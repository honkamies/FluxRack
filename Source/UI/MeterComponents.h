#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "FluxLookAndFeel.h"
#include "../DSP/DspUtils.h"
#include <cmath>

namespace flux
{

// Vertical Stereo Peak + RMS Level Meter with peak-hold ticks and clip LED
class StereoVerticalMeter : public juce::Component
{
public:
    explicit StereoVerticalMeter(juce::String titleText) : title(std::move(titleText)) {}

    void updateLevels(float pL, float pR, float rL, float rR)
    {
        auto smooth = [](float current, float target)
        {
            return (target > current) ? (current + (target - current) * 0.65f)
                                      : (current + (target - current) * 0.16f);
        };

        peakL = smooth(peakL, pL);
        peakR = smooth(peakR, pR);
        rmsL  = smooth(rmsL, rL);
        rmsR  = smooth(rmsR, rR);

        if (pL > -0.1f || pR > -0.1f)
            clipHoldFrames = 45;
        else if (clipHoldFrames > 0)
            --clipHoldFrames;

        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour(Palette::bgPanel);
        g.fillRoundedRectangle(b, 6.0f);
        g.setColour(Palette::borderSubtle);
        g.drawRoundedRectangle(b.reduced(0.5f), 6.0f, 1.0f);

        auto top = b.removeFromTop(18.0f);
        g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        g.setColour(clipHoldFrames > 0 ? Palette::accentTotal : Palette::textMuted);
        g.drawText(title, top, juce::Justification::centred);

        auto meterArea = b.reduced(6.0f, 6.0f);
        const float gap = 3.0f;
        const float barW = (meterArea.getWidth() - gap) * 0.5f;

        auto drawBar = [&](juce::Rectangle<float> r, float peakDb, float rmsDb)
        {
            g.setColour(Palette::bgCanvas);
            g.fillRoundedRectangle(r, 2.5f);

            auto dbToNorm = [](float db) { return juce::jlimit(0.0f, 1.0f, (db + 60.0f) / 60.0f); };
            const float peakH = r.getHeight() * dbToNorm(peakDb);
            const float rmsH  = r.getHeight() * dbToNorm(rmsDb);

            juce::ColourGradient grad(Palette::accentTotal, r.getX(), r.getY(),
                                      Palette::accentGate, r.getX(), r.getBottom(), false);
            grad.addColour(0.22, Palette::accentGold);
            grad.addColour(0.55, Palette::accentComp);

            if (peakH > 1.0f)
            {
                auto peakRect = r.withTop(r.getBottom() - peakH);
                g.setGradientFill(grad);
                g.setOpacity(0.45f);
                g.fillRoundedRectangle(peakRect, 2.0f);
                g.setOpacity(1.0f);
            }
            if (rmsH > 1.0f)
            {
                auto rmsRect = r.withTop(r.getBottom() - rmsH);
                g.setGradientFill(grad);
                g.fillRoundedRectangle(rmsRect, 2.0f);
            }
        };

        drawBar(meterArea.withWidth(barW), peakL, rmsL);
        drawBar(meterArea.withX(meterArea.getX() + barW + gap).withWidth(barW), peakR, rmsR);
    }

private:
    juce::String title;
    float peakL = -96.0f, peakR = -96.0f;
    float rmsL  = -96.0f, rmsR  = -96.0f;
    int clipHoldFrames = 0;
};

// Compact Horizontal Gain-Reduction / Level Bar Meter
class HorizontalBarMeter : public juce::Component
{
public:
    HorizontalBarMeter(juce::String labelText, juce::Colour barColour, bool bipolar = false, float maxRangeDb = 24.0f)
        : label(std::move(labelText)), colour(barColour), isBipolar(bipolar), rangeDb(maxRangeDb) {}

    void setValueDb(float newDb)
    {
        const float alpha = (std::abs(newDb) > std::abs(currentDb)) ? 0.55f : 0.18f;
        currentDb += (newDb - currentDb) * alpha;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        auto header = b.removeFromTop(13.0f);
        g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        g.setColour(Palette::textMuted);
        g.drawText(label, header, juce::Justification::centredLeft);

        juce::String valStr = (currentDb > 0.05f ? "+" : "") + juce::String(currentDb, 1) + " dB";
        g.setColour(Palette::textPrimary);
        g.drawText(valStr, header, juce::Justification::centredRight);

        auto bar = b.reduced(0.0f, 1.5f);
        g.setColour(Palette::bgCanvas);
        g.fillRoundedRectangle(bar, 3.0f);
        g.setColour(Palette::borderSubtle);
        g.drawRoundedRectangle(bar, 3.0f, 0.8f);

        if (isBipolar)
        {
            const float cx = bar.getCentreX();
            const float norm = juce::jlimit(-1.0f, 1.0f, currentDb / rangeDb);
            const float fillW = std::abs(norm) * (bar.getWidth() * 0.5f);
            if (fillW > 0.5f)
            {
                auto fillRect = (norm >= 0.0f)
                    ? juce::Rectangle<float>(cx, bar.getY() + 1.0f, fillW, bar.getHeight() - 2.0f)
                    : juce::Rectangle<float>(cx - fillW, bar.getY() + 1.0f, fillW, bar.getHeight() - 2.0f);
                g.setColour(norm >= 0.0f ? Palette::accentGate : colour);
                g.fillRoundedRectangle(fillRect, 2.0f);
            }
            g.setColour(Palette::textDim);
            g.drawVerticalLine(static_cast<int>(cx), bar.getY(), bar.getBottom());
        }
        else
        {
            // Gain reduction (0 to -rangeDb) fills from right to left (or left to right)
            const float norm = juce::jlimit(0.0f, 1.0f, std::abs(currentDb) / rangeDb);
            const float fillW = norm * bar.getWidth();
            if (fillW > 0.5f)
            {
                auto fillRect = juce::Rectangle<float>(bar.getRight() - fillW, bar.getY() + 1.0f, fillW, bar.getHeight() - 2.0f);
                g.setColour(colour);
                g.fillRoundedRectangle(fillRect, 2.0f);
            }
        }
    }

private:
    juce::String label;
    juce::Colour colour;
    bool isBipolar = false;
    float rangeDb = 24.0f;
    float currentDb = 0.0f;
};

// Visual Echo Tap Decay Preview (shows L/R ping-pong or stereo decaying bounces!)
class EchoTapVisualizer : public juce::Component
{
public:
    void setState(float delayMs, float feedbackPct, float mixPct, bool pingPong, float wetDb, bool bypassed)
    {
        timeMs = delayMs;
        fb = juce::jlimit(0.0f, 0.95f, feedbackPct * 0.01f);
        mix = juce::jlimit(0.0f, 1.0f, mixPct * 0.01f);
        isPingPong = pingPong;
        wetActivity = juce::jlimit(0.0f, 1.0f, (wetDb + 54.0f) / 48.0f);
        isBypassed = bypassed;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour(Palette::bgCanvas);
        g.fillRoundedRectangle(b, 6.0f);
        g.setColour(Palette::borderSubtle);
        g.drawRoundedRectangle(b.reduced(0.5f), 6.0f, 1.0f);

        auto inner = b.reduced(8.0f, 6.0f);
        const float midY = inner.getCentreY();

        // Center timeline line
        g.setColour(Palette::borderSubtle.withAlpha(0.75f));
        g.drawHorizontalLine(static_cast<int>(midY), inner.getX(), inner.getRight());

        // Labels L / R
        g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
        g.setColour(Palette::textDim);
        g.drawText("L", inner.withHeight(11.0f), juce::Justification::centredLeft);
        g.drawText("R", inner.withTop(inner.getBottom() - 11.0f), juce::Justification::centredLeft);

        const float alpha = isBypassed ? 0.25f : 1.0f;
        const float maxTimeWindowMs = 2000.0f;

        // Dry impulse bar at x = 0
        const float x0 = inner.getX() + 14.0f;
        const float availW = inner.getWidth() - 18.0f;
        g.setColour(Palette::textPrimary.withAlpha(0.7f * alpha));
        g.fillRoundedRectangle(x0 - 1.5f, inner.getY() + 3.0f, 3.0f, inner.getHeight() - 6.0f, 1.5f);

        // Decaying echo taps (boost visual legibility so low mix values still clearly preview timing)
        float amp = juce::jlimit(0.45f, 1.0f, 0.35f + mix * 0.65f);
        for (int tap = 1; tap <= 10; ++tap)
        {
            const float tMs = timeMs * static_cast<float>(tap);
            if (tMs > maxTimeWindowMs)
                break;

            const float normX = tMs / maxTimeWindowMs;
            const float x = x0 + normX * availW;
            const float barH = (inner.getHeight() * 0.44f) * amp;

            const float glowBoost = 0.78f + 0.22f * wetActivity;
            const auto tapCol = Palette::accentEcho.brighter(0.15f).withAlpha(juce::jlimit(0.28f, 1.0f, amp * glowBoost) * alpha);

            if (isPingPong)
            {
                const bool topChannel = (tap % 2 == 1);
                const float yStart = topChannel ? (midY - barH) : midY;
                g.setColour(tapCol.withAlpha(0.25f * alpha));
                g.fillRoundedRectangle(x - 4.0f, yStart, 8.0f, barH, 3.0f);
                g.setColour(tapCol);
                g.fillRoundedRectangle(x - 1.75f, yStart, 3.5f, barH, 1.75f);
            }
            else
            {
                g.setColour(tapCol.withAlpha(0.25f * alpha));
                g.fillRoundedRectangle(x - 4.0f, midY - barH, 8.0f, barH * 2.0f, 3.0f);
                g.setColour(tapCol);
                g.fillRoundedRectangle(x - 1.75f, midY - barH, 3.5f, barH * 2.0f, 1.75f);
            }

            amp *= fb;
            if (amp < 0.04f)
                break;
        }

        // Delay ms readout badge top-right
        g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        g.setColour(Palette::accentEcho.withAlpha(0.9f * alpha));
        g.drawText(juce::String(timeMs, 0) + " ms", inner.withHeight(12.0f), juce::Justification::centredRight);
    }

private:
    float timeMs = 320.0f;
    float fb = 0.36f;
    float mix = 0.22f;
    bool  isPingPong = true;
    float wetActivity = 0.0f;
    bool  isBypassed = false;
};

} // namespace flux
