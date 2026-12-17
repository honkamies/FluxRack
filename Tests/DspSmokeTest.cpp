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

    // 4. Modern Guitar Amp (4x oversampling, 4 amp models, Tone Stack, Sag, Built-In Cab IR Convolution)
    {
        flux::GuitarAmpModule amp;
        amp.prepare(sr, blockSize, 2);

        for (int model = 0; model < 4; ++model)
        {
            amp.reset();
            flux::GuitarAmpModule::Params p;
            p.model = model;
            p.tightPct = 70.0f;
            p.gainPct  = 75.0f;
            p.sagPct   = 35.0f;
            p.cabType  = model % 3; // Exercise all 3 built-in studio cab IRs!
            p.masterDb = 0.0f;

            // Process in realistic 512-sample blocks (as DAW does)
            juce::AudioBuffer<float> full(2, 8192);
            fillSine(full, sr, 164.8, 0.15f); // Guitar low-E/E3 note at -16 dBFS DI level!

            for (int off = 0; off < full.getNumSamples(); off += blockSize)
            {
                juce::AudioBuffer<float> slice(full.getArrayOfWritePointers(), 2, off, blockSize);
                amp.process(slice, p);
            }

            const float outRms = measureRms(full, 4096, 4000);
            const float outPk  = measurePeak(full, 4096, 4000);
            assertCond(checkFinite(full) && outRms > 0.04f && outPk <= 2.0f,
                       "GuitarAmp model " + std::to_string(model) + " + Cab IR " + std::to_string(p.cabType)
                       + " finite & saturated (rms=" + std::to_string(outRms) + ")");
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
        assertCond(flux::UpdateChecker::isNewerVersion("v2.2.0", "2.1.0"), "UpdateChecker detects minor update v2.2.0 > 2.1.0");
        assertCond(flux::UpdateChecker::isNewerVersion("v2.10.0", "2.2.0"), "UpdateChecker handles multi-digit minor v2.10.0 > 2.2.0");
        assertCond(!flux::UpdateChecker::isNewerVersion("v2.1.0", "2.1.0"), "UpdateChecker ignores same version v2.1.0 == 2.1.0");
        assertCond(!flux::UpdateChecker::isNewerVersion("v2.0.0", "2.1.0"), "UpdateChecker ignores older version v2.0.0 < 2.1.0");
    }

    std::cout << (failures == 0 ? "ALL FLUXRACK 2.1 DSP & UPDATE TESTS PASSED!\n" : "TESTS FAILED: " + std::to_string(failures) + "\n");
    return failures;
}
