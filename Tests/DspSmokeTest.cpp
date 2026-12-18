#include <iostream>
#include <cmath>
#include <vector>
#include "Parameters.h"
#include "DSP/NoiseGateModule.h"
#include "DSP/ParametricEqModule.h"
#include "DSP/FocusCompModule.h"
#include "DSP/GuitarAmpModule.h"
#include "DSP/DeEsserModule.h"
#include "DSP/TotalLevelerModule.h"
#include "DSP/EchoDelayModule.h"
#include "DSP/SpaceReverbModule.h"
#include "UI/UpdateChecker.h"

namespace
{

bool checkFinite(const juce::AudioBuffer<float>& buf)
{
    for (int ch = 0; ch < buf.getNumChannels(); ++ch)
    {
        const float* p = buf.getReadPointer(ch);
        for (int i = 0; i < buf.getNumSamples(); ++i)
            if (!std::isfinite(p[i])) return false;
    }
    return true;
}

float measureRms(const juce::AudioBuffer<float>& buf, int startSample, int numSamples, int ch = 0)
{
    const float* p = buf.getReadPointer(ch);
    double sum = 0.0;
    for (int i = startSample; i < startSample + numSamples; ++i)
        sum += static_cast<double>(p[i]) * static_cast<double>(p[i]);
    return static_cast<float>(std::sqrt(sum / static_cast<double>(numSamples)));
}

float measurePeak(const juce::AudioBuffer<float>& buf, int startSample, int numSamples)
{
    float pk = 0.0f;
    for (int ch = 0; ch < buf.getNumChannels(); ++ch)
    {
        const float* p = buf.getReadPointer(ch);
        for (int i = startSample; i < startSample + numSamples; ++i)
            pk = juce::jmax(pk, std::abs(p[i]));
    }
    return pk;
}

void fillSine(juce::AudioBuffer<float>& buf, double sr, double freqHz, float amp)
{
    for (int i = 0; i < buf.getNumSamples(); ++i)
    {
        const float s = amp * static_cast<float>(std::sin(2.0 * juce::MathConstants<double>::pi * freqHz * i / sr));
        for (int ch = 0; ch < buf.getNumChannels(); ++ch)
            buf.setSample(ch, i, s);
    }
}

} // namespace

int main()
{
    constexpr double sr = 48000.0;
    constexpr int blockSize = 512;
    int failures = 0;

    auto assertCond = [&](bool cond, const std::string& msg)
    {
        if (cond) std::cout << "[PASS] " << msg << std::endl;
        else { std::cerr << "[FAIL] " << msg << std::endl; ++failures; }
    };

    std::cout << "Starting 8-module DSP tests..." << std::endl;

    // 1. Noise Gate
    {
        flux::NoiseGateModule gate;
        gate.prepare(sr, blockSize, 2);
        flux::NoiseGateModule::Params p;
        p.threshDb = -30.0f; p.rangeDb = -60.0f; p.attackMs = 1.0f; p.holdMs = 10.0f; p.releaseMs = 20.0f;

        juce::AudioBuffer<float> quietBuf(2, 16384);
        fillSine(quietBuf, sr, 440.0, flux::dbToLinearSafe(-50.0f));
        gate.process(quietBuf, p);
        assertCond(checkFinite(quietBuf), "NoiseGate finite");
        assertCond(flux::linearToDbSafe(measureRms(quietBuf, 12000, 4000)) < -85.0f, "NoiseGate closes on -50 dB");

        juce::AudioBuffer<float> loudBuf(2, 8192);
        fillSine(loudBuf, sr, 440.0, 0.5f);
        gate.process(loudBuf, p);
        assertCond(measureRms(loudBuf, 4000, 4000) > 0.34f, "NoiseGate opens on -6 dB");
    }

    // 2. Visual Parametric EQ
    {
        flux::ParametricEqModule eq;
        eq.prepare(sr, blockSize, 2);
        flux::ParametricEqModule::Params p;
        p.hpfFreq = 120.0f; p.lowGain = 0.0f; p.mid1Freq = 1000.0f; p.mid1Gain = 6.0f; p.mid1Q = 1.4f;
        p.mid2Gain = 0.0f; p.highGain = 0.0f;

        juce::AudioBuffer<float> buf1k(2, 8192);
        fillSine(buf1k, sr, 1000.0, 0.2f);
        const float beforeDb = flux::linearToDbSafe(measureRms(buf1k, 4000, 4000));
        eq.process(buf1k, p);
        const float afterDb = flux::linearToDbSafe(measureRms(buf1k, 4000, 4000));
        assertCond(checkFinite(buf1k) && std::abs((afterDb - beforeDb) - 6.0f) < 0.35f,
                   "ParametricEQ +6 dB bell at 1 kHz accurate (gain=" + std::to_string(afterDb - beforeDb) + " dB)");

        eq.reset();
        juce::AudioBuffer<float> bufSub(2, 8192);
        fillSine(bufSub, sr, 40.0, 0.2f);
        const float subBefore = flux::linearToDbSafe(measureRms(bufSub, 4000, 4000));
        eq.process(bufSub, p);
        const float subAfter = flux::linearToDbSafe(measureRms(bufSub, 4000, 4000));
        assertCond((subBefore - subAfter) > 15.0f,
                   "ParametricEQ 120 Hz HPF attenuates 40 Hz rumble (cut=" + std::to_string(subBefore - subAfter) + " dB)");
    }

    // 3. Focus Compressor (LR4 flatness & selective-band compression)
    {
        flux::FocusCompModule comp;
        comp.prepare(sr, blockSize, 2);
        flux::FocusCompModule::Params p;
        p.lowFreq = 400.0f; p.highFreq = 3000.0f; p.ratio = 1.0f; p.makeupDb = 0.0f;

        for (double f : { 120.0, 1000.0, 7000.0 })
        {
            comp.reset();
            juce::AudioBuffer<float> buf(2, 16384);
            fillSine(buf, sr, f, 0.5f);
            const float inR = measureRms(buf, 8192, 8000);
            comp.process(buf, p);
            const float outR = measureRms(buf, 8192, 8000);
            assertCond(std::abs(flux::linearToDbSafe(outR) - flux::linearToDbSafe(inR)) < 0.15f,
                       "FocusComp LR4 flat at " + std::to_string(static_cast<int>(f)) + " Hz");
        }
    }

    // 4. Neural Guitar Amp: Built-In Rebuilt Tube Models + Studio Cab IRs + REAL NAM (.nam) Neural Inference!
    {
        flux::GuitarAmpModule amp;
        amp.prepare(sr, blockSize, 2);

        for (int model = 1; model <= 4; ++model)
        {
            amp.reset();
            flux::GuitarAmpModule::Params p;
            p.model = model;
            p.tightPct = 65.0f;
            p.gainPct  = 65.0f;
            p.sagPct   = 30.0f;
            p.cabType  = (model - 1) % 3;
            p.masterDb = 0.0f;

            juce::AudioBuffer<float> full(2, 8192);
            fillSine(full, sr, 164.8, 0.15f);

            for (int off = 0; off < full.getNumSamples(); off += blockSize)
            {
                juce::AudioBuffer<float> slice(full.getArrayOfWritePointers(), 2, off, blockSize);
                amp.process(slice, p);
            }

            const float outRms = measureRms(full, 4096, 4000);
            const float outPk  = measurePeak(full, 4096, 4000);
            assertCond(checkFinite(full) && outRms > 0.02f && outPk <= 2.0f,
                       "GuitarAmp rebuilt model " + std::to_string(model) + " + Studio Cab IR " + std::to_string(p.cabType)
                       + " finite & punchy (rms=" + std::to_string(outRms) + ")");
        }

        // Verify rebuilt 4x12 V30 Studio Cab IR kills harsh 10 kHz digital fizz strongly!
        {
            amp.reset();
            flux::GuitarAmpModule::Params p;
            p.model = 4; // Clean/Edge
            p.tightPct = 0.0f;
            p.gainPct = 20.0f;
            p.bassDb = 0.0f; p.midDb = 0.0f; p.trebleDb = 0.0f; p.presenceDb = 0.0f; p.sagPct = 0.0f;
            p.cabType = 0; // 4x12 V30 Tight Metal
            p.masterDb = 0.0f;

            juce::AudioBuffer<float> lowNote(2, 8192), fizzTone(2, 8192);
            fillSine(lowNote,  sr, 220.0,   0.15f);
            fillSine(fizzTone, sr, 10000.0, 0.15f);

            for (int off = 0; off < 8192; off += blockSize)
            {
                juce::AudioBuffer<float> s1(lowNote.getArrayOfWritePointers(), 2, off, blockSize);
                amp.process(s1, p);
            }
            amp.reset();
            for (int off = 0; off < 8192; off += blockSize)
            {
                juce::AudioBuffer<float> s2(fizzTone.getArrayOfWritePointers(), 2, off, blockSize);
                amp.process(s2, p);
            }
            const float lowDb  = flux::linearToDbSafe(measureRms(lowNote,  4096, 4000));
            const float fizzDb = flux::linearToDbSafe(measureRms(fizzTone, 4096, 4000));
            assertCond((lowDb - fizzDb) > 18.0f,
                       "Rebuilt 4x12 V30 Cab IR kills 10 kHz fizz (rolloff=" + std::to_string(lowDb - fizzDb) + " dB)");
        }

        // Verify REAL Neural Amp Modeler (.nam) JSON loading + neural inference at BOTH 48 kHz and 44.1 kHz (auto-resampling!)
        {
            const std::string testNamJson = R"({"version":"0.5.4","metadata":{"loudness":-37.84,"name":"Test LSTM"},"architecture":"LSTM","config":{"input_size":1,"hidden_size":3,"num_layers":1},"weights":[-0.21677,-0.66836,-0.25609,-0.35884,0.17952,0.19445,-0.01662,0.53536,-0.25365,-0.51322,-0.02047,0.08592,-0.68917,0.36273,0.00842,0.31131,0.14251,0.07989,-0.18211,0.71189,0.41084,-0.65719,-0.13214,-0.26986,0.49387,-0.34917,0.63536,-0.50051,0.20528,-0.43016,-0.15770,-0.71817,0.05629,-0.49049,0.66234,0.09029,0.34005,0.16416,0.15520,-0.41556,-0.36928,0.32111,-0.67698,-0.15755,0.05268,-0.41914,0.59933,0.21518,-4.24632,-3.31564,-4.32885,4.49608,5.01563,3.64920,0.14431,-0.66338,0.11673,-0.14187,-0.48978,-0.86894,-0.06714,-0.44503,-0.02142,-0.15136,-2.77520,-0.08681,0.05702,0.67029,0.31442,0.30793],"sample_rate":48000})";

            const bool loaded = amp.loadNamFromJsonString(testNamJson, "Test LSTM Capture");
            assertCond(loaded && amp.isNamModelLoaded(),
                       "NeuralAmpModelerCore loaded valid .nam capture cleanly"
                       + (loaded ? std::string("") : (" (err=" + amp.getNamErrorText().toStdString() + ")")));

            flux::GuitarAmpModule::Params p;
            p.model = 0;    // NAM Neural Capture (.nam)
            p.gainPct = 50.0f; // 0 dB calibrated input
            p.cabType = 3;  // Cab Bypass (Full Rig .nam)
            p.masterDb = 0.0f;

            // 48 kHz native NAM inference
            juce::AudioBuffer<float> buf48(2, 4096);
            fillSine(buf48, 48000.0, 220.0, 0.2f);
            for (int off = 0; off < 4096; off += blockSize)
            {
                juce::AudioBuffer<float> slice(buf48.getArrayOfWritePointers(), 2, off, blockSize);
                amp.process(slice, p);
            }
            const float namRms48 = measureRms(buf48, 2048, 2000);
            assertCond(checkFinite(buf48) && namRms48 > 0.005f,
                       "NAM 48 kHz native neural inference valid & finite (rms=" + std::to_string(namRms48) + ")");

            // 44.1 kHz automatic sample-rate conversion for 48 kHz NAM model
            amp.prepare(44100.0, blockSize, 2);
            juce::AudioBuffer<float> buf44(2, 4096);
            fillSine(buf44, 44100.0, 220.0, 0.2f);
            for (int off = 0; off < 4096; off += blockSize)
            {
                juce::AudioBuffer<float> slice(buf44.getArrayOfWritePointers(), 2, off, blockSize);
                amp.process(slice, p);
            }
            const float namRms44 = measureRms(buf44, 2048, 2000);
            assertCond(checkFinite(buf44) && namRms44 > 0.005f,
                       "NAM 44.1 kHz auto-resampled neural inference valid & finite (rms=" + std::to_string(namRms44) + ")");
        }
    }

    // 5. Visual De-Esser (reduces 7 kHz sibilance while leaving 300 Hz fundamental untouched)
    {
        flux::DeEsserModule deess;
        deess.prepare(sr, blockSize, 2);
        flux::DeEsserModule::Params p;
        p.freqHz = 7000.0f; p.threshDb = -24.0f; p.rangeDb = 12.0f;

        juce::AudioBuffer<float> sibBuf(2, 12000);
        fillSine(sibBuf, sr, 7200.0, 0.5f);
        const float sibBefore = flux::linearToDbSafe(measureRms(sibBuf, 6000, 5000));
        deess.process(sibBuf, p);
        const float sibAfter = flux::linearToDbSafe(measureRms(sibBuf, 6000, 5000));
        assertCond(checkFinite(sibBuf) && (sibBefore - sibAfter) > 6.0f,
                   "DeEsser tames 7.2 kHz sibilance (cut=" + std::to_string(sibBefore - sibAfter) + " dB)");

        deess.reset();
        juce::AudioBuffer<float> warmBuf(2, 12000);
        fillSine(warmBuf, sr, 300.0, 0.5f);
        const float warmBefore = flux::linearToDbSafe(measureRms(warmBuf, 6000, 5000));
        deess.process(warmBuf, p);
        const float warmAfter = flux::linearToDbSafe(measureRms(warmBuf, 6000, 5000));
        assertCond(std::abs(warmBefore - warmAfter) < 0.4f,
                   "DeEsser leaves 300 Hz body untouched (diff=" + std::to_string(std::abs(warmBefore - warmAfter)) + " dB)");
    }

    // 6. Total Steady Brickwall Limiter
    {
        flux::TotalLevelerModule total;
        total.prepare(sr, blockSize, 2);
        flux::TotalLevelerModule::Params p;
        p.steadyPct = 80.0f; p.driveDb = 12.0f; p.ceilingDb = -1.0f;

        juce::AudioBuffer<float> buf(2, 24000);
        fillSine(buf, sr, 330.0, 0.9f);
        total.process(buf, p);
        const float ceilLin = flux::dbToLinearSafe(p.ceilingDb);
        assertCond(checkFinite(buf) && measurePeak(buf, 0, buf.getNumSamples()) <= ceilLin + 1.0e-4f,
                   "TotalSteady strict brickwall ceiling respected");
    }

    // 7. Echo Delay
    {
        flux::EchoDelayModule echo;
        echo.prepare(sr, blockSize, 2);
        flux::EchoDelayModule::Params p;
        p.timeMs = 100.0f; p.feedbackPct = 50.0f; p.mixPct = 50.0f; p.pingPong = true; p.duckPct = 0.0f;

        juce::AudioBuffer<float> warm(2, 4800); warm.clear(); echo.process(warm, p);
        juce::AudioBuffer<float> imp(2, 20000); imp.clear(); imp.setSample(0, 0, 1.0f); imp.setSample(1, 0, 1.0f);
        echo.process(imp, p);
        assertCond(checkFinite(imp) && measurePeak(imp, 4750, 200) > 0.2f, "EchoDelay 100 ms tap verified");
    }

    // 8. Space Reverb
    {
        flux::SpaceReverbModule rev;
        rev.prepare(sr, blockSize, 2);
        flux::SpaceReverbModule::Params p;
        p.mode = 0; p.decaySec = 2.0f; p.preDelayMs = 20.0f; p.mixPct = 50.0f; p.duckPct = 0.0f;

        juce::AudioBuffer<float> buf(2, 24000);
        buf.clear();
        // Short impulse burst at start
        for (int i = 0; i < 128; ++i)
        {
            buf.setSample(0, i, 0.7f * std::sin(0.2f * i));
            buf.setSample(1, i, 0.7f * std::sin(0.2f * i));
        }
        for (int off = 0; off < buf.getNumSamples(); off += blockSize)
        {
            const int chunk = juce::jmin(blockSize, buf.getNumSamples() - off);
            juce::AudioBuffer<float> slice(buf.getArrayOfWritePointers(), 2, off, chunk);
            rev.process(slice, p);
        }
        const float tailRms = measureRms(buf, 8000, 10000);
        assertCond(checkFinite(buf) && tailRms > 0.002f,
                   "SpaceReverb generates lush stereo tail (tail rms=" + std::to_string(tailRms) + ")");
    }

    // 9. GitHub Release SemVer Update Sniffer Logic
    {
        assertCond(flux::UpdateChecker::isNewerVersion("v2.3.0", "2.2.0"), "UpdateChecker detects minor update v2.3.0 > 2.2.0");
        assertCond(flux::UpdateChecker::isNewerVersion("v2.10.0", "2.2.0"), "UpdateChecker handles multi-digit minor v2.10.0 > 2.2.0");
        assertCond(!flux::UpdateChecker::isNewerVersion("v2.2.0", "2.2.0"), "UpdateChecker ignores same version v2.2.0 == 2.2.0");
        assertCond(!flux::UpdateChecker::isNewerVersion("v2.1.0", "2.2.0"), "UpdateChecker ignores older version v2.1.0 < 2.2.0");
    }

    std::cout << (failures == 0 ? "ALL FLUXRACK 2.2 DSP, NAM & UPDATE TESTS PASSED!\n" : "TESTS FAILED: " + std::to_string(failures) + "\n");
    return failures;
}
