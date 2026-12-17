#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "FluxLookAndFeel.h"
#include <functional>

namespace flux
{

class RotaryKnob : public juce::Component
{
public:
    RotaryKnob(juce::AudioProcessorValueTreeState& apvts,
               const juce::String& paramId,
               const juce::String& labelText,
               std::function<juce::Colour()> accentGetter)
        : getAccent(std::move(accentGetter))
    {
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        slider.setMouseDragSensitivity(140);
        slider.onValueChange = [this]() { updateReadout(); };
        addAndMakeVisible(slider);

        nameLabel.setText(labelText, juce::dontSendNotification);
        nameLabel.setJustificationType(juce::Justification::centred);
        nameLabel.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        addAndMakeVisible(nameLabel);

        valueLabel.setJustificationType(juce::Justification::centred);
        valueLabel.setFont(juce::FontOptions(10.5f));
        addAndMakeVisible(valueLabel);

        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, paramId, slider);

        if (auto* p = apvts.getParameter(paramId))
        {
            paramPtr = p;
            slider.setDoubleClickReturnValue(true, p->convertFrom0to1(p->getDefaultValue()));
        }
        refreshTheme();
        updateReadout();
    }

    void refreshTheme()
    {
        slider.setColour(juce::Slider::rotarySliderFillColourId, getAccent ? getAccent() : Palette::accentComp());
        nameLabel.setColour(juce::Label::textColourId, Palette::textMuted());
        valueLabel.setColour(juce::Label::textColourId, Palette::textPrimary());
        repaint();
    }

    void setDimmed(bool shouldDim)
    {
        slider.setEnabled(!shouldDim);
        nameLabel.setAlpha(shouldDim ? 0.4f : 1.0f);
        valueLabel.setAlpha(shouldDim ? 0.4f : 1.0f);
        repaint();
    }

    void resized() override
    {
        auto area = getLocalBounds();
        const int lblH = area.getHeight() < 58 ? 11 : 14;
        nameLabel.setFont(juce::FontOptions(area.getHeight() < 58 ? 9.0f : 10.5f, juce::Font::bold));
        valueLabel.setFont(juce::FontOptions(area.getHeight() < 58 ? 9.0f : 10.5f));
        nameLabel.setBounds(area.removeFromTop(lblH));
        valueLabel.setBounds(area.removeFromBottom(lblH));
        slider.setBounds(area);
    }

private:
    void updateReadout()
    {
        if (paramPtr != nullptr)
        {
            const float norm = paramPtr->convertTo0to1(static_cast<float>(slider.getValue()));
            valueLabel.setText(paramPtr->getText(norm, 16), juce::dontSendNotification);
        }
        else
        {
            valueLabel.setText(juce::String(slider.getValue(), 1), juce::dontSendNotification);
        }
    }

    std::function<juce::Colour()> getAccent;
    juce::Slider slider;
    juce::Label nameLabel;
    juce::Label valueLabel;
    juce::RangedAudioParameter* paramPtr = nullptr;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

} // namespace flux
