#pragma once

#include "DspUtils.h"
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace flux
{

// Modern Component-Inspired Guitar Amp & Distortion Engine:
// - Pre-gain TS-style TIGHT boost (HPF + 850 Hz mid push)
// - 4x Polyphase IIR Oversampling for alias-free high-gain harmonics
// - 4 Distinct Multi-Stage Asymmetric Triode / Diode Models with Dynamic Grid-Bias Shift
// - Power-Amp Supply Sag & Push-Pull Transformer Saturation
// - Zero-Allocation 3-Band Tone Stack + Presence
// - Real-Time Partitioned FFT Convolution Cabinet (3 built-in studio cab IRs + Custom .wav IR Loader!)
class GuitarAmpModule
{
public:
    struct Params
    {
        bool  bypass     = false;
        int   model      = 0;      // 0=Modern Hi-Gain, 1=Crunch Plexi, 2=Recto Wall, 3=Djent/Fuzz
        float tightPct   = 55.0f;  // 0..100%
        float gainPct    = 68.0f;  // 0..100%
        float bassDb     = 1.0f;   // -12..+12 dB
        float midDb      = 0.5f;   // -12..+12 dB
        float trebleDb   = 2.0f;   // -12..+12 dB
        float presenceDb = 2.5f;   // -12..+12 dB
        float sagPct     = 30.0f;  // 0..100%
        int   cabType    = 0;      // 0=4x12 V30, 1=4x12 Greenback, 2=2x12 Studio, 3=Bypass, 4=Custom WAV IR
        float masterDb   = -2.0f;  // -24..+12 dB
        float mixPct     = 100.0f; // 0..100%
    };

    static constexpr size_t scopeSize = 256;

    void prepare(double sampleRate, int maxBlockSize, int numChannels)
    {
        sr = juce::jmax(8000.0, sampleRate);
        const int ch = juce::jlimit(1, 2, numChannels);
        const juce::dsp::ProcessSpec baseSpec { sr, static_cast<juce::uint32>(maxBlockSize), static_cast<juce::uint32>(ch) };

        oversampler = std::make_unique<juce::dsp::Oversampling<float>>(
            static_cast<size_t>(ch), 2, // 2^2 = 4x oversampling
            juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
        oversampler->initProcessing(static_cast<size_t>(maxBlockSize));

        osRate = sr * 4.0;
        const juce::dsp::ProcessSpec osSpec { osRate, static_cast<juce::uint32>(maxBlockSize * 4), static_cast<juce::uint32>(ch) };

        preTightHpf.prepare(osSpec);
        preTightHpf.setType(juce::dsp::StateVariableTPTFilterType::highpass);
        preMidBoost.prepare(osSpec);
        preMidBoost.setType(juce::dsp::StateVariableTPTFilterType::bandpass);

        for (int s = 0; s < 3; ++s)
        {
            stageHpf[s].prepare(osSpec);
            stageHpf[s].setType(juce::dsp::StateVariableTPTFilterType::highpass);
            stageLpf[s].prepare(osSpec);
            stageLpf[s].setType(juce::dsp::StateVariableTPTFilterType::lowpass);
        }

        // Tone stack filters at base sample rate (zero-allocation SVF split)
        tsBassLp.prepare(baseSpec);  tsBassLp.setType(juce::dsp::StateVariableTPTFilterType::lowpass);   tsBassLp.setCutoffFrequency(160.0f);
        tsMidBp.prepare(baseSpec);   tsMidBp.setType(juce::dsp::StateVariableTPTFilterType::bandpass);   tsMidBp.setCutoffFrequency(720.0f);  tsMidBp.setResonance(0.75f);
        tsTrebHp.prepare(baseSpec);  tsTrebHp.setType(juce::dsp::StateVariableTPTFilterType::highpass);  tsTrebHp.setCutoffFrequency(2300.0f);
        tsPresBp.prepare(baseSpec);  tsPresBp.setType(juce::dsp::StateVariableTPTFilterType::bandpass);  tsPresBp.setCutoffFrequency(4200.0f); tsPresBp.setResonance(0.85f);
        postDcHpf.prepare(baseSpec); postDcHpf.setType(juce::dsp::StateVariableTPTFilterType::highpass); postDcHpf.setCutoffFrequency(32.0f);

        dryCopy.setSize(ch, juce::jmax(64, maxBlockSize));

        // Prepare real-time partitioned convolution cabinet engine & synthesize 3 built-in studio cab IRs
        cabConvolver.prepare(baseSpec);
        synthesizeBuiltInCabIRs(sr);
        activeLoadedCab = -1;
        loadBuiltInCabIfNeeded(0);

        reset();
    }

    void reset()
    {
        if (oversampler) oversampler->reset();
        preTightHpf.reset();
        preMidBoost.reset();
        for (int s = 0; s < 3; ++s) { stageHpf[s].reset(); stageLpf[s].reset(); }
        tsBassLp.reset(); tsMidBp.reset(); tsTrebHp.reset(); tsPresBp.reset(); postDcHpf.reset();
        cabConvolver.reset();

        biasEnv.fill(0.0f);
        sagEnv = 0.0f;
        driveMeter.store(0.0f, std::memory_order_relaxed);
        sagMeterDb.store(0.0f, std::memory_order_relaxed);
        scopeWriteIdx.store(0, std::memory_order_relaxed);
        scopeIn.fill(0.0f);
        scopeOut.fill(0.0f);
    }

    // Loads any user .wav / .aiff cabinet Impulse Response directly into the real-time FFT convolver!
    bool loadCustomIrFile(const juce::File& irFile)
    {
        if (!irFile.existsAsFile())
            return false;

        cabConvolver.loadImpulseResponse(
            irFile,
            juce::dsp::Convolution::Stereo::yes,
            juce::dsp::Convolution::Trim::yes,
            0,
            juce::dsp::Convolution::Normalise::yes);

        {
            const juce::ScopedLock sl(irNameLock);
            customIrName = irFile.getFileNameWithoutExtension();
        }
        hasCustomIr.store(true, std::memory_order_release);
        activeLoadedCab = 4;
        return true;
    }

    juce::String getCustomIrName() const
    {
        const juce::ScopedLock sl(irNameLock);
        return customIrName;
    }

    bool isCustomIrLoaded() const noexcept { return hasCustomIr.load(std::memory_order_acquire); }

    // Static waveshaper preview for UI Transfer Curve canvas
    static float evaluateTransferPreview(float x, int model, float gainPct) noexcept
    {
        const float gNorm = juce::jlimit(0.0f, 1.0f, gainPct * 0.01f);
        const float drive = 1.5f + gNorm * gNorm * 16.0f;
        float s = x * drive;
        if (model == 0)      s = triodeShape(triodeShape(s * 0.85f, 0.14f) * 2.1f, 0.18f);
        else if (model == 1) s = triodeShape(s * 0.72f, 0.10f);
        else if (model == 2) s = triodeShape(triodeShape(s * 1.05f, 0.24f) * 1.9f, 0.22f);
        else                 s = diodeFuzzShape(s * 1.35f);
        return std::tanh(s * 1.15f);
    }

    void process(juce::AudioBuffer<float>& buffer, const Params& p) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        const int numCh = juce::jmin(2, buffer.getNumChannels());
        if (numSamples <= 0 || numCh <= 0 || oversampler == nullptr)
            return;

        if (p.bypass)
        {
            driveMeter.store(0.0f, std::memory_order_relaxed);
            sagMeterDb.store(0.0f, std::memory_order_relaxed);
            return;
        }

        // Save dry copy for parallel Mix
        if (dryCopy.getNumSamples() < numSamples || dryCopy.getNumChannels() < numCh)
            dryCopy.setSize(numCh, numSamples, false, false, true);
        for (int ch = 0; ch < numCh; ++ch)
            dryCopy.copyFrom(ch, 0, buffer, ch, 0, numSamples);

        // Switch built-in cabinet IR if selection changed (lock-free internal JUCE swap!)
        if (p.cabType >= 0 && p.cabType <= 2 && p.cabType != activeLoadedCab)
            loadBuiltInCabIfNeeded(p.cabType);

        // Configure pre-gain tight boost & interstage coupling frequencies based on model
        const float tightNorm = juce::jlimit(0.0f, 1.0f, p.tightPct * 0.01f);
        const float tightHpfHz = 45.0f + tightNorm * 210.0f; // 45 Hz -> 255 Hz
        preTightHpf.setCutoffFrequency(tightHpfHz);
        preMidBoost.setCutoffFrequency(860.0f);
        preMidBoost.setResonance(0.95f);
        const float midBoostGain = tightNorm * 0.95f;

        configureStageFiltersForModel(p.model);

        const float gNorm = juce::jlimit(0.0f, 1.0f, p.gainPct * 0.01f);
        const float preDrive  = 1.2f + gNorm * gNorm * 26.0f;
        const float sagAmt    = juce::jlimit(0.0f, 1.0f, p.sagPct * 0.01f);
        const float biasAtt   = timeMsToCoeff(2.5f, osRate);
        const float biasRel   = timeMsToCoeff(55.0f, osRate);
        const float sagAtt    = timeMsToCoeff(14.0f, osRate);
        const float sagRel    = timeMsToCoeff(140.0f, osRate);

        // --- 4x OVERSAMPLED NON-LINEAR CIRCUIT BLOCK ---
        juce::dsp::AudioBlock<float> baseBlock(buffer);
        auto osBlock = oversampler->processSamplesUp(baseBlock);
        const size_t osSamples = osBlock.getNumSamples();

        float peakDrive = 0.0f;
        float minSagScale = 1.0f;

        for (size_t i = 0; i < osSamples; ++i)
        {
            // Power-amp sag tracks stereo-linked envelope
            float chEnergy = 0.0f;
            for (int ch = 0; ch < numCh; ++ch)
            {
                float x = osBlock.getSample(static_cast<int>(ch), static_cast<int>(i));

                // 1. Pre-gain TS-style Tightener (HPF + 860 Hz mid focus)
                float tightened = preTightHpf.processSample(ch, x);
                float midPush   = preMidBoost.processSample(ch, tightened);
                float s = tightened + midPush * midBoostGain;

                // 2. Cascaded Multi-Stage 12AX7 Triode / Diode Circuit with Dynamic Grid Bias Shift
                s *= preDrive;
                peakDrive = juce::jmax(peakDrive, std::abs(s));

                // Dynamic grid-current bias shift envelope (authentic tube touch sensitivity!)
                const float posExcursion = juce::jmax(0.0f, s - 0.35f);
                const float bCoeff = (posExcursion > biasEnv[static_cast<size_t>(ch)]) ? biasAtt : biasRel;
                biasEnv[static_cast<size_t>(ch)] = bCoeff * biasEnv[static_cast<size_t>(ch)] + (1.0f - bCoeff) * posExcursion;
                const float dynBias = juce::jmin(0.45f, biasEnv[static_cast<size_t>(ch)] * 0.16f);

                if (p.model == 0) // Modern Hi-Gain (5150-style 3-stage cascaded triodes)
                {
                    s = triodeShape(s - dynBias, 0.15f);
                    s = stageLpf[0].processSample(ch, stageHpf[0].processSample(ch, s)) * (1.8f + gNorm * 2.6f);
                    s = triodeShape(s + dynBias * 0.7f, 0.22f);
                    s = stageLpf[1].processSample(ch, stageHpf[1].processSample(ch, s)) * (1.5f + gNorm * 2.2f);
                    s = triodeShape(s - dynBias * 0.4f, 0.18f);
                    s = stageLpf[2].processSample(ch, stageHpf[2].processSample(ch, s));
                }
                else if (p.model == 1) // British Crunch Plexi (2 warm cathode-biased stages)
                {
                    s = triodeShape(s * 0.65f - dynBias * 0.6f, 0.12f);
                    s = stageLpf[0].processSample(ch, stageHpf[0].processSample(ch, s)) * (1.35f + gNorm * 1.9f);
                    s = triodeShape(s + dynBias * 0.35f, 0.16f);
                    s = stageLpf[1].processSample(ch, stageHpf[1].processSample(ch, s));
                }
                else if (p.model == 2) // Recto Wall (thick asymmetric low-mid wall)
                {
                    s = triodeShape(s * 1.05f - dynBias * 1.1f, 0.26f);
                    s = stageLpf[0].processSample(ch, stageHpf[0].processSample(ch, s)) * (1.7f + gNorm * 2.5f);
                    s = triodeShape(s + dynBias * 0.85f, 0.28f);
                    s = stageLpf[1].processSample(ch, stageHpf[1].processSample(ch, s)) * (1.4f + gNorm * 1.8f);
                    s = triodeShape(s - dynBias * 0.5f, 0.22f);
                    s = stageLpf[2].processSample(ch, stageHpf[2].processSample(ch, s));
                }
                else // Modern Djent / Asymmetric Diode Fuzz Clipper
                {
                    s = diodeFuzzShape(s * 1.1f - dynBias * 0.8f);
                    s = stageLpf[0].processSample(ch, stageHpf[0].processSample(ch, s)) * (1.6f + gNorm * 2.0f);
                    s = diodeFuzzShape(s + dynBias * 0.5f);
                    s = stageLpf[1].processSample(ch, stageHpf[1].processSample(ch, s));
                }

                chEnergy = juce::jmax(chEnergy, std::abs(s));

                // 3. Push-Pull Power-Amp Saturation with B+ Voltage Sag
                const float sagScale = 1.0f / (1.0f + sagEnv * sagAmt * 1.65f);
                if (sagScale < minSagScale) minSagScale = sagScale;
                s = std::tanh(s * (1.15f + sagAmt * 0.45f) * sagScale) * 0.82f;

                osBlock.setSample(static_cast<int>(ch), static_cast<int>(i), s);
            }

            const float sCoeff = (chEnergy > sagEnv) ? sagAtt : sagRel;
            sagEnv = sCoeff * sagEnv + (1.0f - sCoeff) * chEnergy;
        }

        oversampler->processSamplesDown(baseBlock);

        // --- INTERACTIVE 3-BAND TONE STACK + PRESENCE ---
        const float bassGain = dbToLinearSafe(p.bassDb) - 1.0f;
        const float midGain  = dbToLinearSafe(p.midDb)  - 1.0f;
        const float trebGain = dbToLinearSafe(p.trebleDb) - 1.0f;
        const float presGain = dbToLinearSafe(p.presenceDb) - 1.0f;

        for (int ch = 0; ch < numCh; ++ch)
        {
            float* data = buffer.getWritePointer(ch);
            for (int i = 0; i < numSamples; ++i)
            {
                float s = postDcHpf.processSample(ch, data[i]);
                const float lo  = tsBassLp.processSample(ch, s);
                const float mid = tsMidBp.processSample(ch, s);
                const float hi  = tsTrebHp.processSample(ch, s);
                const float pr  = tsPresBp.processSample(ch, s);
                s = s + lo * bassGain * 0.7f + mid * midGain * 0.75f + hi * trebGain * 0.65f + pr * presGain * 0.6f;
                data[i] = s;
            }
        }

        // --- REAL-TIME CONVOLUTION CABINET STAGE (Built-in Studio IR or Custom .wav IR!) ---
        const bool cabActive = (p.cabType != 3) && (p.cabType != 4 || hasCustomIr.load(std::memory_order_acquire));
        if (cabActive)
        {
            juce::dsp::ProcessContextReplacing<float> ctx(baseBlock);
            cabConvolver.process(ctx);
        }

        // --- MASTER VOLUME + PARALLEL MIX + LIVE SCOPE FEED ---
        const float masterLin = dbToLinearSafe(p.masterDb) * (cabActive ? 1.55f : 0.72f);
        const float wetMix = juce::jlimit(0.0f, 1.0f, p.mixPct * 0.01f);

        size_t wIdx = scopeWriteIdx.load(std::memory_order_relaxed);
        const int scopeStep = juce::jmax(1, numSamples / 32);

        for (int i = 0; i < numSamples; ++i)
        {
            for (int ch = 0; ch < numCh; ++ch)
            {
                const float dry = dryCopy.getSample(ch, i);
                float wet = buffer.getSample(ch, i) * masterLin;
                if (!std::isfinite(wet)) wet = 0.0f;
                wet = juce::jlimit(-2.0f, 2.0f, wet);
                buffer.setSample(ch, i, dry * (1.0f - wetMix) + wet * wetMix);
            }

            if (i % scopeStep == 0)
            {
                scopeIn[wIdx % scopeSize]  = dryCopy.getSample(0, i);
                scopeOut[wIdx % scopeSize] = buffer.getSample(0, i);
                ++wIdx;
            }
        }

        scopeWriteIdx.store(wIdx, std::memory_order_release);
        driveMeter.store(juce::jlimit(0.0f, 1.0f, std::tanh(peakDrive * 0.28f)), std::memory_order_relaxed);
        sagMeterDb.store(linearToDbSafe(minSagScale, -18.0f), std::memory_order_relaxed);
    }

    float getDriveActivity() const noexcept { return driveMeter.load(std::memory_order_relaxed); }
    float getSagDb() const noexcept         { return sagMeterDb.load(std::memory_order_relaxed); }

    void copyScope(std::array<float, scopeSize>& inOut, std::array<float, scopeSize>& distOut) const noexcept
    {
        const size_t head = scopeWriteIdx.load(std::memory_order_acquire);
        for (size_t i = 0; i < scopeSize; ++i)
        {
            const size_t idx = (head + i) % scopeSize;
            inOut[i]   = scopeIn[idx];
            distOut[i] = scopeOut[idx];
        }
    }

private:
    static float triodeShape(float x, float asym) noexcept
    {
        // Smooth asymmetric 12AX7-style soft-knee grid/plate saturation
        const float shifted = x + asym;
        const float pos = (shifted >= 0.0f)
            ? std::tanh(shifted * 1.15f)
            : (std::tanh(shifted * 0.85f) * 1.08f);
        const float dcOffset = std::tanh(asym * 1.15f);
        return pos - dcOffset;
    }

    static float diodeFuzzShape(float x) noexcept
    {
        // Harder asymmetric silicon/germanium diode clipping with crisp upper odd harmonics
        const float a = std::abs(x);
        const float shaped = (x >= 0.0f)
            ? (x / (1.0f + std::pow(a, 1.7f)))
            : (x / (1.0f + std::pow(a * 0.78f, 1.35f)));
        return shaped * 1.35f;
    }

    void configureStageFiltersForModel(int model) noexcept
    {
        if (model == lastConfiguredModel) return;
        lastConfiguredModel = model;

        if (model == 0) // Modern Hi-Gain: tight interstage HPF, smooth Miller LPF
        {
            stageHpf[0].setCutoffFrequency(95.0f);  stageLpf[0].setCutoffFrequency(7200.0f);
            stageHpf[1].setCutoffFrequency(80.0f);  stageLpf[1].setCutoffFrequency(6400.0f);
            stageHpf[2].setCutoffFrequency(65.0f);  stageLpf[2].setCutoffFrequency(5800.0f);
        }
        else if (model == 1) // British Crunch Plexi
        {
            stageHpf[0].setCutoffFrequency(60.0f);  stageLpf[0].setCutoffFrequency(7800.0f);
            stageHpf[1].setCutoffFrequency(55.0f);  stageLpf[1].setCutoffFrequency(6800.0f);
            stageHpf[2].setCutoffFrequency(50.0f);  stageLpf[2].setCutoffFrequency(6500.0f);
        }
        else if (model == 2) // Recto Wall: deeper low-mid coupling
        {
            stageHpf[0].setCutoffFrequency(52.0f);  stageLpf[0].setCutoffFrequency(6800.0f);
            stageHpf[1].setCutoffFrequency(65.0f);  stageLpf[1].setCutoffFrequency(6000.0f);
            stageHpf[2].setCutoffFrequency(55.0f);  stageLpf[2].setCutoffFrequency(5400.0f);
        }
        else // Djent / Modern Fuzz
        {
            stageHpf[0].setCutoffFrequency(110.0f); stageLpf[0].setCutoffFrequency(8500.0f);
            stageHpf[1].setCutoffFrequency(90.0f);  stageLpf[1].setCutoffFrequency(7000.0f);
            stageHpf[2].setCutoffFrequency(70.0f);  stageLpf[2].setCutoffFrequency(6500.0f);
        }
    }

    // Synthesize 3 musically voiced studio speaker + mic + cabinet resonance IRs in memory!
    void synthesizeBuiltInCabIRs(double sampleRate)
    {
        const int irLen = juce::jlimit(256, 2048, static_cast<int>(std::round(sampleRate * 0.024))); // 24 ms studio cab IR

        struct CabRecipe
        {
            float hpHz;
            float lpHz;
            float res1Hz, res1Q, res1GainDb;
            float res2Hz, res2Q, res2GainDb;
            float dipHz,  dipQ,  dipGainDb;
            float earlyRefMs, earlyRefGain;
        };

        // Acoustically tailored Celestion V30 + SM57, Greenback, and Open 2x12 profiles
        const CabRecipe recipes[3] = {
            // 0: 4x12 V30 Modern (tight 105 Hz thump, iconic 2.4 kHz upper-mid bite, smooth 5.4 kHz fizz rolloff)
            { 82.0f, 5400.0f, 108.0f, 2.2f, 4.5f, 2400.0f, 1.8f, 4.0f, 480.0f, 1.4f, -3.5f, 2.8f, 0.16f },
            // 1: 4x12 Greenback (woody 900 Hz crunch, warm 4.5 kHz top)
            { 90.0f, 4500.0f, 125.0f, 1.9f, 3.5f, 920.0f,  1.4f, 3.8f, 340.0f, 1.2f, -2.0f, 3.6f, 0.20f },
            // 2: 2x12 Studio Open (airy chime, balanced mids, extended 6.4 kHz top)
            { 72.0f, 6400.0f, 145.0f, 1.6f, 2.8f, 3100.0f, 1.5f, 2.5f, 560.0f, 1.3f, -2.5f, 4.4f, 0.22f }
        };

        for (int c = 0; c < 3; ++c)
        {
            juce::AudioBuffer<float> ir(2, irLen);
            ir.clear();
            // Unit impulse + slight stereo mic early-reflection spread (L/R subtly different room reflections = huge stereo cab width!)
            ir.setSample(0, 0, 1.0f);
            ir.setSample(1, 0, 1.0f);

            const int refL = juce::jlimit(8, irLen - 8, static_cast<int>(std::round(recipes[c].earlyRefMs * 0.001 * sampleRate)));
            const int refR = juce::jlimit(8, irLen - 8, static_cast<int>(std::round((recipes[c].earlyRefMs + 0.45f) * 0.001 * sampleRate)));
            ir.setSample(0, refL, -recipes[c].earlyRefGain);
            ir.setSample(1, refR, -recipes[c].earlyRefGain * 0.92f);
            ir.setSample(0, juce::jmin(irLen - 1, refL * 2), recipes[c].earlyRefGain * 0.45f);
            ir.setSample(1, juce::jmin(irLen - 1, refR * 2), recipes[c].earlyRefGain * 0.42f);

            // Shape the impulse through cascaded biquad speaker/mic/cabinet filters
            auto hp  = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, recipes[c].hpHz, 0.85f);
            auto lp1 = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, recipes[c].lpHz, 0.85f);
            auto lp2 = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, recipes[c].lpHz * 1.15f, 0.707f);
            auto pk1 = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sampleRate, recipes[c].res1Hz, recipes[c].res1Q, dbToLinearSafe(recipes[c].res1GainDb));
            auto pk2 = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sampleRate, recipes[c].res2Hz, recipes[c].res2Q, dbToLinearSafe(recipes[c].res2GainDb));
            auto dip = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sampleRate, recipes[c].dipHz,  recipes[c].dipQ,  dbToLinearSafe(recipes[c].dipGainDb));

            for (int ch = 0; ch < 2; ++ch)
            {
                juce::dsp::IIR::Filter<float> fHp(hp), fLp1(lp1), fLp2(lp2), fPk1(pk1), fPk2(pk2), fDip(dip);
                float* d = ir.getWritePointer(ch);
                for (int i = 0; i < irLen; ++i)
                {
                    float s = d[i];
                    s = fHp.processSample(s);
                    s = fPk1.processSample(s);
                    s = fDip.processSample(s);
                    s = fPk2.processSample(s);
                    s = fLp1.processSample(s);
                    s = fLp2.processSample(s);
                    // Smooth natural window fade at end of 24 ms IR
                    if (i > irLen - 64)
                        s *= static_cast<float>(irLen - i) / 64.0f;
                    d[i] = s;
                }
            }

            builtInCabIRs[static_cast<size_t>(c)] = std::move(ir);
        }
    }

    void loadBuiltInCabIfNeeded(int cabIdx)
    {
        if (cabIdx < 0 || cabIdx > 2) return;
        juce::AudioBuffer<float> irCopy(builtInCabIRs[static_cast<size_t>(cabIdx)]);
        cabConvolver.loadImpulseResponse(
            std::move(irCopy), sr,
            juce::dsp::Convolution::Stereo::yes,
            juce::dsp::Convolution::Trim::no,
            juce::dsp::Convolution::Normalise::yes);
        activeLoadedCab = cabIdx;
    }

    double sr = 48000.0;
    double osRate = 192000.0;
    int lastConfiguredModel = -1;
    int activeLoadedCab = -1;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    juce::dsp::StateVariableTPTFilter<float> preTightHpf, preMidBoost;
    std::array<juce::dsp::StateVariableTPTFilter<float>, 3> stageHpf, stageLpf;
    juce::dsp::StateVariableTPTFilter<float> tsBassLp, tsMidBp, tsTrebHp, tsPresBp, postDcHpf;

    juce::dsp::Convolution cabConvolver;
    std::array<juce::AudioBuffer<float>, 3> builtInCabIRs;

    juce::AudioBuffer<float> dryCopy;
    std::array<float, 2> biasEnv { 0.0f, 0.0f };
    float sagEnv = 0.0f;

    std::atomic<float> driveMeter { 0.0f };
    std::atomic<float> sagMeterDb { 0.0f };
    std::atomic<bool> hasCustomIr { false };

    mutable juce::CriticalSection irNameLock;
    juce::String customIrName { "None Loaded" };

    std::array<float, scopeSize> scopeIn {};
    std::array<float, scopeSize> scopeOut {};
    std::atomic<size_t> scopeWriteIdx { 0 };
};

} // namespace flux
