#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace flux
{

inline float linearToDbSafe(float lin, float floorDb = -96.0f) noexcept
{
    if (lin <= 1.0e-5f)
        return floorDb;
    return juce::jmax(floorDb, 20.0f * std::log10(lin));
}

inline float dbToLinearSafe(float db) noexcept
{
    if (db <= -96.0f)
        return 0.0f;
    return std::pow(10.0f, db * 0.05f);
}

inline float timeMsToCoeff(float timeMs, double sampleRate) noexcept
{
    const double clampedMs = juce::jmax(0.05, static_cast<double>(timeMs));
    return static_cast<float>(std::exp(-1.0 / (clampedMs * 0.001 * sampleRate)));
}

// Single-producer (audio thread), single-consumer (UI thread) lock-free history buffer
// for the scrolling compressor waveform + gain reduction display.
struct DynamicsHistoryFrame
{
    float inputDb = -96.0f;   // Focus band pre-compression peak dB
    float outputDb = -96.0f;  // Focus band post-compression peak dB
    float grDb = 0.0f;        // Gain reduction in dB (0 or negative, e.g. -6.5 dB)
};

template <size_t Capacity = 256>
class DynamicsHistoryBuffer
{
public:
    void reset() noexcept
    {
        for (auto& f : frames)
            f = DynamicsHistoryFrame{};
        writeIndex.store(0, std::memory_order_release);
    }

    void push(const DynamicsHistoryFrame& frame) noexcept
    {
        const size_t idx = writeIndex.load(std::memory_order_relaxed);
        frames[idx % Capacity] = frame;
        writeIndex.store(idx + 1, std::memory_order_release);
    }

    // Copies the most recent `Capacity` frames in chronological order (oldest -> newest)
    void copyOrdered(std::array<DynamicsHistoryFrame, Capacity>& dest) const noexcept
    {
        const size_t head = writeIndex.load(std::memory_order_acquire);
        for (size_t i = 0; i < Capacity; ++i)
        {
            const size_t srcIdx = (head + i) % Capacity;
            dest[i] = frames[srcIdx];
        }
    }

private:
    std::array<DynamicsHistoryFrame, Capacity> frames {};
    std::atomic<size_t> writeIndex { 0 };
};

// Lock-free FIFO for streaming mono-summed pre/post audio samples into the UI FFT analyzer.
template <size_t FftSize = 2048>
class SpectrumAudioFifo
{
public:
    static constexpr size_t bufferSize = FftSize * 4;

    void reset() noexcept
    {
        preBuffer.fill(0.0f);
        postBuffer.fill(0.0f);
        writePos.store(0, std::memory_order_release);
    }

    void pushSample(float preSample, float postSample) noexcept
    {
        const size_t pos = writePos.load(std::memory_order_relaxed);
        const size_t idx = pos & (bufferSize - 1);
        preBuffer[idx] = preSample;
        postBuffer[idx] = postSample;
        writePos.store(pos + 1, std::memory_order_release);
    }

    void copyLatestWindow(std::array<float, FftSize>& preOut,
                          std::array<float, FftSize>& postOut) const noexcept
    {
        const size_t head = writePos.load(std::memory_order_acquire);
        const size_t start = head - FftSize;
        for (size_t i = 0; i < FftSize; ++i)
        {
            const size_t idx = (start + i) & (bufferSize - 1);
            preOut[i] = preBuffer[idx];
            postOut[i] = postBuffer[idx];
        }
    }

private:
    static_assert((bufferSize & (bufferSize - 1)) == 0, "bufferSize must be a power of 2");
    std::array<float, bufferSize> preBuffer {};
    std::array<float, bufferSize> postBuffer {};
    std::atomic<size_t> writePos { 0 };
};

struct StereoMeterState
{
    std::atomic<float> peakL { -96.0f };
    std::atomic<float> peakR { -96.0f };
    std::atomic<float> rmsL  { -96.0f };
    std::atomic<float> rmsR  { -96.0f };

    void updateFromBlock(const juce::AudioBuffer<float>& buffer) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        const int numCh = buffer.getNumChannels();
        if (numSamples <= 0 || numCh <= 0)
            return;

        auto measureChannel = [&](int ch) -> std::pair<float, float>
        {
            const float* data = buffer.getReadPointer(juce::jmin(ch, numCh - 1));
            float peak = 0.0f;
            float sumSq = 0.0f;
            for (int i = 0; i < numSamples; ++i)
            {
                const float s = data[i];
                const float a = std::abs(s);
                if (a > peak) peak = a;
                sumSq += s * s;
            }
            const float rms = std::sqrt(sumSq / static_cast<float>(numSamples));
            return { linearToDbSafe(peak), linearToDbSafe(rms) };
        };

        const auto [pL, rL] = measureChannel(0);
        const auto [pR, rR] = measureChannel(numCh > 1 ? 1 : 0);

        peakL.store(pL, std::memory_order_relaxed);
        peakR.store(pR, std::memory_order_relaxed);
        rmsL.store(rL, std::memory_order_relaxed);
        rmsR.store(rR, std::memory_order_relaxed);
    }
};

} // namespace flux
