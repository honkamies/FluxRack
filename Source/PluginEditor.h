#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UI/FluxLookAndFeel.h"
#include "UI/RotaryKnob.h"
#include "UI/MeterComponents.h"
#include "UI/ModuleStages.h"
#include "UI/ModularRackChrome.h"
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

    FluxRackAudioProcessor& processor;
    flux::FluxLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltipWindow { this, 500 };

    // Top Header Bar
    juce::ComboBox presetBox;
    juce::TextButton splitStageBtn { "SPLIT STAGE" };
    flux::RotaryKnob inputTrimKnob;
    flux::RotaryKnob outputTrimKnob;

    // Expandable Modular Signal Rail
    flux::ExpandableSignalRail signalRail;

    // Edge Stereo Meters
    flux::StereoVerticalMeter inputMeter  { "IN" };
    flux::StereoVerticalMeter outputMeter { "OUT" };

    // All 8 Morphing Hero Module Stages (1 shown full-width, or 2 side-by-side in Split Stage mode!)
    std::array<std::unique_ptr<flux::StagePanelBase>, flux::kNumModules> stages;
    flux::ModuleId primaryStageId   = flux::ModuleId::FocusComp;
    flux::ModuleId secondaryStageId = flux::ModuleId::Eq;
    bool splitStageEnabled = false;

    // Bottom Quick Mix Strip
    flux::QuickMixStrip quickMixStrip;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FluxRackAudioProcessorEditor)
};
