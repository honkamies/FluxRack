#pragma once

#include "DspUtils.h"
#include <juce_dsp/juce_dsp.h>
#include <atomic>

namespace flux
{

class NoiseGateModule
{
public:
    struct Params
    {
        bool  bypass    = false;
        float threshDb  = -46.0f;
        float hystDb    = 4.0f;
        float attackMs  = 1.5f;
        float holdMs    = 60.0f;
        float releaseMs = 180.0f;
        float rangeDb   = -60.0f;
    };

    void prepare(double sampleRate, int maxBlockSize, int /*numChannels*/)
    {
        sr = juce::jmax(8000.0, sampleRate);
        juce::dsp::ProcessSpec spec { sr, static_cast<juce::uint32>(maxBlockSize), 1 };
        detectorHpf.prepare(spec);
        detectorHpf.setType(juce::dsp::StateVariableTPTFilterType::highpass);
        detectorHpf.setCutoffFrequency(75.0f);
        reset();
    }

    void reset()
    {
        detectorHpf.reset();
        envDetector = 0.0f;
        gateGain = 1.0f;
        gateOpen = false;
        holdCounterSamples = 0;
        inputLevelDb.store(-96.0f, std::memory_order_relaxed);
        gainReductionDb.store(0.0f, std::memory_order_relaxed);
        openAmount.store(0.0f, std::memory_order_relaxed);
    }

    void process(juce::AudioBuffer<float>& buffer, const Params& p) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        const int numCh = buffer.getNumChannels();
        if (numSamples <= 0 || numCh <= 0)
            return;

        if (p.bypass)
        {
            // Still track input level so meter stays alive
            float peak = 0.0f;
            for (int ch = 0; ch < numCh; ++ch)
                peak = juce::jmax(peak, buffer.getMagnitude(ch, 0, numSamples));
            inputLevelDb.store(linearToDbSafe(peak), std::memory_order_relaxed);
            gainReductionDb.store(0.0f, std::memory_order_relaxed);
            openAmount.store(1.0f, std::memory_order_relaxed);
            return;
        }

        const float openThreshLin  = dbToLinearSafe(p.threshDb);
        const float closeThreshLin = dbToLinearSafe(p.threshDb - juce::jmax(0.0f, p.hystDb));
        const float floorGain      = (p.rangeDb <= -79.5f) ? 0.0f : dbToLinearSafe(p.rangeDb);

        const float detAttackCoeff  = timeMsToCoeff(0.5f, sr);
        const float detReleaseCoeff = timeMsToCoeff(35.0f, sr);

        const float gainAttackCoeff  = timeMsToCoeff(juce::jmax(0.1f, p.attackMs), sr);
        const float gainReleaseCoeff = timeMsToCoeff(juce::jmax(5.0f, p.releaseMs), sr);
        const int   holdSamples      = static_cast<int>(juce::jmax(0.0f, p.holdMs) * 0.001 * sr);

        float blockPeak = 0.0f;
        float minGain = 1.0f;

        auto* left  = buffer.getWritePointer(0);
        auto* right = numCh > 1 ? buffer.getWritePointer(1) : nullptr;

        for (int i = 0; i < numSamples; ++i)
        {
            const float inL = left[i];
            const float inR = right ? right[i] : inL;

            // Stereo-linked detector (75 Hz HPF keeps low-end rumble from falsely opening gate)
            const float rawMag = juce::jmax(std::abs(inL), std::abs(inR));
            if (rawMag > blockPeak)
                blockPeak = rawMag;

            const float detSample = detectorHpf.processSample(0, 0.5f * (inL + inR));
            const float monoMag = juce::jmax(std::abs(detSample), 0.35f * rawMag);

            // Fast attack / smooth release level follower for stable gating
            const float coeff = (monoMag > envDetector) ? detAttackCoeff : detReleaseCoeff;
            envDetector = coeff * envDetector + (1.0f - coeff) * monoMag;

            // Hysteresis + Hold state machine
            if (!gateOpen)
            {
                if (envDetector >= openThreshLin)
                {
                    gateOpen = true;
                    holdCounterSamples = holdSamples;
                }
            }
            else
            {
                if (envDetector >= closeThreshLin)
                {
                    holdCounterSamples = holdSamples;
                }
                else if (holdCounterSamples > 0)
                {
                    --holdCounterSamples;
                }
                else
                {
                    gateOpen = false;
                }
            }

            const float targetGain = gateOpen ? 1.0f : floorGain;
            const float smoothCoeff = (targetGain > gateGain) ? gainAttackCoeff : gainReleaseCoeff;
            gateGain = smoothCoeff * gateGain + (1.0f - smoothCoeff) * targetGain;

            if (gateGain < minGain)
                minGain = gateGain;

            left[i] = inL * gateGain;
            if (right)
                right[i] = inR * gateGain;
        }

        inputLevelDb.store(linearToDbSafe(blockPeak), std::memory_order_relaxed);
        gainReductionDb.store(linearToDbSafe(minGain, -80.0f), std::memory_order_relaxed);
        openAmount.store(gateOpen ? 1.0f : juce::jlimit(0.0f, 1.0f, (gateGain - floorGain) / juce::jmax(1e-4f, 1.0f - floorGain)),
                         std::memory_order_relaxed);
    }

    float getInputLevelDb() const noexcept    { return inputLevelDb.load(std::memory_order_relaxed); }
    float getGainReductionDb() const noexcept { return gainReductionDb.load(std::memory_order_relaxed); }
    float getOpenAmount() const noexcept      { return openAmount.load(std::memory_order_relaxed); }

private:
    double sr = 44100.0;
    juce::dsp::StateVariableTPTFilter<float> detectorHpf;

    float envDetector = 0.0f;
    float gateGain = 1.0f;
    bool  gateOpen = false;
    int   holdCounterSamples = 0;

    std::atomic<float> inputLevelDb { -96.0f };
    std::atomic<float> gainReductionDb { 0.0f };
    std::atomic<float> openAmount { 0.0f };
};

} // namespace flux
