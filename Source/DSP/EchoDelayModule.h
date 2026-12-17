#pragma once

#include "DspUtils.h"
#include <juce_dsp/juce_dsp.h>
#include <atomic>

namespace flux
{

// Stereo / Ping-Pong Echo Delay Module:
// - Lagrange3rd interpolated fractional delay line (up to 2500 ms) with smooth time glide
// - Tempo Sync (reads DAW BPM) or Free ms
// - Feedback Low-Cut & High-Cut tone shaping + gentle soft saturation in feedback loop
// - Smart Echo Ducking (ducks wet repeats while dry audio is active)
class EchoDelayModule
{
public:
    struct Params
    {
        bool   bypass     = false;
        bool   tempoSync  = false;
        float  timeMs     = 320.0f;
        int    syncDivIdx = 5;       // 1/4 note
        double hostBpm    = 120.0;
        float  feedbackPct = 36.0f;  // 0..95%
        float  mixPct      = 22.0f;  // 0..100%
        bool   pingPong    = true;
        float  lowCutHz    = 140.0f;
        float  highCutHz   = 6500.0f;
        float  duckPct     = 25.0f;  // 0..100%
    };

    void prepare(double sampleRate, int maxBlockSize, int /*numChannels*/)
    {
        sr = juce::jmax(8000.0, sampleRate);
        maxDelaySamples = static_cast<int>(std::ceil(2.5 * sr)) + 16;

        const juce::dsp::ProcessSpec monoSpec { sr, static_cast<juce::uint32>(maxBlockSize), 1 };
        delayL.prepare(monoSpec);
        delayR.prepare(monoSpec);
        delayL.setMaximumDelayInSamples(maxDelaySamples);
        delayR.setMaximumDelayInSamples(maxDelaySamples);

        hpL.prepare(monoSpec);
        hpR.prepare(monoSpec);
        lpL.prepare(monoSpec);
        lpR.prepare(monoSpec);
        hpL.setType(juce::dsp::StateVariableTPTFilterType::highpass);
        hpR.setType(juce::dsp::StateVariableTPTFilterType::highpass);
        lpL.setType(juce::dsp::StateVariableTPTFilterType::lowpass);
        lpR.setType(juce::dsp::StateVariableTPTFilterType::lowpass);

        smoothedDelaySamples.reset(sr, 0.045); // 45 ms smooth tape-style glide
        smoothedDelaySamples.setCurrentAndTargetValue(static_cast<float>(0.32 * sr));

        lastLowCut = -1.0f;
        lastHighCut = -1.0f;
        updateFilters(140.0f, 6500.0f);

        reset();
    }

    void reset()
    {
        delayL.reset();
        delayR.reset();
        hpL.reset();
        hpR.reset();
        lpL.reset();
        lpR.reset();
        duckEnv = 0.0f;
        wetLevelDb.store(-96.0f, std::memory_order_relaxed);
        activeDelayMs.store(320.0f, std::memory_order_relaxed);
    }

    float computeEffectiveDelayMs(const Params& p) const noexcept
    {
        if (p.tempoSync)
        {
            const double bpm = juce::jlimit(20.0, 300.0, p.hostBpm);
            const double beats = syncDivisionToBeats(p.syncDivIdx);
            const double ms = (60000.0 / bpm) * beats;
            return static_cast<float>(juce::jlimit(10.0, 2400.0, ms));
        }
        return juce::jlimit(10.0f, 2000.0f, p.timeMs);
    }

    void process(juce::AudioBuffer<float>& buffer, const Params& p) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        const int numCh = buffer.getNumChannels();
        if (numSamples <= 0 || numCh <= 0)
            return;

        const float effMs = computeEffectiveDelayMs(p);
        activeDelayMs.store(effMs, std::memory_order_relaxed);

        if (p.bypass)
        {
            wetLevelDb.store(-96.0f, std::memory_order_relaxed);
            return;
        }

        const float targetSamples = juce::jlimit(1.0f, static_cast<float>(maxDelaySamples - 4),
                                                 static_cast<float>(effMs * 0.001 * sr));
        smoothedDelaySamples.setTargetValue(targetSamples);

        const float nyquist = static_cast<float>(sr * 0.45);
        updateFilters(juce::jlimit(20.0f, 2500.0f, p.lowCutHz),
                      juce::jlimit(800.0f, juce::jmin(20000.0f, nyquist), p.highCutHz));

        const float fb = juce::jlimit(0.0f, 0.95f, p.feedbackPct * 0.01f);
        const float mix = juce::jlimit(0.0f, 1.0f, p.mixPct * 0.01f);
        const float duckAmt = juce::jlimit(0.0f, 1.0f, p.duckPct * 0.01f);

        const float duckAtt = timeMsToCoeff(8.0f, sr);
        const float duckRel = timeMsToCoeff(220.0f, sr);

        auto* chL = buffer.getWritePointer(0);
        auto* chR = numCh > 1 ? buffer.getWritePointer(1) : nullptr;

        float wetPeak = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            const float dryL = chL[i];
            const float dryR = chR ? chR[i] : dryL;

            const float dSamples = smoothedDelaySamples.getNextValue();

            // Read delayed signals
            const float delL = delayL.popSample(0, dSamples, true);
            const float delR = delayR.popSample(0, dSamples, true);

            // Shape feedback tone (HPF + LPF) + gentle warm saturation to keep high feedback musical
            float filtL = lpL.processSample(0, hpL.processSample(0, delL));
            float filtR = lpR.processSample(0, hpR.processSample(0, delR));
            filtL = std::tanh(filtL * 0.95f) / 0.95f;
            filtR = std::tanh(filtR * 0.95f) / 0.95f;

            // Feed delay lines (Ping-Pong cross-feeds L <-> R; Stereo keeps L -> L, R -> R)
            if (p.pingPong)
            {
                const float monoIn = 0.5f * (dryL + dryR);
                delayL.pushSample(0, monoIn + filtR * fb);
                delayR.pushSample(0, filtL * fb);
            }
            else
            {
                delayL.pushSample(0, dryL + filtL * fb);
                delayR.pushSample(0, dryR + filtR * fb);
            }

            // Ducking envelope driven by dry signal
            const float dryMag = juce::jmax(std::abs(dryL), std::abs(dryR));
            const float dCoeff = (dryMag > duckEnv) ? duckAtt : duckRel;
            duckEnv = dCoeff * duckEnv + (1.0f - dCoeff) * dryMag;

            // Reduce wet level smoothly when dry signal is loud
            const float duckGain = 1.0f / (1.0f + duckEnv * 7.5f * duckAmt);

            const float wetL = filtL * duckGain;
            const float wetR = filtR * duckGain;

            const float wMag = juce::jmax(std::abs(wetL), std::abs(wetR));
            if (wMag > wetPeak) wetPeak = wMag;

            // Equal-power-ish dry/wet blend (keep full dry up to 50%, fade dry gracefully above 50%)
            const float dryGain = (mix <= 0.5f) ? 1.0f : (1.0f - (mix - 0.5f) * 2.0f);
            const float wetGain = (mix <= 0.5f) ? (mix * 2.0f) : 1.0f;

            chL[i] = dryL * dryGain + wetL * wetGain;
            if (chR)
                chR[i] = dryR * dryGain + wetR * wetGain;
        }

        wetLevelDb.store(linearToDbSafe(wetPeak), std::memory_order_relaxed);
    }

    float getWetLevelDb() const noexcept    { return wetLevelDb.load(std::memory_order_relaxed); }
    float getActiveDelayMs() const noexcept { return activeDelayMs.load(std::memory_order_relaxed); }

private:
    void updateFilters(float lowCut, float highCut) noexcept
    {
        if (std::abs(lowCut - lastLowCut) > 0.5f)
        {
            hpL.setCutoffFrequency(lowCut);
            hpR.setCutoffFrequency(lowCut);
            lastLowCut = lowCut;
        }
        if (std::abs(highCut - lastHighCut) > 1.0f)
        {
            lpL.setCutoffFrequency(highCut);
            lpR.setCutoffFrequency(highCut);
            lastHighCut = highCut;
        }
    }

    double sr = 44100.0;
    int maxDelaySamples = 120000;

    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd> delayL { 120000 };
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd> delayR { 120000 };

    juce::dsp::StateVariableTPTFilter<float> hpL, hpR;
    juce::dsp::StateVariableTPTFilter<float> lpL, lpR;
    float lastLowCut = -1.0f;
    float lastHighCut = -1.0f;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedDelaySamples;
    float duckEnv = 0.0f;

    std::atomic<float> wetLevelDb    { -96.0f };
    std::atomic<float> activeDelayMs { 320.0f };
};

} // namespace flux
