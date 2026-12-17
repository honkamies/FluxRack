#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Parameters.h"
#include "../PluginProcessor.h"
#include "FluxLookAndFeel.h"
#include "RotaryKnob.h"
#include <functional>
#include <vector>

namespace flux
{

// ============================================================================
// EXPANDABLE MODULAR SIGNAL RAIL (Top strip with live mini-meters + "+ ADD MODULE")
// ============================================================================
class ExpandableSignalRail : public juce::Component
{
public:
    explicit ExpandableSignalRail(FluxRackAudioProcessor& p) : processor(p)
    {
        addBtn.setButtonText("+ ADD");
        addBtn.setColour(juce::TextButton::buttonColourId, Palette::bgPanel);
        addBtn.setColour(juce::TextButton::textColourOffId, Palette::accentComp);
        addBtn.onClick = [this]() { showAddModuleMenu(); };
        addAndMakeVisible(addBtn);
    }

    std::function<void(ModuleId)> onModuleSelected;
    std::function<void()> onRackChanged;

    void refresh()
    {
        const auto curRev = processor.getRackRevision();
        if (curRev != cachedRev)
        {
            cachedRack = processor.getActiveRack();
            cachedRev = curRev;
            resized();
        }
        repaint();
    }

    void resized() override
    {
        cachedRack = processor.getActiveRack();
        auto b = getLocalBounds();
        const bool canAddMore = static_cast<int>(cachedRack.size()) < kNumModules;
        addBtn.setVisible(canAddMore);

        const int addW = canAddMore ? 76 : 0;
        const int arrowGap = 14;
        const int n = juce::jmax(1, static_cast<int>(cachedRack.size()));
        const int totalGaps = (n - 1) * arrowGap + (canAddMore ? 12 : 0);
        const int tileW = juce::jlimit(78, 165, (b.getWidth() - addW - totalGaps) / n);

        tileRects.clear();
        int x = b.getX();
        for (int i = 0; i < n; ++i)
        {
            tileRects.push_back(juce::Rectangle<int>(x, b.getY() + 2, tileW, b.getHeight() - 10));
            x += tileW + arrowGap;
        }
        if (canAddMore)
            addBtn.setBounds(x - 2, b.getY() + 6, addW, b.getHeight() - 18);
    }

    void paint(juce::Graphics& g) override
    {
        const auto selected = processor.getSelectedModule();

        for (size_t i = 0; i < cachedRack.size() && i < tileRects.size(); ++i)
        {
            const auto mod = cachedRack[i];
            const auto r = tileRects[i].toFloat();
            const auto accent = getModuleAccent(mod);
            const bool isSelected = (mod == selected);
            const bool isBypassed = processor.getAPVTS().getRawParameterValue(getModuleBypassParamId(mod))->load() > 0.5f;
            const float alpha = isBypassed ? 0.38f : 1.0f;

            // Card background
            g.setColour(isSelected ? accent.withAlpha(0.16f) : Palette::bgPanel);
            g.fillRoundedRectangle(r, 7.0f);

            // Top color strip
            g.setColour(accent.withAlpha(isBypassed ? 0.25f : 0.92f));
            g.fillRoundedRectangle(r.getX() + 6.0f, r.getY() + 1.0f, r.getWidth() - 12.0f, 3.0f, 1.5f);

            // Outer border (bright glow if selected!)
            g.setColour(isSelected ? accent : Palette::borderBright.withAlpha(0.65f));
            g.drawRoundedRectangle(r.reduced(0.5f), 7.0f, isSelected ? 1.8f : 1.0f);

            // Downward selection pointer triangle into the Hero Stage!
            if (isSelected)
            {
                juce::Path tri;
                const float cx = r.getCentreX();
                const float by = r.getBottom() + 1.0f;
                tri.addTriangle(cx - 6.0f, by, cx + 6.0f, by, cx, by + 6.0f);
                g.setColour(accent);
                g.fillPath(tri);
            }

            // Module Short Name + Power LED Dot
            auto topRow = r.reduced(7.0f, 6.0f).removeFromTop(16.0f);
            g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
            g.setColour((isSelected ? Palette::textPrimary : accent.brighter(0.15f)).withAlpha(alpha));
            g.drawText(getModuleShortName(mod), topRow.withTrimmedRight(16.0f), juce::Justification::centredLeft);

            // Clickable Power LED dot top-right
            const auto ledC = juce::Point<float>(r.getRight() - 12.0f, r.getY() + 13.0f);
            g.setColour(isBypassed ? Palette::textDim : accent);
            g.fillEllipse(ledC.x - 4.0f, ledC.y - 4.0f, 8.0f, 8.0f);

            // Live Mini Activity Meter Bar inside tile!
            auto meterR = juce::Rectangle<float>(r.getX() + 8.0f, r.getY() + 26.0f, r.getWidth() - 16.0f, 6.0f);
            g.setColour(Palette::bgCanvas);
            g.fillRoundedRectangle(meterR, 3.0f);
            const float act = isBypassed ? 0.0f : getModuleActivity01(mod);
            if (act > 0.01f)
            {
                g.setColour(accent.withAlpha(0.9f));
                g.fillRoundedRectangle(meterR.withWidth(meterR.getWidth() * act), 3.0f);
            }

            // Bottom subtle reorder / remove strip (<  >  x)
            auto bot = r.reduced(6.0f, 2.0f).removeFromBottom(14.0f);
            g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
            g.setColour(Palette::textMuted.withAlpha(i > 0 ? 0.85f : 0.22f));
            g.drawText("<", bot.withWidth(14.0f), juce::Justification::centred);
            g.setColour(Palette::textMuted.withAlpha(i + 1 < cachedRack.size() ? 0.85f : 0.22f));
            g.drawText(">", bot.withX(bot.getX() + 15.0f).withWidth(14.0f), juce::Justification::centred);

            if (cachedRack.size() > 1)
            {
                g.setColour(Palette::textMuted.withAlpha(0.65f));
                g.drawText("x", bot.withLeft(bot.getRight() - 14.0f), juce::Justification::centred);
            }

            // Connector arrow to next tile
            if (i + 1 < cachedRack.size())
            {
                const float ax1 = r.getRight() + 2.0f;
                const float ax2 = static_cast<float>(tileRects[i + 1].getX()) - 2.0f;
                const float ay  = r.getCentreY();
                g.setColour(Palette::textMuted.withAlpha(0.6f));
                g.drawArrow(juce::Line<float>(ax1, ay, ax2, ay), 1.3f, 4.5f, 4.0f);
            }
        }
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        for (size_t i = 0; i < cachedRack.size() && i < tileRects.size(); ++i)
        {
            if (!tileRects[i].contains(e.getPosition())) continue;
            const auto mod = cachedRack[i];
            const auto r = tileRects[i];

            // Power LED dot top-right -> toggle bypass!
            if (e.x >= r.getRight() - 22 && e.y <= r.getY() + 24)
            {
                if (auto* p = processor.getAPVTS().getParameter(getModuleBypassParamId(mod)))
                    p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.0f : 1.0f);
                repaint();
                return;
            }

            // Bottom controls: <, >, x
            if (e.y >= r.getBottom() - 18)
            {
                if (e.x <= r.getX() + 20)
                {
                    processor.moveModuleInRack(mod, -1);
                    if (onRackChanged) onRackChanged();
                    return;
                }
                if (e.x <= r.getX() + 36)
                {
                    processor.moveModuleInRack(mod, +1);
                    if (onRackChanged) onRackChanged();
                    return;
                }
                if (e.x >= r.getRight() - 20 && cachedRack.size() > 1)
                {
                    processor.removeModuleFromRack(mod);
                    if (onRackChanged) onRackChanged();
                    return;
                }
            }

            // Otherwise select module into the Hero Stage!
            processor.setSelectedModule(mod);
            if (onModuleSelected) onModuleSelected(mod);
            repaint();
            return;
        }
    }

private:
    float getModuleActivity01(ModuleId mod) const noexcept
    {
        switch (mod)
        {
            case ModuleId::Gate:        return processor.getGateModule().getOpenAmount();
            case ModuleId::Eq:          return juce::jlimit(0.0f, 1.0f, processor.getEqModule().getMaxBandGainDb() / 12.0f);
            case ModuleId::FocusComp:   return juce::jlimit(0.0f, 1.0f, std::abs(processor.getCompModule().getCurrentGrDb()) / 18.0f);
            case ModuleId::GuitarAmp:   return processor.getAmpModule().getDriveActivity();
            case ModuleId::DeEsser:     return juce::jlimit(0.0f, 1.0f, std::abs(processor.getDeEssModule().getGainReductionDb()) / 14.0f);
            case ModuleId::TotalSteady: return juce::jlimit(0.0f, 1.0f, std::abs(processor.getTotalModule().getLimiterGrDb()) / 12.0f);
            case ModuleId::EchoDelay:   return juce::jlimit(0.0f, 1.0f, (processor.getEchoModule().getWetLevelDb() + 54.0f) / 48.0f);
            case ModuleId::Reverb:      return juce::jlimit(0.0f, 1.0f, (processor.getRevModule().getWetLevelDb() + 54.0f) / 48.0f);
            default:                    return 0.0f;
        }
    }

    void showAddModuleMenu()
    {
        juce::PopupMenu menu;
        for (int i = 0; i < kNumModules; ++i)
        {
            const auto id = static_cast<ModuleId>(i);
            const bool alreadyIn = processor.isModuleInRack(id);
            menu.addItem(i + 1, juce::String("+  ") + getModuleFullTitle(id), !alreadyIn, alreadyIn);
        }
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&addBtn),
            [this](int chosen)
            {
                if (chosen >= 1 && chosen <= kNumModules)
                {
                    const auto id = static_cast<ModuleId>(chosen - 1);
                    processor.addModuleToRack(id);
                    if (onRackChanged) onRackChanged();
                    if (onModuleSelected) onModuleSelected(id);
                }
            });
    }

    FluxRackAudioProcessor& processor;
    juce::TextButton addBtn;
    std::vector<ModuleId> cachedRack;
    std::vector<juce::Rectangle<int>> tileRects;
    uint32_t cachedRev = 0;
};

// ============================================================================
// BOTTOM QUICK MIX STRIP (1 Always-On Hero Macro Knob per Active Module + A/B)
// ============================================================================
class QuickMixStrip : public juce::Component
{
public:
    explicit QuickMixStrip(FluxRackAudioProcessor& p) : processor(p)
    {
        for (int i = 0; i < kNumModules; ++i)
        {
            const auto id = static_cast<ModuleId>(i);
            macroKnobs[static_cast<size_t>(i)] = std::make_unique<RotaryKnob>(
                p.getAPVTS(), getModuleQuickMacroParamId(id), getModuleQuickMacroLabel(id), getModuleAccent(id));
            addChildComponent(*macroKnobs[static_cast<size_t>(i)]);
        }

        btnA.setButtonText("A");
        btnB.setButtonText("B");
        btnCopy.setButtonText("A>B");
        btnA.onClick = [this]() { processor.switchABSlot(0); updateABStyles(); };
        btnB.onClick = [this]() { processor.switchABSlot(1); updateABStyles(); };
        btnCopy.onClick = [this]() { processor.copyAtoB(); };
        for (auto* b : { &btnA, &btnB, &btnCopy }) addAndMakeVisible(b);
        updateABStyles();
    }

    void refresh()
    {
        const auto rev = processor.getRackRevision();
        if (rev != cachedRev)
        {
            cachedRev = rev;
            resized();
        }
        updateABStyles();
    }

    void paint(juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour(Palette::bgPanel.darker(0.18f));
        g.fillRoundedRectangle(b, 8.0f);
        g.setColour(Palette::borderSubtle);
        g.drawRoundedRectangle(b.reduced(0.5f), 8.0f, 1.0f);

        g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        g.setColour(Palette::textMuted);
        g.drawText("QUICK MIX", b.reduced(10.0f, 4.0f).withWidth(68.0f), juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced(8, 3);
        b.removeFromLeft(74); // QUICK MIX STRIP label

        auto abArea = b.removeFromRight(106).reduced(2, 10);
        btnA.setBounds(abArea.removeFromLeft(28).reduced(1, 0));
        btnB.setBounds(abArea.removeFromLeft(28).reduced(1, 0));
        abArea.removeFromLeft(4);
        btnCopy.setBounds(abArea);

        for (auto& k : macroKnobs) k->setVisible(false);

        const auto rack = processor.getActiveRack();
        if (rack.empty()) return;
        const int slotW = juce::jmin(115, b.getWidth() / static_cast<int>(rack.size()));
        for (auto id : rack)
        {
            auto* k = macroKnobs[static_cast<size_t>(id)].get();
            k->setVisible(true);
            k->setBounds(b.removeFromLeft(slotW).reduced(3, 0));
        }
    }

private:
    void updateABStyles()
    {
        const int ab = processor.getActiveABSlot();
        auto style = [](juce::TextButton& b, bool on)
        {
            b.setToggleState(on, juce::dontSendNotification);
            b.setColour(juce::TextButton::buttonColourId, on ? Palette::accentComp.withAlpha(0.28f) : Palette::bgDeep);
            b.setColour(juce::TextButton::textColourOffId, on ? Palette::accentComp.brighter(0.2f) : Palette::textMuted);
        };
        style(btnA, ab == 0);
        style(btnB, ab == 1);
    }

    FluxRackAudioProcessor& processor;
    std::array<std::unique_ptr<RotaryKnob>, kNumModules> macroKnobs;
    juce::TextButton btnA, btnB, btnCopy;
    uint32_t cachedRev = 0;
};

} // namespace flux
