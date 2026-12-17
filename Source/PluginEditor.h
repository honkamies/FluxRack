#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UI/FluxLookAndFeel.h"
#include "UI/RotaryKnob.h"
#include "UI/MeterComponents.h"
#include "UI/ModuleStages.h"
#include "UI/ModularRackChrome.h"
#include "UI/UpdateChecker.h"
#include <array>
#include <memory>

class FluxRackAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     private juce::Timer
{
public:
    explicit FluxRackAudioProcessorEditor(FluxRackAudioProcessor&);
    ~FluxRackAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void syncStageVisibility();
    void applyThemeSelection(flux::ThemeId id);
    void refreshUpdatePill();

    FluxRackAudioProcessor& processor;
    flux::FluxLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltipWindow { this, 500 };
    flux::UpdateChecker updateChecker { JucePlugin_VersionString };

    // Top Header Bar
    juce::ComboBox presetBox;
    juce::ComboBox themeBox;
    juce::TextButton updatePillBtn { "v" JucePlugin_VersionString };
    juce::TextButton splitStageBtn { "SPLIT STAGE" };
    flux::RotaryKnob inputTrimKnob;
    flux::RotaryKnob outputTrimKnob;

    // Expandable Modular Signal Rail
    flux::ExpandableSignalRail signalRail;

    // Edge Stereo Meters
    flux::StereoVerticalMeter inputMeter  { "IN" };
    flux::StereoVerticalMeter outputMeter { "OUT" };

    // All 8 Morphing Hero Module Stages
    std::array<std::unique_ptr<flux::StagePanelBase>, flux::kNumModules> stages;
    flux::ModuleId primaryStageId   = flux::ModuleId::FocusComp;
    flux::ModuleId secondaryStageId = flux::ModuleId::Eq;
    bool splitStageEnabled = false;

    // Bottom Quick Mix Strip
    flux::QuickMixStrip quickMixStrip;

    int lastUpdateStatus = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FluxRackAudioProcessorEditor)
};
