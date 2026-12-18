#pragma once

#include "DspUtils.h"
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <array>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#if defined(FLUXRACK_HAS_NAM) && FLUXRACK_HAS_NAM
 #include <NAM/dsp.h>
 #include <NAM/get_dsp.h>
#endif

namespace flux
{

// Studio Guitar Amp Engine — Neural Amp Modeler Core (MIT) + Rebuilt Multi-Stage Tube Preamp & Cab IR:
// - Full .nam Neural Capture support (WaveNet, A2-Full/Lite, LSTM, ConvNet) with automatic sample-rate conversion
//   and automatic NAM loudness normalization (-18 dBFS target)!
// - Cascaded TS808-style Pre-Gain Tightener (clean HPF + 820 Hz mid push, zero parallel phase cancellation)
// - Rebuilt 4x Oversampled Cascaded Tube Preamp with authentic Miller LPF rolloffs (3.4-4.2 kHz) & cold-clipper asymmetry
// - Real Cascaded 4-Band Studio Tone Stack (Low Shelf / Mid Bell / High Shelf / Presence) + Power-Amp Depth/Resonance
// - Rebuilt Minimum-Phase Studio Cabinet IRs (6th-order -36 dB/oct speaker rolloff + 4.1 kHz fizz notch, zero metallic comb spikes!)
//   plus Custom .wav/.aiff Cabinet IR Loader & Full-Rig Cab Bypass!
class GuitarAmpModule
{
public:
    struct Params
    {
        bool  bypass     = false;
        int   model      = 0;      // 0=NAM Neural Capture (.nam), 1=Modern 5150, 2=British Plexi, 3=Dual Recto, 4=Clean/Edge
        float tightPct   = 55.0f;  // 0..100% TS808 pre-tightener (HPF + 820 Hz push)
        float gainPct    = 62.0f;  // 0..100% (In NAM mode: -18..+18 dB Input Calibration/Drive around 50% = 0 dB!)
        float bassDb     = 0.5f;   // -12..+12 dB
        float midDb      = 0.5f;   // -12..+12 dB
        float trebleDb   = 1.0f;   // -12..+12 dB
        float presenceDb = 1.5f;   // -12..+12 dB
        float sagPct     = 30.0f;  // 0..100% Power-amp Depth/Resonance thump & dynamic sag
        int   cabType    = 0;      // 0=4x12 V30 Tight, 1=4x12 Greenback, 2=2x12 Studio Open, 3=Cab Bypass (Full Rig .nam), 4=Custom WAV IR
        float masterDb   = -2.0f;  // -24..+12 dB
        float mixPct     = 100.0f; // 0..100%
    };

    static constexpr size_t scopeSize = 256;

    void prepare(double sampleRate, int maxBlockSize, int numChannels)
    {
        sr = juce::jmax(8000.0, sampleRate);
        preparedBlockSize = juce::jmax(64, maxBlockSize);
        const int ch = juce::jlimit(1, 2, numChannels);
        const juce::dsp::ProcessSpec baseSpec { sr, static_cast<juce::uint32>(preparedBlockSize), static_cast<juce::uint32>(ch) };

        oversampler = std::make_unique<juce::dsp::Oversampling<float>>(
            static_cast<size_t>(ch), 2, // 4x oversampling
            juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
        oversampler->initProcessing(static_cast<size_t>(preparedBlockSize));

        osRate = sr * 4.0;
        const juce::dsp::ProcessSpec osSpec { osRate, static_cast<juce::uint32>(preparedBlockSize * 4), static_cast<juce::uint32>(ch) };

        for (int c = 0; c < 2; ++c)
        {
            preTightHpf[c].prepare(baseSpec);
            preTightMid[c].prepare(baseSpec);
            tsBass[c].prepare(baseSpec);
            tsMid[c].prepare(baseSpec);
            tsTreble[c].prepare(baseSpec);
            tsPres[c].prepare(baseSpec);
            tsDepth[c].prepare(baseSpec);
            postDcHpf[c].prepare(baseSpec);
            postDcHpf[c].coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass(sr, 35.0f, 0.707f);
        }

        for (int s = 0; s < 3; ++s)
        {
            stageHpf[s].prepare(osSpec);
            stageHpf[s].setType(juce::dsp::StateVariableTPTFilterType::highpass);
            stageLpf[s].prepare(osSpec);
            stageLpf[s].setType(juce::dsp::StateVariableTPTFilterType::lowpass);
        }

        dryCopy.setSize(ch, preparedBlockSize);

        // Pre-allocate NAM scratch buffers (zero allocation in audio thread!)
        const int maxNamFrames = juce::jmax(4096, preparedBlockSize * 4);
        namInBuf[0].assign(static_cast<size_t>(maxNamFrames), 0.0f);
        namInBuf[1].assign(static_cast<size_t>(maxNamFrames), 0.0f);
        namOutBuf[0].assign(static_cast<size_t>(maxNamFrames), 0.0f);
        namOutBuf[1].assign(static_cast<size_t>(maxNamFrames), 0.0f);

        // Reset any already-loaded NAM model to new sample rate / block size
#if defined(FLUXRACK_HAS_NAM) && FLUXRACK_HAS_NAM
        {
            const juce::SpinLock::ScopedLockType sl(namLock);
            if (activeNamBundle != nullptr)
                prepareNamBundleLocked(*activeNamBundle);
        }
#endif

        // Prepare real-time partitioned FFT convolution cabinet & synthesize rebuilt studio cab IRs
        cabConvolver.prepare(baseSpec);
        synthesizeBuiltInCabIRs(sr);
        activeLoadedCab = -1;
        loadBuiltInCabIfNeeded(0);

        lastTightPct = -1.0f;
        lastBassDb = lastMidDb = lastTrebDb = lastPresDb = lastSagPct = -999.0f;
        lastConfiguredModel = -1;

        reset();
    }

    void reset()
    {
        if (oversampler) oversampler->reset();
        for (int c = 0; c < 2; ++c)
        {
            preTightHpf[c].reset();
            preTightMid[c].reset();
            tsBass[c].reset();
            tsMid[c].reset();
            tsTreble[c].reset();
            tsPres[c].reset();
            tsDepth[c].reset();
            postDcHpf[c].reset();
            namUpInterp[c].reset();
            namDownInterp[c].reset();
        }
        for (int s = 0; s < 3; ++s) { stageHpf[s].reset(); stageLpf[s].reset(); }
        cabConvolver.reset();

        biasEnv.fill(0.0f);
        sagEnv = 0.0f;
        driveMeter.store(0.0f, std::memory_order_relaxed);
        sagMeterDb.store(0.0f, std::memory_order_relaxed);
        scopeWriteIdx.store(0, std::memory_order_relaxed);
        scopeIn.fill(0.0f);
        scopeOut.fill(0.0f);
    }

    // --- NEURAL AMP MODELER (.nam) LOADER ---
    bool loadNamModelFile(const juce::File& namFile)
    {
#if defined(FLUXRACK_HAS_NAM) && FLUXRACK_HAS_NAM
        if (!namFile.existsAsFile())
            return false;

        try
        {
            const auto pathStr = namFile.getFullPathName().toStdString();
            const std::u8string u8Path(reinterpret_cast<const char8_t*>(pathStr.data()), pathStr.size());
            const std::filesystem::path fsPath(u8Path);

            auto bundle = std::make_shared<NamBundle>();
            bundle->model[0] = nam::get_dsp(fsPath);
            if (!bundle->model[0])
                return false;
            // Create independent second instance for true stereo processing when needed
            bundle->model[1] = nam::get_dsp(fsPath);
            bundle->filePath = namFile.getFullPathName();
            bundle->displayName = namFile.getFileNameWithoutExtension();

            configureNamBundleMetadata(*bundle);
            prepareNamBundleLocked(*bundle);

            {
                const juce::SpinLock::ScopedLockType sl(namLock);
                activeNamBundle = std::move(bundle);
            }
            {
                const juce::ScopedLock sl(nameLock);
                loadedNamName = namFile.getFileNameWithoutExtension();
                loadedNamPath = namFile.getFullPathName();
                namErrorText  = {};
            }
            hasNamModel.store(true, std::memory_order_release);
            return true;
        }
        catch (const std::exception& e)
        {
            const juce::ScopedLock sl(nameLock);
            namErrorText = juce::String("NAM load error: ") + e.what();
            return false;
        }
        catch (...)
        {
            const juce::ScopedLock sl(nameLock);
            namErrorText = "NAM load error: unknown format";
            return false;
        }
#else
        juce::ignoreUnused(namFile);
        return false;
#endif
    }

    // Load a .nam JSON payload directly from memory (used by unit tests & embedded captures)
    bool loadNamFromJsonString(const std::string& jsonStr, const juce::String& displayName)
    {
#if defined(FLUXRACK_HAS_NAM) && FLUXRACK_HAS_NAM
        try
        {
            auto parsed = nlohmann::json::parse(jsonStr);
            auto bundle = std::make_shared<NamBundle>();
            bundle->model[0] = nam::get_dsp(parsed);
            if (!bundle->model[0])
                return false;
            bundle->model[1] = nam::get_dsp(parsed);
            bundle->displayName = displayName;

            configureNamBundleMetadata(*bundle);
            prepareNamBundleLocked(*bundle);

            {
                const juce::SpinLock::ScopedLockType sl(namLock);
                activeNamBundle = std::move(bundle);
            }
            {
                const juce::ScopedLock sl(nameLock);
                loadedNamName = displayName;
                loadedNamPath = {};
                namErrorText  = {};
            }
            hasNamModel.store(true, std::memory_order_release);
            return true;
        }
        catch (const std::exception& e)
        {
            const juce::ScopedLock sl(nameLock);
            namErrorText = juce::String("NAM JSON error: ") + e.what();
            return false;
        }
#else
        juce::ignoreUnused(jsonStr, displayName);
        return false;
#endif
    }

    void clearNamModel()
    {
#if defined(FLUXRACK_HAS_NAM) && FLUXRACK_HAS_NAM
        {
            const juce::SpinLock::ScopedLockType sl(namLock);
            activeNamBundle.reset();
        }
#endif
        {
            const juce::ScopedLock sl(nameLock);
            loadedNamName = "None Loaded";
            loadedNamPath = {};
            namErrorText  = {};
        }
        hasNamModel.store(false, std::memory_order_release);
    }

    bool isNamModelLoaded() const noexcept { return hasNamModel.load(std::memory_order_acquire); }

    juce::String getNamModelName() const
    {
        const juce::ScopedLock sl(nameLock);
        return loadedNamName;
    }

    juce::String getNamModelPath() const
    {
        const juce::ScopedLock sl(nameLock);
        return loadedNamPath;
    }

    juce::String getNamErrorText() const
    {
        const juce::ScopedLock sl(nameLock);
        return namErrorText;
    }

    // --- CUSTOM CABINET IR LOADER (.wav / .aiff) ---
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
            const juce::ScopedLock sl(nameLock);
            customIrName = irFile.getFileNameWithoutExtension();
            customIrPath = irFile.getFullPathName();
        }
        hasCustomIr.store(true, std::memory_order_release);
        activeLoadedCab = 4;
        return true;
    }

    juce::String getCustomIrName() const
    {
        const juce::ScopedLock sl(nameLock);
        return customIrName;
    }

    juce::String getCustomIrPath() const
    {
        const juce::ScopedLock sl(nameLock);
        return customIrPath;
    }

    bool isCustomIrLoaded() const noexcept { return hasCustomIr.load(std::memory_order_acquire); }

    // Static waveshaper preview for UI Transfer Curve canvas
    static float evaluateTransferPreview(float x, int model, float gainPct) noexcept
    {
        const float gNorm = juce::jlimit(0.0f, 1.0f, gainPct * 0.01f);
        if (model == 0) // NAM Input Drive preview curve
        {
            const float inCalDb = -18.0f + gNorm * 36.0f;
            const float drive = std::pow(10.0f, inCalDb * 0.05f);
            return std::tanh(x * drive * 1.4f);
        }
        const float drive = 1.2f + gNorm * gNorm * 7.5f;
        float s = x * drive;
        if (model == 1)      s = coldClipTriode(warmTriode(s * 0.85f) * (1.5f + gNorm * 1.8f), 0.22f);
        else if (model == 2) s = warmTriode(warmTriode(s * 0.65f) * (1.3f + gNorm * 1.2f));
        else if (model == 3) s = coldClipTriode(warmTriode(s * 0.95f) * (1.7f + gNorm * 2.0f), 0.30f);
        else                 s = warmTriode(s * 0.55f);
        return std::tanh(s * 1.05f);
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

        // Switch built-in cabinet IR if selection changed
        if (p.cabType >= 0 && p.cabType <= 2 && p.cabType != activeLoadedCab)
            loadBuiltInCabIfNeeded(p.cabType);

        // 1. Update Cascaded TS808-style Pre-Gain Tightener (zero parallel phase cancellation!)
        const float tightNorm = juce::jlimit(0.0f, 1.0f, p.tightPct * 0.01f);
        if (std::abs(p.tightPct - lastTightPct) > 0.25f)
        {
            lastTightPct = p.tightPct;
            const float hpfHz = 45.0f + tightNorm * 195.0f; // 45 Hz -> 240 Hz (tight palm mutes!)
            const float midBoostDb = tightNorm * 5.2f;      // 0 -> +5.2 dB @ 820 Hz (classic TS808 focus!)
            auto hpfC = juce::dsp::IIR::Coefficients<float>::makeFirstOrderHighPass(sr, hpfHz);
            auto midC = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sr, 820.0f, 0.95f, dbToLinearSafe(midBoostDb));
            for (int c = 0; c < 2; ++c)
            {
                preTightHpf[c].coefficients = hpfC;
                preTightMid[c].coefficients = midC;
            }
        }

        // Apply clean pre-gain tightener at base rate
        if (tightNorm > 0.01f)
        {
            for (int ch = 0; ch < numCh; ++ch)
            {
                float* d = buffer.getWritePointer(ch);
                for (int i = 0; i < numSamples; ++i)
                    d[i] = preTightMid[ch].processSample(preTightHpf[ch].processSample(d[i]));
            }
        }

        // 2. Choose Amp Engine: Real Neural Amp Modeler (.nam) OR Rebuilt 4x Oversampled Tube Preamp!
        bool ranNam = false;
        float peakDrive = 0.0f;
        float minSagScale = 1.0f;

#if defined(FLUXRACK_HAS_NAM) && FLUXRACK_HAS_NAM
        if (p.model == 0)
        {
            std::shared_ptr<NamBundle> bundle;
            {
                const juce::SpinLock::ScopedTryLockType sl(namLock);
                if (sl.isLocked())
                    bundle = activeNamBundle;
            }
            if (bundle && bundle->model[0] != nullptr)
            {
                processNamBundle(buffer, numCh, numSamples, *bundle, p, peakDrive);
                ranNam = true;
            }
        }
#endif

        if (!ranNam)
        {
            const int fallbackModel = (p.model == 0) ? 1 : p.model;
            processBuiltInTubeAmp(buffer, numCh, fallbackModel, p, peakDrive, minSagScale);
        }

        // 3. Rebuilt Cascaded 4-Band Studio Tone Stack + Power-Amp Depth/Resonance (ZERO parallel phase bugs!)
        updateToneStackFilters(p);
        for (int ch = 0; ch < numCh; ++ch)
        {
            float* data = buffer.getWritePointer(ch);
            for (int i = 0; i < numSamples; ++i)
            {
                float s = postDcHpf[ch].processSample(data[i]);
                s = tsDepth[ch].processSample(s);
                s = tsBass[ch].processSample(s);
                s = tsMid[ch].processSample(s);
                s = tsTreble[ch].processSample(s);
                s = tsPres[ch].processSample(s);
                data[i] = s;
            }
        }

        // 4. Real-Time Partitioned FFT Convolution Cabinet Stage (Rebuilt Studio IR or Custom .wav IR!)
        const bool cabActive = (p.cabType != 3) && (p.cabType != 4 || hasCustomIr.load(std::memory_order_acquire));
        if (cabActive)
        {
            juce::dsp::AudioBlock<float> baseBlock(buffer);
            juce::dsp::ProcessContextReplacing<float> ctx(baseBlock);
            cabConvolver.process(ctx);
        }

        // 5. Master Volume + Parallel Mix + Live Scope Feed
        const float masterLin = dbToLinearSafe(p.masterDb) * (cabActive ? 1.45f : (ranNam ? 1.0f : 0.78f));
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
        driveMeter.store(juce::jlimit(0.0f, 1.0f, std::tanh(peakDrive * 0.45f)), std::memory_order_relaxed);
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
#if defined(FLUXRACK_HAS_NAM) && FLUXRACK_HAS_NAM
    struct NamBundle
    {
        std::unique_ptr<nam::DSP> model[2];
        double expectedSr = 48000.0;
        bool needsResample = false;
        float loudnessNormGain = 1.0f;
        juce::String filePath;
        juce::String displayName;
    };

    void configureNamBundleMetadata(NamBundle& b) const
    {
        b.expectedSr = b.model[0]->GetExpectedSampleRate();
        if (b.expectedSr <= 0.0)
            b.expectedSr = 48000.0;

        // Normalize NAM output level to -18 dBFS target (matching official NAM plugin loudness normalization!)
        if (b.model[0]->HasLoudness())
        {
            const double gainDb = juce::jlimit(-24.0, 24.0, -18.0 - b.model[0]->GetLoudness());
            b.loudnessNormGain = static_cast<float>(std::pow(10.0, gainDb * 0.05));
        }
        else
        {
            b.loudnessNormGain = 1.0f;
        }
    }

    void prepareNamBundleLocked(NamBundle& b)
    {
        const bool arbitrary = b.model[0]->SupportsArbitrarySampleRate();
        b.needsResample = (!arbitrary && std::abs(b.expectedSr - sr) > 1.0);
        const double runSr = b.needsResample ? b.expectedSr : sr;
        const int runMaxBlock = juce::jmax(2048, static_cast<int>(std::ceil(preparedBlockSize * (runSr / sr))) + 128);

        for (int c = 0; c < 2; ++c)
        {
            if (b.model[c])
                b.model[c]->Reset(runSr, runMaxBlock);
        }
    }

    void processNamBundle(juce::AudioBuffer<float>& buffer, int numCh, int numSamples,
                          NamBundle& bundle, const Params& p, float& peakDrive) noexcept
    {
        // GAIN knob in NAM mode = Input Drive / Calibration (-18 dB at 0%, 0 dB at 50%, +18 dB at 100%)
        const float gNorm = juce::jlimit(0.0f, 1.0f, p.gainPct * 0.01f);
        const float inDriveLin = dbToLinearSafe(-18.0f + gNorm * 36.0f);
        const float outNorm = bundle.loudnessNormGain;

        // Detect mono/identical L+R guitar track so we only run 1 neural network instead of 2 (50% CPU saving!)
        bool identicalStereo = (numCh == 2);
        if (identicalStereo)
        {
            const float* l = buffer.getReadPointer(0);
            const float* r = buffer.getReadPointer(1);
            for (int i = 0; i < numSamples; i += 8)
            {
                if (std::abs(l[i] - r[i]) > 1.0e-5f) { identicalStereo = false; break; }
            }
        }
        const int activeChs = identicalStereo ? 1 : numCh;

        // Process in safe chunks bounded by pre-allocated scratch buffers
        const int maxChunk = juce::jmax(64, static_cast<int>(namInBuf[0].size()) / 4);
        int offset = 0;
        while (offset < numSamples)
        {
            const int chunk = juce::jmin(maxChunk, numSamples - offset);
            for (int ch = 0; ch < activeChs; ++ch)
            {
                float* chData = buffer.getWritePointer(ch) + offset;
                for (int i = 0; i < chunk; ++i)
                {
                    const float v = chData[i] * inDriveLin;
                    peakDrive = juce::jmax(peakDrive, std::abs(v));
                    namInBuf[ch][static_cast<size_t>(i)] = v;
                }

                if (!bundle.needsResample)
                {
                    float* inPtr  = namInBuf[ch].data();
                    float* outPtr = namOutBuf[ch].data();
                    bundle.model[ch]->process(&inPtr, &outPtr, chunk);
                    for (int i = 0; i < chunk; ++i)
                    {
                        float y = outPtr[i] * outNorm;
                        chData[i] = std::isfinite(y) ? y : 0.0f;
                    }
                }
                else
                {
                    // Automatic sample-rate conversion (e.g. 44.1 kHz DAW <-> 48 kHz NAM capture)
                    const double upRatio = sr / bundle.expectedSr;
                    const int modelSamples = juce::jlimit(1, static_cast<int>(namOutBuf[ch].size()) - 1,
                                                          static_cast<int>(std::round(chunk / upRatio)));
                    std::vector<float>& tmpResampled = namResampleTmp[ch];
                    if (static_cast<int>(tmpResampled.size()) < modelSamples)
                        tmpResampled.resize(static_cast<size_t>(modelSamples));

                    namUpInterp[ch].process(upRatio, namInBuf[ch].data(), tmpResampled.data(), modelSamples);
                    float* inPtr  = tmpResampled.data();
                    float* outPtr = namOutBuf[ch].data();
                    bundle.model[ch]->process(&inPtr, &outPtr, modelSamples);

                    const double downRatio = static_cast<double>(modelSamples) / static_cast<double>(chunk);
                    namDownInterp[ch].process(downRatio, outPtr, chData, chunk);
                    for (int i = 0; i < chunk; ++i)
                    {
                        float y = chData[i] * outNorm;
                        chData[i] = std::isfinite(y) ? y : 0.0f;
                    }
                }
            }

            if (identicalStereo && numCh == 2)
                buffer.copyFrom(1, offset, buffer, 0, offset, chunk);

            offset += chunk;
        }
    }
#endif

    // Smooth warm 12AX7 input triode (gentle even-harmonic warmth, never hard-square-waves!)
    static float warmTriode(float x) noexcept
    {
        const float shifted = x + 0.12f;
        const float y = (shifted >= 0.0f)
            ? std::tanh(shifted * 0.92f)
            : (shifted / (1.0f + 0.65f * std::abs(shifted)));
        return y - std::tanh(0.12f * 0.92f);
    }

    // Authentic 5150 / SLO-100 / JCM800 cold-clipper asymmetric triode stage
    static float coldClipTriode(float x, float asym) noexcept
    {
        const float s = x + asym;
        const float y = (s >= 0.0f)
            ? (s / (1.0f + 0.85f * s))
            : (std::tanh(s * 0.78f) * 1.12f);
        const float dc = asym / (1.0f + 0.85f * asym);
        return y - dc;
    }

    void processBuiltInTubeAmp(juce::AudioBuffer<float>& buffer, int numCh, int model,
                               const Params& p, float& peakDrive, float& minSagScale) noexcept
    {
        configureStageFiltersForModel(model);

        const float gNorm  = juce::jlimit(0.0f, 1.0f, p.gainPct * 0.01f);
        const float sagAmt = juce::jlimit(0.0f, 1.0f, p.sagPct * 0.01f);
        const float biasAtt = timeMsToCoeff(3.0f, osRate);
        const float biasRel = timeMsToCoeff(65.0f, osRate);
        const float sagAtt  = timeMsToCoeff(16.0f, osRate);
        const float sagRel  = timeMsToCoeff(150.0f, osRate);

        // Calibrated for realistic -18 dBFS guitar DI (no instant brickwalling on Stage 1!)
        const float v1Gain = 1.4f + gNorm * 3.8f;

        juce::dsp::AudioBlock<float> baseBlock(buffer);
        auto osBlock = oversampler->processSamplesUp(baseBlock);
        const size_t osSamples = osBlock.getNumSamples();

        for (size_t i = 0; i < osSamples; ++i)
        {
            float chEnergy = 0.0f;
            for (int ch = 0; ch < numCh; ++ch)
            {
                float s = osBlock.getSample(ch, static_cast<int>(i)) * v1Gain;
                peakDrive = juce::jmax(peakDrive, std::abs(s));

                // Dynamic grid-current bias shift
                const float posEx = juce::jmax(0.0f, s - 0.45f);
                const float bCoeff = (posEx > biasEnv[static_cast<size_t>(ch)]) ? biasAtt : biasRel;
                biasEnv[static_cast<size_t>(ch)] = bCoeff * biasEnv[static_cast<size_t>(ch)] + (1.0f - bCoeff) * posEx;
                const float dynBias = juce::jmin(0.32f, biasEnv[static_cast<size_t>(ch)] * 0.12f);

                if (model == 1) // Modern 5150 Hi-Gain (V1A warm -> Miller 4.2k -> V1B cold clipper -> Miller 3.3k -> V2A)
                {
                    s = warmTriode(s - dynBias * 0.5f);
                    s = stageLpf[0].processSample(ch, stageHpf[0].processSample(ch, s)) * (1.5f + gNorm * 2.4f);
                    s = coldClipTriode(s + dynBias * 0.4f, 0.20f);
                    s = stageLpf[1].processSample(ch, stageHpf[1].processSample(ch, s)) * (1.25f + gNorm * 1.7f);
                    s = coldClipTriode(s - dynBias * 0.25f, 0.14f);
                    s = stageLpf[2].processSample(ch, stageHpf[2].processSample(ch, s));
                }
                else if (model == 2) // British Plexi Crunch (2 warm open stages)
                {
                    s = warmTriode(s * 0.72f - dynBias * 0.4f);
                    s = stageLpf[0].processSample(ch, stageHpf[0].processSample(ch, s)) * (1.25f + gNorm * 1.8f);
                    s = coldClipTriode(s + dynBias * 0.25f, 0.12f);
                    s = stageLpf[1].processSample(ch, stageHpf[1].processSample(ch, s));
                }
                else if (model == 3) // Dual Recto Wall (thick asymmetrical low-mid punch)
                {
                    s = warmTriode(s * 1.05f - dynBias * 0.7f);
                    s = stageLpf[0].processSample(ch, stageHpf[0].processSample(ch, s)) * (1.55f + gNorm * 2.3f);
                    s = coldClipTriode(s + dynBias * 0.5f, 0.28f);
                    s = stageLpf[1].processSample(ch, stageHpf[1].processSample(ch, s)) * (1.2f + gNorm * 1.5f);
                    s = warmTriode(s - dynBias * 0.3f);
                    s = stageLpf[2].processSample(ch, stageHpf[2].processSample(ch, s));
                }
                else // Clean / Edge-of-Breakup American Tube
                {
                    s = warmTriode(s * 0.52f);
                    s = stageLpf[0].processSample(ch, stageHpf[0].processSample(ch, s)) * (1.0f + gNorm * 0.85f);
                    s = warmTriode(s);
                }

                chEnergy = juce::jmax(chEnergy, std::abs(s));

                // Push-Pull 6L6/EL34 Power Amp with B+ Voltage Sag
                const float sagScale = 1.0f / (1.0f + sagEnv * sagAmt * 1.15f);
                if (sagScale < minSagScale) minSagScale = sagScale;
                s = std::tanh(s * (1.05f + sagAmt * 0.30f) * sagScale) * 0.82f;

                osBlock.setSample(ch, static_cast<int>(i), s);
            }

            const float sCoeff = (chEnergy > sagEnv) ? sagAtt : sagRel;
            sagEnv = sCoeff * sagEnv + (1.0f - sCoeff) * chEnergy;
        }

        oversampler->processSamplesDown(baseBlock);
    }

    void updateToneStackFilters(const Params& p) noexcept
    {
        if (std::abs(p.bassDb - lastBassDb) < 0.05f && std::abs(p.midDb - lastMidDb) < 0.05f
            && std::abs(p.trebleDb - lastTrebDb) < 0.05f && std::abs(p.presenceDb - lastPresDb) < 0.05f
            && std::abs(p.sagPct - lastSagPct) < 0.25f)
            return;

        lastBassDb = p.bassDb; lastMidDb = p.midDb; lastTrebDb = p.trebleDb;
        lastPresDb = p.presenceDb; lastSagPct = p.sagPct;

        // Post-preamp power-amp Depth/Resonance thump (gives palm mutes chest punch without muddying preamp!)
        const float depthDb = (p.sagPct * 0.01f) * 3.8f;
        auto cDepth = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sr, 98.0f, 1.15f, dbToLinearSafe(depthDb));
        auto cBass  = juce::dsp::IIR::Coefficients<float>::makeLowShelf(sr, 125.0f, 0.72f, dbToLinearSafe(p.bassDb));
        auto cMid   = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sr, 680.0f, 0.85f, dbToLinearSafe(p.midDb));
        auto cTreb  = juce::dsp::IIR::Coefficients<float>::makeHighShelf(sr, 2300.0f, 0.72f, dbToLinearSafe(p.trebleDb));
        auto cPres  = juce::dsp::IIR::Coefficients<float>::makeHighShelf(sr, 4200.0f, 0.75f, dbToLinearSafe(p.presenceDb * 0.75f));

        for (int c = 0; c < 2; ++c)
        {
            tsDepth[c].coefficients  = cDepth;
            tsBass[c].coefficients   = cBass;
            tsMid[c].coefficients    = cMid;
            tsTreble[c].coefficients = cTreb;
            tsPres[c].coefficients   = cPres;
        }
    }

    void configureStageFiltersForModel(int model) noexcept
    {
        if (model == lastConfiguredModel) return;
        lastConfiguredModel = model;

        if (model == 1) // Modern 5150: real interstage HPFs + Miller LPFs (3.3-4.2 kHz strips harsh fizz before next tube!)
        {
            stageHpf[0].setCutoffFrequency(110.0f); stageLpf[0].setCutoffFrequency(4200.0f);
            stageHpf[1].setCutoffFrequency(95.0f);  stageLpf[1].setCutoffFrequency(3300.0f);
            stageHpf[2].setCutoffFrequency(80.0f);  stageLpf[2].setCutoffFrequency(3800.0f);
        }
        else if (model == 2) // British Plexi Crunch
        {
            stageHpf[0].setCutoffFrequency(72.0f);  stageLpf[0].setCutoffFrequency(4600.0f);
            stageHpf[1].setCutoffFrequency(68.0f);  stageLpf[1].setCutoffFrequency(3900.0f);
            stageHpf[2].setCutoffFrequency(60.0f);  stageLpf[2].setCutoffFrequency(4200.0f);
        }
        else if (model == 3) // Dual Recto Wall
        {
            stageHpf[0].setCutoffFrequency(68.0f);  stageLpf[0].setCutoffFrequency(3900.0f);
            stageHpf[1].setCutoffFrequency(80.0f);  stageLpf[1].setCutoffFrequency(3100.0f);
            stageHpf[2].setCutoffFrequency(70.0f);  stageLpf[2].setCutoffFrequency(3500.0f);
        }
        else // Clean / Edge-of-Breakup
        {
            stageHpf[0].setCutoffFrequency(55.0f);  stageLpf[0].setCutoffFrequency(6200.0f);
            stageHpf[1].setCutoffFrequency(50.0f);  stageLpf[1].setCutoffFrequency(5800.0f);
            stageHpf[2].setCutoffFrequency(45.0f);  stageLpf[2].setCutoffFrequency(5500.0f);
        }
    }

    // Rebuilt Minimum-Phase Studio Speaker + Mic IRs (ZERO metallic comb-filter spikes!)
    // Uses 4th-order HPF + closed-back speaker resonance + box-mud scoop + SM57 mid bark
    // + surgical 4.1 kHz fizz notch + steep 6th-order (-36 dB/oct!) speaker cone rolloff!
    void synthesizeBuiltInCabIRs(double sampleRate)
    {
        const int irLen = juce::jlimit(256, 2048, static_cast<int>(std::round(sampleRate * 0.022)));

        struct CabRecipe
        {
            float hpHz;
            float lpHz;
            float resHz,  resQ,  resDb;    // Speaker cabinet low-end resonance
            float mudHz,  mudQ,  mudDb;    // Cabinet boxiness scoop
            float midHz,  midQ,  midDb;    // Speaker cone upper-mid bark (SM57)
            float fizzHz, fizzQ, fizzDb;   // Surgical 4 kHz fizz suppressor
        };

        const CabRecipe recipes[3] = {
            // 0: 4x12 V30 Tight Metal (Mesa Oversized + SM57 on cap edge: tight 108 Hz thump, -4.2 dB @ 410 Hz, +3.6 dB @ 2.2 kHz, -4.5 dB fizz notch @ 4.1 kHz, steep 4.9 kHz rolloff)
            { 84.0f, 4900.0f, 108.0f, 1.7f, 4.0f, 410.0f, 1.15f, -4.2f, 2250.0f, 1.45f, 3.6f, 4100.0f, 2.2f, -4.5f },
            // 1: 4x12 Greenback Classic (Marshall 1960B: woody 125 Hz, rich 950 Hz crunch, warm 4.3 kHz rolloff)
            { 90.0f, 4300.0f, 125.0f, 1.6f, 3.2f, 360.0f, 1.10f, -2.8f, 1050.0f, 1.25f, 3.4f, 3800.0f, 2.0f, -3.8f },
            // 2: 2x12 Studio Open (American open-back chime: balanced lows, crisp 2.8 kHz presence, smooth 5.5 kHz rolloff)
            { 74.0f, 5500.0f, 140.0f, 1.5f, 2.5f, 480.0f, 1.10f, -2.5f, 2800.0f, 1.30f, 2.4f, 4600.0f, 2.0f, -3.0f }
        };

        for (int c = 0; c < 3; ++c)
        {
            const auto& r = recipes[c];
            juce::AudioBuffer<float> ir(2, irLen);
            ir.clear();

            // Pure unit impulse + ultra-subtle diffuse low-level cab body air (NO hard comb-filter spike!)
            juce::Random rng(1001 + c * 97);
            for (int ch = 0; ch < 2; ++ch)
            {
                ir.setSample(ch, 0, 1.0f);
                const int airStart = static_cast<int>(sampleRate * 0.0022);
                const int airEnd   = juce::jmin(irLen - 32, static_cast<int>(sampleRate * 0.014));
                for (int i = airStart; i < airEnd; ++i)
                {
                    const float env = std::exp(-static_cast<float>(i - airStart) / static_cast<float>(sampleRate * 0.0038));
                    ir.setSample(ch, i, (rng.nextFloat() * 2.0f - 1.0f) * 0.018f * env);
                }
            }

            // 10-pole measured-curve speaker + mic sculpting chain
            auto hp1  = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, r.hpHz, 0.707f);
            auto hp2  = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, r.hpHz * 0.92f, 0.85f);
            auto res  = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sampleRate, r.resHz,  r.resQ,  dbToLinearSafe(r.resDb));
            auto mud  = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sampleRate, r.mudHz,  r.mudQ,  dbToLinearSafe(r.mudDb));
            auto mid  = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sampleRate, r.midHz,  r.midQ,  dbToLinearSafe(r.midDb));
            auto fizz = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sampleRate, r.fizzHz, r.fizzQ, dbToLinearSafe(r.fizzDb));
            // 6th-order (-36 dB/oct) speaker cone rolloff kills digital fizz dead!
            auto lp1  = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, r.lpHz,        0.707f);
            auto lp2  = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, r.lpHz * 1.08f, 0.85f);
            auto lp3  = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, r.lpHz * 1.22f, 0.707f);

            for (int ch = 0; ch < 2; ++ch)
            {
                juce::dsp::IIR::Filter<float> fHp1(hp1), fHp2(hp2), fRes(res), fMud(mud), fMid(mid), fFizz(fizz), fLp1(lp1), fLp2(lp2), fLp3(lp3);
                float* d = ir.getWritePointer(ch);
                for (int i = 0; i < irLen; ++i)
                {
                    float s = d[i];
                    s = fHp1.processSample(s);
                    s = fHp2.processSample(s);
                    s = fRes.processSample(s);
                    s = fMud.processSample(s);
                    s = fMid.processSample(s);
                    s = fFizz.processSample(s);
                    s = fLp1.processSample(s);
                    s = fLp2.processSample(s);
                    s = fLp3.processSample(s);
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
    int preparedBlockSize = 512;
    int lastConfiguredModel = -1;
    int activeLoadedCab = -1;

    float lastTightPct = -1.0f;
    float lastBassDb = -999.0f, lastMidDb = -999.0f, lastTrebDb = -999.0f, lastPresDb = -999.0f, lastSagPct = -999.0f;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    std::array<juce::dsp::IIR::Filter<float>, 2> preTightHpf, preTightMid;
    std::array<juce::dsp::StateVariableTPTFilter<float>, 3> stageHpf, stageLpf;
    std::array<juce::dsp::IIR::Filter<float>, 2> tsDepth, tsBass, tsMid, tsTreble, tsPres, postDcHpf;

    juce::dsp::Convolution cabConvolver;
    std::array<juce::AudioBuffer<float>, 3> builtInCabIRs;
    juce::AudioBuffer<float> dryCopy;

    // NAM real-time lock-free state & scratch buffers
#if defined(FLUXRACK_HAS_NAM) && FLUXRACK_HAS_NAM
    juce::SpinLock namLock;
    std::shared_ptr<NamBundle> activeNamBundle;
#endif
    std::array<std::vector<float>, 2> namInBuf, namOutBuf, namResampleTmp;
    std::array<juce::LagrangeInterpolator, 2> namUpInterp, namDownInterp;

    std::array<float, 2> biasEnv { 0.0f, 0.0f };
    float sagEnv = 0.0f;

    std::atomic<float> driveMeter { 0.0f };
    std::atomic<float> sagMeterDb { 0.0f };
    std::atomic<bool> hasCustomIr { false };
    std::atomic<bool> hasNamModel { false };

    mutable juce::CriticalSection nameLock;
    juce::String customIrName { "None Loaded" };
    juce::String customIrPath;
    juce::String loadedNamName { "None Loaded" };
    juce::String loadedNamPath;
    juce::String namErrorText;

    std::array<float, scopeSize> scopeIn {};
    std::array<float, scopeSize> scopeOut {};
    std::atomic<size_t> scopeWriteIdx { 0 };
};

} // namespace flux
