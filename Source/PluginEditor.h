#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UI/FluxLookAndFeel.h"
#include "UI/RotaryKnob.h"
#include "UI/MeterComponents.h"
#include "UI/CompressorVisualWindow.h"
#include "UI/ModulePanels.h"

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

    FluxRackAudioProcessor& processor;
    flux::FluxLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltipWindow { this, 500 };

    // Top bar
    flux::SignalChainBar signalChainBar;
    juce::ComboBox presetBox;
    flux::RotaryKnob inputTrimKnob;
    flux::RotaryKnob outputTrimKnob;

    // Edge meters
    flux::StereoVerticalMeter inputMeter  { "IN" };
    flux::StereoVerticalMeter outputMeter { "OUT" };

    // Centerpiece interactive compressor visual window
    flux::CompressorVisualWindow compVisualWindow;

    // 4 Modular rack cards
    flux::NoiseGatePanel   gatePanel;
    flux::FocusCompPanel   compPanel;
    flux::TotalSteadyPanel totalPanel;
    flux::EchoDelayPanel   echoPanel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FluxRackAudioProcessorEditor)
};
