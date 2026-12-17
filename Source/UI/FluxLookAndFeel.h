#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Parameters.h"

namespace flux
{

enum class ThemeId : int
{
    ObsidianNeon = 0,
    ArcticWhite  = 1,
    BloodMetal   = 2
};

inline const juce::StringArray& getThemeNames()
{
    static const juce::StringArray names {
        "Dark: Obsidian Neon", "Light: Arctic White", "Dark: Blood Metal"
    };
    return names;
}

struct ThemeColors
{
    ThemeId id = ThemeId::ObsidianNeon;
    bool isLight = false;

    juce::Colour bgDeep       { 0xFF0A0D13 };
    juce::Colour bgPanel      { 0xFF121722 };
    juce::Colour bgPanelLight { 0xFF192030 };
    juce::Colour bgCanvas     { 0xFF0B0F18 };
    juce::Colour borderSubtle { 0xFF232C3F };
    juce::Colour borderBright { 0xFF35435E };

    juce::Colour knobTop      { 0xFF273146 };
    juce::Colour knobBottom   { 0xFF111622 };

    juce::Colour textPrimary  { 0xFFEAF0FA };
    juce::Colour textMuted    { 0xFF8B99B4 };
    juce::Colour textDim      { 0xFF56637D };

    juce::Colour accentGate   { 0xFF1EE3A8 };
    juce::Colour accentEq     { 0xFF3B9EFF };
    juce::Colour accentComp   { 0xFF29C7FF };
    juce::Colour accentGr     { 0xFFFF8A3D };
    juce::Colour accentAmp    { 0xFFFF6A2B };
    juce::Colour accentDeEss  { 0xFFF472B6 };
    juce::Colour accentTotal  { 0xFFFF5E73 };
    juce::Colour accentGold   { 0xFFFFC24D };
    juce::Colour accentEcho   { 0xFFA87BFF };
    juce::Colour accentReverb { 0xFF2DD4BF };
};

inline ThemeColors& currentTheme() noexcept
{
    static ThemeColors t;
    return t;
}

inline void applyThemeColors(ThemeId id) noexcept
{
    auto& t = currentTheme();
    t.id = id;

    if (id == ThemeId::ArcticWhite)
    {
        t.isLight      = true;
        t.bgDeep       = juce::Colour(0xFFE7ECF3);
        t.bgPanel      = juce::Colour(0xFFFFFFFF);
        t.bgPanelLight = juce::Colour(0xFFF1F5FA);
        t.bgCanvas     = juce::Colour(0xFFE2E8F2);
        t.borderSubtle = juce::Colour(0xFFCBD5E1);
        t.borderBright = juce::Colour(0xFF94A3B8);

        t.knobTop      = juce::Colour(0xFFFFFFFF);
        t.knobBottom   = juce::Colour(0xFFCBD5E1);

        t.textPrimary  = juce::Colour(0xFF0F172A);
        t.textMuted    = juce::Colour(0xFF475569);
        t.textDim      = juce::Colour(0xFF64748B);

        // Deep, crisp high-contrast studio accents for White theme
        t.accentGate   = juce::Colour(0xFF059669);
        t.accentEq     = juce::Colour(0xFF2563EB);
        t.accentComp   = juce::Colour(0xFF0284C7);
        t.accentGr     = juce::Colour(0xFFEA580C);
        t.accentAmp    = juce::Colour(0xFFD9480F);
        t.accentDeEss  = juce::Colour(0xFFDB2777);
        t.accentTotal  = juce::Colour(0xFFDC2626);
        t.accentGold   = juce::Colour(0xFFD97706);
        t.accentEcho   = juce::Colour(0xFF7C3AED);
        t.accentReverb = juce::Colour(0xFF0D9488);
    }
    else if (id == ThemeId::BloodMetal)
    {
        t.isLight      = false;
        t.bgDeep       = juce::Colour(0xFF050507);
        t.bgPanel      = juce::Colour(0xFF0E0A0C);
        t.bgPanelLight = juce::Colour(0xFF181014);
        t.bgCanvas     = juce::Colour(0xFF070506);
        t.borderSubtle = juce::Colour(0xFF331118);
        t.borderBright = juce::Colour(0xFF6B1826);

        t.knobTop      = juce::Colour(0xFF24161A);
        t.knobBottom   = juce::Colour(0xFF090607);

        t.textPrimary  = juce::Colour(0xFFF9ECEE);
        t.textMuted    = juce::Colour(0xFFB38B92);
        t.textDim      = juce::Colour(0xFF734F56);

        // Pitch-Black & Blood-Red studio highlight palette
        t.accentGate   = juce::Colour(0xFFDC263F);
        t.accentEq     = juce::Colour(0xFFFF2A4B);
        t.accentComp   = juce::Colour(0xFFE61938);
        t.accentGr     = juce::Colour(0xFFFF4D3D);
        t.accentAmp    = juce::Colour(0xFFFF1E3C);
        t.accentDeEss  = juce::Colour(0xFFFB3C66);
        t.accentTotal  = juce::Colour(0xFFFF1434);
        t.accentGold   = juce::Colour(0xFFFF6B57);
        t.accentEcho   = juce::Colour(0xFFC81E45);
        t.accentReverb = juce::Colour(0xFFE12D4B);
    }
    else // ObsidianNeon (Default)
    {
        t.isLight      = false;
        t.bgDeep       = juce::Colour(0xFF0A0D13);
        t.bgPanel      = juce::Colour(0xFF121722);
        t.bgPanelLight = juce::Colour(0xFF192030);
        t.bgCanvas     = juce::Colour(0xFF0B0F18);
        t.borderSubtle = juce::Colour(0xFF232C3F);
        t.borderBright = juce::Colour(0xFF35435E);

        t.knobTop      = juce::Colour(0xFF273146);
        t.knobBottom   = juce::Colour(0xFF111622);

        t.textPrimary  = juce::Colour(0xFFEAF0FA);
        t.textMuted    = juce::Colour(0xFF8B99B4);
        t.textDim      = juce::Colour(0xFF56637D);

        t.accentGate   = juce::Colour(0xFF1EE3A8);
        t.accentEq     = juce::Colour(0xFF3B9EFF);
        t.accentComp   = juce::Colour(0xFF29C7FF);
        t.accentGr     = juce::Colour(0xFFFF8A3D);
        t.accentAmp    = juce::Colour(0xFFFF6A2B);
        t.accentDeEss  = juce::Colour(0xFFF472B6);
        t.accentTotal  = juce::Colour(0xFFFF5E73);
        t.accentGold   = juce::Colour(0xFFFFC24D);
        t.accentEcho   = juce::Colour(0xFFA87BFF);
        t.accentReverb = juce::Colour(0xFF2DD4BF);
    }
}

// Dynamic Palette accessors (always read currentTheme() live!)
namespace Palette
{
    inline juce::Colour bgDeep()       noexcept { return currentTheme().bgDeep; }
    inline juce::Colour bgPanel()      noexcept { return currentTheme().bgPanel; }
    inline juce::Colour bgPanelLight() noexcept { return currentTheme().bgPanelLight; }
    inline juce::Colour bgCanvas()     noexcept { return currentTheme().bgCanvas; }
    inline juce::Colour borderSubtle() noexcept { return currentTheme().borderSubtle; }
    inline juce::Colour borderBright() noexcept { return currentTheme().borderBright; }
    inline juce::Colour textPrimary()  noexcept { return currentTheme().textPrimary; }
    inline juce::Colour textMuted()    noexcept { return currentTheme().textMuted; }
    inline juce::Colour textDim()      noexcept { return currentTheme().textDim; }

    inline juce::Colour accentGate()   noexcept { return currentTheme().accentGate; }
    inline juce::Colour accentEq()     noexcept { return currentTheme().accentEq; }
    inline juce::Colour accentComp()   noexcept { return currentTheme().accentComp; }
    inline juce::Colour accentGr()     noexcept { return currentTheme().accentGr; }
    inline juce::Colour accentAmp()    noexcept { return currentTheme().accentAmp; }
    inline juce::Colour accentDeEss()  noexcept { return currentTheme().accentDeEss; }
    inline juce::Colour accentTotal()  noexcept { return currentTheme().accentTotal; }
    inline juce::Colour accentGold()   noexcept { return currentTheme().accentGold; }
    inline juce::Colour accentEcho()   noexcept { return currentTheme().accentEcho; }
    inline juce::Colour accentReverb() noexcept { return currentTheme().accentReverb; }
}

inline juce::Colour getModuleAccent(ModuleId id) noexcept
{
    const auto& t = currentTheme();
    switch (id)
    {
        case ModuleId::Gate:        return t.accentGate;
        case ModuleId::Eq:          return t.accentEq;
        case ModuleId::FocusComp:   return t.accentComp;
        case ModuleId::GuitarAmp:   return t.accentAmp;
        case ModuleId::DeEsser:     return t.accentDeEss;
        case ModuleId::TotalSteady: return t.accentTotal;
        case ModuleId::EchoDelay:   return t.accentEcho;
        case ModuleId::Reverb:      return t.accentReverb;
        default:                    return t.accentComp;
    }
}

class FluxLookAndFeel : public juce::LookAndFeel_V4
{
public:
    FluxLookAndFeel()
    {
        refreshThemeColours();
    }

    void refreshThemeColours()
    {
        const auto& t = currentTheme();
        setColour(juce::ResizableWindow::backgroundColourId, t.bgDeep);
        setColour(juce::ComboBox::backgroundColourId, t.bgPanelLight);
        setColour(juce::ComboBox::outlineColourId, t.borderBright);
        setColour(juce::ComboBox::textColourId, t.textPrimary);
        setColour(juce::ComboBox::arrowColourId, t.textMuted);
        setColour(juce::PopupMenu::backgroundColourId, t.bgPanel);
        setColour(juce::PopupMenu::textColourId, t.textPrimary);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, t.accentComp.withAlpha(0.24f));
        setColour(juce::PopupMenu::highlightedTextColourId, t.textPrimary);
        setColour(juce::TextButton::buttonColourId, t.bgPanelLight);
        setColour(juce::TextButton::buttonOnColourId, t.accentComp.withAlpha(0.26f));
        setColour(juce::TextButton::textColourOffId, t.textMuted);
        setColour(juce::TextButton::textColourOnId, t.textPrimary);
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider& slider) override
    {
        const auto& t = currentTheme();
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
        g.setColour(t.borderSubtle.withAlpha(0.95f * alpha));
        g.strokePath(trackArc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
        if (sliderPosProportional > 0.002f)
        {
            juce::Path valueArc;
            valueArc.addCentredArc(cx, cy, arcRadius, arcRadius, 0.0f, rotaryStartAngle, angle, true);
            g.setColour(accent.withAlpha((t.isLight ? 0.18f : 0.24f) * alpha));
            g.strokePath(valueArc, juce::PathStrokeType(6.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour(accent.withAlpha(alpha));
            g.strokePath(valueArc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        const float knobR = radius * 0.72f;
        juce::ColourGradient bodyGrad(t.knobTop, cx, cy - knobR,
                                      t.knobBottom, cx, cy + knobR, false);
        g.setGradientFill(bodyGrad);
        g.fillEllipse(cx - knobR, cy - knobR, knobR * 2.0f, knobR * 2.0f);

        g.setColour((slider.isMouseOverOrDragging() ? accent.withAlpha(0.85f) : t.borderBright).withAlpha(alpha));
        g.drawEllipse(cx - knobR, cy - knobR, knobR * 2.0f, knobR * 2.0f, 1.2f);

        juce::Path pointer;
        const float pLen = knobR * 0.56f;
        const float pThick = 2.4f;
        pointer.addRoundedRectangle(-pThick * 0.5f, -knobR + 3.0f, pThick, pLen, 1.2f);
        pointer.applyTransform(juce::AffineTransform::rotation(angle).translated(cx, cy));
        g.setColour((enabled ? (t.isLight ? accent.darker(0.15f) : accent.brighter(0.25f)) : t.textDim).withAlpha(alpha));
        g.fillPath(pointer);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override
    {
        const auto& t = currentTheme();
        auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
        const float corner = juce::jmin(6.0f, bounds.getHeight() * 0.35f);
        auto base = shouldDrawButtonAsDown
            ? (t.isLight ? backgroundColour.darker(0.10f) : backgroundColour.brighter(0.15f))
            : (shouldDrawButtonAsHighlighted ? (t.isLight ? backgroundColour.darker(0.05f) : backgroundColour.brighter(0.08f)) : backgroundColour);
        g.setColour(base);
        g.fillRoundedRectangle(bounds, corner);

        const auto borderCol = button.getToggleState()
            ? button.findColour(juce::TextButton::textColourOnId).withAlpha(0.75f)
            : t.borderBright;
        g.setColour(borderCol);
        g.drawRoundedRectangle(bounds, corner, 1.0f);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool,
                      int, int, int, int, juce::ComboBox& box) override
    {
        const auto& t = currentTheme();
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
        g.setColour(t.textMuted);
        g.strokePath(arrow, juce::PathStrokeType(1.5f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
    }
};

} // namespace flux
