#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "DSP/DspUtils.h"
#include "DSP/NoiseGateModule.h"
#include "DSP/ParametricEqModule.h"
#include "DSP/FocusCompModule.h"
#include "DSP/GuitarAmpModule.h"
#include "DSP/DeEsserModule.h"
#include "DSP/TotalLevelerModule.h"
#include "DSP/EchoDelayModule.h"
#include "DSP/SpaceReverbModule.h"
#include <array>
#include <atomic>
#include <vector>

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

    // Dynamic Expandable Modular Rack (1..8 active modules in any order!)
    std::vector<flux::ModuleId> getActiveRack() const;
    void setActiveRack(const std::vector<flux::ModuleId>& modules);
    bool isModuleInRack(flux::ModuleId id) const;
    void addModuleToRack(flux::ModuleId id);
    void removeModuleFromRack(flux::ModuleId id);
    void moveModuleInRack(flux::ModuleId id, int delta);
    uint32_t getRackRevision() const noexcept { return rackRevision.load(std::memory_order_relaxed); }

    // Selected module(s) & UI Theme
    flux::ModuleId getSelectedModule() const noexcept { return static_cast<flux::ModuleId>(selectedModule.load(std::memory_order_relaxed)); }
    void setSelectedModule(flux::ModuleId id) noexcept { selectedModule.store(static_cast<int>(id), std::memory_order_relaxed); }
    int getSelectedThemeIndex() const noexcept { return selectedThemeIndex.load(std::memory_order_relaxed); }
    void setSelectedThemeIndex(int idx) noexcept { selectedThemeIndex.store(juce::jlimit(0, 2, idx), std::memory_order_relaxed); }

    // A / B Instant Compare
    int getActiveABSlot() const noexcept { return activeABSlot.load(std::memory_order_relaxed); }
    void switchABSlot(int targetSlot);
    void copyAtoB();

    // Neural Amp Modeler (.nam) & Custom Guitar Cabinet IR (.wav / .aiff) Loaders
    bool loadCustomNamModel(const juce::File& namFile);
    void clearCustomNamModel();
    bool loadCustomAmpIr(const juce::File& irFile);

    // Presets
    void applyFactoryPreset(int presetIndex);
    int getCurrentPresetIndex() const noexcept { return currentPresetIndex.load(std::memory_order_relaxed); }

    // Live metering & visualization accessors (thread-safe)
    const flux::StereoMeterState&   getInputMeter() const noexcept  { return inputMeter; }
    const flux::StereoMeterState&   getOutputMeter() const noexcept { return outputMeter; }
    const flux::NoiseGateModule&    getGateModule() const noexcept  { return gateModule; }
    const flux::ParametricEqModule& getEqModule() const noexcept    { return eqModule; }
    const flux::FocusCompModule&    getCompModule() const noexcept  { return compModule; }
    const flux::GuitarAmpModule&    getAmpModule() const noexcept   { return ampModule; }
    const flux::DeEsserModule&      getDeEssModule() const noexcept { return deEssModule; }
    const flux::TotalLevelerModule& getTotalModule() const noexcept { return totalModule; }
    const flux::EchoDelayModule&    getEchoModule() const noexcept  { return echoModule; }
    const flux::SpaceReverbModule&  getRevModule() const noexcept   { return revModule; }
    double getCurrentSampleRate() const noexcept { return currentSampleRate.load(std::memory_order_relaxed); }
    double getLastHostBpm() const noexcept       { return lastHostBpm.load(std::memory_order_relaxed); }

private:
    juce::ValueTree captureFullStateTree();
    void applyFullStateTree(const juce::ValueTree& tree);

    juce::AudioProcessorValueTreeState apvts;

    // Cached raw atomic parameter pointers
    std::atomic<float>* pInputGain = nullptr;
    std::atomic<float>* pOutputGain = nullptr;

    std::atomic<float>* pGateBypass = nullptr, *pGateThresh = nullptr, *pGateHyst = nullptr,
                      *pGateAttack = nullptr, *pGateHold = nullptr, *pGateRelease = nullptr, *pGateRange = nullptr;

    std::atomic<float>* pEqBypass = nullptr, *pEqHpf = nullptr, *pEqLowF = nullptr, *pEqLowG = nullptr,
                      *pEqM1F = nullptr, *pEqM1G = nullptr, *pEqM1Q = nullptr,
                      *pEqM2F = nullptr, *pEqM2G = nullptr, *pEqM2Q = nullptr,
                      *pEqHiF = nullptr, *pEqHiG = nullptr;

    std::atomic<float>* pCompBypass = nullptr, *pCompThresh = nullptr, *pCompRatio = nullptr, *pCompKnee = nullptr,
                      *pCompAttack = nullptr, *pCompRelease = nullptr, *pCompMakeup = nullptr, *pCompMix = nullptr,
                      *pCompLowF = nullptr, *pCompHighF = nullptr, *pCompSolo = nullptr;

    std::atomic<float>* pAmpBypass = nullptr, *pAmpModel = nullptr, *pAmpTight = nullptr, *pAmpGain = nullptr,
                      *pAmpBass = nullptr, *pAmpMid = nullptr, *pAmpTreble = nullptr, *pAmpPres = nullptr,
                      *pAmpSag = nullptr, *pAmpCab = nullptr, *pAmpMaster = nullptr, *pAmpMix = nullptr;

    std::atomic<float>* pDeBypass = nullptr, *pDeFreq = nullptr, *pDeThresh = nullptr, *pDeRange = nullptr, *pDeListen = nullptr;

    std::atomic<float>* pTotalBypass = nullptr, *pTotalSteady = nullptr, *pTotalDrive = nullptr,
                      *pTotalCeiling = nullptr, *pTotalRelease = nullptr;

    std::atomic<float>* pEchoBypass = nullptr, *pEchoSync = nullptr, *pEchoTimeMs = nullptr, *pEchoSyncDiv = nullptr,
                      *pEchoFb = nullptr, *pEchoMix = nullptr, *pEchoPP = nullptr,
                      *pEchoLoCut = nullptr, *pEchoHiCut = nullptr, *pEchoDuck = nullptr;

    std::atomic<float>* pRevBypass = nullptr, *pRevMode = nullptr, *pRevDecay = nullptr, *pRevPre = nullptr,
                      *pRevDamp = nullptr, *pRevLoCut = nullptr, *pRevWidth = nullptr, *pRevDuck = nullptr, *pRevMix = nullptr;

    // 8 Real-Time DSP Modules
    flux::NoiseGateModule    gateModule;
    flux::ParametricEqModule eqModule;
    flux::FocusCompModule    compModule;
    flux::GuitarAmpModule    ampModule;
    flux::DeEsserModule      deEssModule;
    flux::TotalLevelerModule totalModule;
    flux::EchoDelayModule    echoModule;
    flux::SpaceReverbModule  revModule;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> smoothedInGain;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> smoothedOutGain;

    // Lock-free active rack list (atomic count + atomic module IDs)
    std::array<std::atomic<int>, flux::kNumModules> rackSlots {};
    std::atomic<int> rackCount { 0 };
    std::atomic<uint32_t> rackRevision { 1 };
    std::atomic<int> selectedModule { static_cast<int>(flux::ModuleId::FocusComp) };
    std::atomic<int> selectedThemeIndex { 0 };

    // A / B Snapshots
    std::atomic<int> activeABSlot { 0 };
    juce::ValueTree abSnapshots[2];
    bool abInitialized[2] { false, false };

    std::atomic<int> currentPresetIndex { 0 };
    std::atomic<double> currentSampleRate { 48000.0 };
    std::atomic<double> lastHostBpm { 120.0 };

    flux::StereoMeterState inputMeter;
    flux::StereoMeterState outputMeter;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FluxRackAudioProcessor)
};
