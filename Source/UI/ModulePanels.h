#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Parameters.h"
#include "../PluginProcessor.h"
#include "FluxLookAndFeel.h"
#include "RotaryKnob.h"
#include "MeterComponents.h"
#include <array>
#include <tuple>

namespace flux
{

// Reusable sleek module card container with colored accent top bar & Power/Bypass pill
class ModuleCardBase : public juce::Component
{
public:
    ModuleCardBase(juce::AudioProcessorValueTreeState& apvts,
                   const juce::String& titleText,
                   const juce::String& subtitleText,
                   const juce::String& bypassParamId,
                   juce::Colour accentColour)
        : title(titleText), subtitle(subtitleText), accent(accentColour), state(apvts), bypassId(bypassParamId)
    {
        powerBtn.setButtonText("ON");
        powerBtn.setClickingTogglesState(true);
        powerBtn.setColour(juce::TextButton::buttonOnColourId, accent.withAlpha(0.28f));
        powerBtn.setColour(juce::TextButton::textColourOnId, accent.brighter(0.25f));
        powerBtn.setColour(juce::TextButton::buttonColourId, Palette::bgDeep);
        powerBtn.setColour(juce::TextButton::textColourOffId, Palette::textDim);
        powerBtn.onClick = [this]()
        {
            const bool active = powerBtn.getToggleState();
            if (auto* p = state.getParameter(bypassId))
                p->setValueNotifyingHost(active ? 0.0f : 1.0f);
            updatePowerState();
        };
        addAndMakeVisible(powerBtn);
        updatePowerState();
    }

    void syncPowerFromProcessor()
    {
        updatePowerState();
    }

    bool isModuleActive() const noexcept
    {
        if (auto* v = state.getRawParameterValue(bypassId))
            return v->load(std::memory_order_relaxed) < 0.5f;
        return true;
    }

    void paint(juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        const bool active = isModuleActive();

        juce::ColourGradient grad(Palette::bgPanel.brighter(active ? 0.03f : -0.02f), 0.0f, 0.0f,
                                  Palette::bgPanel.darker(0.14f), 0.0f, b.getHeight(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(b, 9.0f);

        // Top colored accent stripe
        g.setColour(accent.withAlpha(active ? 0.9f : 0.22f));
        g.fillRoundedRectangle(b.getX() + 10.0f, b.getY() + 1.0f, b.getWidth() - 20.0f, 3.0f, 1.5f);

        g.setColour(active ? Palette::borderBright.withAlpha(0.8f) : Palette::borderSubtle.withAlpha(0.55f));
        g.drawRoundedRectangle(b.reduced(0.5f), 9.0f, 1.0f);

        // Header text
        auto hdr = b.reduced(10.0f, 8.0f).removeFromTop(26.0f);
        g.setFont(juce::FontOptions(12.5f, juce::Font::bold));
        g.setColour(active ? accent : Palette::textDim);
        g.drawText(title, hdr.removeFromTop(14.0f), juce::Justification::centredLeft);

        g.setFont(juce::FontOptions(9.0f));
        g.setColour(Palette::textMuted.withAlpha(active ? 0.85f : 0.4f));
        g.drawText(subtitle, hdr, juce::Justification::centredLeft);
    }

    juce::Rectangle<int> getContentBounds() const
    {
        return getLocalBounds().reduced(10, 8).withTrimmedTop(34);
    }

    void layoutHeader()
    {
        auto topRight = getLocalBounds().reduced(10, 9).removeFromTop(22);
        powerBtn.setBounds(topRight.removeFromRight(42));
    }

protected:
    void updatePowerState()
    {
        const bool active = isModuleActive();
        powerBtn.setToggleState(active, juce::dontSendNotification);
        powerBtn.setButtonText(active ? "ON" : "OFF");
        onActiveChanged(active);
        repaint();
    }

    virtual void onActiveChanged(bool /*active*/) {}

    juce::String title, subtitle;
    juce::Colour accent;
    juce::AudioProcessorValueTreeState& state;
    juce::String bypassId;
    juce::TextButton powerBtn;
};

// ============================================================================
// MODULE 1: NOISE GATE PANEL
// ============================================================================
class NoiseGatePanel : public ModuleCardBase
{
public:
    explicit NoiseGatePanel(FluxRackAudioProcessor& p)
        : ModuleCardBase(p.getAPVTS(), "NOISE GATE", "Hysteresis Floor Gate", ParamID::gateBypass, Palette::accentGate),
          processor(p),
          grMeter("GATE ATTEN", Palette::accentGate, false, 60.0f),
          kThresh(p.getAPVTS(), ParamID::gateThresh, "THRESH", Palette::accentGate),
          kRange(p.getAPVTS(), ParamID::gateRange, "FLOOR", Palette::accentGate),
          kHyst(p.getAPVTS(), ParamID::gateHyst, "HYST", Palette::accentGate),
          kAttack(p.getAPVTS(), ParamID::gateAttack, "ATTACK", Palette::accentGate),
          kHold(p.getAPVTS(), ParamID::gateHold, "HOLD", Palette::accentGate),
          kRelease(p.getAPVTS(), ParamID::gateRelease, "RELEASE", Palette::accentGate)
    {
        addAndMakeVisible(grMeter);
        for (auto* k : { &kThresh, &kRange, &kHyst, &kAttack, &kHold, &kRelease })
            addAndMakeVisible(k);
        updatePowerState();
    }

    void updateMeters()
    {
        syncPowerFromProcessor();
        grMeter.setValueDb(processor.getGateModule().getGainReductionDb());
        gateOpenAmt = processor.getGateModule().getOpenAmount();
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        ModuleCardBase::paint(g);

        // Gate Open/Closed LED indicator pill in header
        auto pill = getLocalBounds().reduced(10, 9).removeFromTop(20);
        pill.removeFromRight(48);
        auto ledRect = pill.removeFromRight(58).toFloat().reduced(0.0f, 1.0f);
        const bool active = isModuleActive();
        const bool isOpen = (gateOpenAmt > 0.5f) || !active;
        const auto col = isOpen ? Palette::accentGate : Palette::accentTotal;

        g.setColour(col.withAlpha(active ? 0.16f : 0.06f));
        g.fillRoundedRectangle(ledRect, 4.0f);
        g.setColour(col.withAlpha(active ? 0.65f : 0.2f));
        g.drawRoundedRectangle(ledRect, 4.0f, 0.9f);
        g.setFont(juce::FontOptions(8.5f, juce::Font::bold));
        g.setColour(col.withAlpha(active ? 1.0f : 0.35f));
        g.drawText(isOpen ? "OPEN" : "CLOSED", ledRect, juce::Justification::centred);
    }

    void resized() override
    {
        layoutHeader();
        auto area = getContentBounds();
        grMeter.setBounds(area.removeFromTop(28));
        area.removeFromTop(6);

        auto row1 = area.removeFromTop(area.getHeight() / 2);
        auto row2 = area;
        const int w = row1.getWidth() / 3;
        kThresh.setBounds(row1.removeFromLeft(w).reduced(2));
        kRange.setBounds(row1.removeFromLeft(w).reduced(2));
        kHyst.setBounds(row1.reduced(2));

        kAttack.setBounds(row2.removeFromLeft(w).reduced(2));
        kHold.setBounds(row2.removeFromLeft(w).reduced(2));
        kRelease.setBounds(row2.reduced(2));
    }

protected:
    void onActiveChanged(bool active) override
    {
        for (auto* k : { &kThresh, &kRange, &kHyst, &kAttack, &kHold, &kRelease })
            k->setDimmed(!active);
    }

private:
    FluxRackAudioProcessor& processor;
    HorizontalBarMeter grMeter;
    RotaryKnob kThresh, kRange, kHyst, kAttack, kHold, kRelease;
    float gateOpenAmt = 1.0f;
};

// ============================================================================
// MODULE 2: FOCUS COMPRESSOR CONTROLS PANEL
// ============================================================================
class FocusCompPanel : public ModuleCardBase
{
public:
    explicit FocusCompPanel(FluxRackAudioProcessor& p)
        : ModuleCardBase(p.getAPVTS(), "FOCUS COMP", "Selective-Band Dynamics", ParamID::compBypass, Palette::accentComp),
          processor(p),
          grMeter("COMP GR", Palette::accentGr, false, 24.0f),
          kThresh(p.getAPVTS(), ParamID::compThresh, "THRESH", Palette::accentComp),
          kRatio(p.getAPVTS(), ParamID::compRatio, "RATIO", Palette::accentComp),
          kKnee(p.getAPVTS(), ParamID::compKnee, "KNEE", Palette::accentComp),
          kAttack(p.getAPVTS(), ParamID::compAttack, "ATTACK", Palette::accentComp),
          kRelease(p.getAPVTS(), ParamID::compRelease, "RELEASE", Palette::accentComp),
          kMakeup(p.getAPVTS(), ParamID::compMakeup, "MAKEUP", Palette::accentGr),
          kMix(p.getAPVTS(), ParamID::compMix, "MIX", Palette::accentComp)
    {
        addAndMakeVisible(grMeter);
        for (auto* k : { &kThresh, &kRatio, &kKnee, &kAttack, &kRelease, &kMakeup, &kMix })
            addAndMakeVisible(k);
        updatePowerState();
    }

    void updateMeters()
    {
        syncPowerFromProcessor();
        grMeter.setValueDb(processor.getCompModule().getCurrentGrDb());
    }

    void resized() override
    {
        layoutHeader();
        auto area = getContentBounds();
        grMeter.setBounds(area.removeFromTop(28));
        area.removeFromTop(6);

        auto row1 = area.removeFromTop(area.getHeight() / 2);
        auto row2 = area;

        const int w1 = row1.getWidth() / 4;
        kThresh.setBounds(row1.removeFromLeft(w1).reduced(1));
        kRatio.setBounds(row1.removeFromLeft(w1).reduced(1));
        kKnee.setBounds(row1.removeFromLeft(w1).reduced(1));
        kMix.setBounds(row1.reduced(1));

        const int w2 = row2.getWidth() / 3;
        kAttack.setBounds(row2.removeFromLeft(w2).reduced(2));
        kRelease.setBounds(row2.removeFromLeft(w2).reduced(2));
        kMakeup.setBounds(row2.reduced(2));
    }

protected:
    void onActiveChanged(bool active) override
    {
        for (auto* k : { &kThresh, &kRatio, &kKnee, &kAttack, &kRelease, &kMakeup, &kMix })
            k->setDimmed(!active);
    }

private:
    FluxRackAudioProcessor& processor;
    HorizontalBarMeter grMeter;
    RotaryKnob kThresh, kRatio, kKnee, kAttack, kRelease, kMakeup, kMix;
};

// ============================================================================
// MODULE 3: TOTAL STEADY (OVERALL COMPRESSOR + BRICKWALL LIMITER) PANEL
// ============================================================================
class TotalSteadyPanel : public ModuleCardBase
{
public:
    explicit TotalSteadyPanel(FluxRackAudioProcessor& p)
        : ModuleCardBase(p.getAPVTS(), "TOTAL STEADY", "Master Leveler & Limiter", ParamID::totalBypass, Palette::accentTotal),
          processor(p),
          steadyMeter("STEADY", Palette::accentGold, true, 12.0f),
          limiterMeter("LIMIT GR", Palette::accentTotal, false, 18.0f),
          kSteady(p.getAPVTS(), ParamID::totalSteady, "STEADY", Palette::accentGold),
          kDrive(p.getAPVTS(), ParamID::totalDrive, "DRIVE", Palette::accentTotal),
          kCeiling(p.getAPVTS(), ParamID::totalCeiling, "CEILING", Palette::accentTotal),
          kRelease(p.getAPVTS(), ParamID::totalRelease, "RELEASE", Palette::accentGold)
    {
        addAndMakeVisible(steadyMeter);
        addAndMakeVisible(limiterMeter);
        for (auto* k : { &kSteady, &kDrive, &kCeiling, &kRelease })
            addAndMakeVisible(k);
        updatePowerState();
    }

    void updateMeters()
    {
        syncPowerFromProcessor();
        steadyMeter.setValueDb(processor.getTotalModule().getSteadyGainDb());
        limiterMeter.setValueDb(processor.getTotalModule().getLimiterGrDb());
    }

    void resized() override
    {
        layoutHeader();
        auto area = getContentBounds();
        auto meterRow = area.removeFromTop(28);
        const int halfM = (meterRow.getWidth() - 6) / 2;
        steadyMeter.setBounds(meterRow.removeFromLeft(halfM));
        meterRow.removeFromLeft(6);
        limiterMeter.setBounds(meterRow);

        area.removeFromTop(6);

        auto row1 = area.removeFromTop(area.getHeight() / 2);
        auto row2 = area;
        const int halfW = row1.getWidth() / 2;
        kSteady.setBounds(row1.removeFromLeft(halfW).reduced(4, 1));
        kDrive.setBounds(row1.reduced(4, 1));

        kCeiling.setBounds(row2.removeFromLeft(halfW).reduced(4, 1));
        kRelease.setBounds(row2.reduced(4, 1));
    }

protected:
    void onActiveChanged(bool active) override
    {
        for (auto* k : { &kSteady, &kDrive, &kCeiling, &kRelease })
            k->setDimmed(!active);
    }

private:
    FluxRackAudioProcessor& processor;
    HorizontalBarMeter steadyMeter;
    HorizontalBarMeter limiterMeter;
    RotaryKnob kSteady, kDrive, kCeiling, kRelease;
};

// ============================================================================
// MODULE 4: ECHO DELAY PANEL
// ============================================================================
class EchoDelayPanel : public ModuleCardBase
{
public:
    explicit EchoDelayPanel(FluxRackAudioProcessor& p)
        : ModuleCardBase(p.getAPVTS(), "ECHO DELAY", "Stereo & Ping-Pong Space", ParamID::echoBypass, Palette::accentEcho),
          processor(p),
          kTime(p.getAPVTS(), ParamID::echoTimeMs, "TIME", Palette::accentEcho),
          kFeedback(p.getAPVTS(), ParamID::echoFeedback, "FEEDBACK", Palette::accentEcho),
          kMix(p.getAPVTS(), ParamID::echoMix, "MIX", Palette::accentEcho),
          kDuck(p.getAPVTS(), ParamID::echoDuck, "DUCK", Palette::accentEcho),
          kLowCut(p.getAPVTS(), ParamID::echoLowCut, "LOW CUT", Palette::accentEcho),
          kHighCut(p.getAPVTS(), ParamID::echoHighCut, "HIGH CUT", Palette::accentEcho)
    {
        addAndMakeVisible(tapViz);

        btnSync.setButtonText("SYNC");
        btnSync.setClickingTogglesState(true);
        btnSync.setColour(juce::TextButton::buttonOnColourId, Palette::accentEcho.withAlpha(0.32f));
        btnSync.setColour(juce::TextButton::textColourOnId, Palette::accentEcho.brighter(0.25f));
        addAndMakeVisible(btnSync);
        syncAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.getAPVTS(), ParamID::echoSync, btnSync);

        btnPingPong.setButtonText("PING-PONG");
        btnPingPong.setClickingTogglesState(true);
        btnPingPong.setColour(juce::TextButton::buttonOnColourId, Palette::accentEcho.withAlpha(0.32f));
        btnPingPong.setColour(juce::TextButton::textColourOnId, Palette::accentEcho.brighter(0.25f));
        addAndMakeVisible(btnPingPong);
        ppAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.getAPVTS(), ParamID::echoPingPong, btnPingPong);

        divBox.addItemList(getSyncDivisionNames(), 1);
        divBox.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(divBox);
        divAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.getAPVTS(), ParamID::echoSyncDiv, divBox);

        for (auto* k : { &kTime, &kFeedback, &kMix, &kDuck, &kLowCut, &kHighCut })
            addAndMakeVisible(k);

        updatePowerState();
        updateSyncVisibility();
    }

    void updateMeters()
    {
        syncPowerFromProcessor();
        updateSyncVisibility();

        auto& ap = processor.getAPVTS();
        const float activeMs = processor.getEchoModule().getActiveDelayMs();
        const float fb       = ap.getRawParameterValue(ParamID::echoFeedback)->load();
        const float mix      = ap.getRawParameterValue(ParamID::echoMix)->load();
        const bool  pp       = ap.getRawParameterValue(ParamID::echoPingPong)->load() > 0.5f;
        const float wetDb    = processor.getEchoModule().getWetLevelDb();
        tapViz.setState(activeMs, fb, mix, pp, wetDb, !isModuleActive());
    }

    void resized() override
    {
        layoutHeader();
        auto area = getContentBounds();

        // Top echo tap visualizer + mode pills
        auto topRow = area.removeFromTop(42);
        auto btnCol = topRow.removeFromRight(76);
        btnSync.setBounds(btnCol.removeFromTop(19).reduced(1, 1));
        btnCol.removeFromTop(3);
        btnPingPong.setBounds(btnCol.reduced(1, 1));
        topRow.removeFromRight(6);
        tapViz.setBounds(topRow);

        area.removeFromTop(5);

        auto row1 = area.removeFromTop(area.getHeight() / 2);
        auto row2 = area;
        const int w = row1.getWidth() / 3;

        auto timeSlot = row1.removeFromLeft(w).reduced(2);
        kTime.setBounds(timeSlot);
        divBox.setBounds(timeSlot.withSizeKeepingCentre(timeSlot.getWidth() - 4, 26));

        kFeedback.setBounds(row1.removeFromLeft(w).reduced(2));
        kMix.setBounds(row1.reduced(2));

        kDuck.setBounds(row2.removeFromLeft(w).reduced(2));
        kLowCut.setBounds(row2.removeFromLeft(w).reduced(2));
        kHighCut.setBounds(row2.reduced(2));
    }

protected:
    void onActiveChanged(bool active) override
    {
        for (auto* k : { &kTime, &kFeedback, &kMix, &kDuck, &kLowCut, &kHighCut })
            k->setDimmed(!active);
        btnSync.setEnabled(active);
        btnPingPong.setEnabled(active);
        divBox.setEnabled(active);
    }

private:
    void updateSyncVisibility()
    {
        const bool isSync = processor.getAPVTS().getRawParameterValue(ParamID::echoSync)->load() > 0.5f;
        kTime.setVisible(!isSync);
        divBox.setVisible(isSync);
    }

    FluxRackAudioProcessor& processor;
    EchoTapVisualizer tapViz;
    juce::TextButton btnSync, btnPingPong;
    juce::ComboBox divBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> syncAttach, ppAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> divAttach;
    RotaryKnob kTime, kFeedback, kMix, kDuck, kLowCut, kHighCut;
};

// Custom crisp chevron arrow button for reordering modules cleanly without text truncation
class ChainArrowButton : public juce::Button
{
public:
    explicit ChainArrowButton(bool pointLeft) : juce::Button(pointLeft ? "Left" : "Right"), isLeft(pointLeft) {}

    void paintButton(juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
    {
        auto b = getLocalBounds().toFloat().reduced(1.0f);
        const float alpha = isEnabled() ? (shouldDrawButtonAsDown ? 1.0f : (shouldDrawButtonAsHighlighted ? 0.95f : 0.7f)) : 0.2f;

        if (isEnabled() && (shouldDrawButtonAsHighlighted || shouldDrawButtonAsDown))
        {
            g.setColour(Palette::textPrimary.withAlpha(shouldDrawButtonAsDown ? 0.22f : 0.12f));
            g.fillRoundedRectangle(b, 4.0f);
        }

        const float cx = b.getCentreX();
        const float cy = b.getCentreY();
        juce::Path p;
        if (isLeft)
        {
            p.startNewSubPath(cx + 2.2f, cy - 3.5f);
            p.lineTo(cx - 2.2f, cy);
            p.lineTo(cx + 2.2f, cy + 3.5f);
        }
        else
        {
            p.startNewSubPath(cx - 2.2f, cy - 3.5f);
            p.lineTo(cx + 2.2f, cy);
            p.lineTo(cx - 2.2f, cy + 3.5f);
        }
        g.setColour(Palette::textPrimary.withAlpha(alpha));
        g.strokePath(p, juce::PathStrokeType(1.6f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
    }

private:
    bool isLeft = true;
};

// ============================================================================
// INTERACTIVE SIGNAL CHAIN ORDER BAR (Move modules left/right in real time!)
// ============================================================================
class SignalChainBar : public juce::Component
{
public:
    explicit SignalChainBar(FluxRackAudioProcessor& p) : processor(p)
    {
        for (int i = 0; i < 4; ++i)
        {
            leftBtns[static_cast<size_t>(i)]  = std::make_unique<ChainArrowButton>(true);
            rightBtns[static_cast<size_t>(i)] = std::make_unique<ChainArrowButton>(false);

            leftBtns[static_cast<size_t>(i)]->onClick = [this, i]()
            {
                const auto order = processor.getChainOrder();
                processor.moveModuleInChain(static_cast<ModuleId>(order[static_cast<size_t>(i)]), -1);
                repaint();
            };
            rightBtns[static_cast<size_t>(i)]->onClick = [this, i]()
            {
                const auto order = processor.getChainOrder();
                processor.moveModuleInChain(static_cast<ModuleId>(order[static_cast<size_t>(i)]), +1);
                repaint();
            };

            addAndMakeVisible(*leftBtns[static_cast<size_t>(i)]);
            addAndMakeVisible(*rightBtns[static_cast<size_t>(i)]);
        }
    }

    void resized() override
    {
        auto b = getLocalBounds();
        const int arrowGap = 18;
        const int pillW = (b.getWidth() - arrowGap * 3) / 4;

        for (int i = 0; i < 4; ++i)
        {
            const int x = i * (pillW + arrowGap);
            pillBounds[static_cast<size_t>(i)] = juce::Rectangle<int>(x, b.getY() + 2, pillW, b.getHeight() - 4);
            auto r = pillBounds[static_cast<size_t>(i)];
            leftBtns[static_cast<size_t>(i)]->setBounds(r.removeFromLeft(20).reduced(1, 2));
            rightBtns[static_cast<size_t>(i)]->setBounds(r.removeFromRight(20).reduced(1, 2));
            leftBtns[static_cast<size_t>(i)]->setEnabled(i > 0);
            rightBtns[static_cast<size_t>(i)]->setEnabled(i < 3);
        }
    }

    void paint(juce::Graphics& g) override
    {
        const auto order = processor.getChainOrder();

        auto getModMeta = [this](int modIdx) -> std::tuple<juce::String, juce::Colour, bool>
        {
            auto& ap = processor.getAPVTS();
            switch (static_cast<ModuleId>(modIdx))
            {
                case ModuleId::Gate:        return { "1. GATE",  Palette::accentGate,  ap.getRawParameterValue(ParamID::gateBypass)->load() < 0.5f };
                case ModuleId::FocusComp:   return { "2. COMP",  Palette::accentComp,  ap.getRawParameterValue(ParamID::compBypass)->load() < 0.5f };
                case ModuleId::TotalSteady: return { "3. TOTAL", Palette::accentTotal, ap.getRawParameterValue(ParamID::totalBypass)->load() < 0.5f };
                case ModuleId::EchoDelay:   return { "4. ECHO",  Palette::accentEcho,  ap.getRawParameterValue(ParamID::echoBypass)->load() < 0.5f };
            }
            return { "MOD", Palette::textMuted, true };
        };

        for (int i = 0; i < 4; ++i)
        {
            const auto [name, col, active] = getModMeta(order[static_cast<size_t>(i)]);
            auto r = pillBounds[static_cast<size_t>(i)].toFloat();

            g.setColour(active ? col.withAlpha(0.14f) : Palette::bgPanel);
            g.fillRoundedRectangle(r, 6.0f);
            g.setColour(active ? col.withAlpha(0.75f) : Palette::borderSubtle);
            g.drawRoundedRectangle(r, 6.0f, 1.0f);

            g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
            g.setColour(active ? col.brighter(0.2f) : Palette::textDim);
            g.drawText(name, r.reduced(18.0f, 0.0f), juce::Justification::centred);

            // Connector arrow between pills
            if (i < 3)
            {
                const float ax1 = r.getRight() + 3.0f;
                const float ax2 = pillBounds[static_cast<size_t>(i + 1)].getX() - 3.0f;
                const float ay = r.getCentreY();
                g.setColour(Palette::textMuted.withAlpha(0.7f));
                g.drawArrow(juce::Line<float>(ax1, ay, ax2, ay), 1.4f, 5.0f, 4.5f);
            }
        }
    }

private:
    FluxRackAudioProcessor& processor;
    std::array<juce::Rectangle<int>, 4> pillBounds;
    std::array<std::unique_ptr<ChainArrowButton>, 4> leftBtns;
    std::array<std::unique_ptr<ChainArrowButton>, 4> rightBtns;
};

} // namespace flux
