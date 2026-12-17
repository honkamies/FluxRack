#pragma once

#include "DspUtils.h"
#include <juce_dsp/juce_dsp.h>
#include <atomic>

namespace flux
{

// Lush Algorithmic Stereo Space Reverb (Vocal Plate / Studio Room / Lush Hall):
// - Fractional Pre-Delay (0..150 ms) so dry vocal/guitar transients stay upfront
// - Low-Cut & High-Frequency Damping on wet signal
// - Smart Vocal/Instrument Ducking (ducks reverb wash during active phrases, blooms in gaps!)
// - Stereo Width control
class SpaceReverbModule
{
public:
    struct Params
    {
        bool  bypass     = false;
        int   mode       = 0;      // 0=Plate, 1=Studio Room, 2=Lush Hall
        float decaySec   = 1.8f;   // 0.2..8.0 s
        float preDelayMs = 24.0f;  // 0..150 ms
        float dampingHz  = 6500.0f;
        float lowCutHz   = 160.0f;
        float widthPct   = 85.0f;
        float duckPct    = 30.0f;
        float mixPct     = 18.0f;
    };

    void prepare(double sampleRate, int maxBlockSize, int /*numChannels*/)
    {
        sr = juce::jmax(8000.0, sampleRate);
        const juce::dsp::ProcessSpec monoSpec { sr, static_cast<juce::uint32>(maxBlockSize), 1 };
        const juce::dsp::ProcessSpec stereoSpec { sr, static_cast<juce::uint32>(maxBlockSize), 2 };

        maxPreSamples = static_cast<int>(std::ceil(0.20 * sr)) + 16;
        preDelayL.prepare(monoSpec);
        preDelayR.prepare(monoSpec);
        preDelayL.setMaximumDelayInSamples(maxPreSamples);
        preDelayR.setMaximumDelayInSamples(maxPreSamples);

        reverb.prepare(stereoSpec);
        wetHpf.prepare(stereoSpec);
        wetHpf.setType(juce::dsp::StateVariableTPTFilterType::highpass);
        wetLpf.prepare(stereoSpec);
        wetLpf.setType(juce::dsp::StateVariableTPTFilterType::lowpass);

        wetBuf.setSize(2, juce::jmax(64, maxBlockSize));
        reset();
    }

    void reset()
    {
        preDelayL.reset();
        preDelayR.reset();
        reverb.reset();
        wetHpf.reset();
        wetLpf.reset();
        duckEnv = 0.0f;
        wetLevelDb.store(-96.0f, std::memory_order_relaxed);
    }

    void process(juce::AudioBuffer<float>& buffer, const Params& p) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        const int numCh = juce::jmin(2, buffer.getNumChannels());
        if (numSamples <= 0 || numCh <= 0)
            return;

        if (p.bypass)
        {
            wetLevelDb.store(-96.0f, std::memory_order_relaxed);
            return;
        }

        if (wetBuf.getNumSamples() < numSamples)
            wetBuf.setSize(2, numSamples, false, false, true);

        const float preSamples = juce::jlimit(0.0f, static_cast<float>(maxPreSamples - 4),
                                              static_cast<float>(p.preDelayMs * 0.001 * sr));

        // Feed pre-delayed input into wetBuf
        const float* inL = buffer.getReadPointer(0);
        const float* inR = numCh > 1 ? buffer.getReadPointer(1) : inL;
        float* wL = wetBuf.getWritePointer(0);
        float* wR = wetBuf.getWritePointer(1);

        for (int i = 0; i < numSamples; ++i)
        {
            preDelayL.pushSample(0, inL[i]);
            preDelayR.pushSample(0, inR[i]);
            wL[i] = (preSamples > 1.0f) ? preDelayL.popSample(0, preSamples, true) : inL[i];
            wR[i] = (preSamples > 1.0f) ? preDelayR.popSample(0, preSamples, true) : inR[i];
        }

        // Map user-friendly Mode + Decay + Damping + Width to JUCE Reverb parameters
        juce::dsp::Reverb::Parameters rp;
        const float decayNorm = juce::jlimit(0.0f, 1.0f, (p.decaySec - 0.2f) / 7.8f);
        const float modeRoomBase = (p.mode == 0) ? 0.56f : ((p.mode == 1) ? 0.38f : 0.72f);
        rp.roomSize = juce::jlimit(0.15f, 0.98f, modeRoomBase + decayNorm * (0.97f - modeRoomBase));

        const float dampNorm = 1.0f - juce::jlimit(0.0f, 1.0f, (std::log10(juce::jmax(1000.0f, p.dampingHz)) - 3.0f) / 1.204f);
        rp.damping = juce::jlimit(0.05f, 0.95f, dampNorm);
        rp.width   = juce::jlimit(0.0f, 1.0f, p.widthPct * 0.01f);
        rp.wetLevel = 1.0f;
        rp.dryLevel = 0.0f;
        rp.freezeMode = 0.0f;
        reverb.setParameters(rp);

        juce::dsp::AudioBlock<float> wetBlock(wetBuf.getArrayOfWritePointers(), 2, static_cast<size_t>(numSamples));
        juce::dsp::ProcessContextReplacing<float> ctx(wetBlock);
        reverb.process(ctx);

        // Tone shape wet tail (Low-Cut + High-Cut) + Smart Ducking + Dry/Wet Mix
        wetHpf.setCutoffFrequency(juce::jlimit(20.0f, 1000.0f, p.lowCutHz));
        wetLpf.setCutoffFrequency(juce::jlimit(1000.0f, static_cast<float>(sr * 0.44), p.dampingHz));

        const float mix = juce::jlimit(0.0f, 1.0f, p.mixPct * 0.01f);
        const float duckAmt = juce::jlimit(0.0f, 1.0f, p.duckPct * 0.01f);
        const float duckAtt = timeMsToCoeff(10.0f, sr);
        const float duckRel = timeMsToCoeff(260.0f, sr);

        const float dryGain = (mix <= 0.5f) ? 1.0f : (1.0f - (mix - 0.5f) * 2.0f);
        const float wetGain = (mix <= 0.5f) ? (mix * 1.9f) : 0.95f;

        auto* outL = buffer.getWritePointer(0);
        auto* outR = numCh > 1 ? buffer.getWritePointer(1) : nullptr;
        float wetPeak = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            const float dL = outL[i];
            const float dR = outR ? outR[i] : dL;

            const float dryMag = juce::jmax(std::abs(dL), std::abs(dR));
            const float dc = (dryMag > duckEnv) ? duckAtt : duckRel;
            duckEnv = dc * duckEnv + (1.0f - dc) * dryMag;
            const float duckScale = 1.0f / (1.0f + duckEnv * 7.0f * duckAmt);

            const float fL = wetLpf.processSample(0, wetHpf.processSample(0, wL[i])) * duckScale;
            const float fR = wetLpf.processSample(1, wetHpf.processSample(1, wR[i])) * duckScale;

            wetPeak = juce::jmax(wetPeak, juce::jmax(std::abs(fL), std::abs(fR)));

            outL[i] = dL * dryGain + fL * wetGain;
            if (outR) outR[i] = dR * dryGain + fR * wetGain;
        }

        wetLevelDb.store(linearToDbSafe(wetPeak), std::memory_order_relaxed);
    }

    float getWetLevelDb() const noexcept { return wetLevelDb.load(std::memory_order_relaxed); }

private:
    double sr = 48000.0;
    int maxPreSamples = 12000;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> preDelayL { 12000 };
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> preDelayR { 12000 };
    juce::dsp::Reverb reverb;
    juce::dsp::StateVariableTPTFilter<float> wetHpf, wetLpf;
    juce::AudioBuffer<float> wetBuf;
    float duckEnv = 0.0f;

    std::atomic<float> wetLevelDb { -96.0f };
};

} // namespace flux
