#pragma once

#include "DspUtils.h"
#include <juce_dsp/juce_dsp.h>
#include <atomic>

namespace flux
{

// Selective-Band Visual Compressor:
// - Phase-coherent 3-band LR4 (24 dB/oct) crossover splits audio into [Low | Focus Band | High].
// - Compresses ONLY the Focus Band (or Full Band with zero crossover overhead when 20 Hz - 20 kHz).
// - Streams live dynamics history + pre/post FFT audio into lock-free buffers for the UI window.
class FocusCompModule
{
public:
    struct Params
    {
        bool  bypass    = false;
        float threshDb  = -20.0f;
        float ratio     = 4.0f;
        float kneeDb    = 6.0f;
        float attackMs  = 8.0f;
        float releaseMs = 120.0f;
        float makeupDb  = 2.0f;
        float mixPct    = 100.0f;
        float lowFreq   = 20.0f;
        float highFreq  = 20000.0f;
        bool  bandSolo  = false;
    };

    static constexpr size_t historySize = 256;
    static constexpr size_t fftSize     = 2048;

    void prepare(double sampleRate, int maxBlockSize, int numChannels)
    {
        sr = juce::jmax(8000.0, sampleRate);
        const int ch = juce::jmax(1, numChannels);
        const juce::dsp::ProcessSpec spec { sr, static_cast<juce::uint32>(maxBlockSize), static_cast<juce::uint32>(ch) };

        lowSplitLP.prepare(spec);
        lowSplitHP.prepare(spec);
        highSplitLP.prepare(spec);
        highSplitHP.prepare(spec);
        lowPhaseMatchLP.prepare(spec);
        lowPhaseMatchHP.prepare(spec);

        lowSplitLP.setType(juce::dsp::LinkwitzRileyFilterType::lowpass);
        lowSplitHP.setType(juce::dsp::LinkwitzRileyFilterType::highpass);
        highSplitLP.setType(juce::dsp::LinkwitzRileyFilterType::lowpass);
        highSplitHP.setType(juce::dsp::LinkwitzRileyFilterType::highpass);
        lowPhaseMatchLP.setType(juce::dsp::LinkwitzRileyFilterType::lowpass);
        lowPhaseMatchHP.setType(juce::dsp::LinkwitzRileyFilterType::highpass);

        lastLowFreq = -1.0f;
        lastHighFreq = -1.0f;
        updateCrossovers(20.0f, 20000.0f);

        // ~60 Hz UI scroll rate -> bucket size in samples
        historyBucketSize = juce::jmax(64, static_cast<int>(sr / 55.0));

        reset();
    }

    void reset()
    {
        lowSplitLP.reset();
        lowSplitHP.reset();
        highSplitLP.reset();
        highSplitHP.reset();
        lowPhaseMatchLP.reset();
        lowPhaseMatchHP.reset();

        envDb = -96.0f;
        bucketCounter = 0;
        bucketInPeak = 0.0f;
        bucketOutPeak = 0.0f;
        bucketMinGrDb = 0.0f;

        historyBuffer.reset();
        spectrumFifo.reset();

        currentInputDb.store(-96.0f, std::memory_order_relaxed);
        currentOutputDb.store(-96.0f, std::memory_order_relaxed);
        currentGrDb.store(0.0f, std::memory_order_relaxed);
    }

    // Soft-knee static transfer curve: returns desired gain reduction in dB (<= 0.0)
    static float computeGainReductionDb(float inputDb, float threshDb, float ratio, float kneeDb) noexcept
    {
        if (ratio <= 1.001f)
            return 0.0f;

        const float slope = 1.0f - (1.0f / ratio);
        const float halfKnee = 0.5f * juce::jmax(0.0f, kneeDb);
        const float overDb = inputDb - threshDb;

        if (halfKnee <= 0.01f)
        {
            return (overDb > 0.0f) ? (-overDb * slope) : 0.0f;
        }

        if (overDb <= -halfKnee)
        {
            return 0.0f;
        }
        else if (overDb >= halfKnee)
        {
            return -overDb * slope;
        }
        else
        {
            const float x = overDb + halfKnee;
            return -slope * (x * x) / (2.0f * kneeDb);
        }
    }

    void process(juce::AudioBuffer<float>& buffer, const Params& p) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        const int numCh = buffer.getNumChannels();
        if (numSamples <= 0 || numCh <= 0)
            return;

        // Enforce valid frequency ordering
        const float nyquistLimit = static_cast<float>(sr * 0.45);
        float lowF  = juce::jlimit(20.0f, nyquistLimit * 0.85f, p.lowFreq);
        float highF = juce::jlimit(lowF * 1.15f, juce::jmin(20000.0f, nyquistLimit), p.highFreq);

        const bool useLowSplit  = (lowF > 23.0f);
        const bool useHighSplit = (highF < juce::jmin(19600.0f, nyquistLimit * 0.96f));
        const bool useBandSplit = useLowSplit || useHighSplit;

        if (useBandSplit)
            updateCrossovers(lowF, highF);

        const float attackCoeff  = timeMsToCoeff(juce::jmax(0.1f, p.attackMs), sr);
        const float releaseCoeff = timeMsToCoeff(juce::jmax(5.0f, p.releaseMs), sr);
        const float makeupLin    = dbToLinearSafe(p.makeupDb);
        const float mixWet       = juce::jlimit(0.0f, 1.0f, p.mixPct * 0.01f);

        auto* chL = buffer.getWritePointer(0);
        auto* chR = numCh > 1 ? buffer.getWritePointer(1) : nullptr;

        float blockInPeak = 0.0f;
        float blockOutPeak = 0.0f;
        float blockMinGrDb = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            const float rawL = chL[i];
            const float rawR = chR ? chR[i] : rawL;
            const float preMono = 0.5f * (rawL + rawR);

            // Split into Low, Focus, High with LR4 phase alignment
            float lowL = 0.0f, lowR = 0.0f;
            float focL = rawL, focR = rawR;
            float highL = 0.0f, highR = 0.0f;

            if (useBandSplit)
            {
                float midHighL = rawL;
                float midHighR = rawR;

                if (useLowSplit)
                {
                    lowL     = lowSplitLP.processSample(0, rawL);
                    midHighL = lowSplitHP.processSample(0, rawL);
                    if (chR)
                    {
                        lowR     = lowSplitLP.processSample(1, rawR);
                        midHighR = lowSplitHP.processSample(1, rawR);
                    }
                    else
                    {
                        lowR = lowL;
                        midHighR = midHighL;
                    }
                }

                if (useHighSplit)
                {
                    focL  = highSplitLP.processSample(0, midHighL);
                    highL = highSplitHP.processSample(0, midHighL);
                    if (chR)
                    {
                        focR  = highSplitLP.processSample(1, midHighR);
                        highR = highSplitHP.processSample(1, midHighR);
                    }
                    else
                    {
                        focR = focL;
                        highR = highL;
                    }

                    // Match phase of Low band with High crossover via LR4 all-pass (LP + HP)
                    if (useLowSplit)
                    {
                        const float lpL = lowPhaseMatchLP.processSample(0, lowL);
                        const float hpL = lowPhaseMatchHP.processSample(0, lowL);
                        lowL = lpL + hpL;
                        if (chR)
                        {
                            const float lpR = lowPhaseMatchLP.processSample(1, lowR);
                            const float hpR = lowPhaseMatchHP.processSample(1, lowR);
                            lowR = lpR + hpR;
                        }
                        else
                        {
                            lowR = lowL;
                        }
                    }
                }
                else
                {
                    focL = midHighL;
                    focR = midHighR;
                }
            }

            // Detect stereo-linked peak level of Focus band
            const float focMag = juce::jmax(std::abs(focL), std::abs(focR));
            const float focDb  = linearToDbSafe(focMag);

            float grDb = 0.0f;
            float compFocL = focL;
            float compFocR = focR;

            if (!p.bypass)
            {
                // Smooth envelope in dB domain (ballistics on detector)
                const float coeff = (focDb > envDb) ? attackCoeff : releaseCoeff;
                envDb = coeff * envDb + (1.0f - coeff) * focDb;

                grDb = computeGainReductionDb(envDb, p.threshDb, p.ratio, p.kneeDb);
                const float gainLin = dbToLinearSafe(grDb) * makeupLin;

                compFocL = focL * (1.0f - mixWet) + (focL * gainLin) * mixWet;
                compFocR = focR * (1.0f - mixWet) + (focR * gainLin) * mixWet;
            }
            else
            {
                envDb = releaseCoeff * envDb + (1.0f - releaseCoeff) * focDb;
            }

            // Recombine bands (or solo Focus band for auditioning!)
            float outL = 0.0f;
            float outR = 0.0f;

            if (p.bandSolo && useBandSplit)
            {
                outL = compFocL;
                outR = compFocR;
            }
            else if (useBandSplit)
            {
                outL = lowL + compFocL + highL;
                outR = lowR + compFocR + highR;
            }
            else
            {
                outL = compFocL;
                outR = compFocR;
            }

            chL[i] = outL;
            if (chR)
                chR[i] = outR;

            const float postMono = 0.5f * (outL + outR);
            spectrumFifo.pushSample(preMono, postMono);

            // Track Focus band pre/post peak for the scrolling waveform display
            const float compFocMag = juce::jmax(std::abs(compFocL), std::abs(compFocR));
            if (focMag > bucketInPeak)      bucketInPeak  = focMag;
            if (compFocMag > bucketOutPeak) bucketOutPeak = compFocMag;
            if (grDb < bucketMinGrDb)       bucketMinGrDb = grDb;

            if (focMag > blockInPeak)       blockInPeak   = focMag;
            if (compFocMag > blockOutPeak)  blockOutPeak  = compFocMag;
            if (grDb < blockMinGrDb)        blockMinGrDb  = grDb;

            if (++bucketCounter >= historyBucketSize)
            {
                DynamicsHistoryFrame frame;
                frame.inputDb  = linearToDbSafe(bucketInPeak);
                frame.outputDb = linearToDbSafe(bucketOutPeak);
                frame.grDb     = bucketMinGrDb;
                historyBuffer.push(frame);

                bucketCounter = 0;
                bucketInPeak  = 0.0f;
                bucketOutPeak = 0.0f;
                bucketMinGrDb = 0.0f;
            }
        }

        currentInputDb.store(linearToDbSafe(blockInPeak), std::memory_order_relaxed);
        currentOutputDb.store(linearToDbSafe(blockOutPeak), std::memory_order_relaxed);
        currentGrDb.store(blockMinGrDb, std::memory_order_relaxed);
    }

    const DynamicsHistoryBuffer<historySize>& getHistoryBuffer() const noexcept { return historyBuffer; }
    const SpectrumAudioFifo<fftSize>& getSpectrumFifo() const noexcept          { return spectrumFifo; }

    float getCurrentInputDb() const noexcept  { return currentInputDb.load(std::memory_order_relaxed); }
    float getCurrentOutputDb() const noexcept { return currentOutputDb.load(std::memory_order_relaxed); }
    float getCurrentGrDb() const noexcept     { return currentGrDb.load(std::memory_order_relaxed); }

private:
    void updateCrossovers(float lowF, float highF) noexcept
    {
        if (std::abs(lowF - lastLowFreq) > 0.25f)
        {
            lowSplitLP.setCutoffFrequency(lowF);
            lowSplitHP.setCutoffFrequency(lowF);
            lastLowFreq = lowF;
        }
        if (std::abs(highF - lastHighFreq) > 0.25f)
        {
            highSplitLP.setCutoffFrequency(highF);
            highSplitHP.setCutoffFrequency(highF);
            lowPhaseMatchLP.setCutoffFrequency(highF);
            lowPhaseMatchHP.setCutoffFrequency(highF);
            lastHighFreq = highF;
        }
    }

    double sr = 44100.0;
    float lastLowFreq = -1.0f;
    float lastHighFreq = -1.0f;

    juce::dsp::LinkwitzRileyFilter<float> lowSplitLP;
    juce::dsp::LinkwitzRileyFilter<float> lowSplitHP;
    juce::dsp::LinkwitzRileyFilter<float> highSplitLP;
    juce::dsp::LinkwitzRileyFilter<float> highSplitHP;
    juce::dsp::LinkwitzRileyFilter<float> lowPhaseMatchLP;
    juce::dsp::LinkwitzRileyFilter<float> lowPhaseMatchHP;

    float envDb = -96.0f;

    int historyBucketSize = 750;
    int bucketCounter = 0;
    float bucketInPeak = 0.0f;
    float bucketOutPeak = 0.0f;
    float bucketMinGrDb = 0.0f;

    DynamicsHistoryBuffer<historySize> historyBuffer;
    SpectrumAudioFifo<fftSize> spectrumFifo;

    std::atomic<float> currentInputDb  { -96.0f };
    std::atomic<float> currentOutputDb { -96.0f };
    std::atomic<float> currentGrDb     { 0.0f };
};

} // namespace flux
