#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "DSP/DspUtils.h"
#include "DSP/NoiseGateModule.h"
#include "DSP/FocusCompModule.h"
#include "DSP/TotalLevelerModule.h"
#include "DSP/EchoDelayModule.h"
#include <array>
#include <atomic>

class FluxRackAudioProcessor : public juce::AudioProcessor
{
public:
    FluxRackAudioProcessor();
    ~FluxRackAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }

    // Modular Signal Chain Order
    std::array<int, 4> getChainOrder() const noexcept;
    void setChainOrder(const std::array<int, 4>& order) noexcept;
    void moveModuleInChain(flux::ModuleId mod, int delta) noexcept;

    // Presets
    void applyFactoryPreset(int presetIndex);
    int getCurrentPresetIndex() const noexcept { return currentPresetIndex.load(std::memory_order_relaxed); }

    // Live metering & visualization accessors (thread-safe)
    const flux::StereoMeterState& getInputMeter() const noexcept  { return inputMeter; }
    const flux::StereoMeterState& getOutputMeter() const noexcept { return outputMeter; }
    const flux::NoiseGateModule& getGateModule() const noexcept   { return gateModule; }
    const flux::FocusCompModule& getCompModule() const noexcept   { return compModule; }
    const flux::TotalLevelerModule& getTotalModule() const noexcept { return totalModule; }
    const flux::EchoDelayModule& getEchoModule() const noexcept   { return echoModule; }
    double getCurrentSampleRate() const noexcept { return currentSampleRate.load(std::memory_order_relaxed); }
    double getLastHostBpm() const noexcept       { return lastHostBpm.load(std::memory_order_relaxed); }

private:
    juce::AudioProcessorValueTreeState apvts;

    // Cached raw atomic parameter pointers (zero-lookup on audio thread)
    std::atomic<float>* pInputGain    = nullptr;
    std::atomic<float>* pOutputGain   = nullptr;

    std::atomic<float>* pGateBypass   = nullptr;
    std::atomic<float>* pGateThresh   = nullptr;
    std::atomic<float>* pGateHyst     = nullptr;
    std::atomic<float>* pGateAttack   = nullptr;
    std::atomic<float>* pGateHold     = nullptr;
    std::atomic<float>* pGateRelease  = nullptr;
    std::atomic<float>* pGateRange    = nullptr;

    std::atomic<float>* pCompBypass   = nullptr;
    std::atomic<float>* pCompThresh   = nullptr;
    std::atomic<float>* pCompRatio    = nullptr;
    std::atomic<float>* pCompKnee     = nullptr;
    std::atomic<float>* pCompAttack   = nullptr;
    std::atomic<float>* pCompRelease  = nullptr;
    std::atomic<float>* pCompMakeup   = nullptr;
    std::atomic<float>* pCompMix      = nullptr;
    std::atomic<float>* pCompLowFreq  = nullptr;
    std::atomic<float>* pCompHighFreq = nullptr;
    std::atomic<float>* pCompBandSolo = nullptr;

    std::atomic<float>* pTotalBypass  = nullptr;
    std::atomic<float>* pTotalSteady  = nullptr;
    std::atomic<float>* pTotalDrive   = nullptr;
    std::atomic<float>* pTotalCeiling = nullptr;
    std::atomic<float>* pTotalRelease = nullptr;

    std::atomic<float>* pEchoBypass   = nullptr;
    std::atomic<float>* pEchoSync     = nullptr;
    std::atomic<float>* pEchoTimeMs   = nullptr;
    std::atomic<float>* pEchoSyncDiv  = nullptr;
    std::atomic<float>* pEchoFeedback = nullptr;
    std::atomic<float>* pEchoMix      = nullptr;
    std::atomic<float>* pEchoPingPong = nullptr;
    std::atomic<float>* pEchoLowCut   = nullptr;
    std::atomic<float>* pEchoHighCut  = nullptr;
    std::atomic<float>* pEchoDuck     = nullptr;

    flux::NoiseGateModule    gateModule;
    flux::FocusCompModule    compModule;
    flux::TotalLevelerModule totalModule;
    flux::EchoDelayModule    echoModule;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> smoothedInGain;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> smoothedOutGain;

    std::array<std::atomic<int>, 4> chainOrder { 0, 1, 2, 3 };
    std::atomic<int> currentPresetIndex { 0 };
    std::atomic<double> currentSampleRate { 44100.0 };
    std::atomic<double> lastHostBpm { 120.0 };

    flux::StereoMeterState inputMeter;
    flux::StereoMeterState outputMeter;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FluxRackAudioProcessor)
};
