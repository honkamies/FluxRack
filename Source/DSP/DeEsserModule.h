#pragma once

#include "DspUtils.h"
#include <juce_dsp/juce_dsp.h>
#include <atomic>

namespace flux
{

// Split-Band Visual De-Esser:
// Uses phase-coherent LR4 crossover around the chosen sibilance center frequency (2-12 kHz)
// to compress ONLY harsh "S/T/Sh" energy while leaving warmth and mid-body 100% untouched!
class DeEsserModule
{
public:
    struct Params
    {
        bool  bypass   = false;
        float freqHz   = 6500.0f;
        float threshDb = -24.0f;
        float rangeDb  = 9.0f;   // 0..24 dB max cut
        bool  listen   = false;
    };

    void prepare(double sampleRate, int maxBlockSize, int numChannels)
    {
        sr = juce::jmax(8000.0, sampleRate);
        const juce::dsp::ProcessSpec spec { sr, static_cast<juce::uint32>(maxBlockSize), static_cast<juce::uint32>(juce::jlimit(1, 2, numChannels)) };

        splitLP.prepare(spec);
        splitHP.prepare(spec);
        splitLP.setType(juce::dsp::LinkwitzRileyFilterType::lowpass);
        splitHP.setType(juce::dsp::LinkwitzRileyFilterType::highpass);
        lastCutoff = -1.0f;
        reset();
    }

    void reset()
    {
        splitLP.reset();
        splitHP.reset();
        sibEnvDb = -96.0f;
        grDb.store(0.0f, std::memory_order_relaxed);
        sibLevelDb.store(-96.0f, std::memory_order_relaxed);
    }

    void process(juce::AudioBuffer<float>& buffer, const Params& p) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        const int numCh = juce::jmin(2, buffer.getNumChannels());
        if (numSamples <= 0 || numCh <= 0)
            return;

        if (p.bypass)
        {
            grDb.store(0.0f, std::memory_order_relaxed);
            sibLevelDb.store(-96.0f, std::memory_order_relaxed);
            return;
        }

        // Split slightly below center sibilance frequency so full sibilance band lives in HP
        const float splitHz = juce::jlimit(1500.0f, static_cast<float>(sr * 0.42), p.freqHz * 0.68f);
        if (std::abs(splitHz - lastCutoff) > 5.0f)
        {
            splitLP.setCutoffFrequency(splitHz);
            splitHP.setCutoffFrequency(splitHz);
            lastCutoff = splitHz;
        }

        const float attCoeff = timeMsToCoeff(0.8f, sr);
        const float relCoeff = timeMsToCoeff(45.0f, sr);
        const float maxCut   = juce::jlimit(0.0f, 24.0f, p.rangeDb);

        auto* chL = buffer.getWritePointer(0);
        auto* chR = numCh > 1 ? buffer.getWritePointer(1) : nullptr;

        float minGr = 0.0f;
        float peakSib = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            const float inL = chL[i];
            const float inR = chR ? chR[i] : inL;

            const float loL = splitLP.processSample(0, inL);
            const float hiL = splitHP.processSample(0, inL);
            const float loR = chR ? splitLP.processSample(1, inR) : loL;
            const float hiR = chR ? splitHP.processSample(1, inR) : hiL;

            const float hiMag = juce::jmax(std::abs(hiL), std::abs(hiR));
            if (hiMag > peakSib) peakSib = hiMag;
            const float hiDb = linearToDbSafe(hiMag);

            const float c = (hiDb > sibEnvDb) ? attCoeff : relCoeff;
            sibEnvDb = c * sibEnvDb + (1.0f - c) * hiDb;

            float reductionDb = 0.0f;
            const float over = sibEnvDb - p.threshDb;
            if (over > 0.0f)
                reductionDb = -juce::jmin(maxCut, over * 0.85f);

            if (reductionDb < minGr) minGr = reductionDb;

            const float hiGain = dbToLinearSafe(reductionDb);
            if (p.listen)
            {
                chL[i] = hiL * hiGain;
                if (chR) chR[i] = hiR * hiGain;
            }
            else
            {
                chL[i] = loL + hiL * hiGain;
                if (chR) chR[i] = loR + hiR * hiGain;
            }
        }

        grDb.store(minGr, std::memory_order_relaxed);
        sibLevelDb.store(linearToDbSafe(peakSib), std::memory_order_relaxed);
    }

    float getGainReductionDb() const noexcept { return grDb.load(std::memory_order_relaxed); }
    float getSibilanceLevelDb() const noexcept { return sibLevelDb.load(std::memory_order_relaxed); }

private:
    double sr = 48000.0;
    float lastCutoff = -1.0f;
    juce::dsp::LinkwitzRileyFilter<float> splitLP, splitHP;
    float sibEnvDb = -96.0f;

    std::atomic<float> grDb       { 0.0f };
    std::atomic<float> sibLevelDb { -96.0f };
};

} // namespace flux
