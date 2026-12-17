#pragma once

#include "DspUtils.h"
#include <vector>
#include <atomic>

namespace flux
{

// Overall Compressor / Limiter ("Total Steady"):
// Stage 1: Program-adaptive RMS Steady Auto-Leveler (evens out quiet & loud sections smoothly).
// Stage 2: 1.5 ms Lookahead Brickwall Limiter (guarantees steady, loud, zero-clipping output).
class TotalLevelerModule
{
public:
    struct Params
    {
        bool  bypass     = false;
        float steadyPct  = 45.0f;  // 0..100% auto-leveling & glue intensity
        float driveDb    = 3.0f;   // 0..24 dB input push into limiter
        float ceilingDb  = -0.5f;  // -12..-0.1 dB strict brickwall ceiling
        float releaseMs  = 80.0f;  // 10..500 ms limiter release
    };

    void prepare(double sampleRate, int /*maxBlockSize*/, int /*numChannels*/)
    {
        sr = juce::jmax(8000.0, sampleRate);
        // 1.5 ms lookahead for clean transient limiting
        lookaheadSamples = juce::jmax(8, static_cast<int>(std::round(0.0015 * sr)));
        lookaheadL.assign(static_cast<size_t>(lookaheadSamples), 0.0f);
        lookaheadR.assign(static_cast<size_t>(lookaheadSamples), 0.0f);
        peakWindow.assign(static_cast<size_t>(lookaheadSamples), 0.0f);
        reset();
    }

    void reset()
    {
        std::fill(lookaheadL.begin(), lookaheadL.end(), 0.0f);
        std::fill(lookaheadR.begin(), lookaheadR.end(), 0.0f);
        std::fill(peakWindow.begin(), peakWindow.end(), 0.0f);
        writePos = 0;

        rmsSq = 0.0f;
        steadyGainDb = 0.0f;
        limGainLin = 1.0f;

        steadyGrDb.store(0.0f, std::memory_order_relaxed);
        limiterGrDb.store(0.0f, std::memory_order_relaxed);
    }

    int getLatencySamples() const noexcept { return lookaheadSamples; }

    void process(juce::AudioBuffer<float>& buffer, const Params& p) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        const int numCh = buffer.getNumChannels();
        if (numSamples <= 0 || numCh <= 0)
            return;

        if (p.bypass)
        {
            steadyGrDb.store(0.0f, std::memory_order_relaxed);
            limiterGrDb.store(0.0f, std::memory_order_relaxed);
            return;
        }

        const float steadyAmt   = juce::jlimit(0.0f, 1.0f, p.steadyPct * 0.01f);
        const float driveLin    = dbToLinearSafe(p.driveDb);
        const float ceilingLin  = dbToLinearSafe(juce::jlimit(-18.0f, -0.05f, p.ceilingDb));

        // Stage 1 (Steady Auto-Leveler) coefficients: ~250ms RMS window, smooth attack/release
        const float rmsCoeff        = timeMsToCoeff(220.0f, sr);
        const float steadyAttCoeff  = timeMsToCoeff(65.0f, sr);
        const float steadyRelCoeff  = timeMsToCoeff(380.0f, sr);

        // Target RMS level scales smoothly as Steady increases (-16 dBFS target)
        const float targetRmsDb = -16.0f;
        // Never boost pure silence/noise floor below -52 dBFS!
        const float noiseGuardDb = -52.0f;

        // Stage 2 (Lookahead Limiter) coefficients
        const float limAttackCoeff  = timeMsToCoeff(0.35f, sr);
        const float limReleaseCoeff = timeMsToCoeff(juce::jmax(10.0f, p.releaseMs), sr);

        auto* chL = buffer.getWritePointer(0);
        auto* chR = numCh > 1 ? buffer.getWritePointer(1) : nullptr;

        float worstSteadyDb = 0.0f;
        float minLimGain = 1.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            float inL = chL[i];
            float inR = chR ? chR[i] : inL;

            // --- Stage 1: Steady RMS Auto-Leveler & Glue ---
            const float instSq = 0.5f * (inL * inL + inR * inR);
            rmsSq = rmsCoeff * rmsSq + (1.0f - rmsCoeff) * instSq;
            const float rmsDb = linearToDbSafe(std::sqrt(juce::jmax(0.0f, rmsSq)));

            float desiredSteadyDb = 0.0f;
            if (steadyAmt > 0.001f && rmsDb > noiseGuardDb)
            {
                // Smooth fade-in above noiseGuardDb so quiet background doesn't pump up
                const float gateBlend = juce::jlimit(0.0f, 1.0f, (rmsDb - noiseGuardDb) / 10.0f);
                const float diffDb = targetRmsDb - rmsDb;

                // Upward leveling (capped at +9 dB) + downward glue compression (capped at -14 dB)
                float rawCorrection = 0.0f;
                if (diffDb > 0.0f)
                    rawCorrection = juce::jmin(9.0f, diffDb * 0.55f);
                else
                    rawCorrection = juce::jmax(-14.0f, diffDb * 0.72f);

                desiredSteadyDb = rawCorrection * steadyAmt * gateBlend;
            }

            const float sCoeff = (desiredSteadyDb < steadyGainDb) ? steadyAttCoeff : steadyRelCoeff;
            steadyGainDb = sCoeff * steadyGainDb + (1.0f - sCoeff) * desiredSteadyDb;

            if (std::abs(steadyGainDb) > std::abs(worstSteadyDb))
                worstSteadyDb = steadyGainDb;

            const float stage1Gain = dbToLinearSafe(steadyGainDb) * driveLin;
            const float preLimL = inL * stage1Gain;
            const float preLimR = inR * stage1Gain;

            // --- Stage 2: Lookahead Brickwall Peak Limiter ---
            const float absPeak = juce::jmax(std::abs(preLimL), std::abs(preLimR));

            // Push into lookahead ring buffer
            const float delayedL = lookaheadL[static_cast<size_t>(writePos)];
            const float delayedR = lookaheadR[static_cast<size_t>(writePos)];
            lookaheadL[static_cast<size_t>(writePos)] = preLimL;
            lookaheadR[static_cast<size_t>(writePos)] = preLimR;
            peakWindow[static_cast<size_t>(writePos)] = absPeak;

            writePos = (writePos + 1) % lookaheadSamples;

            // Find peak across the entire lookahead window (typically 66-72 samples at 44.1/48 kHz)
            float windowMax = 0.0f;
            for (int k = 0; k < lookaheadSamples; ++k)
            {
                const float pk = peakWindow[static_cast<size_t>(k)];
                if (pk > windowMax) windowMax = pk;
            }

            const float requiredGain = (windowMax > ceilingLin) ? (ceilingLin / windowMax) : 1.0f;

            // Fast attack to catch lookahead peak, smooth release afterward
            const float lCoeff = (requiredGain < limGainLin) ? limAttackCoeff : limReleaseCoeff;
            limGainLin = lCoeff * limGainLin + (1.0f - lCoeff) * requiredGain;

            // Strict safety clamp on the delayed sample so ceiling is NEVER exceeded
            const float delayedPeak = juce::jmax(std::abs(delayedL), std::abs(delayedR));
            float appliedGain = limGainLin;
            if (delayedPeak * appliedGain > ceilingLin && delayedPeak > 1e-6f)
            {
                appliedGain = ceilingLin / delayedPeak;
                limGainLin = juce::jmin(limGainLin, appliedGain);
            }

            if (appliedGain < minLimGain)
                minLimGain = appliedGain;

            chL[i] = delayedL * appliedGain;
            if (chR)
                chR[i] = delayedR * appliedGain;
        }

        steadyGrDb.store(worstSteadyDb, std::memory_order_relaxed);
        limiterGrDb.store(linearToDbSafe(minLimGain, -48.0f), std::memory_order_relaxed);
    }

    float getSteadyGainDb() const noexcept  { return steadyGrDb.load(std::memory_order_relaxed); }
    float getLimiterGrDb() const noexcept   { return limiterGrDb.load(std::memory_order_relaxed); }

private:
    double sr = 44100.0;
    int lookaheadSamples = 66;
    int writePos = 0;
    std::vector<float> lookaheadL;
    std::vector<float> lookaheadR;
    std::vector<float> peakWindow;

    float rmsSq = 0.0f;
    float steadyGainDb = 0.0f;
    float limGainLin = 1.0f;

    std::atomic<float> steadyGrDb  { 0.0f };
    std::atomic<float> limiterGrDb { 0.0f };
};

} // namespace flux
