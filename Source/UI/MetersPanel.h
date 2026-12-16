#pragma once

#include "LookAndFeel.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <algorithm>
#include <array>
#include <cmath>

namespace apex::ui
{

/**
 * Classic Rack Hardware MEDIDORES bay:
 * Top: Vintage backlit warm-amber analog GR VU meter (#f2c572 -> #c9963e, #1c1c1c needle, #d93829 danger zone)
 * Bottom: 6-column BS.1770-4 LUFS / True Peak / GR bars inside #16202a recessed frame.
 */
class MetersPanel final : public juce::Component
{
public:
    explicit MetersPanel(const ApexLookAndFeel& lf)
        : lookAndFeel_(lf)
    {
    }

    void updateValues(float inputShortTermLufs,
                      float outputMomentaryLufs,
                      float outputShortTermLufs,
                      float outputIntegratedLufs,
                      float outputTruePeakDb,
                      float gainReductionDb,
                      float targetLufs,
                      float ceilingDbTp) noexcept
    {
        targetLufs_ = targetLufs;
        ceilingDbTp_ = ceilingDbTp;

        smoothInS_ = smoothLufs(smoothInS_, inputShortTermLufs);
        smoothOutM_ = smoothLufs(smoothOutM_, outputMomentaryLufs);
        smoothOutS_ = smoothLufs(smoothOutS_, outputShortTermLufs);
        integratedLufs_ = outputIntegratedLufs;

        const float clampedTp = std::clamp(outputTruePeakDb, kMinDb, kMaxDb);
        smoothTruePeak_ = (clampedTp > smoothTruePeak_) ? clampedTp : (smoothTruePeak_ * 0.84f + clampedTp * 0.16f);

        const float clampedGr = std::clamp(gainReductionDb, -12.0f, 0.0f);
        smoothGr_ = (clampedGr < smoothGr_) ? clampedGr : (smoothGr_ * 0.80f + clampedGr * 0.20f);

        repaint();
    }

    void resetVisuals() noexcept
    {
        smoothInS_ = kMinDb;
        smoothOutM_ = kMinDb;
        smoothOutS_ = kMinDb;
        integratedLufs_ = -70.0f;
        smoothTruePeak_ = kMinDb;
        smoothGr_ = 0.0f;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();

        // Recessed bay (--panel-inset #16202a + --border-divider)
        g.setColour(Colors::panelInset);
        g.fillRoundedRectangle(bounds, 6.0f);
        g.setColour(Colors::borderDivider);
        g.drawRoundedRectangle(bounds.reduced(0.5f), 6.0f, 1.0f);

        auto area = getLocalBounds().reduced(12, 10);

        // 1. Header label
        auto titleRow = area.removeFromTop(16);
        g.setColour(Colors::vuBgLight);
        g.setFont(lookAndFeel_.makeUiFont(10.0f, true, 0.10f));
        g.drawFittedText(juce::String::fromUTF8("MEDIDORES  ·  BS.1770-4"), titleRow, juce::Justification::centredLeft, 1);

        area.removeFromTop(5);

        // 2. Vintage backlit warm-amber analog GR VU meter (#f2c572 -> #c9963e)
        auto vuOuter = area.removeFromTop(104).toFloat();
        drawAnalogVuMeter(g, vuOuter);

        area.removeFromTop(10);

        // 3. 6-column LUFS / True Peak / GR strip
        auto leftScale = area.removeFromLeft(22);
        auto rightScale = area.removeFromRight(18);

        auto nameRow = area.removeFromBottom(24);
        auto valueRow = area.removeFromBottom(16);

        leftScale.setTop(area.getY());
        leftScale.setBottom(area.getBottom());
        rightScale.setTop(area.getY());
        rightScale.setBottom(area.getBottom());

        for (int db = 0; db >= -36; db -= 6)
        {
            const float norm = static_cast<float>(db - static_cast<int>(kMinDb)) / (kMaxDb - kMinDb);
            const float y = static_cast<float>(area.getBottom()) - norm * static_cast<float>(area.getHeight());

            g.setColour(Colors::borderDivider.withAlpha(db == 0 || db == -12 ? 0.65f : 0.28f));
            g.drawHorizontalLine(juce::roundToInt(y), static_cast<float>(area.getX()), static_cast<float>(area.getRight()));

            g.setColour(Colors::textSecondary);
            g.setFont(lookAndFeel_.makeUiFont(9.2f, false));
            g.drawText(juce::String(db),
                       leftScale.getX(), juce::roundToInt(y) - 6, leftScale.getWidth() - 3, 12,
                       juce::Justification::centredRight);
        }

        for (int gr = 0; gr <= 12; gr += 3)
        {
            const float norm = static_cast<float>(gr) / 12.0f;
            const float y = static_cast<float>(area.getY()) + norm * static_cast<float>(area.getHeight());
            g.setColour(Colors::textSecondary);
            g.setFont(lookAndFeel_.makeUiFont(9.2f, false));
            g.drawText(juce::String(gr),
                       rightScale.getX() + 3, juce::roundToInt(y) - 6, rightScale.getWidth() - 3, 12,
                       juce::Justification::centredLeft);
        }

        constexpr int kCols = 6;
        const int colW = area.getWidth() / kCols;

        const std::array<const char*, kCols> labels {
            "Entrada\nS", "Salida\nM", "Salida\nS", "Salida\nInteg.", "Pico\nreal", "Reduc.\ngan."
        };

        const std::array<float, kCols> values {
            smoothInS_, smoothOutM_, smoothOutS_, integratedLufs_, smoothTruePeak_, smoothGr_
        };

        for (int i = 0; i < kCols; ++i)
        {
            auto colRect = juce::Rectangle<int>(area.getX() + i * colW, area.getY(), colW, area.getHeight());
            auto barTrack = colRect.reduced(5, 0).toFloat();

            g.setColour(Colors::readoutBg);
            g.fillRoundedRectangle(barTrack, 3.0f);
            g.setColour(Colors::borderDivider.withAlpha(0.55f));
            g.drawRoundedRectangle(barTrack, 3.0f, 1.0f);

            if (i < 4)
            {
                const float norm = dbToNorm(values[static_cast<std::size_t>(i)]);
                if (norm > 0.005f)
                {
                    auto fill = barTrack.withTop(barTrack.getBottom() - barTrack.getHeight() * norm);
                    juce::ColourGradient grad(Colors::chassisHighlight, fill.getX(), barTrack.getBottom(),
                                              Colors::vuDanger, fill.getX(), barTrack.getY(), false);
                    grad.addColour(0.70, Colors::vuBgLight);
                    g.setGradientFill(grad);
                    g.fillRoundedRectangle(fill, 2.5f);
                }

                // Target LUFS marker (--text-primary #e8ecf0)
                const float targetNorm = dbToNorm(targetLufs_);
                const float markerY = barTrack.getBottom() - barTrack.getHeight() * targetNorm;
                g.setColour(Colors::textPrimary);
                g.fillRect(barTrack.getX() - 2.0f, markerY - 0.8f, barTrack.getWidth() + 4.0f, 1.6f);
            }
            else if (i == 4)
            {
                // True Peak meter (--vu-danger #d93829 top)
                const float norm = dbToNorm(values[4]);
                if (norm > 0.005f)
                {
                    auto fill = barTrack.withTop(barTrack.getBottom() - barTrack.getHeight() * norm);
                    juce::ColourGradient grad(Colors::textSecondary, fill.getX(), barTrack.getBottom(),
                                              Colors::vuDanger, fill.getX(), barTrack.getY(), false);
                    grad.addColour(0.72, Colors::vuBgLight);
                    g.setGradientFill(grad);
                    g.fillRoundedRectangle(fill, 2.5f);
                }

                // Ceiling reference line (--vu-danger #d93829)
                const float ceilNorm = dbToNorm(ceilingDbTp_);
                const float markerY = barTrack.getBottom() - barTrack.getHeight() * ceilNorm;
                g.setColour(Colors::vuDanger);
                g.fillRect(barTrack.getX() - 2.0f, markerY - 0.8f, barTrack.getWidth() + 4.0f, 1.6f);
            }
            else
            {
                // Top-down Gain Reduction bar (--knob-indicator-accent #e07a3f -> --vu-danger #d93829)
                const float norm = std::clamp(-smoothGr_ / 12.0f, 0.0f, 1.0f);
                if (norm > 0.005f)
                {
                    auto fill = barTrack.withHeight(barTrack.getHeight() * norm);
                    juce::ColourGradient grad(Colors::vuBgLight, fill.getX(), barTrack.getY(),
                                              Colors::vuDanger, fill.getX(), barTrack.getBottom(), false);
                    g.setGradientFill(grad);
                    g.fillRoundedRectangle(fill, 2.5f);
                }
            }

            auto valCell = juce::Rectangle<int>(colRect.getX(), valueRow.getY(), colW, valueRow.getHeight());
            auto lblCell = juce::Rectangle<int>(colRect.getX(), nameRow.getY(), colW, nameRow.getHeight());

            juce::String valStr = juce::String::fromUTF8("—");
            if (i == 5)
            {
                valStr = juce::String(std::abs(smoothGr_), 1) + " dB";
                g.setColour(smoothGr_ < -0.1f ? Colors::knobIndAccent : Colors::textPrimary);
                g.setFont(lookAndFeel_.makeUiFont(9.8f, true));
            }
            else
            {
                if (values[static_cast<std::size_t>(i)] > -39.5f)
                    valStr = juce::String(values[static_cast<std::size_t>(i)], 1);
                g.setColour(Colors::textPrimary);
                g.setFont(lookAndFeel_.makeUiFont(9.8f, true));
            }
            g.drawFittedText(valStr, valCell, juce::Justification::centred, 1);

            g.setColour(Colors::textSecondary);
            g.setFont(lookAndFeel_.makeUiFont(9.2f, false));
            g.drawFittedText(labels[static_cast<std::size_t>(i)], lblCell, juce::Justification::centredTop, 2);
        }
    }

private:
    static constexpr float kMinDb = -40.0f;
    static constexpr float kMaxDb = 0.0f;

    void drawAnalogVuMeter(juce::Graphics& g, juce::Rectangle<float> outer) const
    {
        // Recessed black bezel
        g.setColour(Colors::bgCanvas);
        g.fillRoundedRectangle(outer, 5.0f);
        g.setColour(Colors::borderDivider);
        g.drawRoundedRectangle(outer, 5.0f, 1.1f);

        auto face = outer.reduced(5.0f);
        juce::ColourGradient vuGrad(Colors::vuBgLight, face.getX(), face.getY(),
                                    Colors::vuBgShadow, face.getX(), face.getBottom(), false);
        g.setGradientFill(vuGrad);
        g.fillRoundedRectangle(face, 3.0f);

        // Clip drawing to VU glass window
        juce::Graphics::ScopedSaveState state(g);
        g.reduceClipRegion(face.toNearestInt());

        const float pivotX = face.getCentreX();
        const float pivotY = face.getBottom() + 18.0f;
        const float arcR = face.getHeight() * 0.88f;
        const float startA = -juce::MathConstants<float>::pi * 0.28f;
        const float endA = juce::MathConstants<float>::pi * 0.28f;
        const float zeroA = startA + 0.72f * (endA - startA);

        // Scale arc: normal (--vu-needle #1c1c1c) & danger zone (--vu-danger #d93829)
        juce::Path normalArc;
        normalArc.addCentredArc(pivotX, pivotY, arcR, arcR, 0.0f, startA, zeroA, true);
        g.setColour(Colors::vuNeedle);
        g.strokePath(normalArc, juce::PathStrokeType(1.8f));

        juce::Path dangerArc;
        dangerArc.addCentredArc(pivotX, pivotY, arcR, arcR, 0.0f, zeroA, endA, true);
        g.setColour(Colors::vuDanger);
        g.strokePath(dangerArc, juce::PathStrokeType(3.0f));

        struct VuTick { float norm; const char* text; bool danger; };
        constexpr std::array<VuTick, 7> ticks {{
            { 0.00f, "-12", true },
            { 0.22f, "-6",  true },
            { 0.44f, "-3",  false },
            { 0.58f, "-1",  false },
            { 0.72f, "0",   false },
            { 0.86f, "+1",  true },
            { 1.00f, "+3",  true }
        }};

        g.setFont(lookAndFeel_.makeUiFont(8.8f, true));
        for (const auto& tk : ticks)
        {
            const float a = startA + tk.norm * (endA - startA) - juce::MathConstants<float>::halfPi;
            const auto col = tk.danger ? Colors::vuDanger : Colors::vuNeedle;
            g.setColour(col);
            g.drawLine(pivotX + std::cos(a) * (arcR - 3.5f), pivotY + std::sin(a) * (arcR - 3.5f),
                       pivotX + std::cos(a) * (arcR + 4.0f), pivotY + std::sin(a) * (arcR + 4.0f), 1.4f);

            const float tx = pivotX + std::cos(a) * (arcR + 12.0f);
            const float ty = pivotY + std::sin(a) * (arcR + 12.0f);
            g.drawText(tk.text, juce::roundToInt(tx - 14.0f), juce::roundToInt(ty - 6.0f), 28, 12,
                       juce::Justification::centred, false);
        }

        // Vintage VU label
        g.setColour(Colors::vuNeedle);
        g.setFont(lookAndFeel_.makeTitleFont(10.5f, 0.08f));
        g.drawText("GR  VU", juce::roundToInt(face.getX()), juce::roundToInt(face.getY() + face.getHeight() * 0.54f),
                   juce::roundToInt(face.getWidth()), 14, juce::Justification::centred);

        // Needle deflects left from 0 dB (norm 0.72) down to -12 dB (norm 0.0) as GR increases
        const float grNorm = std::clamp(0.72f + (smoothGr_ / 12.0f) * 0.72f, 0.0f, 0.72f);
        const float nA = startA + grNorm * (endA - startA) - juce::MathConstants<float>::halfPi;
        g.setColour(Colors::vuNeedle);
        g.drawLine(pivotX, pivotY - 12.0f,
                   pivotX + std::cos(nA) * (arcR + 3.0f), pivotY + std::sin(nA) * (arcR + 3.0f), 1.8f);

        // Upper glass sheen
        auto glass = face.withHeight(face.getHeight() * 0.45f);
        juce::ColourGradient glassG(juce::Colours::white.withAlpha(0.22f), glass.getX(), glass.getY(),
                                    juce::Colours::white.withAlpha(0.0f), glass.getX(), glass.getBottom(), false);
        g.setGradientFill(glassG);
        g.fillRoundedRectangle(glass, 3.0f);

        // Bottom pivot mask
        g.setColour(Colors::bgCanvas);
        g.fillRect(face.getX(), face.getBottom() - 8.0f, face.getWidth(), 10.0f);
    }

    static float smoothLufs(float current, float target) noexcept
    {
        const float clamped = std::clamp(target, kMinDb, kMaxDb);
        return (clamped > current) ? (current * 0.45f + clamped * 0.55f)
                                   : (current * 0.82f + clamped * 0.18f);
    }

    static float dbToNorm(float db) noexcept
    {
        return std::clamp((db - kMinDb) / (kMaxDb - kMinDb), 0.0f, 1.0f);
    }

    const ApexLookAndFeel& lookAndFeel_;
    float targetLufs_ = -14.0f;
    float ceilingDbTp_ = -1.0f;

    float smoothInS_ = kMinDb;
    float smoothOutM_ = kMinDb;
    float smoothOutS_ = kMinDb;
    float integratedLufs_ = -70.0f;
    float smoothTruePeak_ = kMinDb;
    float smoothGr_ = 0.0f;
};

} // namespace apex::ui
