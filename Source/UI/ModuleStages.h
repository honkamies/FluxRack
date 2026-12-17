#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../Parameters.h"
#include "../PluginProcessor.h"
#include "FluxLookAndFeel.h"
#include "RotaryKnob.h"
#include "MeterComponents.h"
#include "CompressorVisualWindow.h"
#include <array>
#include <cmath>

namespace flux
{

// Base container for each Morphing Hero Stage module view
class StagePanelBase : public juce::Component
{
public:
    StagePanelBase(FluxRackAudioProcessor& p, ModuleId modId)
        : processor(p), apvts(p.getAPVTS()), moduleId(modId), accent(getModuleAccent(modId))
    {
        powerBtn.setButtonText("ACTIVE");
        powerBtn.setClickingTogglesState(true);
        powerBtn.setColour(juce::TextButton::buttonOnColourId, accent.withAlpha(0.28f));
        powerBtn.setColour(juce::TextButton::textColourOnId, accent.brighter(0.25f));
        powerBtn.setColour(juce::TextButton::buttonColourId, Palette::bgDeep);
        powerBtn.setColour(juce::TextButton::textColourOffId, Palette::textDim);
        powerBtn.onClick = [this]()
        {
            const bool active = powerBtn.getToggleState();
            if (auto* param = apvts.getParameter(getModuleBypassParamId(moduleId)))
                param->setValueNotifyingHost(active ? 0.0f : 1.0f);
            syncPower();
        };
        addAndMakeVisible(powerBtn);
        syncPower();
    }

    virtual void updateLiveVisuals() { syncPower(); }

    bool isActive() const noexcept
    {
        if (auto* v = apvts.getRawParameterValue(getModuleBypassParamId(moduleId)))
            return v->load(std::memory_order_relaxed) < 0.5f;
        return true;
    }

    void paint(juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        const bool active = isActive();

        juce::ColourGradient grad(Palette::bgPanel.brighter(0.03f), 0.0f, 0.0f,
                                  Palette::bgPanel.darker(0.14f), 0.0f, b.getHeight(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(b, 10.0f);

        g.setColour(accent.withAlpha(active ? 0.85f : 0.25f));
        g.drawRoundedRectangle(b.reduced(0.5f), 10.0f, 1.3f);

        auto hdr = b.reduced(12.0f, 8.0f).removeFromTop(24.0f);
        g.setFont(juce::FontOptions(12.5f, juce::Font::bold));
        g.setColour(active ? accent : Palette::textDim);
        g.drawText(getModuleFullTitle(moduleId), hdr.withTrimmedRight(80.0f), juce::Justification::centredLeft);
    }

protected:
    void syncPower()
    {
        const bool active = isActive();
        powerBtn.setToggleState(active, juce::dontSendNotification);
        powerBtn.setButtonText(active ? "ON" : "BYPASS");
    }

    juce::Rectangle<int> layoutStageHeader()
    {
        auto b = getLocalBounds().reduced(12, 8);
        auto hdr = b.removeFromTop(26);
        powerBtn.setBounds(hdr.removeFromRight(66).reduced(0, 1));
        b.removeFromTop(6);
        return b;
    }

    FluxRackAudioProcessor& processor;
    juce::AudioProcessorValueTreeState& apvts;
    ModuleId moduleId;
    juce::Colour accent;
    juce::TextButton powerBtn;
};

// ============================================================================
// STAGE 0: NOISE GATE
// ============================================================================
class GateStage : public StagePanelBase
{
public:
    explicit GateStage(FluxRackAudioProcessor& p)
        : StagePanelBase(p, ModuleId::Gate),
          kThresh(p.getAPVTS(), ParamID::gateThresh, "THRESH", Palette::accentGate),
          kRange(p.getAPVTS(), ParamID::gateRange, "FLOOR", Palette::accentGate),
          kHyst(p.getAPVTS(), ParamID::gateHyst, "HYSTERESIS", Palette::accentGate),
          kAttack(p.getAPVTS(), ParamID::gateAttack, "ATTACK", Palette::accentGate),
          kHold(p.getAPVTS(), ParamID::gateHold, "HOLD", Palette::accentGate),
          kRelease(p.getAPVTS(), ParamID::gateRelease, "RELEASE", Palette::accentGate)
    {
        for (auto* k : { &kThresh, &kRange, &kHyst, &kAttack, &kHold, &kRelease })
            addAndMakeVisible(k);
    }

    void updateLiveVisuals() override
    {
        StagePanelBase::updateLiveVisuals();
        liveInDb = processor.getGateModule().getInputLevelDb();
        liveGrDb = processor.getGateModule().getGainReductionDb();
        openAmt  = processor.getGateModule().getOpenAmount();
        repaint(vizRect);
    }

    void paint(juce::Graphics& g) override
    {
        StagePanelBase::paint(g);
        auto r = vizRect.toFloat();
        g.setColour(Palette::bgCanvas);
        g.fillRoundedRectangle(r, 8.0f);
        g.setColour(Palette::borderSubtle);
        g.drawRoundedRectangle(r.reduced(0.5f), 8.0f, 1.0f);

        const float threshDb = apvts.getRawParameterValue(ParamID::gateThresh)->load();
        const float hystDb   = apvts.getRawParameterValue(ParamID::gateHyst)->load();

        auto inner = r.reduced(16.0f, 18.0f);
        const bool isOpen = openAmt > 0.5f || !isActive();

        // Status badge top-right
        auto badge = inner.removeFromTop(26.0f);
        g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.setColour(Palette::textMuted);
        g.drawText("INPUT LEVEL vs. GATE THRESHOLD  (Drag bar to adjust Threshold)", badge.withTrimmedRight(110.0f), juce::Justification::centredLeft);

        auto led = badge.removeFromRight(96.0f);
        const auto ledCol = isOpen ? Palette::accentGate : Palette::accentTotal;
        g.setColour(ledCol.withAlpha(0.18f));
        g.fillRoundedRectangle(led, 5.0f);
        g.setColour(ledCol);
        g.drawRoundedRectangle(led, 5.0f, 1.2f);
        g.drawText(isOpen ? "GATE OPEN" : "CLOSED", led, juce::Justification::centred);

        inner.removeFromTop(14.0f);

        // Big horizontal Input Meter bar with draggable Threshold + Hysteresis zone
        auto bar = inner.removeFromTop(44.0f);
        g.setColour(Palette::bgDeep);
        g.fillRoundedRectangle(bar, 6.0f);

        auto dbToX = [&](float db) { return bar.getX() + juce::jlimit(0.0f, 1.0f, (db + 80.0f) / 80.0f) * bar.getWidth(); };
        const float inX = dbToX(liveInDb);
        const float thX = dbToX(threshDb);
        const float hyX = dbToX(threshDb - hystDb);

        // Hysteresis shaded band
        g.setColour(Palette::accentGate.withAlpha(0.14f));
        g.fillRect(juce::Rectangle<float>(hyX, bar.getY(), juce::jmax(2.0f, thX - hyX), bar.getHeight()));

        // Live signal level bar
        g.setColour((isOpen ? Palette::accentGate : Palette::textMuted).withAlpha(0.75f));
        g.fillRoundedRectangle(bar.withRight(inX).reduced(1.0f, 4.0f), 4.0f);

        // Threshold marker line
        g.setColour(Palette::accentGold);
        g.drawLine(thX, bar.getY() - 4.0f, thX, bar.getBottom() + 4.0f, 2.2f);
        g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        g.drawText("THRESH " + juce::String(threshDb, 1) + " dB",
                   juce::Rectangle<float>(juce::jlimit(bar.getX(), bar.getRight() - 95.0f, thX - 45.0f), bar.getBottom() + 6.0f, 95.0f, 14.0f),
                   juce::Justification::centred);

        // Gain Reduction readout below
        inner.removeFromTop(28.0f);
        auto grBar = inner.removeFromTop(22.0f);
        g.setColour(Palette::bgDeep);
        g.fillRoundedRectangle(grBar, 4.0f);
        const float grNorm = juce::jlimit(0.0f, 1.0f, std::abs(liveGrDb) / 60.0f);
        g.setColour(Palette::accentTotal.withAlpha(0.8f));
        g.fillRoundedRectangle(grBar.withLeft(grBar.getRight() - grNorm * grBar.getWidth()).reduced(1.0f, 2.0f), 3.0f);
        g.setColour(Palette::textPrimary);
        g.drawText("ATTENUATION: " + juce::String(liveGrDb, 1) + " dB", grBar.reduced(8.0f, 0.0f), juce::Justification::centredLeft);
    }

    void mouseDown(const juce::MouseEvent& e) override { handleThreshDrag(e.position); }
    void mouseDrag(const juce::MouseEvent& e) override { handleThreshDrag(e.position); }

    void resized() override
    {
        auto b = layoutStageHeader();
        auto knobRow = b.removeFromBottom(128);
        b.removeFromBottom(10);
        vizRect = b;

        const int w = knobRow.getWidth() / 6;
        for (auto* k : { &kThresh, &kRange, &kHyst, &kAttack, &kHold, &kRelease })
            k->setBounds(knobRow.removeFromLeft(w).reduced(6, 4));
    }

private:
    void handleThreshDrag(juce::Point<float> pos)
    {
        auto r = vizRect.toFloat().reduced(16.0f, 18.0f);
        if (!vizRect.toFloat().contains(pos)) return;
        const float norm = juce::jlimit(0.0f, 1.0f, (pos.x - r.getX()) / juce::jmax(1.0f, r.getWidth()));
        if (auto* p = apvts.getParameter(ParamID::gateThresh))
            p->setValueNotifyingHost(norm);
    }

    juce::Rectangle<int> vizRect;
    RotaryKnob kThresh, kRange, kHyst, kAttack, kHold, kRelease;
    float liveInDb = -96.0f, liveGrDb = 0.0f, openAmt = 0.0f;
};

// ============================================================================
// STAGE 1: VISUAL 5-BAND PARAMETRIC EQ (Interactive Draggable FFT Nodes!)
// ============================================================================
class EqStage : public StagePanelBase
{
public:
    explicit EqStage(FluxRackAudioProcessor& p)
        : StagePanelBase(p, ModuleId::Eq),
          fft(11), hann(2048, juce::dsp::WindowingFunction<float>::hann),
          kHpf(p.getAPVTS(), ParamID::eqHpfFreq, "LOW CUT", Palette::accentEq),
          kLowG(p.getAPVTS(), ParamID::eqLowGain, "LOW SHELF", Palette::accentEq),
          kM1F(p.getAPVTS(), ParamID::eqMid1Freq, "MID 1 HZ", Palette::accentEq),
          kM1G(p.getAPVTS(), ParamID::eqMid1Gain, "MID 1 dB", Palette::accentEq),
          kM2F(p.getAPVTS(), ParamID::eqMid2Freq, "MID 2 HZ", Palette::accentEq),
          kM2G(p.getAPVTS(), ParamID::eqMid2Gain, "MID 2 dB", Palette::accentEq),
          kHighG(p.getAPVTS(), ParamID::eqHighGain, "AIR SHELF", Palette::accentEq)
    {
        smoothedDb.fill(-84.0f);
        for (auto* k : { &kHpf, &kLowG, &kM1F, &kM1G, &kM2F, &kM2G, &kHighG })
            addAndMakeVisible(k);
    }

    void updateLiveVisuals() override
    {
        StagePanelBase::updateLiveVisuals();
        std::array<float, 2048> preBuf {}, postBuf {};
        processor.getEqModule().getSpectrumFifo().copyLatestWindow(preBuf, postBuf);

        fftWork.fill(0.0f);
        std::copy(postBuf.begin(), postBuf.end(), fftWork.begin());
        hann.multiplyWithWindowingTable(fftWork.data(), 2048);
        fft.performFrequencyOnlyForwardTransform(fftWork.data(), true);

        const float scale = 2.0f / 2048.0f;
        for (size_t i = 0; i < 1024; ++i)
        {
            const float db = juce::jlimit(-84.0f, 6.0f, linearToDbSafe(fftWork[i] * scale, -84.0f) + 6.0f);
            smoothedDb[i] += (db - smoothedDb[i]) * (db > smoothedDb[i] ? 0.5f : 0.16f);
        }
        repaint(canvasRect);
    }

    void paint(juce::Graphics& g) override
    {
        StagePanelBase::paint(g);
        auto r = canvasRect.toFloat();
        g.saveState();
        g.setColour(Palette::bgCanvas);
        g.fillRoundedRectangle(r, 8.0f);
        g.setColour(Palette::borderSubtle);
        g.drawRoundedRectangle(r.reduced(0.5f), 8.0f, 1.0f);

        juce::Path clip; clip.addRoundedRectangle(r.reduced(1.0f), 7.0f);
        g.reduceClipRegion(clip);

        // Frequency & dB grid
        g.setFont(juce::FontOptions(9.0f));
        for (float db : { -12.0f, -6.0f, 0.0f, 6.0f, 12.0f })
        {
            const float y = gainDbToY(db, r);
            g.setColour(Palette::borderSubtle.withAlpha(db == 0.0f ? 0.9f : 0.4f));
            g.drawHorizontalLine(static_cast<int>(y), r.getX(), r.getRight());
        }
        const std::pair<float, const char*> freqs[] = {
            { 50.0f, "50" }, { 100.0f, "100" }, { 250.0f, "250" }, { 500.0f, "500" },
            { 1000.0f, "1k" }, { 2500.0f, "2.5k" }, { 5000.0f, "5k" }, { 10000.0f, "10k" }
        };
        for (const auto& [hz, lbl] : freqs)
        {
            const float x = freqToX(hz, r);
            g.setColour(Palette::borderSubtle.withAlpha(0.45f));
            g.drawVerticalLine(static_cast<int>(x), r.getY(), r.getBottom());
            g.setColour(Palette::textDim);
            g.drawText(lbl, juce::Rectangle<float>(x - 16.0f, r.getBottom() - 14.0f, 32.0f, 12.0f), juce::Justification::centred);
        }

        // Live FFT Spectrum behind EQ curve
        const double sr = processor.getCurrentSampleRate();
        juce::Path specFill;
        specFill.startNewSubPath(r.getX(), r.getBottom());
        for (int i = 0; i < 160; ++i)
        {
            const float nx = static_cast<float>(i) / 159.0f;
            const float hz = 20.0f * std::pow(10.0f, nx * 3.0f);
            const int bin = juce::jlimit(1, 1022, static_cast<int>(hz * 2048.0 / sr));
            const float normY = juce::jlimit(0.0f, 1.0f, (smoothedDb[static_cast<size_t>(bin)] + 84.0f) / 90.0f);
            specFill.lineTo(r.getX() + nx * r.getWidth(), r.getBottom() - normY * r.getHeight());
        }
        specFill.lineTo(r.getRight(), r.getBottom());
        specFill.closeSubPath();
        g.setColour(Palette::accentEq.withAlpha(0.11f));
        g.fillPath(specFill);

        // Composite EQ magnitude curve
        const auto p = readEqParams();
        juce::Path curve, curveFill;
        const float zeroY = gainDbToY(0.0f, r);
        curveFill.startNewSubPath(r.getX(), zeroY);
        for (int i = 0; i <= 180; ++i)
        {
            const float nx = static_cast<float>(i) / 180.0f;
            const float hz = 20.0f * std::pow(10.0f, nx * 3.0f);
            const float db = isActive() ? ParametricEqModule::computeTotalResponseDb(p, hz, sr) : 0.0f;
            const float x = r.getX() + nx * r.getWidth();
            const float y = gainDbToY(db, r);
            if (i == 0) curve.startNewSubPath(x, y);
            else        curve.lineTo(x, y);
            curveFill.lineTo(x, y);
        }
        curveFill.lineTo(r.getRight(), zeroY);
        curveFill.closeSubPath();

        g.setColour(Palette::accentEq.withAlpha(isActive() ? 0.20f : 0.05f));
        g.fillPath(curveFill);
        g.setColour(Palette::accentEq.withAlpha(isActive() ? 0.95f : 0.35f));
        g.strokePath(curve, juce::PathStrokeType(2.2f));

        // 5 Draggable Interactive Nodes
        const auto nodes = getNodes(r);
        for (int i = 0; i < 5; ++i)
        {
            const auto pt = nodes[static_cast<size_t>(i)];
            const bool sel = (dragNode == i);
            g.setColour(Palette::accentEq.withAlpha(sel ? 0.45f : 0.22f));
            g.fillEllipse(pt.x - 11.0f, pt.y - 11.0f, 22.0f, 22.0f);
            g.setColour(Palette::bgPanel);
            g.fillEllipse(pt.x - 6.5f, pt.y - 6.5f, 13.0f, 13.0f);
            g.setColour(sel ? Palette::textPrimary : Palette::accentEq);
            g.drawEllipse(pt.x - 6.5f, pt.y - 6.5f, 13.0f, 13.0f, 1.8f);
            g.setFont(juce::FontOptions(8.5f, juce::Font::bold));
            g.setColour(Palette::textPrimary);
            g.drawText(juce::String(i + 1), juce::Rectangle<float>(pt.x - 6.0f, pt.y - 6.0f, 12.0f, 12.0f), juce::Justification::centred);
        }

        g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        g.setColour(Palette::textMuted);
        g.drawText("DRAG NODES 1-5 DIRECTLY ON SPECTRUM  (Wheel on Mid 3/4: Q  |  Dbl-Click: Flatten)",
                   r.reduced(8.0f, 4.0f).withHeight(14.0f), juce::Justification::centredRight);
        g.restoreState();
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        dragNode = -1;
        if (!canvasRect.toFloat().contains(e.position)) return;
        const auto nodes = getNodes(canvasRect.toFloat());
        float bestD = 28.0f;
        for (int i = 0; i < 5; ++i)
        {
            const float d = e.position.getDistanceFrom(nodes[static_cast<size_t>(i)]);
            if (d < bestD) { bestD = d; dragNode = i; }
        }
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (dragNode < 0) return;
        auto r = canvasRect.toFloat();
        const float hz = xToFreq(e.position.x, r);
        const float db = juce::jlimit(-15.0f, 15.0f, yToGainDb(e.position.y, r));

        auto setP = [&](const char* id, float v)
        {
            if (auto* p = apvts.getParameter(id))
                p->setValueNotifyingHost(p->convertTo0to1(v));
        };

        if (dragNode == 0)      { setP(ParamID::eqHpfFreq, juce::jlimit(20.0f, 500.0f, hz)); }
        else if (dragNode == 1) { setP(ParamID::eqLowFreq, juce::jlimit(40.0f, 600.0f, hz)); setP(ParamID::eqLowGain, db); }
        else if (dragNode == 2) { setP(ParamID::eqMid1Freq, juce::jlimit(150.0f, 3500.0f, hz)); setP(ParamID::eqMid1Gain, db); }
        else if (dragNode == 3) { setP(ParamID::eqMid2Freq, juce::jlimit(600.0f, 10000.0f, hz)); setP(ParamID::eqMid2Gain, db); }
        else if (dragNode == 4) { setP(ParamID::eqHighFreq, juce::jlimit(2000.0f, 18000.0f, hz)); setP(ParamID::eqHighGain, db); }
        repaint(canvasRect);
    }

    void mouseUp(const juce::MouseEvent&) override { dragNode = -1; }

    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        if (!canvasRect.toFloat().contains(e.position)) return;
        for (const char* id : { ParamID::eqLowGain, ParamID::eqMid1Gain, ParamID::eqMid2Gain, ParamID::eqHighGain })
            if (auto* p = apvts.getParameter(id)) p->setValueNotifyingHost(p->convertTo0to1(0.0f));
    }

    void resized() override
    {
        auto b = layoutStageHeader();
        auto knobRow = b.removeFromBottom(116);
        b.removeFromBottom(8);
        canvasRect = b;

        const int w = knobRow.getWidth() / 7;
        for (auto* k : { &kHpf, &kLowG, &kM1F, &kM1G, &kM2F, &kM2G, &kHighG })
            k->setBounds(knobRow.removeFromLeft(w).reduced(3, 2));
    }

private:
    static float freqToX(float hz, juce::Rectangle<float> r) noexcept
    {
        return r.getX() + (std::log10(juce::jlimit(20.0f, 20000.0f, hz) / 20.0f) / 3.0f) * r.getWidth();
    }
    static float xToFreq(float x, juce::Rectangle<float> r) noexcept
    {
        const float n = juce::jlimit(0.0f, 1.0f, (x - r.getX()) / juce::jmax(1.0f, r.getWidth()));
        return 20.0f * std::pow(10.0f, n * 3.0f);
    }
    static float gainDbToY(float db, juce::Rectangle<float> r) noexcept
    {
        const float n = juce::jlimit(0.0f, 1.0f, (db + 18.0f) / 36.0f);
        return r.getBottom() - n * r.getHeight();
    }
    static float yToGainDb(float y, juce::Rectangle<float> r) noexcept
    {
        const float n = juce::jlimit(0.0f, 1.0f, (r.getBottom() - y) / juce::jmax(1.0f, r.getHeight()));
        return -18.0f + n * 36.0f;
    }

    ParametricEqModule::Params readEqParams() const noexcept
    {
        return {
            !isActive(),
            apvts.getRawParameterValue(ParamID::eqHpfFreq)->load(),
            apvts.getRawParameterValue(ParamID::eqLowFreq)->load(),
            apvts.getRawParameterValue(ParamID::eqLowGain)->load(),
            apvts.getRawParameterValue(ParamID::eqMid1Freq)->load(),
            apvts.getRawParameterValue(ParamID::eqMid1Gain)->load(),
            apvts.getRawParameterValue(ParamID::eqMid1Q)->load(),
            apvts.getRawParameterValue(ParamID::eqMid2Freq)->load(),
            apvts.getRawParameterValue(ParamID::eqMid2Gain)->load(),
            apvts.getRawParameterValue(ParamID::eqMid2Q)->load(),
            apvts.getRawParameterValue(ParamID::eqHighFreq)->load(),
            apvts.getRawParameterValue(ParamID::eqHighGain)->load()
        };
    }

    std::array<juce::Point<float>, 5> getNodes(juce::Rectangle<float> r) const noexcept
    {
        const auto p = readEqParams();
        return {{
            { freqToX(p.hpfFreq, r),  gainDbToY(-3.0f, r) },
            { freqToX(p.lowFreq, r),  gainDbToY(p.lowGain, r) },
            { freqToX(p.mid1Freq, r), gainDbToY(p.mid1Gain, r) },
            { freqToX(p.mid2Freq, r), gainDbToY(p.mid2Gain, r) },
            { freqToX(p.highFreq, r), gainDbToY(p.highGain, r) }
        }};
    }

    juce::Rectangle<int> canvasRect;
    juce::dsp::FFT fft;
    juce::dsp::WindowingFunction<float> hann;
    std::array<float, 4096> fftWork {};
    std::array<float, 1024> smoothedDb {};
    int dragNode = -1;

    RotaryKnob kHpf, kLowG, kM1F, kM1G, kM2F, kM2G, kHighG;
};

// ============================================================================
// STAGE 2: FOCUS COMPRESSOR (Split Waveform + Frequency Focus + 7 Big Knobs!)
// ============================================================================
class FocusCompStage : public StagePanelBase
{
public:
    explicit FocusCompStage(FluxRackAudioProcessor& p)
        : StagePanelBase(p, ModuleId::FocusComp),
          visualWindow(p),
          kThresh(p.getAPVTS(), ParamID::compThresh, "THRESH", Palette::accentComp),
          kRatio(p.getAPVTS(), ParamID::compRatio, "RATIO", Palette::accentComp),
          kKnee(p.getAPVTS(), ParamID::compKnee, "KNEE", Palette::accentComp),
          kAttack(p.getAPVTS(), ParamID::compAttack, "ATTACK", Palette::accentComp),
          kRelease(p.getAPVTS(), ParamID::compRelease, "RELEASE", Palette::accentComp),
          kMakeup(p.getAPVTS(), ParamID::compMakeup, "MAKEUP", Palette::accentGr),
          kMix(p.getAPVTS(), ParamID::compMix, "MIX", Palette::accentComp)
    {
        addAndMakeVisible(visualWindow);
        for (auto* k : { &kThresh, &kRatio, &kKnee, &kAttack, &kRelease, &kMakeup, &kMix })
            addAndMakeVisible(k);
    }

    void updateLiveVisuals() override
    {
        StagePanelBase::updateLiveVisuals();
        visualWindow.updateFromAudio();
    }

    void resized() override
    {
        auto b = layoutStageHeader();
        auto knobRow = b.removeFromBottom(116);
        b.removeFromBottom(6);
        visualWindow.setBounds(b);

        const int w = knobRow.getWidth() / 7;
        for (auto* k : { &kThresh, &kRatio, &kKnee, &kAttack, &kRelease, &kMakeup, &kMix })
            k->setBounds(knobRow.removeFromLeft(w).reduced(4, 2));
    }

private:
    CompressorVisualWindow visualWindow;
    RotaryKnob kThresh, kRatio, kKnee, kAttack, kRelease, kMakeup, kMix;
};

// ============================================================================
// STAGE 3: MODERN GUITAR AMP & DISTORTION (4x Oversampled Tube + Cab IR Loader!)
// ============================================================================
class GuitarAmpStage : public StagePanelBase
{
public:
    explicit GuitarAmpStage(FluxRackAudioProcessor& p)
        : StagePanelBase(p, ModuleId::GuitarAmp),
          kTight(p.getAPVTS(), ParamID::ampTight, "TIGHT", Palette::accentGold),
          kGain(p.getAPVTS(), ParamID::ampGain, "GAIN", Palette::accentAmp),
          kBass(p.getAPVTS(), ParamID::ampBass, "BASS", Palette::accentAmp),
          kMid(p.getAPVTS(), ParamID::ampMid, "MID", Palette::accentAmp),
          kTreble(p.getAPVTS(), ParamID::ampTreble, "TREBLE", Palette::accentAmp),
          kPres(p.getAPVTS(), ParamID::ampPresence, "PRESENCE", Palette::accentGold),
          kSag(p.getAPVTS(), ParamID::ampSag, "TUBE SAG", Palette::accentTotal),
          kMaster(p.getAPVTS(), ParamID::ampMaster, "MASTER", Palette::accentAmp),
          kMix(p.getAPVTS(), ParamID::ampMix, "MIX", Palette::textPrimary)
    {
        modelBox.addItemList(getAmpModelNames(), 1);
        addAndMakeVisible(modelBox);
        modelAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::ampModel, modelBox);

        cabBox.addItemList(getCabTypeNames(), 1);
        addAndMakeVisible(cabBox);
        cabAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::ampCabType, cabBox);

        loadIrBtn.setButtonText("LOAD .WAV IR");
        loadIrBtn.setColour(juce::TextButton::buttonColourId, Palette::accentAmp.withAlpha(0.22f));
        loadIrBtn.setColour(juce::TextButton::textColourOffId, Palette::accentAmp.brighter(0.25f));
        loadIrBtn.setTooltip("Load any third-party .wav or .aiff guitar cabinet Impulse Response");
        loadIrBtn.onClick = [this]()
        {
            irChooser = std::make_unique<juce::FileChooser>("Select Guitar Cabinet Impulse Response (.wav)", juce::File(), "*.wav;*.aif;*.aiff");
            irChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [this](const juce::FileChooser& fc)
                {
                    auto f = fc.getResult();
                    if (f.existsAsFile())
                        processor.loadCustomAmpIr(f);
                });
        };
        addAndMakeVisible(loadIrBtn);

        for (auto* k : { &kTight, &kGain, &kBass, &kMid, &kTreble, &kPres, &kSag, &kMaster, &kMix })
            addAndMakeVisible(k);
    }

    void updateLiveVisuals() override
    {
        StagePanelBase::updateLiveVisuals();
        processor.getAmpModule().copyScope(scopeIn, scopeOut);
        driveAct = processor.getAmpModule().getDriveActivity();
        sagDb    = processor.getAmpModule().getSagDb();
        repaint(vizRect);
    }

    void paint(juce::Graphics& g) override
    {
        StagePanelBase::paint(g);
        auto r = vizRect.toFloat();
        const int halfW = (vizRect.getWidth() - 10) / 2;
        auto leftR  = r.withWidth(static_cast<float>(halfW));
        auto rightR = r.withLeft(leftR.getRight() + 10.0f);

        // Left Visual: Live Harmonic Tube Transfer Curve
        g.setColour(Palette::bgCanvas);
        g.fillRoundedRectangle(leftR, 8.0f);
        g.setColour(Palette::borderSubtle);
        g.drawRoundedRectangle(leftR.reduced(0.5f), 8.0f, 1.0f);

        auto inL = leftR.reduced(12.0f, 16.0f);
        g.setColour(Palette::borderSubtle.withAlpha(0.55f));
        g.drawHorizontalLine(static_cast<int>(inL.getCentreY()), inL.getX(), inL.getRight());
        g.drawVerticalLine(static_cast<int>(inL.getCentreX()), inL.getY(), inL.getBottom());

        const int model = static_cast<int>(std::round(apvts.getRawParameterValue(ParamID::ampModel)->load()));
        const float gainPct = apvts.getRawParameterValue(ParamID::ampGain)->load();

        juce::Path transfer;
        constexpr int steps = 120;
        for (int i = 0; i <= steps; ++i)
        {
            const float xNorm = -1.0f + 2.0f * static_cast<float>(i) / static_cast<float>(steps);
            const float yVal = isActive() ? GuitarAmpModule::evaluateTransferPreview(xNorm, model, gainPct) : xNorm;
            const float px = inL.getX() + (xNorm * 0.5f + 0.5f) * inL.getWidth();
            const float py = inL.getCentreY() - juce::jlimit(-1.0f, 1.0f, yVal) * (inL.getHeight() * 0.45f);
            if (i == 0) transfer.startNewSubPath(px, py);
            else        transfer.lineTo(px, py);
        }
        g.setColour(Palette::accentAmp.withAlpha(0.28f));
        g.strokePath(transfer, juce::PathStrokeType(6.0f));
        g.setColour(Palette::accentAmp.withAlpha(isActive() ? 0.96f : 0.35f));
        g.strokePath(transfer, juce::PathStrokeType(2.2f));

        g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        g.setColour(Palette::textMuted);
        g.drawText("4x OVERSAMPLED TUBE SATURATION CURVE", leftR.reduced(8.0f, 4.0f).withHeight(14.0f), juce::Justification::centredLeft);

        // Right Visual: Live Pre vs Post Distortion Scope + Power Sag & Cab Status
        g.setColour(Palette::bgCanvas);
        g.fillRoundedRectangle(rightR, 8.0f);
        g.setColour(Palette::borderSubtle);
        g.drawRoundedRectangle(rightR.reduced(0.5f), 8.0f, 1.0f);

        auto inR = rightR.reduced(10.0f, 20.0f);
        g.setColour(Palette::borderSubtle.withAlpha(0.45f));
        g.drawHorizontalLine(static_cast<int>(inR.getCentreY()), inR.getX(), inR.getRight());

        juce::Path pIn, pOut;
        for (size_t i = 0; i < scopeIn.size(); ++i)
        {
            const float px = inR.getX() + (static_cast<float>(i) / static_cast<float>(scopeIn.size() - 1)) * inR.getWidth();
            const float y1 = inR.getCentreY() - juce::jlimit(-1.0f, 1.0f, scopeIn[i] * 1.4f) * (inR.getHeight() * 0.42f);
            const float y2 = inR.getCentreY() - juce::jlimit(-1.0f, 1.0f, scopeOut[i] * 1.1f) * (inR.getHeight() * 0.42f);
            if (i == 0) { pIn.startNewSubPath(px, y1); pOut.startNewSubPath(px, y2); }
            else        { pIn.lineTo(px, y1);          pOut.lineTo(px, y2); }
        }
        g.setColour(Palette::textMuted.withAlpha(0.35f));
        g.strokePath(pIn, juce::PathStrokeType(1.1f));
        g.setColour(Palette::accentAmp.withAlpha(0.92f));
        g.strokePath(pOut, juce::PathStrokeType(1.8f));

        g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        g.setColour(Palette::textMuted);
        g.drawText("LIVE DISTORTION SCOPE  |  POWER SAG: " + juce::String(sagDb, 1) + " dB",
                   rightR.reduced(8.0f, 4.0f).withHeight(14.0f), juce::Justification::centredLeft);

        const juce::String irInfo = processor.getAmpModule().isCustomIrLoaded()
            ? ("Custom IR: " + processor.getAmpModule().getCustomIrName())
            : "Built-In Studio Convolution Cab Active";
        g.setColour(Palette::accentGold.withAlpha(0.85f));
        g.drawText(irInfo, rightR.reduced(8.0f, 4.0f).withTop(rightR.getBottom() - 18.0f), juce::Justification::centredRight);
    }

    void resized() override
    {
        auto b = layoutStageHeader();

        // Model + Cabinet IR bar at top of stage
        auto bar = b.removeFromTop(28);
        modelBox.setBounds(bar.removeFromLeft(210).reduced(0, 1));
        bar.removeFromLeft(10);
        cabBox.setBounds(bar.removeFromLeft(185).reduced(0, 1));
        bar.removeFromLeft(8);
        loadIrBtn.setBounds(bar.removeFromLeft(108).reduced(0, 1));

        b.removeFromTop(8);
        auto knobRow = b.removeFromBottom(112);
        b.removeFromBottom(8);
        vizRect = b;

        const int w = knobRow.getWidth() / 9;
        for (auto* k : { &kTight, &kGain, &kBass, &kMid, &kTreble, &kPres, &kSag, &kMaster, &kMix })
            k->setBounds(knobRow.removeFromLeft(w).reduced(2, 2));
    }

private:
    juce::Rectangle<int> vizRect;
    juce::ComboBox modelBox, cabBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modelAttach, cabAttach;
    juce::TextButton loadIrBtn;
    std::unique_ptr<juce::FileChooser> irChooser;

    RotaryKnob kTight, kGain, kBass, kMid, kTreble, kPres, kSag, kMaster, kMix;
    std::array<float, GuitarAmpModule::scopeSize> scopeIn {}, scopeOut {};
    float driveAct = 0.0f, sagDb = 0.0f;
};

// ============================================================================
// STAGE 4: VISUAL DE-ESSER
// ============================================================================
class DeEsserStage : public StagePanelBase
{
public:
    explicit DeEsserStage(FluxRackAudioProcessor& p)
        : StagePanelBase(p, ModuleId::DeEsser),
          kFreq(p.getAPVTS(), ParamID::deessFreq, "SIBILANCE HZ", Palette::accentDeEss),
          kThresh(p.getAPVTS(), ParamID::deessThresh, "THRESH", Palette::accentDeEss),
          kRange(p.getAPVTS(), ParamID::deessRange, "MAX CUT", Palette::accentDeEss)
    {
        listenBtn.setButtonText("LISTEN SIBILANCE");
        listenBtn.setClickingTogglesState(true);
        listenBtn.setColour(juce::TextButton::buttonOnColourId, Palette::accentDeEss.withAlpha(0.32f));
        listenBtn.setColour(juce::TextButton::textColourOnId, Palette::accentDeEss.brighter(0.25f));
        addAndMakeVisible(listenBtn);
        listenAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamID::deessListen, listenBtn);

        for (auto* k : { &kFreq, &kThresh, &kRange }) addAndMakeVisible(k);
    }

    void updateLiveVisuals() override
    {
        StagePanelBase::updateLiveVisuals();
        sibDb = processor.getDeEssModule().getSibilanceLevelDb();
        grDb  = processor.getDeEssModule().getGainReductionDb();
        repaint(vizRect);
    }

    void paint(juce::Graphics& g) override
    {
        StagePanelBase::paint(g);
        auto r = vizRect.toFloat();
        g.setColour(Palette::bgCanvas);
        g.fillRoundedRectangle(r, 8.0f);
        g.setColour(Palette::borderSubtle);
        g.drawRoundedRectangle(r.reduced(0.5f), 8.0f, 1.0f);

        auto inner = r.reduced(20.0f, 18.0f);
        const float freq = apvts.getRawParameterValue(ParamID::deessFreq)->load();
        const float th   = apvts.getRawParameterValue(ParamID::deessThresh)->load();

        g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.setColour(Palette::accentDeEss);
        g.drawText("ACTIVE SIBILANCE BAND: " + juce::String(freq / 1000.0f, 2) + " kHz   |   CUT: " + juce::String(grDb, 1) + " dB",
                   inner.removeFromTop(22.0f), juce::Justification::centredLeft);

        inner.removeFromTop(12.0f);
        auto bar = inner.removeFromTop(38.0f);
        g.setColour(Palette::bgDeep);
        g.fillRoundedRectangle(bar, 6.0f);

        const float sibNorm = juce::jlimit(0.0f, 1.0f, (sibDb + 60.0f) / 60.0f);
        const float thNorm  = juce::jlimit(0.0f, 1.0f, (th + 60.0f) / 60.0f);
        g.setColour(Palette::accentDeEss.withAlpha(0.75f));
        g.fillRoundedRectangle(bar.withWidth(sibNorm * bar.getWidth()).reduced(1.0f, 4.0f), 4.0f);
        g.setColour(Palette::accentGold);
        g.drawLine(bar.getX() + thNorm * bar.getWidth(), bar.getY() - 3.0f, bar.getX() + thNorm * bar.getWidth(), bar.getBottom() + 3.0f, 2.0f);

        inner.removeFromTop(18.0f);
        auto grBar = inner.removeFromTop(24.0f);
        g.setColour(Palette::bgDeep);
        g.fillRoundedRectangle(grBar, 4.0f);
        const float grN = juce::jlimit(0.0f, 1.0f, std::abs(grDb) / 24.0f);
        g.setColour(Palette::accentGr.withAlpha(0.88f));
        g.fillRoundedRectangle(grBar.withLeft(grBar.getRight() - grN * grBar.getWidth()).reduced(1.0f, 2.0f), 3.0f);
        g.setColour(Palette::textPrimary);
        g.drawText("DE-ESSER REDUCTION: " + juce::String(grDb, 1) + " dB", grBar.reduced(8.0f, 0.0f), juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto b = layoutStageHeader();
        auto knobRow = b.removeFromBottom(130);
        b.removeFromBottom(10);
        vizRect = b;

        const int w = knobRow.getWidth() / 4;
        kFreq.setBounds(knobRow.removeFromLeft(w).reduced(10, 4));
        kThresh.setBounds(knobRow.removeFromLeft(w).reduced(10, 4));
        kRange.setBounds(knobRow.removeFromLeft(w).reduced(10, 4));
        listenBtn.setBounds(knobRow.withSizeKeepingCentre(140, 34));
    }

private:
    juce::Rectangle<int> vizRect;
    RotaryKnob kFreq, kThresh, kRange;
    juce::TextButton listenBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> listenAttach;
    float sibDb = -96.0f, grDb = 0.0f;
};

// ============================================================================
// STAGE 5: TOTAL STEADY (Overall Auto-Leveler + Brickwall Limiter)
// ============================================================================
class TotalSteadyStage : public StagePanelBase
{
public:
    explicit TotalSteadyStage(FluxRackAudioProcessor& p)
        : StagePanelBase(p, ModuleId::TotalSteady),
          steadyMeter("STEADY AUTO-LEVELER (+/- dB)", Palette::accentGold, true, 12.0f),
          limitMeter("BRICKWALL LIMITER GR", Palette::accentTotal, false, 18.0f),
          kSteady(p.getAPVTS(), ParamID::totalSteady, "STEADY", Palette::accentGold),
          kDrive(p.getAPVTS(), ParamID::totalDrive, "DRIVE", Palette::accentTotal),
          kCeiling(p.getAPVTS(), ParamID::totalCeiling, "CEILING", Palette::accentTotal),
          kRelease(p.getAPVTS(), ParamID::totalRelease, "RELEASE", Palette::accentGold)
    {
        addAndMakeVisible(steadyMeter);
        addAndMakeVisible(limitMeter);
        for (auto* k : { &kSteady, &kDrive, &kCeiling, &kRelease }) addAndMakeVisible(k);
    }

    void updateLiveVisuals() override
    {
        StagePanelBase::updateLiveVisuals();
        steadyMeter.setValueDb(processor.getTotalModule().getSteadyGainDb());
        limitMeter.setValueDb(processor.getTotalModule().getLimiterGrDb());
    }

    void resized() override
    {
        auto b = layoutStageHeader();
        auto meterBox = b.removeFromTop(88).reduced(16, 12);
        const int halfW = (meterBox.getWidth() - 18) / 2;
        steadyMeter.setBounds(meterBox.removeFromLeft(halfW));
        meterBox.removeFromLeft(18);
        limitMeter.setBounds(meterBox);

        b.removeFromTop(10);
        const int kw = b.getWidth() / 4;
        for (auto* k : { &kSteady, &kDrive, &kCeiling, &kRelease })
            k->setBounds(b.removeFromLeft(kw).reduced(18, 14));
    }

private:
    HorizontalBarMeter steadyMeter, limitMeter;
    RotaryKnob kSteady, kDrive, kCeiling, kRelease;
};

// ============================================================================
// STAGE 6: ECHO DELAY
// ============================================================================
class EchoStage : public StagePanelBase
{
public:
    explicit EchoStage(FluxRackAudioProcessor& p)
        : StagePanelBase(p, ModuleId::EchoDelay),
          kTime(p.getAPVTS(), ParamID::echoTimeMs, "TIME", Palette::accentEcho),
          kFb(p.getAPVTS(), ParamID::echoFeedback, "FEEDBACK", Palette::accentEcho),
          kMix(p.getAPVTS(), ParamID::echoMix, "MIX", Palette::accentEcho),
          kDuck(p.getAPVTS(), ParamID::echoDuck, "DUCKING", Palette::accentEcho),
          kLo(p.getAPVTS(), ParamID::echoLowCut, "LOW CUT", Palette::accentEcho),
          kHi(p.getAPVTS(), ParamID::echoHighCut, "HIGH CUT", Palette::accentEcho)
    {
        addAndMakeVisible(tapViz);

        btnSync.setButtonText("TEMPO SYNC");
        btnSync.setClickingTogglesState(true);
        btnSync.setColour(juce::TextButton::buttonOnColourId, Palette::accentEcho.withAlpha(0.32f));
        btnSync.setColour(juce::TextButton::textColourOnId, Palette::accentEcho.brighter(0.25f));
        addAndMakeVisible(btnSync);
        syncAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamID::echoSync, btnSync);

        btnPP.setButtonText("PING-PONG");
        btnPP.setClickingTogglesState(true);
        btnPP.setColour(juce::TextButton::buttonOnColourId, Palette::accentEcho.withAlpha(0.32f));
        btnPP.setColour(juce::TextButton::textColourOnId, Palette::accentEcho.brighter(0.25f));
        addAndMakeVisible(btnPP);
        ppAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamID::echoPingPong, btnPP);

        divBox.addItemList(getSyncDivisionNames(), 1);
        addAndMakeVisible(divBox);
        divAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::echoSyncDiv, divBox);

        for (auto* k : { &kTime, &kFb, &kMix, &kDuck, &kLo, &kHi }) addAndMakeVisible(k);
    }

    void updateLiveVisuals() override
    {
        StagePanelBase::updateLiveVisuals();
        const bool isSync = apvts.getRawParameterValue(ParamID::echoSync)->load() > 0.5f;
        kTime.setVisible(!isSync);
        divBox.setVisible(isSync);

        tapViz.setState(processor.getEchoModule().getActiveDelayMs(),
                        apvts.getRawParameterValue(ParamID::echoFeedback)->load(),
                        apvts.getRawParameterValue(ParamID::echoMix)->load(),
                        apvts.getRawParameterValue(ParamID::echoPingPong)->load() > 0.5f,
                        processor.getEchoModule().getWetLevelDb(),
                        !isActive());
    }

    void resized() override
    {
        auto b = layoutStageHeader();
        auto topBar = b.removeFromTop(28);
        btnSync.setBounds(topBar.removeFromLeft(110).reduced(0, 1));
        topBar.removeFromLeft(8);
        btnPP.setBounds(topBar.removeFromLeft(110).reduced(0, 1));

        b.removeFromTop(8);
        auto knobRow = b.removeFromBottom(122);
        b.removeFromBottom(10);
        tapViz.setBounds(b);

        const int w = knobRow.getWidth() / 6;
        auto timeSlot = knobRow.removeFromLeft(w).reduced(6, 4);
        kTime.setBounds(timeSlot);
        divBox.setBounds(timeSlot.withSizeKeepingCentre(juce::jmin(110, timeSlot.getWidth()), 28));

        for (auto* k : { &kFb, &kMix, &kDuck, &kLo, &kHi })
            k->setBounds(knobRow.removeFromLeft(w).reduced(6, 4));
    }

private:
    EchoTapVisualizer tapViz;
    juce::TextButton btnSync, btnPP;
    juce::ComboBox divBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> syncAttach, ppAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> divAttach;
    RotaryKnob kTime, kFb, kMix, kDuck, kLo, kHi;
};

// ============================================================================
// STAGE 7: SPACE REVERB (Lush Decay Envelope Visualizer + Plate / Room / Hall)
// ============================================================================
class ReverbStage : public StagePanelBase
{
public:
    explicit ReverbStage(FluxRackAudioProcessor& p)
        : StagePanelBase(p, ModuleId::Reverb),
          kDecay(p.getAPVTS(), ParamID::revDecay, "DECAY", Palette::accentReverb),
          kPre(p.getAPVTS(), ParamID::revPreDelay, "PRE-DELAY", Palette::accentReverb),
          kDamp(p.getAPVTS(), ParamID::revDamping, "DAMPING", Palette::accentReverb),
          kLo(p.getAPVTS(), ParamID::revLowCut, "LOW CUT", Palette::accentReverb),
          kWidth(p.getAPVTS(), ParamID::revWidth, "WIDTH", Palette::accentReverb),
          kDuck(p.getAPVTS(), ParamID::revDuck, "DUCKING", Palette::accentReverb),
          kMix(p.getAPVTS(), ParamID::revMix, "MIX", Palette::accentReverb)
    {
        modeBox.addItemList(getReverbModeNames(), 1);
        addAndMakeVisible(modeBox);
        modeAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamID::revMode, modeBox);

        for (auto* k : { &kDecay, &kPre, &kDamp, &kLo, &kWidth, &kDuck, &kMix }) addAndMakeVisible(k);
    }

    void updateLiveVisuals() override
    {
        StagePanelBase::updateLiveVisuals();
        wetDb = processor.getRevModule().getWetLevelDb();
        repaint(vizRect);
    }

    void paint(juce::Graphics& g) override
    {
        StagePanelBase::paint(g);
        auto r = vizRect.toFloat();
        g.setColour(Palette::bgCanvas);
        g.fillRoundedRectangle(r, 8.0f);
        g.setColour(Palette::borderSubtle);
        g.drawRoundedRectangle(r.reduced(0.5f), 8.0f, 1.0f);

        auto inner = r.reduced(14.0f, 18.0f);
        const float decay = apvts.getRawParameterValue(ParamID::revDecay)->load();
        const float preMs = apvts.getRawParameterValue(ParamID::revPreDelay)->load();
        const float mix   = apvts.getRawParameterValue(ParamID::revMix)->load() * 0.01f;
        const float act   = juce::jlimit(0.0f, 1.0f, (wetDb + 54.0f) / 48.0f);

        const float maxSec = 6.0f;
        const float preX = inner.getX() + juce::jlimit(0.0f, 0.25f, (preMs * 0.001f) / maxSec * 4.0f) * inner.getWidth();

        // Dry impulse marker
        g.setColour(Palette::textPrimary.withAlpha(0.8f));
        g.fillRoundedRectangle(inner.getX(), inner.getY() + 6.0f, 3.5f, inner.getHeight() - 12.0f, 1.5f);

        // Exponential decay reverb tail envelope
        juce::Path envFill, envLine;
        envFill.startNewSubPath(preX, inner.getBottom());
        constexpr int steps = 120;
        for (int i = 0; i <= steps; ++i)
        {
            const float u = static_cast<float>(i) / static_cast<float>(steps);
            const float tSec = u * maxSec;
            const float amp = std::exp(-3.2f * tSec / juce::jmax(0.2f, decay)) * (0.45f + 0.55f * mix);
            const float px = preX + u * (inner.getRight() - preX);
            const float py = inner.getBottom() - amp * (inner.getHeight() * 0.85f);
            if (i == 0) envLine.startNewSubPath(px, py);
            else        envLine.lineTo(px, py);
            envFill.lineTo(px, py);
        }
        envFill.lineTo(inner.getRight(), inner.getBottom());
        envFill.closeSubPath();

        juce::ColourGradient tailGrad(Palette::accentReverb.withAlpha(0.32f + 0.2f * act), preX, inner.getY(),
                                      Palette::accentReverb.withAlpha(0.03f), inner.getRight(), inner.getBottom(), false);
        g.setGradientFill(tailGrad);
        g.fillPath(envFill);
        g.setColour(Palette::accentReverb.withAlpha(isActive() ? 0.95f : 0.35f));
        g.strokePath(envLine, juce::PathStrokeType(2.0f));

        g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        g.setColour(Palette::textMuted);
        g.drawText("PRE-DELAY: " + juce::String(preMs, 0) + " ms   |   DECAY: " + juce::String(decay, 2) + " s",
                   r.reduced(10.0f, 4.0f).withHeight(14.0f), juce::Justification::centredRight);
    }

    void resized() override
    {
        auto b = layoutStageHeader();
        auto topBar = b.removeFromTop(28);
        modeBox.setBounds(topBar.removeFromLeft(165).reduced(0, 1));
        b.removeFromTop(8);

        auto knobRow = b.removeFromBottom(116);
        b.removeFromBottom(8);
        vizRect = b;

        const int w = knobRow.getWidth() / 7;
        for (auto* k : { &kDecay, &kPre, &kDamp, &kLo, &kWidth, &kDuck, &kMix })
            k->setBounds(knobRow.removeFromLeft(w).reduced(4, 2));
    }

private:
    juce::Rectangle<int> vizRect;
    juce::ComboBox modeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAttach;
    RotaryKnob kDecay, kPre, kDamp, kLo, kWidth, kDuck, kMix;
    float wetDb = -96.0f;
};

} // namespace flux
