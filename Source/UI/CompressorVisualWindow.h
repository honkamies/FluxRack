#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../Parameters.h"
#include "../PluginProcessor.h"
#include "FluxLookAndFeel.h"
#include <array>
#include <cmath>

namespace flux
{

class CompressorVisualWindow : public juce::Component
{
public:
    enum class ViewMode { Split = 0, WaveformOnly = 1, SpectrumOnly = 2 };

    explicit CompressorVisualWindow(FluxRackAudioProcessor& proc)
        : processor(proc),
          apvts(proc.getAPVTS()),
          fft(fftOrder),
          hannWindow(fftSize, juce::dsp::WindowingFunction<float>::hann)
    {
        auto setupModeBtn = [this](juce::TextButton& btn, const juce::String& text, ViewMode mode)
        {
            btn.setButtonText(text);
            btn.setClickingTogglesState(false);
            btn.onClick = [this, mode]() { setViewMode(mode); };
            addAndMakeVisible(btn);
        };

        setupModeBtn(btnSplit,    "SPLIT VIEW", ViewMode::Split);
        setupModeBtn(btnWave,     "WAVEFORM",   ViewMode::WaveformOnly);
        setupModeBtn(btnSpectrum, "SPECTRUM",   ViewMode::SpectrumOnly);

        btnSolo.setButtonText("SOLO BAND");
        btnSolo.setClickingTogglesState(true);
        btnSolo.setColour(juce::TextButton::buttonOnColourId, Palette::accentGr.withAlpha(0.32f));
        btnSolo.setColour(juce::TextButton::textColourOnId, Palette::accentGr.brighter(0.25f));
        btnSolo.setTooltip("Audition only the selected frequency band being compressed");
        addAndMakeVisible(btnSolo);
        soloAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamID::compBandSolo, btnSolo);

        btnFullBand.setButtonText("FULL BAND");
        btnFullBand.onClick = [this]() { resetFullBand(); };
        btnFullBand.setTooltip("Reset frequency focus window to full spectrum (20 Hz - 20 kHz)");
        addAndMakeVisible(btnFullBand);

        smoothedPreMagDb.fill(-84.0f);
        smoothedPostMagDb.fill(-84.0f);

        setViewMode(ViewMode::Split);
    }

    void setViewMode(ViewMode m)
    {
        viewMode = m;
        auto styleBtn = [](juce::TextButton& b, bool active)
        {
            b.setToggleState(active, juce::dontSendNotification);
            b.setColour(juce::TextButton::buttonColourId, active ? Palette::accentComp.withAlpha(0.24f) : Palette::bgPanelLight);
            b.setColour(juce::TextButton::textColourOffId, active ? Palette::accentComp.brighter(0.2f) : Palette::textMuted);
        };
        styleBtn(btnSplit,    viewMode == ViewMode::Split);
        styleBtn(btnWave,     viewMode == ViewMode::WaveformOnly);
        styleBtn(btnSpectrum, viewMode == ViewMode::SpectrumOnly);
        resized();
        repaint();
    }

    void updateFromAudio()
    {
        // Copy scrolling dynamics history
        processor.getCompModule().getHistoryBuffer().copyOrdered(historyFrames);

        // Compute smoothed FFT magnitudes for pre & post compression spectrum
        if (viewMode != ViewMode::WaveformOnly)
        {
            processor.getCompModule().getSpectrumFifo().copyLatestWindow(preTimeBuf, postTimeBuf);
            computeSpectrum(preTimeBuf, smoothedPreMagDb);
            computeSpectrum(postTimeBuf, smoothedPostMagDb);
        }

        repaint();
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(10, 8);
        headerBounds = area.removeFromTop(28);

        auto hdrRight = headerBounds;
        btnFullBand.setBounds(hdrRight.removeFromRight(76).reduced(2, 2));
        btnSolo.setBounds(hdrRight.removeFromRight(82).reduced(2, 2));
        hdrRight.removeFromRight(8);
        btnSpectrum.setBounds(hdrRight.removeFromRight(74).reduced(2, 2));
        btnWave.setBounds(hdrRight.removeFromRight(74).reduced(2, 2));
        btnSplit.setBounds(hdrRight.removeFromRight(74).reduced(2, 2));

        area.removeFromTop(6);

        if (viewMode == ViewMode::Split)
        {
            const int gap = 10;
            const int halfW = (area.getWidth() - gap) / 2;
            waveBounds = area.removeFromLeft(halfW);
            area.removeFromLeft(gap);
            specBounds = area;
        }
        else if (viewMode == ViewMode::WaveformOnly)
        {
            waveBounds = area;
            specBounds = {};
        }
        else
        {
            waveBounds = {};
            specBounds = area;
        }
    }

    void paint(juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();

        // Outer glass card frame
        juce::ColourGradient bgGrad(Palette::bgPanel.brighter(0.03f), 0.0f, 0.0f,
                                    Palette::bgPanel.darker(0.12f), 0.0f, b.getHeight(), false);
        g.setGradientFill(bgGrad);
        g.fillRoundedRectangle(b, 10.0f);

        g.setColour(Palette::borderBright.withAlpha(0.75f));
        g.drawRoundedRectangle(b.reduced(0.5f), 10.0f, 1.1f);

        // Header title + live pills
        auto hdr = headerBounds.toFloat();
        g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        g.setColour(Palette::accentComp);
        g.drawText("COMPRESSOR VISUAL WINDOW", hdr.removeFromLeft(185.0f), juce::Justification::centredLeft);

        // Live parameter badges
        const float threshDb = getParamValue(ParamID::compThresh, -20.0f);
        const float lowF     = getParamValue(ParamID::compLowFreq, 20.0f);
        const float highF    = getParamValue(ParamID::compHighFreq, 20000.0f);
        const float grDb     = processor.getCompModule().getCurrentGrDb();

        auto drawPill = [&](float x, const juce::String& txt, juce::Colour col) -> float
        {
            const float w = 8.0f + static_cast<float>(txt.length()) * 6.3f;
            auto r = juce::Rectangle<float>(x, hdr.getY() + 4.0f, w, hdr.getHeight() - 8.0f);
            g.setColour(col.withAlpha(0.14f));
            g.fillRoundedRectangle(r, 4.0f);
            g.setColour(col.withAlpha(0.5f));
            g.drawRoundedRectangle(r, 4.0f, 0.8f);
            g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
            g.setColour(col.brighter(0.25f));
            g.drawText(txt, r, juce::Justification::centred);
            return x + w + 6.0f;
        };

        float px = hdr.getX();
        px = drawPill(px, "THRESH " + juce::String(threshDb, 1) + " dB", Palette::accentComp);
        const bool isFull = (lowF <= 23.0f && highF >= 19500.0f);
        const juce::String bandTxt = isFull ? "BAND: FULL" : (formatHz(lowF) + " - " + formatHz(highF));
        px = drawPill(px, bandTxt, isFull ? Palette::textMuted : Palette::accentComp);
        drawPill(px, "GR " + juce::String(grDb, 1) + " dB", std::abs(grDb) > 0.3f ? Palette::accentGr : Palette::textMuted);

        if (!waveBounds.isEmpty())
            paintWaveformPanel(g, waveBounds.toFloat());

        if (!specBounds.isEmpty())
            paintSpectrumPanel(g, specBounds.toFloat());
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        const auto pos = e.position;
        if (!waveBounds.isEmpty() && waveBounds.toFloat().contains(pos))
        {
            const float threshY = dbToWaveY(getParamValue(ParamID::compThresh, -20.0f), waveBounds.toFloat());
            if (std::abs(pos.y - threshY) < 10.0f)
                setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
            else
                setMouseCursor(juce::MouseCursor::PointingHandCursor);
            return;
        }

        if (!specBounds.isEmpty() && specBounds.toFloat().contains(pos))
        {
            const auto hit = hitTestSpectrum(pos, specBounds.toFloat());
            if (hit == DragMode::LowFreq || hit == DragMode::HighFreq)
                setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
            else if (hit == DragMode::MoveBand)
                setMouseCursor(juce::MouseCursor::DraggingHandCursor);
            else
                setMouseCursor(juce::MouseCursor::NormalCursor);
            return;
        }

        setMouseCursor(juce::MouseCursor::NormalCursor);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        dragMode = DragMode::None;
        const auto pos = e.position;

        if (!waveBounds.isEmpty() && waveBounds.toFloat().contains(pos))
        {
            dragMode = DragMode::Threshold;
            if (auto* p = apvts.getParameter(ParamID::compThresh))
                p->beginChangeGesture();
            applyThresholdDrag(pos.y);
            return;
        }

        if (!specBounds.isEmpty() && specBounds.toFloat().contains(pos))
        {
            dragMode = hitTestSpectrum(pos, specBounds.toFloat());
            if (dragMode == DragMode::LowFreq)
            {
                if (auto* p = apvts.getParameter(ParamID::compLowFreq)) p->beginChangeGesture();
                applyLowFreqDrag(pos.x);
            }
            else if (dragMode == DragMode::HighFreq)
            {
                if (auto* p = apvts.getParameter(ParamID::compHighFreq)) p->beginChangeGesture();
                applyHighFreqDrag(pos.x);
            }
            else if (dragMode == DragMode::MoveBand)
            {
                dragStartX = pos.x;
                dragStartLowFreq = getParamValue(ParamID::compLowFreq, 20.0f);
                dragStartHighFreq = getParamValue(ParamID::compHighFreq, 20000.0f);
                if (auto* p = apvts.getParameter(ParamID::compLowFreq)) p->beginChangeGesture();
                if (auto* p = apvts.getParameter(ParamID::compHighFreq)) p->beginChangeGesture();
            }
        }
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (dragMode == DragMode::Threshold)
            applyThresholdDrag(e.position.y);
        else if (dragMode == DragMode::LowFreq)
            applyLowFreqDrag(e.position.x);
        else if (dragMode == DragMode::HighFreq)
            applyHighFreqDrag(e.position.x);
        else if (dragMode == DragMode::MoveBand)
            applyMoveBandDrag(e.position.x);
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        if (dragMode == DragMode::Threshold)
        {
            if (auto* p = apvts.getParameter(ParamID::compThresh)) p->endChangeGesture();
        }
        else if (dragMode == DragMode::LowFreq)
        {
            if (auto* p = apvts.getParameter(ParamID::compLowFreq)) p->endChangeGesture();
        }
        else if (dragMode == DragMode::HighFreq)
        {
            if (auto* p = apvts.getParameter(ParamID::compHighFreq)) p->endChangeGesture();
        }
        else if (dragMode == DragMode::MoveBand)
        {
            if (auto* p = apvts.getParameter(ParamID::compLowFreq)) p->endChangeGesture();
            if (auto* p = apvts.getParameter(ParamID::compHighFreq)) p->endChangeGesture();
        }
        dragMode = DragMode::None;
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        if (!specBounds.isEmpty() && specBounds.toFloat().contains(e.position))
        {
            resetFullBand();
        }
        else if (!waveBounds.isEmpty() && waveBounds.toFloat().contains(e.position))
        {
            setParamValue(ParamID::compThresh, -20.0f);
        }
    }

    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (!waveBounds.isEmpty() && waveBounds.toFloat().contains(e.position))
        {
            // Scroll wheel over waveform smoothly adjusts Ratio!
            const float curRatio = getParamValue(ParamID::compRatio, 4.0f);
            const float nextRatio = juce::jlimit(1.0f, 20.0f, curRatio + wheel.deltaY * 2.5f);
            setParamValue(ParamID::compRatio, nextRatio);
        }
        else if (!specBounds.isEmpty() && specBounds.toFloat().contains(e.position))
        {
            // Scroll wheel over spectrum widens/narrows the frequency focus window!
            const float lowF = getParamValue(ParamID::compLowFreq, 20.0f);
            const float highF = getParamValue(ParamID::compHighFreq, 20000.0f);
            const float factor = std::pow(1.22f, wheel.deltaY);
            const float newLow = juce::jlimit(20.0f, highF * 0.7f, lowF / factor);
            const float newHigh = juce::jlimit(newLow * 1.3f, 20000.0f, highF * factor);
            setParamValue(ParamID::compLowFreq, newLow);
            setParamValue(ParamID::compHighFreq, newHigh);
        }
    }

private:
    static constexpr int fftOrder = 11;
    static constexpr size_t fftSize = 1u << fftOrder; // 2048
    static constexpr size_t numBins = fftSize / 2;

    enum class DragMode { None, Threshold, LowFreq, HighFreq, MoveBand };

    float getParamValue(const char* id, float fallback) const noexcept
    {
        if (auto* v = apvts.getRawParameterValue(id))
            return v->load(std::memory_order_relaxed);
        return fallback;
    }

    void setParamValue(const char* id, float val)
    {
        if (auto* p = apvts.getParameter(id))
            p->setValueNotifyingHost(p->convertTo0to1(val));
    }

    void resetFullBand()
    {
        setParamValue(ParamID::compLowFreq, 20.0f);
        setParamValue(ParamID::compHighFreq, 20000.0f);
    }

    static juce::String formatHz(float hz)
    {
        if (hz >= 1000.0f) return juce::String(hz / 1000.0f, 1) + "k";
        return juce::String(static_cast<int>(std::round(hz))) + " Hz";
    }

    // Coordinate conversions for Waveform canvas (-60 dB to 0 dB)
    static float dbToWaveY(float db, juce::Rectangle<float> r) noexcept
    {
        const float norm = juce::jlimit(0.0f, 1.0f, (db + 60.0f) / 60.0f);
        return r.getBottom() - norm * r.getHeight();
    }

    static float waveYToDb(float y, juce::Rectangle<float> r) noexcept
    {
        const float norm = juce::jlimit(0.0f, 1.0f, (r.getBottom() - y) / juce::jmax(1.0f, r.getHeight()));
        return -60.0f + norm * 60.0f;
    }

    // Coordinate conversions for Logarithmic Frequency Spectrum (20 Hz to 20,000 Hz)
    static float freqToSpecX(float hz, juce::Rectangle<float> r) noexcept
    {
        const float clamped = juce::jlimit(20.0f, 20000.0f, hz);
        const float norm = std::log10(clamped / 20.0f) / 3.0f; // log10(20000/20) = 3.0
        return r.getX() + norm * r.getWidth();
    }

    static float specXToFreq(float x, juce::Rectangle<float> r) noexcept
    {
        const float norm = juce::jlimit(0.0f, 1.0f, (x - r.getX()) / juce::jmax(1.0f, r.getWidth()));
        return 20.0f * std::pow(10.0f, norm * 3.0f);
    }

    DragMode hitTestSpectrum(juce::Point<float> pos, juce::Rectangle<float> r) const noexcept
    {
        const float xLow  = freqToSpecX(getParamValue(ParamID::compLowFreq, 20.0f), r);
        const float xHigh = freqToSpecX(getParamValue(ParamID::compHighFreq, 20000.0f), r);

        if (std::abs(pos.x - xLow) <= 10.0f)
            return DragMode::LowFreq;
        if (std::abs(pos.x - xHigh) <= 10.0f)
            return DragMode::HighFreq;
        if (pos.x > xLow + 10.0f && pos.x < xHigh - 10.0f)
            return DragMode::MoveBand;
        // Clicking outside moves nearest handle
        return (std::abs(pos.x - xLow) < std::abs(pos.x - xHigh)) ? DragMode::LowFreq : DragMode::HighFreq;
    }

    void applyThresholdDrag(float y)
    {
        if (waveBounds.isEmpty()) return;
        const float db = juce::jlimit(-60.0f, 0.0f, waveYToDb(y, waveBounds.toFloat()));
        setParamValue(ParamID::compThresh, db);
    }

    void applyLowFreqDrag(float x)
    {
        if (specBounds.isEmpty()) return;
        const float highF = getParamValue(ParamID::compHighFreq, 20000.0f);
        const float freq = juce::jlimit(20.0f, juce::jmin(16000.0f, highF * 0.8f), specXToFreq(x, specBounds.toFloat()));
        setParamValue(ParamID::compLowFreq, freq);
    }

    void applyHighFreqDrag(float x)
    {
        if (specBounds.isEmpty()) return;
        const float lowF = getParamValue(ParamID::compLowFreq, 20.0f);
        const float freq = juce::jlimit(juce::jmax(60.0f, lowF * 1.25f), 20000.0f, specXToFreq(x, specBounds.toFloat()));
        setParamValue(ParamID::compHighFreq, freq);
    }

    void applyMoveBandDrag(float x)
    {
        if (specBounds.isEmpty()) return;
        const float rW = juce::jmax(1.0f, specBounds.toFloat().getWidth());
        const float deltaDecades = ((x - dragStartX) / rW) * 3.0f;
        const float mul = std::pow(10.0f, deltaDecades);

        float newLow = dragStartLowFreq * mul;
        float newHigh = dragStartHighFreq * mul;
        const float ratioSpan = dragStartHighFreq / juce::jmax(20.0f, dragStartLowFreq);

        if (newLow < 20.0f)
        {
            newLow = 20.0f;
            newHigh = juce::jmin(20000.0f, newLow * ratioSpan);
        }
        if (newHigh > 20000.0f)
        {
            newHigh = 20000.0f;
            newLow = juce::jmax(20.0f, newHigh / ratioSpan);
        }

        setParamValue(ParamID::compLowFreq, newLow);
        setParamValue(ParamID::compHighFreq, newHigh);
    }

    void computeSpectrum(const std::array<float, fftSize>& timeBuf, std::array<float, numBins>& smoothedDb)
    {
        fftWorkBuf.fill(0.0f);
        std::copy(timeBuf.begin(), timeBuf.end(), fftWorkBuf.begin());
        hannWindow.multiplyWithWindowingTable(fftWorkBuf.data(), fftSize);
        fft.performFrequencyOnlyForwardTransform(fftWorkBuf.data(), true);

        const float normScale = 2.0f / static_cast<float>(fftSize);
        for (size_t i = 0; i < numBins; ++i)
        {
            const float mag = fftWorkBuf[i] * normScale;
            const float db = juce::jlimit(-84.0f, 6.0f, linearToDbSafe(mag, -84.0f) + 6.0f);
            const float coeff = (db > smoothedDb[i]) ? 0.55f : 0.16f;
            smoothedDb[i] += (db - smoothedDb[i]) * coeff;
        }
    }

    void paintWaveformPanel(juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.saveState();
        g.setColour(Palette::bgCanvas);
        g.fillRoundedRectangle(r, 8.0f);
        g.setColour(Palette::borderSubtle);
        g.drawRoundedRectangle(r.reduced(0.5f), 8.0f, 1.0f);

        juce::Path clipPath;
        clipPath.addRoundedRectangle(r.reduced(1.0f), 7.5f);
        g.reduceClipRegion(clipPath);

        const float threshDb = getParamValue(ParamID::compThresh, -20.0f);
        const float ratio    = getParamValue(ParamID::compRatio, 4.0f);
        const float kneeDb   = getParamValue(ParamID::compKnee, 6.0f);
        const bool  bypassed = getParamValue(ParamID::compBypass, 0.0f) > 0.5f;

        // 1. Horizontal dB grid lines
        g.setFont(juce::FontOptions(9.0f));
        for (float db : { -6.0f, -12.0f, -24.0f, -36.0f, -48.0f })
        {
            const float y = dbToWaveY(db, r);
            g.setColour(Palette::borderSubtle.withAlpha(0.5f));
            g.drawHorizontalLine(static_cast<int>(y), r.getX(), r.getRight());
            g.setColour(Palette::textDim);
            g.drawText(juce::String(static_cast<int>(db)) + " dB",
                       juce::Rectangle<float>(r.getX() + 5.0f, y - 6.0f, 34.0f, 12.0f),
                       juce::Justification::centredLeft);
        }

        // 2. Highlighted "Compression Zone" above Threshold (visually shows what gets squashed!)
        const float threshY = dbToWaveY(threshDb, r);
        const float halfKnee = kneeDb * 0.5f;
        const float kneeBotY = dbToWaveY(threshDb - halfKnee, r);
        const float zoneAlpha = bypassed ? 0.06f : 1.0f;

        {
            juce::ColourGradient compZoneGrad(Palette::accentGr.withAlpha(0.24f * zoneAlpha), r.getX(), r.getY(),
                                              Palette::accentGr.withAlpha(0.08f * zoneAlpha), r.getX(), threshY, false);
            g.setGradientFill(compZoneGrad);
            g.fillRect(r.withBottom(threshY));

            // Soft knee feather below threshold
            if (kneeDb > 0.5f)
            {
                juce::ColourGradient kneeGrad(Palette::accentGr.withAlpha(0.08f * zoneAlpha), r.getX(), threshY,
                                              Palette::accentGr.withAlpha(0.0f), r.getX(), kneeBotY, false);
                g.setGradientFill(kneeGrad);
                g.fillRect(juce::Rectangle<float>(r.getX(), threshY, r.getWidth(), juce::jmax(1.0f, kneeBotY - threshY)));
            }
        }

        // 3. Scrolling Pre-Compression Waveform (translucent blue-white) & Post-Compression Waveform (cyan)
        juce::Path preFill, postLine, postFill, grLine, grFill;
        const size_t N = historyFrames.size();
        const float stepX = r.getWidth() / static_cast<float>(N - 1);

        preFill.startNewSubPath(r.getX(), r.getBottom());
        postFill.startNewSubPath(r.getX(), r.getBottom());
        grFill.startNewSubPath(r.getX(), r.getY());

        for (size_t i = 0; i < N; ++i)
        {
            const float x = r.getX() + static_cast<float>(i) * stepX;
            const float yIn  = dbToWaveY(historyFrames[i].inputDb, r);
            const float yOut = dbToWaveY(historyFrames[i].outputDb, r);
            // Map GR (0..-30 dB) descending from top
            const float grNorm = juce::jlimit(0.0f, 1.0f, std::abs(historyFrames[i].grDb) / 30.0f);
            const float yGr = r.getY() + grNorm * (r.getHeight() * 0.65f);

            preFill.lineTo(x, yIn);
            postFill.lineTo(x, yOut);
            grFill.lineTo(x, yGr);

            if (i == 0)
            {
                postLine.startNewSubPath(x, yOut);
                grLine.startNewSubPath(x, yGr);
            }
            else
            {
                postLine.lineTo(x, yOut);
                grLine.lineTo(x, yGr);
            }
        }

        preFill.lineTo(r.getRight(), r.getBottom());
        preFill.closeSubPath();
        postFill.lineTo(r.getRight(), r.getBottom());
        postFill.closeSubPath();
        grFill.lineTo(r.getRight(), r.getY());
        grFill.closeSubPath();

        // Pre-compression input peaks (shows original sound sticking into the compression zone!)
        g.setColour(Palette::textPrimary.withAlpha(0.16f));
        g.fillPath(preFill);

        // Post-compression output waveform
        juce::ColourGradient outGrad(Palette::accentComp.withAlpha(0.32f), r.getX(), r.getY(),
                                     Palette::accentComp.withAlpha(0.04f), r.getX(), r.getBottom(), false);
        g.setGradientFill(outGrad);
        g.fillPath(postFill);

        g.setColour(Palette::accentComp.withAlpha(bypassed ? 0.35f : 0.92f));
        g.strokePath(postLine, juce::PathStrokeType(1.6f));

        // Gain Reduction trace descending from top in glowing coral-amber
        if (!bypassed)
        {
            g.setColour(Palette::accentGr.withAlpha(0.18f));
            g.fillPath(grFill);
            g.setColour(Palette::accentGr.withAlpha(0.95f));
            g.strokePath(grLine, juce::PathStrokeType(1.8f));
        }

        // 4. Draggable Threshold Line + Interactive Handle Pill
        g.setColour(Palette::accentGr.withAlpha(bypassed ? 0.3f : 0.9f));
        const float dashes[] = { 5.0f, 3.0f };
        g.drawDashedLine(juce::Line<float>(r.getX(), threshY, r.getRight(), threshY), dashes, 2, 1.5f);

        auto handleRect = juce::Rectangle<float>(r.getX() + 44.0f, threshY - 9.0f, 118.0f, 18.0f);
        g.setColour(Palette::bgPanel.withAlpha(0.92f));
        g.fillRoundedRectangle(handleRect, 5.0f);
        g.setColour(Palette::accentGr.withAlpha(0.85f));
        g.drawRoundedRectangle(handleRect, 5.0f, 1.1f);
        g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        g.setColour(Palette::textPrimary);
        g.drawText("DRAG THRESH " + juce::String(threshDb, 1) + " dB", handleRect, juce::Justification::centred);

        // 5. Mini Transfer Curve Overlay (bottom-right corner)
        const float insetSize = juce::jmin(92.0f, r.getHeight() * 0.48f);
        auto curveBox = juce::Rectangle<float>(r.getRight() - insetSize - 8.0f,
                                               r.getBottom() - insetSize - 8.0f,
                                               insetSize, insetSize);
        paintTransferCurveInset(g, curveBox, threshDb, ratio, kneeDb, bypassed);

        // Panel caption top-right
        g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        g.setColour(Palette::textMuted.withAlpha(0.85f));
        g.drawText("LIVE DYNAMICS & COMPRESSION ZONE  (Wheel: Ratio)",
                   juce::Rectangle<float>(r.getX() + 8.0f, r.getY() + 4.0f, r.getWidth() - 16.0f, 14.0f),
                   juce::Justification::centredRight);

        g.restoreState();
    }

    void paintTransferCurveInset(juce::Graphics& g, juce::Rectangle<float> box,
                                 float threshDb, float ratio, float kneeDb, bool bypassed)
    {
        g.setColour(Palette::bgDeep.withAlpha(0.86f));
        g.fillRoundedRectangle(box, 6.0f);
        g.setColour(Palette::borderBright.withAlpha(0.75f));
        g.drawRoundedRectangle(box, 6.0f, 1.0f);

        auto inner = box.reduced(6.0f);

        // 1:1 diagonal reference
        g.setColour(Palette::textDim.withAlpha(0.55f));
        g.drawLine(inner.getX(), inner.getBottom(), inner.getRight(), inner.getY(), 1.0f);

        // Soft-knee transfer curve (-60..0 dB)
        juce::Path curve;
        constexpr int steps = 48;
        for (int i = 0; i <= steps; ++i)
        {
            const float norm = static_cast<float>(i) / static_cast<float>(steps);
            const float inDb = -60.0f + norm * 60.0f;
            const float gr   = bypassed ? 0.0f : FocusCompModule::computeGainReductionDb(inDb, threshDb, ratio, kneeDb);
            const float outDb = juce::jlimit(-60.0f, 0.0f, inDb + gr);

            const float px = inner.getX() + norm * inner.getWidth();
            const float py = inner.getBottom() - ((outDb + 60.0f) / 60.0f) * inner.getHeight();
            if (i == 0) curve.startNewSubPath(px, py);
            else        curve.lineTo(px, py);
        }
        g.setColour(Palette::accentComp.withAlpha(bypassed ? 0.35f : 0.95f));
        g.strokePath(curve, juce::PathStrokeType(1.8f));

        // Live bouncing signal ball on transfer curve
        const float liveIn = juce::jlimit(-60.0f, 0.0f, processor.getCompModule().getCurrentInputDb());
        const float liveGr = bypassed ? 0.0f : FocusCompModule::computeGainReductionDb(liveIn, threshDb, ratio, kneeDb);
        const float liveOut = juce::jlimit(-60.0f, 0.0f, liveIn + liveGr);
        const float bx = inner.getX() + ((liveIn + 60.0f) / 60.0f) * inner.getWidth();
        const float by = inner.getBottom() - ((liveOut + 60.0f) / 60.0f) * inner.getHeight();

        g.setColour(Palette::accentGr.withAlpha(0.35f));
        g.fillEllipse(bx - 5.5f, by - 5.5f, 11.0f, 11.0f);
        g.setColour(Palette::accentGr);
        g.fillEllipse(bx - 3.0f, by - 3.0f, 6.0f, 6.0f);

        g.setFont(juce::FontOptions(8.5f, juce::Font::bold));
        g.setColour(Palette::textMuted);
        g.drawText(juce::String(ratio, 1) + ":1", inner.withHeight(10.0f), juce::Justification::centredLeft);
    }

    void paintSpectrumPanel(juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.saveState();
        g.setColour(Palette::bgCanvas);
        g.fillRoundedRectangle(r, 8.0f);
        g.setColour(Palette::borderSubtle);
        g.drawRoundedRectangle(r.reduced(0.5f), 8.0f, 1.0f);

        juce::Path clipPath;
        clipPath.addRoundedRectangle(r.reduced(1.0f), 7.5f);
        g.reduceClipRegion(clipPath);

        const float lowF     = getParamValue(ParamID::compLowFreq, 20.0f);
        const float highF    = getParamValue(ParamID::compHighFreq, 20000.0f);
        const bool  bypassed = getParamValue(ParamID::compBypass, 0.0f) > 0.5f;
        const bool  soloed   = getParamValue(ParamID::compBandSolo, 0.0f) > 0.5f;
        const double sr      = processor.getCurrentSampleRate();

        // 1. Vertical logarithmic frequency grid
        g.setFont(juce::FontOptions(9.0f));
        const std::pair<float, const char*> gridFreqs[] = {
            { 50.0f, "50" }, { 100.0f, "100" }, { 250.0f, "250" }, { 500.0f, "500" },
            { 1000.0f, "1k" }, { 2000.0f, "2k" }, { 5000.0f, "5k" }, { 10000.0f, "10k" }
        };
        for (const auto& [hz, lbl] : gridFreqs)
        {
            const float x = freqToSpecX(hz, r);
            g.setColour(Palette::borderSubtle.withAlpha(0.55f));
            g.drawVerticalLine(static_cast<int>(x), r.getY(), r.getBottom());
            g.setColour(Palette::textDim);
            g.drawText(lbl, juce::Rectangle<float>(x - 14.0f, r.getBottom() - 14.0f, 28.0f, 12.0f),
                       juce::Justification::centred);
        }

        // 2. Highlighted Frequency Focus Band Window
        const float xLow  = freqToSpecX(lowF, r);
        const float xHigh = freqToSpecX(highF, r);
        const auto bandRect = juce::Rectangle<float>(xLow, r.getY(), juce::jmax(4.0f, xHigh - xLow), r.getHeight());

        // Dim non-selected frequency regions outside the focus band
        g.setColour(Palette::bgDeep.withAlpha(0.52f));
        if (xLow > r.getX() + 1.0f)
            g.fillRect(r.withRight(xLow));
        if (xHigh < r.getRight() - 1.0f)
            g.fillRect(r.withLeft(xHigh));

        // Glowing fill inside the active compression frequency band
        const juce::Colour bandCol = soloed ? Palette::accentGr : Palette::accentComp;
        juce::ColourGradient bandGrad(bandCol.withAlpha(bypassed ? 0.05f : 0.20f), bandRect.getX(), bandRect.getY(),
                                      bandCol.withAlpha(0.03f), bandRect.getX(), bandRect.getBottom(), false);
        g.setGradientFill(bandGrad);
        g.fillRect(bandRect);

        // 3. Plot Pre & Post FFT Spectrum Curves
        auto magDbToY = [&](float db)
        {
            const float norm = juce::jlimit(0.0f, 1.0f, (db + 84.0f) / 90.0f);
            return r.getBottom() - 14.0f - norm * (r.getHeight() - 28.0f);
        };

        auto buildSpectrumPath = [&](const std::array<float, numBins>& mags, juce::Path& line, juce::Path& fill)
        {
            const int numPoints = 160;
            bool started = false;
            for (int px = 0; px < numPoints; ++px)
            {
                const float normX = static_cast<float>(px) / static_cast<float>(numPoints - 1);
                const float freq = 20.0f * std::pow(10.0f, normX * 3.0f);
                const float exactBin = freq * static_cast<float>(fftSize) / static_cast<float>(sr);
                const int b0 = juce::jlimit(1, static_cast<int>(numBins) - 2, static_cast<int>(exactBin));
                const float frac = exactBin - static_cast<float>(b0);
                const float db = mags[static_cast<size_t>(b0)] * (1.0f - frac) + mags[static_cast<size_t>(b0 + 1)] * frac;

                const float x = r.getX() + normX * r.getWidth();
                const float y = magDbToY(db);

                if (!started)
                {
                    line.startNewSubPath(x, y);
                    fill.startNewSubPath(x, r.getBottom());
                    fill.lineTo(x, y);
                    started = true;
                }
                else
                {
                    line.lineTo(x, y);
                    fill.lineTo(x, y);
                }
            }
            fill.lineTo(r.getRight(), r.getBottom());
            fill.closeSubPath();
        };

        juce::Path preLine, preFill, postLine, postFill;
        buildSpectrumPath(smoothedPreMagDb, preLine, preFill);
        buildSpectrumPath(smoothedPostMagDb, postLine, postFill);

        // Pre-compression spectrum silhouette
        g.setColour(Palette::textPrimary.withAlpha(0.14f));
        g.fillPath(preFill);
        g.setColour(Palette::textMuted.withAlpha(0.45f));
        g.strokePath(preLine, juce::PathStrokeType(1.1f));

        // Post-compression spectrum
        g.setColour(bandCol.withAlpha(0.22f));
        g.fillPath(postFill);
        g.setColour(bandCol.withAlpha(bypassed ? 0.35f : 0.95f));
        g.strokePath(postLine, juce::PathStrokeType(1.7f));

        // 4. Draggable Left & Right Frequency Handle Lines + Top Band Grip Bar
        auto drawHandle = [&](float x, const juce::String& label, bool alignRight)
        {
            g.setColour(bandCol.withAlpha(0.95f));
            g.drawVerticalLine(static_cast<int>(x), r.getY(), r.getBottom());

            // Grip circles on the handle
            const float cy = r.getCentreY();
            g.setColour(Palette::bgPanel);
            g.fillRoundedRectangle(x - 4.0f, cy - 14.0f, 8.0f, 28.0f, 4.0f);
            g.setColour(bandCol);
            g.drawRoundedRectangle(x - 4.0f, cy - 14.0f, 8.0f, 28.0f, 4.0f, 1.2f);

            const float tx = alignRight ? (x - 46.0f) : (x + 6.0f);
            g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
            g.setColour(Palette::textPrimary);
            g.drawText(label, juce::Rectangle<float>(tx, r.getY() + 20.0f, 42.0f, 14.0f),
                       alignRight ? juce::Justification::centredRight : juce::Justification::centredLeft);
        };

        drawHandle(xLow, formatHz(lowF), xLow > r.getX() + 50.0f);
        drawHandle(xHigh, formatHz(highF), xHigh > r.getRight() - 55.0f);

        // Top glowing drag bar across the band
        auto topBar = juce::Rectangle<float>(xLow, r.getY(), juce::jmax(4.0f, xHigh - xLow), 4.0f);
        g.setColour(bandCol);
        g.fillRect(topBar);

        // Panel caption top-right
        g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        g.setColour(Palette::textMuted.withAlpha(0.85f));
        g.drawText("FREQUENCY FOCUS WINDOW  (Drag edges/band | Dbl-click: Full)",
                   juce::Rectangle<float>(r.getX() + 8.0f, r.getY() + 4.0f, r.getWidth() - 16.0f, 14.0f),
                   juce::Justification::centredRight);

        g.restoreState();
    }

    FluxRackAudioProcessor& processor;
    juce::AudioProcessorValueTreeState& apvts;

    ViewMode viewMode = ViewMode::Split;
    juce::TextButton btnSplit, btnWave, btnSpectrum, btnSolo, btnFullBand;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> soloAttach;

    juce::Rectangle<int> headerBounds, waveBounds, specBounds;

    std::array<DynamicsHistoryFrame, FocusCompModule::historySize> historyFrames {};
    std::array<float, fftSize> preTimeBuf {};
    std::array<float, fftSize> postTimeBuf {};
    std::array<float, fftSize * 2> fftWorkBuf {};
    std::array<float, numBins> smoothedPreMagDb {};
    std::array<float, numBins> smoothedPostMagDb {};

    juce::dsp::FFT fft;
    juce::dsp::WindowingFunction<float> hannWindow;

    DragMode dragMode = DragMode::None;
    float dragStartX = 0.0f;
    float dragStartLowFreq = 20.0f;
    float dragStartHighFreq = 20000.0f;
};

} // namespace flux
