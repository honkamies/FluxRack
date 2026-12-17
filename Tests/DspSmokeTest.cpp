#include <iostream>
#include <cmath>
#include <vector>
#include "Parameters.h"
#include "DSP/NoiseGateModule.h"
#include "DSP/FocusCompModule.h"
#include "DSP/TotalLevelerModule.h"
#include "DSP/EchoDelayModule.h"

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
        if (cond)
        {
            std::cout << "[PASS] " << msg << "\n";
        }
        else
        {
            std::cerr << "[FAIL] " << msg << "\n";
            ++failures;
        }
    };

    // 1. Noise Gate test: quiet signal (-60 dB) attenuated, loud signal (-6 dB) passes clean
    {
        flux::NoiseGateModule gate;
        gate.prepare(sr, blockSize, 2);
        flux::NoiseGateModule::Params p;
        p.threshDb = -30.0f;
        p.rangeDb  = -60.0f;
        p.attackMs = 1.0f;
        p.holdMs   = 10.0f;
        p.releaseMs = 20.0f;

        juce::AudioBuffer<float> quietBuf(2, 16384);
        fillSine(quietBuf, sr, 440.0, flux::dbToLinearSafe(-50.0f));
        gate.process(quietBuf, p);
        assertCond(checkFinite(quietBuf), "NoiseGate quiet signal finite");
        const float quietOutDb = flux::linearToDbSafe(measureRms(quietBuf, 12000, 4000));
        assertCond(quietOutDb < -85.0f, "NoiseGate closes on -50 dB signal (out=" + std::to_string(quietOutDb) + " dB)");

        juce::AudioBuffer<float> loudBuf(2, 8192);
        fillSine(loudBuf, sr, 440.0, 0.5f);
        gate.process(loudBuf, p);
        const float loudOutRms = measureRms(loudBuf, 4000, 4000);
        assertCond(loudOutRms > 0.34f, "NoiseGate opens cleanly on -6 dB signal (rms=" + std::to_string(loudOutRms) + ")");
    }

    // 2. Focus Compressor: LR4 phase-coherent band split flatness & selective-band compression
    {
        flux::FocusCompModule comp;
        comp.prepare(sr, blockSize, 2);
        flux::FocusCompModule::Params p;
        p.lowFreq = 400.0f;
        p.highFreq = 3000.0f;
        p.ratio = 1.0f; // Unity gain -> crossover sum MUST be flat!
        p.makeupDb = 0.0f;

        for (double testFreq : { 120.0, 1000.0, 7000.0 })
        {
            comp.reset();
            juce::AudioBuffer<float> buf(2, 16384);
            fillSine(buf, sr, testFreq, 0.5f);
            const float inRms = measureRms(buf, 8192, 8000);
            comp.process(buf, p);
            const float outRms = measureRms(buf, 8192, 8000);
            const float diffDb = std::abs(flux::linearToDbSafe(outRms) - flux::linearToDbSafe(inRms));
            assertCond(diffDb < 0.15f, "FocusComp LR4 flat response at " + std::to_string(static_cast<int>(testFreq))
                                       + " Hz (err=" + std::to_string(diffDb) + " dB)");
        }

        // Now engage heavy compression ONLY in 600 Hz - 2500 Hz
        p.lowFreq = 600.0f;
        p.highFreq = 2500.0f;
        p.threshDb = -24.0f;
        p.ratio = 10.0f;
        p.kneeDb = 0.0f;
        p.attackMs = 1.0f;
        p.releaseMs = 50.0f;
        p.makeupDb = 0.0f;

        comp.reset();
        juce::AudioBuffer<float> inBandBuf(2, 16384);
        fillSine(inBandBuf, sr, 1200.0, 0.5f);
        const float inBandBefore = flux::linearToDbSafe(measureRms(inBandBuf, 8192, 8000));
        comp.process(inBandBuf, p);
        const float inBandAfter = flux::linearToDbSafe(measureRms(inBandBuf, 8192, 8000));
        assertCond((inBandBefore - inBandAfter) > 10.0f,
                   "FocusComp heavily compresses in-band 1200 Hz (GR=" + std::to_string(inBandBefore - inBandAfter) + " dB)");

        comp.reset();
        juce::AudioBuffer<float> outBandBuf(2, 16384);
        fillSine(outBandBuf, sr, 100.0, 0.5f);
        const float outBandBefore = flux::linearToDbSafe(measureRms(outBandBuf, 8192, 8000));
        comp.process(outBandBuf, p);
        const float outBandAfter = flux::linearToDbSafe(measureRms(outBandBuf, 8192, 8000));
        assertCond(std::abs(outBandBefore - outBandAfter) < 0.5f,
                   "FocusComp leaves out-of-band 100 Hz untouched (diff=" + std::to_string(std::abs(outBandBefore - outBandAfter)) + " dB)");
    }

    // 3. Total Steady / Brickwall Limiter: strict ceiling enforcement & dynamic steadiness
    {
        flux::TotalLevelerModule total;
        total.prepare(sr, blockSize, 2);
        flux::TotalLevelerModule::Params p;
        p.steadyPct = 80.0f;
        p.driveDb   = 12.0f;
        p.ceilingDb = -1.0f;
        p.releaseMs = 60.0f;

        juce::AudioBuffer<float> buf(2, 24000);
        fillSine(buf, sr, 330.0, 0.9f);
        total.process(buf, p);
        assertCond(checkFinite(buf), "TotalSteady output finite");

        const float ceilingLin = flux::dbToLinearSafe(p.ceilingDb);
        const float peakOut = measurePeak(buf, 0, buf.getNumSamples());
        assertCond(peakOut <= ceilingLin + 1.0e-4f,
                   "TotalSteady brickwall ceiling respected (peak=" + std::to_string(peakOut)
                   + " <= " + std::to_string(ceilingLin) + ")");
    }

    // 4. Echo Delay: ping-pong impulse delay timing
    {
        flux::EchoDelayModule echo;
        echo.prepare(sr, blockSize, 2);
        flux::EchoDelayModule::Params p;
        p.tempoSync = false;
        p.timeMs = 100.0f; // 4800 samples at 48 kHz
        p.feedbackPct = 50.0f;
        p.mixPct = 50.0f;
        p.pingPong = true;
        p.duckPct = 0.0f;

        // Pre-warm smoother
        juce::AudioBuffer<float> warm(2, 4800);
        warm.clear();
        echo.process(warm, p);

        juce::AudioBuffer<float> imp(2, 20000);
        imp.clear();
        imp.setSample(0, 0, 1.0f);
        imp.setSample(1, 0, 1.0f);
        echo.process(imp, p);
        assertCond(checkFinite(imp), "EchoDelay output finite");

        const float tap1L = measurePeak(imp, 4750, 200);
        const float tap2R = std::abs(imp.getMagnitude(1, 9550, 200));
        assertCond(tap1L > 0.2f, "EchoDelay first repeat arrives at 100 ms (peak=" + std::to_string(tap1L) + ")");
        assertCond(tap2R > 0.05f, "EchoDelay ping-pong second repeat arrives on R at 200 ms (peak=" + std::to_string(tap2R) + ")");
    }

    std::cout << (failures == 0 ? "ALL DSP TESTS PASSED!\n" : "DSP TESTS FAILED: " + std::to_string(failures) + "\n");
    return failures;
}
