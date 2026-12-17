#pragma once

#include "DspUtils.h"
#include <array>
#include <atomic>
#include <cmath>
#include <complex>

namespace flux
{

// Zero-Allocation 5-Band Parametric EQ (RBJ Audio EQ Cookbook Biquads):
// Band 0: 12 dB/oct High-Pass Filter (Low Cut)
// Band 1: Low Shelf
// Band 2: Low-Mid Bell (Parametric)
// Band 3: High-Mid Bell (Parametric)
// Band 4: High Shelf (Air)
// Also feeds a lock-free 2048-pt FFT spectrum buffer for the interactive Pro-Q style EQ canvas!
class ParametricEqModule
{
public:
    struct Params
    {
        bool  bypass   = false;
        float hpfFreq  = 75.0f;
        float lowFreq  = 140.0f;
        float lowGain  = 0.0f;
        float mid1Freq = 420.0f;
        float mid1Gain = -1.5f;
        float mid1Q    = 1.2f;
        float mid2Freq = 2800.0f;
        float mid2Gain = 1.5f;
        float mid2Q    = 1.1f;
        float highFreq = 8500.0f;
        float highGain = 2.0f;
    };

    static constexpr size_t fftSize = 2048;

    struct BiquadCoeffs
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
        float a1 = 0.0f, a2 = 0.0f;

        float magnitudeAt(double freqHz, double sampleRate) const noexcept
        {
            const double w = 2.0 * juce::MathConstants<double>::pi * freqHz / juce::jmax(8000.0, sampleRate);
            const std::complex<double> z1(std::cos(-w), std::sin(-w));
            const std::complex<double> z2 = z1 * z1;
            const std::complex<double> num = static_cast<double>(b0) + static_cast<double>(b1) * z1 + static_cast<double>(b2) * z2;
            const std::complex<double> den = 1.0 + static_cast<double>(a1) * z1 + static_cast<double>(a2) * z2;
            return static_cast<float>(std::abs(num) / juce::jmax(1.0e-12, std::abs(den)));
        }
    };

    void prepare(double sampleRate, int /*maxBlockSize*/, int /*numChannels*/)
    {
        sr = juce::jmax(8000.0, sampleRate);
        reset();
    }

    void reset()
    {
        for (auto& ch : state)
            for (auto& s : ch)
                s = { 0.0f, 0.0f };
        spectrumFifo.reset();
        activityDb.store(0.0f, std::memory_order_relaxed);
    }

    static std::array<BiquadCoeffs, 5> computeAllCoeffs(const Params& p, double sampleRate) noexcept
    {
        const double nyq = sampleRate * 0.45;
        std::array<BiquadCoeffs, 5> c {};
        c[0] = (p.hpfFreq <= 22.0f) ? BiquadCoeffs{} : makeHighPass(juce::jlimit(20.0, nyq, static_cast<double>(p.hpfFreq)), 0.7071, sampleRate);
        c[1] = makeLowShelf(juce::jlimit(30.0, nyq, static_cast<double>(p.lowFreq)), p.lowGain, 0.7071, sampleRate);
        c[2] = makePeak(juce::jlimit(40.0, nyq, static_cast<double>(p.mid1Freq)), p.mid1Gain, juce::jlimit(0.25, 10.0, static_cast<double>(p.mid1Q)), sampleRate);
        c[3] = makePeak(juce::jlimit(40.0, nyq, static_cast<double>(p.mid2Freq)), p.mid2Gain, juce::jlimit(0.25, 10.0, static_cast<double>(p.mid2Q)), sampleRate);
        c[4] = makeHighShelf(juce::jlimit(500.0, nyq, static_cast<double>(p.highFreq)), p.highGain, 0.7071, sampleRate);
        return c;
    }

    static float computeTotalResponseDb(const Params& p, double freqHz, double sampleRate) noexcept
    {
        const auto c = computeAllCoeffs(p, sampleRate);
        float mag = 1.0f;
        for (const auto& b : c)
            mag *= b.magnitudeAt(freqHz, sampleRate);
        return juce::jlimit(-30.0f, 24.0f, 20.0f * std::log10(juce::jmax(1.0e-5f, mag)));
    }

    void process(juce::AudioBuffer<float>& buffer, const Params& p) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        const int numCh = juce::jmin(2, buffer.getNumChannels());
        if (numSamples <= 0 || numCh <= 0)
            return;

        const auto coeffs = computeAllCoeffs(p, sr);
        auto* chL = buffer.getWritePointer(0);
        auto* chR = numCh > 1 ? buffer.getWritePointer(1) : nullptr;

        if (p.bypass)
        {
            for (int i = 0; i < numSamples; ++i)
            {
                const float mono = chR ? 0.5f * (chL[i] + chR[i]) : chL[i];
                spectrumFifo.pushSample(mono, mono);
            }
            activityDb.store(0.0f, std::memory_order_relaxed);
            return;
        }

        for (int i = 0; i < numSamples; ++i)
        {
            const float inL = chL[i];
            const float inR = chR ? chR[i] : inL;
            const float preMono = 0.5f * (inL + inR);

            float outL = inL;
            float outR = inR;

            for (size_t b = 0; b < 5; ++b)
            {
                outL = tickBiquad(outL, coeffs[b], state[0][b]);
                if (chR)
                    outR = tickBiquad(outR, coeffs[b], state[1][b]);
            }

            chL[i] = outL;
            if (chR) chR[i] = outR;

            const float postMono = chR ? 0.5f * (outL + outR) : outL;
            spectrumFifo.pushSample(preMono, postMono);
        }

        // Report max active boost/cut magnitude for rail mini-indicator
        const float maxGain = juce::jmax(juce::jmax(std::abs(p.lowGain), std::abs(p.mid1Gain)),
                                         juce::jmax(std::abs(p.mid2Gain), std::abs(p.highGain)));
        activityDb.store(maxGain, std::memory_order_relaxed);
    }

    const SpectrumAudioFifo<fftSize>& getSpectrumFifo() const noexcept { return spectrumFifo; }
    float getMaxBandGainDb() const noexcept { return activityDb.load(std::memory_order_relaxed); }

private:
    struct BiquadState { float z1 = 0.0f, z2 = 0.0f; };

    static float tickBiquad(float x, const BiquadCoeffs& c, BiquadState& s) noexcept
    {
        const float y = c.b0 * x + s.z1;
        s.z1 = c.b1 * x - c.a1 * y + s.z2;
        s.z2 = c.b2 * x - c.a2 * y;
        return y;
    }

    static BiquadCoeffs makeHighPass(double freq, double q, double sr) noexcept
    {
        const double w0 = 2.0 * juce::MathConstants<double>::pi * freq / sr;
        const double cw = std::cos(w0), sw = std::sin(w0);
        const double alpha = sw / (2.0 * q);
        const double a0 = 1.0 + alpha;
        return {
            static_cast<float>(((1.0 + cw) * 0.5) / a0),
            static_cast<float>(-(1.0 + cw) / a0),
            static_cast<float>(((1.0 + cw) * 0.5) / a0),
            static_cast<float>((-2.0 * cw) / a0),
            static_cast<float>((1.0 - alpha) / a0)
        };
    }

    static BiquadCoeffs makePeak(double freq, float gainDb, double q, double sr) noexcept
    {
        if (std::abs(gainDb) < 0.02f) return {};
        const double A  = std::pow(10.0, static_cast<double>(gainDb) / 40.0);
        const double w0 = 2.0 * juce::MathConstants<double>::pi * freq / sr;
        const double cw = std::cos(w0), sw = std::sin(w0);
        const double alpha = sw / (2.0 * q);
        const double a0 = 1.0 + alpha / A;
        return {
            static_cast<float>((1.0 + alpha * A) / a0),
            static_cast<float>((-2.0 * cw) / a0),
            static_cast<float>((1.0 - alpha * A) / a0),
            static_cast<float>((-2.0 * cw) / a0),
            static_cast<float>((1.0 - alpha / A) / a0)
        };
    }

    static BiquadCoeffs makeLowShelf(double freq, float gainDb, double q, double sr) noexcept
    {
        if (std::abs(gainDb) < 0.02f) return {};
        const double A  = std::pow(10.0, static_cast<double>(gainDb) / 40.0);
        const double w0 = 2.0 * juce::MathConstants<double>::pi * freq / sr;
        const double cw = std::cos(w0), sw = std::sin(w0);
        const double alpha = sw / (2.0 * q);
        const double twoSqrtA = 2.0 * std::sqrt(A) * alpha;
        const double a0 = (A + 1.0) + (A - 1.0) * cw + twoSqrtA;
        return {
            static_cast<float>((A * ((A + 1.0) - (A - 1.0) * cw + twoSqrtA)) / a0),
            static_cast<float>((2.0 * A * ((A - 1.0) - (A + 1.0) * cw)) / a0),
            static_cast<float>((A * ((A + 1.0) - (A - 1.0) * cw - twoSqrtA)) / a0),
            static_cast<float>((-2.0 * ((A - 1.0) + (A + 1.0) * cw)) / a0),
            static_cast<float>(((A + 1.0) + (A - 1.0) * cw - twoSqrtA) / a0)
        };
    }

    static BiquadCoeffs makeHighShelf(double freq, float gainDb, double q, double sr) noexcept
    {
        if (std::abs(gainDb) < 0.02f) return {};
        const double A  = std::pow(10.0, static_cast<double>(gainDb) / 40.0);
        const double w0 = 2.0 * juce::MathConstants<double>::pi * freq / sr;
        const double cw = std::cos(w0), sw = std::sin(w0);
        const double alpha = sw / (2.0 * q);
        const double twoSqrtA = 2.0 * std::sqrt(A) * alpha;
        const double a0 = (A + 1.0) - (A - 1.0) * cw + twoSqrtA;
        return {
            static_cast<float>((A * ((A + 1.0) + (A - 1.0) * cw + twoSqrtA)) / a0),
            static_cast<float>((-2.0 * A * ((A - 1.0) + (A + 1.0) * cw)) / a0),
            static_cast<float>((A * ((A + 1.0) + (A - 1.0) * cw - twoSqrtA)) / a0),
            static_cast<float>((2.0 * ((A - 1.0) - (A + 1.0) * cw)) / a0),
            static_cast<float>(((A + 1.0) - (A - 1.0) * cw - twoSqrtA) / a0)
        };
    }

    double sr = 48000.0;
    std::array<std::array<BiquadState, 5>, 2> state {};
    SpectrumAudioFifo<fftSize> spectrumFifo;
    std::atomic<float> activityDb { 0.0f };
};

} // namespace flux
