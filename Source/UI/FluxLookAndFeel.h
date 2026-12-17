#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Parameters.h"

namespace flux
{

namespace Palette
{
    inline const juce::Colour bgDeep       { 0xFF0A0D13 };
    inline const juce::Colour bgPanel      { 0xFF121722 };
    inline const juce::Colour bgPanelLight { 0xFF192030 };
    inline const juce::Colour bgCanvas     { 0xFF0B0F18 };
    inline const juce::Colour borderSubtle { 0xFF232C3F };
    inline const juce::Colour borderBright { 0xFF35435E };

    inline const juce::Colour textPrimary  { 0xFFEAF0FA };
    inline const juce::Colour textMuted    { 0xFF8B99B4 };
    inline const juce::Colour textDim      { 0xFF56637D };

    inline const juce::Colour accentGate   { 0xFF1EE3A8 }; // Emerald Teal
    inline const juce::Colour accentEq     { 0xFF3B9EFF }; // Electric Blue
    inline const juce::Colour accentComp   { 0xFF29C7FF }; // Electric Cyan
    inline const juce::Colour accentGr     { 0xFFFF8A3D }; // Glowing Amber-Orange
    inline const juce::Colour accentAmp    { 0xFFFF6A2B }; // Blazing Tube Orange
    inline const juce::Colour accentDeEss  { 0xFFF472B6 }; // Rose Pink
    inline const juce::Colour accentTotal  { 0xFFFF5E73 }; // Coral Rose
    inline const juce::Colour accentGold   { 0xFFFFC24D }; // Warm Gold
    inline const juce::Colour accentEcho   { 0xFFA87BFF }; // Neon Violet
    inline const juce::Colour accentReverb { 0xFF2DD4BF }; // Aqua Teal
}

inline juce::Colour getModuleAccent(ModuleId id) noexcept
{
    switch (id)
    {
        case ModuleId::Gate:        return Palette::accentGate;
        case ModuleId::Eq:          return Palette::accentEq;
        case ModuleId::FocusComp:   return Palette::accentComp;
        case ModuleId::GuitarAmp:   return Palette::accentAmp;
        case ModuleId::DeEsser:     return Palette::accentDeEss;
        case ModuleId::TotalSteady: return Palette::accentTotal;
        case ModuleId::EchoDelay:   return Palette::accentEcho;
        case ModuleId::Reverb:      return Palette::accentReverb;
        default:                    return Palette::accentComp;
    }
}

class FluxLookAndFeel : public juce::LookAndFeel_V4
{
public:
    FluxLookAndFeel()
    {
        setColour(juce::ResizableWindow::backgroundColourId, Palette::bgDeep);
        setColour(juce::ComboBox::backgroundColourId, Palette::bgPanelLight);
        setColour(juce::ComboBox::outlineColourId, Palette::borderBright);
        setColour(juce::ComboBox::textColourId, Palette::textPrimary);
        setColour(juce::ComboBox::arrowColourId, Palette::textMuted);
        setColour(juce::PopupMenu::backgroundColourId, Palette::bgPanel);
        setColour(juce::PopupMenu::textColourId, Palette::textPrimary);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, Palette::accentComp.withAlpha(0.24f));
        setColour(juce::PopupMenu::highlightedTextColourId, Palette::textPrimary);
        setColour(juce::TextButton::buttonColourId, Palette::bgPanelLight);
        setColour(juce::TextButton::buttonOnColourId, Palette::accentComp.withAlpha(0.28f));
        setColour(juce::TextButton::textColourOffId, Palette::textMuted);
        setColour(juce::TextButton::textColourOnId, Palette::textPrimary);
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                                   static_cast<float>(width), static_cast<float>(height)).reduced(3.5f);
        const float radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const float cx = bounds.getCentreX();
        const float cy = bounds.getCentreY();
        const float arcRadius = radius - 2.0f;

        const juce::Colour accent = slider.findColour(juce::Slider::rotarySliderFillColourId);
        const bool enabled = slider.isEnabled();
        const float alpha = enabled ? 1.0f : 0.35f;

        juce::Path trackArc;
        trackArc.addCentredArc(cx, cy, arcRadius, arcRadius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(Palette::borderSubtle.withAlpha(0.9f * alpha));
        g.strokePath(trackArc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
        if (sliderPosProportional > 0.002f)
        {
            juce::Path valueArc;
            valueArc.addCentredArc(cx, cy, arcRadius, arcRadius, 0.0f, rotaryStartAngle, angle, true);
            g.setColour(accent.withAlpha(0.24f * alpha));
            g.strokePath(valueArc, juce::PathStrokeType(6.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour(accent.withAlpha(alpha));
            g.strokePath(valueArc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        const float knobR = radius * 0.72f;
        juce::ColourGradient bodyGrad(juce::Colour(0xFF273146), cx, cy - knobR,
                                      juce::Colour(0xFF111622), cx, cy + knobR, false);
        g.setGradientFill(bodyGrad);
        g.fillEllipse(cx - knobR, cy - knobR, knobR * 2.0f, knobR * 2.0f);

        g.setColour((slider.isMouseOverOrDragging() ? accent.withAlpha(0.75f) : Palette::borderBright).withAlpha(alpha));
        g.drawEllipse(cx - knobR, cy - knobR, knobR * 2.0f, knobR * 2.0f, 1.2f);

        juce::Path pointer;
        const float pLen = knobR * 0.56f;
        const float pThick = 2.4f;
        pointer.addRoundedRectangle(-pThick * 0.5f, -knobR + 3.0f, pThick, pLen, 1.2f);
        pointer.applyTransform(juce::AffineTransform::rotation(angle).translated(cx, cy));
        g.setColour((enabled ? accent.brighter(0.25f) : Palette::textDim).withAlpha(alpha));
        g.fillPath(pointer);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
        const float corner = juce::jmin(6.0f, bounds.getHeight() * 0.35f);
        auto base = shouldDrawButtonAsDown ? backgroundColour.brighter(0.15f)
                                           : (shouldDrawButtonAsHighlighted ? backgroundColour.brighter(0.08f) : backgroundColour);
        g.setColour(base);
        g.fillRoundedRectangle(bounds, corner);

        const auto borderCol = button.getToggleState()
            ? button.findColour(juce::TextButton::textColourOnId).withAlpha(0.75f)
            : Palette::borderBright;
        g.setColour(borderCol);
        g.drawRoundedRectangle(bounds, corner, 1.0f);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool,
                      int, int, int, int, juce::ComboBox& box) override
    {
        auto bounds = juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(width) - 1.0f, static_cast<float>(height) - 1.0f);
        g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
        g.fillRoundedRectangle(bounds, 6.0f);
        g.setColour(box.findColour(juce::ComboBox::outlineColourId));
        g.drawRoundedRectangle(bounds, 6.0f, 1.0f);

        const float cx = static_cast<float>(width) - 13.0f;
        const float cy = static_cast<float>(height) * 0.5f;
        juce::Path arrow;
        arrow.startNewSubPath(cx - 4.0f, cy - 2.0f);
        arrow.lineTo(cx, cy + 2.5f);
        arrow.lineTo(cx + 4.0f, cy - 2.0f);
        g.setColour(Palette::textMuted);
        g.strokePath(arrow, juce::PathStrokeType(1.5f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
    }
};

} // namespace flux
