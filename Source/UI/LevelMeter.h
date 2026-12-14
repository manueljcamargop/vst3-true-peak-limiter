#pragma once

#include "LookAndFeel.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <algorithm>
#include <cmath>

namespace apex::ui
{

/**
 * Vertical stereo peak/dBFS meter or top-down Gain Reduction meter.
 */
class LevelMeter final : public juce::Component
{
public:
    enum class Mode
    {
        StereoLevel,
        GainReduction
    };

    explicit LevelMeter(Mode mode, juce::String title)
        : mode_(mode), title_(std::move(title))
    {
    }

    void setStereoLevelsDb(float leftDb, float rightDb) noexcept
    {
        targetLeftDb_ = std::clamp(leftDb, kMinDb, kMaxDb);
        targetRightDb_ = std::clamp(rightDb, kMinDb, kMaxDb);

        // Smooth ballistics (fast attack, smooth release)
        smoothLeftDb_ = (targetLeftDb_ > smoothLeftDb_)
            ? targetLeftDb_
            : smoothLeftDb_ * 0.84f + targetLeftDb_ * 0.16f;
        smoothRightDb_ = (targetRightDb_ > smoothRightDb_)
            ? targetRightDb_
            : smoothRightDb_ * 0.84f + targetRightDb_ * 0.16f;

        if (targetLeftDb_ >= peakHoldL_)
        {
            peakHoldL_ = targetLeftDb_;
            peakHoldCounterL_ = 45;
        }
        else if (peakHoldCounterL_ > 0)
        {
            --peakHoldCounterL_;
        }
        else
        {
            peakHoldL_ = std::max(kMinDb, peakHoldL_ - 0.5f);
        }

        if (targetRightDb_ >= peakHoldR_)
        {
            peakHoldR_ = targetRightDb_;
            peakHoldCounterR_ = 45;
        }
        else if (peakHoldCounterR_ > 0)
        {
            --peakHoldCounterR_;
        }
        else
        {
            peakHoldR_ = std::max(kMinDb, peakHoldR_ - 0.5f);
        }

        repaint();
    }

    void setGainReductionDb(float grDb) noexcept
    {
        // grDb is <= 0.0 (e.g. -6.0 dB)
        const float clamped = std::clamp(grDb, -24.0f, 0.0f);
        smoothGrDb_ = (clamped < smoothGrDb_)
            ? clamped
            : smoothGrDb_ * 0.82f + clamped * 0.18f;

        if (clamped <= maxGrHoldDb_)
        {
            maxGrHoldDb_ = clamped;
            grHoldCounter_ = 45;
        }
        else if (grHoldCounter_ > 0)
        {
            --grHoldCounter_;
        }
        else
        {
            maxGrHoldDb_ = std::min(0.0f, maxGrHoldDb_ + 0.35f);
        }

        repaint();
    }

    void resetHold() noexcept
    {
        peakHoldL_ = kMinDb;
        peakHoldR_ = kMinDb;
        maxGrHoldDb_ = 0.0f;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();

        // Title at top
        auto titleArea = bounds.removeFromTop(18.0f);
        g.setColour(Colors::textSecondary);
        g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.drawFittedText(title_, titleArea.toNearestInt(), juce::Justification::centred, 1);

        // Numeric readout at bottom
        auto readoutArea = bounds.removeFromBottom(18.0f);
        g.setFont(juce::FontOptions(11.0f, juce::Font::plain));
        if (mode_ == Mode::GainReduction)
        {
            g.setColour(smoothGrDb_ < -0.1f ? Colors::accentRed : Colors::textSecondary);
            g.drawFittedText(juce::String(maxGrHoldDb_, 1) + " dB",
                             readoutArea.toNearestInt(), juce::Justification::centred, 1);
        }
        else
        {
            const float maxHold = std::max(peakHoldL_, peakHoldR_);
            g.setColour(maxHold > -0.1f ? Colors::accentRed : Colors::textPrimary);
            const juce::String txt = (maxHold <= -59.5f) ? "-inf" : juce::String(maxHold, 1);
            g.drawFittedText(txt, readoutArea.toNearestInt(), juce::Justification::centred, 1);
        }

        const auto meterArea = bounds.reduced(4.0f, 3.0f);
        g.setColour(Colors::meterTrack);
        g.fillRoundedRectangle(meterArea, 4.0f);

        if (mode_ == Mode::GainReduction)
        {
            paintGainReduction(g, meterArea.reduced(3.0f));
        }
        else
        {
            const float gap = 3.0f;
            const float chWidth = (meterArea.getWidth() - 6.0f - gap) * 0.5f;
            auto leftRect = juce::Rectangle<float>(meterArea.getX() + 3.0f, meterArea.getY() + 3.0f,
                                                   chWidth, meterArea.getHeight() - 6.0f);
            auto rightRect = juce::Rectangle<float>(leftRect.getRight() + gap, leftRect.getY(),
                                                    chWidth, leftRect.getHeight());
            paintLevelBar(g, leftRect, smoothLeftDb_, peakHoldL_);
            paintLevelBar(g, rightRect, smoothRightDb_, peakHoldR_);
        }
    }

private:
    static constexpr float kMinDb = -60.0f;
    static constexpr float kMaxDb = 0.0f;

    static float dbToNorm(float db) noexcept
    {
        return std::clamp((db - kMinDb) / (kMaxDb - kMinDb), 0.0f, 1.0f);
    }

    void paintLevelBar(juce::Graphics& g, juce::Rectangle<float> rect, float db, float peakDb) const
    {
        const float norm = dbToNorm(db);
        const float fillH = rect.getHeight() * norm;
        if (fillH > 0.5f)
        {
            auto fillRect = rect.withTop(rect.getBottom() - fillH);
            juce::ColourGradient grad(Colors::accentGreen, rect.getX(), rect.getBottom(),
                                      Colors::accentRed, rect.getX(), rect.getY(), false);
            grad.addColour(0.72, Colors::accentAmber);
            g.setGradientFill(grad);
            g.fillRoundedRectangle(fillRect, 2.0f);
        }

        // Peak hold line
        const float peakNorm = dbToNorm(peakDb);
        if (peakNorm > 0.01f)
        {
            const float peakY = rect.getBottom() - rect.getHeight() * peakNorm;
            g.setColour(peakDb > -0.1f ? Colors::accentRed : Colors::textPrimary);
            g.fillRect(rect.getX(), peakY - 1.0f, rect.getWidth(), 2.0f);
        }
    }

    void paintGainReduction(juce::Graphics& g, juce::Rectangle<float> rect) const
    {
        // Top-down meter for 0 to -24 dB
        const float norm = std::clamp(-smoothGrDb_ / 24.0f, 0.0f, 1.0f);
        const float fillH = rect.getHeight() * norm;
        if (fillH > 0.5f)
        {
            auto fillRect = rect.withHeight(fillH);
            juce::ColourGradient grad(Colors::accentAmber, rect.getX(), rect.getY(),
                                      Colors::accentRed, rect.getX(), rect.getBottom(), false);
            g.setGradientFill(grad);
            g.fillRoundedRectangle(fillRect, 2.0f);
        }
    }

    Mode mode_;
    juce::String title_;

    float targetLeftDb_ = kMinDb;
    float targetRightDb_ = kMinDb;
    float smoothLeftDb_ = kMinDb;
    float smoothRightDb_ = kMinDb;
    float peakHoldL_ = kMinDb;
    float peakHoldR_ = kMinDb;
    int peakHoldCounterL_ = 0;
    int peakHoldCounterR_ = 0;

    float smoothGrDb_ = 0.0f;
    float maxGrHoldDb_ = 0.0f;
    int grHoldCounter_ = 0;
};

} // namespace apex::ui
