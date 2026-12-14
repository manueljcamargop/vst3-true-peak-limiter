#pragma once

#include "LookAndFeel.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <algorithm>
#include <functional>

namespace apex::ui
{

/**
 * ITU-R BS.1770-4 Loudness & True Peak Readout Panel.
 */
class LufsPanel final : public juce::Component
{
public:
    explicit LufsPanel(std::function<void()> onResetClicked)
        : onReset_(std::move(onResetClicked))
    {
        resetButton_.setButtonText("RESET");
        resetButton_.onClick = [this]
        {
            if (onReset_)
                onReset_();
        };
        addAndMakeVisible(resetButton_);
    }

    void updateValues(float momentary, float shortTerm, float integrated,
                      float lra, float truePeak, float truePeakHold) noexcept
    {
        momentary_ = momentary;
        shortTerm_ = shortTerm;
        integrated_ = integrated;
        lra_ = lra;
        truePeak_ = truePeak;
        truePeakHold_ = truePeakHold;
        repaint();
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(12, 10);
        auto header = area.removeFromTop(22);
        resetButton_.setBounds(header.removeFromRight(62).reduced(0, 1));
    }

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();
        g.setColour(Colors::panelBg);
        g.fillRoundedRectangle(bounds, 8.0f);
        g.setColour(Colors::panelBorder);
        g.drawRoundedRectangle(bounds, 8.0f, 1.0f);

        auto area = getLocalBounds().reduced(12, 10);
        auto header = area.removeFromTop(24);

        g.setColour(Colors::textSecondary);
        g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
        g.drawFittedText("LOUDNESS & TRUE PEAK (BS.1770-4)", header.withTrimmedRight(70),
                         juce::Justification::centredLeft, 1);

        area.removeFromTop(6);

        // Top row: Integrated LUFS (hero card) + True Peak Hold
        auto topRow = area.removeFromTop(64);
        auto intCard = topRow.removeFromLeft(topRow.getWidth() / 2 - 4);
        topRow.removeFromLeft(8);
        auto tpCard = topRow;

        drawMetricCard(g, intCard, "INTEGRATED", formatLufs(integrated_), "LUFS",
                       integrated_ > -8.0f ? Colors::accentAmber : Colors::accentCyan, true);

        const bool tpHot = truePeakHold_ > -0.1f;
        drawMetricCard(g, tpCard, "TRUE PEAK MAX", formatDb(truePeakHold_), "dBTP",
                       tpHot ? Colors::accentRed : Colors::accentGreen, true);

        area.removeFromTop(8);

        // Bottom rows: Momentary bar, Short-Term bar, LRA & Live True Peak
        auto rowM = area.removeFromTop(30);
        drawLufsBarRow(g, rowM, "MOMENTARY (M)", momentary_);

        area.removeFromTop(6);
        auto rowS = area.removeFromTop(30);
        drawLufsBarRow(g, rowS, "SHORT-TERM (S)", shortTerm_);

        area.removeFromTop(8);
        auto bottomRow = area;
        auto lraBox = bottomRow.removeFromLeft(bottomRow.getWidth() / 2 - 4);
        bottomRow.removeFromLeft(8);
        auto liveTpBox = bottomRow;

        drawCompactStat(g, lraBox, "LRA", juce::String(lra_, 1) + " LU");
        drawCompactStat(g, liveTpBox, "LIVE TP", formatDb(truePeak_) + " dBTP");
    }

private:
    static juce::String formatLufs(float val)
    {
        if (val <= -69.5f)
            return "-inf";
        return juce::String(val, 1);
    }

    static juce::String formatDb(float val)
    {
        if (val <= -99.0f)
            return "-inf";
        return juce::String(val, 1);
    }

    static void drawMetricCard(juce::Graphics& g, juce::Rectangle<int> rect,
                               const juce::String& label, const juce::String& value,
                               const juce::String& unit, juce::Colour accent, bool large)
    {
        auto f = rect.toFloat();
        g.setColour(Colors::meterTrack);
        g.fillRoundedRectangle(f, 6.0f);

        g.setColour(Colors::textSecondary);
        g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        g.drawFittedText(label, rect.reduced(8, 5).removeFromTop(14), juce::Justification::centredLeft, 1);

        auto valArea = rect.reduced(8, 4).withTrimmedTop(16);
        g.setColour(accent);
        g.setFont(juce::FontOptions(large ? 24.0f : 18.0f, juce::Font::bold));
        g.drawFittedText(value + " ", valArea.withTrimmedRight(34), juce::Justification::centredLeft, 1);

        g.setColour(Colors::textSecondary);
        g.setFont(juce::FontOptions(11.0f, juce::Font::plain));
        g.drawFittedText(unit, valArea.removeFromRight(36), juce::Justification::bottomRight, 1);
    }

    static void drawLufsBarRow(juce::Graphics& g, juce::Rectangle<int> rect,
                               const juce::String& label, float lufs)
    {
        auto top = rect.removeFromTop(15);
        g.setColour(Colors::textSecondary);
        g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        g.drawFittedText(label, top.removeFromLeft(130), juce::Justification::centredLeft, 1);

        g.setColour(Colors::textPrimary);
        g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
        g.drawFittedText(formatLufs(lufs) + " LUFS", top, juce::Justification::centredRight, 1);

        auto barTrack = rect.reduced(0, 3).toFloat();
        g.setColour(Colors::meterTrack);
        g.fillRoundedRectangle(barTrack, 3.0f);

        const float norm = std::clamp((lufs + 48.0f) / 48.0f, 0.0f, 1.0f);
        if (norm > 0.01f)
        {
            auto fill = barTrack.withWidth(barTrack.getWidth() * norm);
            g.setColour(lufs > -9.0f ? Colors::accentAmber : Colors::accentCyan);
            g.fillRoundedRectangle(fill, 3.0f);
        }
    }

    static void drawCompactStat(juce::Graphics& g, juce::Rectangle<int> rect,
                                const juce::String& label, const juce::String& value)
    {
        g.setColour(Colors::meterTrack);
        g.fillRoundedRectangle(rect.toFloat(), 5.0f);

        auto inner = rect.reduced(8, 2);
        g.setColour(Colors::textSecondary);
        g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        g.drawFittedText(label, inner.removeFromLeft(55), juce::Justification::centredLeft, 1);

        g.setColour(Colors::textPrimary);
        g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        g.drawFittedText(value, inner, juce::Justification::centredRight, 1);
    }

    std::function<void()> onReset_;
    juce::TextButton resetButton_;

    float momentary_ = -70.0f;
    float shortTerm_ = -70.0f;
    float integrated_ = -70.0f;
    float lra_ = 0.0f;
    float truePeak_ = -100.0f;
    float truePeakHold_ = -100.0f;
};

} // namespace apex::ui
