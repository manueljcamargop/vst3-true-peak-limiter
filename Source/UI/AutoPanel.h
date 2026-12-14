#pragma once

#include "../DSP/AutoPreset.h"
#include "LookAndFeel.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <functional>

namespace apex::ui
{

/**
 * Second tab/view ("AUTO") for 30-second signal analysis and automatic
 * calibration to YouTube, Spotify, Netflix, and Apple Music loudness targets.
 */
class AutoPanel final : public juce::Component
{
public:
    enum class State
    {
        Idle = 0,
        Analyzing = 1,
        Completed = 2
    };

    struct Status
    {
        State state = State::Idle;
        int presetIndex = 1; // Spotify default
        float progress = 0.0f;
        float elapsedSeconds = 0.0f;
        float measuredInputLufs = -70.0f;
        float measuredInputPeakDb = -100.0f;
        float appliedGainDb = 0.0f;
        float appliedCeilingDb = -1.0f;
    };

    AutoPanel(std::function<void(int)> onStartAnalysis,
              std::function<void()> onCancelAnalysis,
              std::function<void(int)> onPresetSelected)
        : onStart_(std::move(onStartAnalysis)),
          onCancel_(std::move(onCancelAnalysis)),
          onPresetSelected_(std::move(onPresetSelected))
    {
        for (std::size_t i = 0; i < presetButtons_.size(); ++i)
        {
            auto& btn = presetButtons_[i];
            btn.setButtonText(apex::dsp::kMasteringPresets[i].name);
            btn.setClickingTogglesState(false);
            btn.onClick = [this, i]
            {
                selectedPreset_ = static_cast<int>(i);
                if (onPresetSelected_)
                    onPresetSelected_(selectedPreset_);
                repaint();
            };
            addAndMakeVisible(btn);
        }

        actionButton_.setButtonText("START 30s ANALYSIS");
        actionButton_.onClick = [this]
        {
            if (currentStatus_.state == State::Analyzing)
            {
                if (onCancel_)
                    onCancel_();
            }
            else
            {
                if (onStart_)
                    onStart_(selectedPreset_);
            }
        };
        addAndMakeVisible(actionButton_);
    }

    void updateStatus(const Status& status)
    {
        currentStatus_ = status;
        if (status.state == State::Analyzing)
        {
            actionButton_.setButtonText("CANCEL ANALYSIS");
            actionButton_.setColour(juce::TextButton::buttonColourId, Colors::accentRed.withAlpha(0.25f));
            actionButton_.setColour(juce::TextButton::textColourOffId, Colors::textPrimary);
        }
        else
        {
            actionButton_.setButtonText(status.state == State::Completed ? "RE-ANALYZE (30s)" : "START 30s ANALYSIS");
            actionButton_.setColour(juce::TextButton::buttonColourId, Colors::accentCyan.withAlpha(0.22f));
            actionButton_.setColour(juce::TextButton::textColourOffId, Colors::textPrimary);
        }

        for (std::size_t i = 0; i < presetButtons_.size(); ++i)
        {
            const bool active = (static_cast<int>(i) == selectedPreset_);
            presetButtons_[i].setColour(juce::TextButton::buttonColourId,
                                        active ? Colors::accentCyan.withAlpha(0.25f) : Colors::meterTrack);
            presetButtons_[i].setColour(juce::TextButton::textColourOffId,
                                        active ? Colors::textPrimary : Colors::textSecondary);
            presetButtons_[i].setEnabled(status.state != State::Analyzing);
        }

        repaint();
    }

    int getSelectedPreset() const noexcept { return selectedPreset_; }

    void resized() override
    {
        auto area = getLocalBounds().reduced(16, 14);
        area.removeFromTop(42); // Title + subtitle

        // 4 preset buttons row
        auto presetRow = area.removeFromTop(58);
        const int gap = 10;
        const int btnW = (presetRow.getWidth() - gap * 3) / 4;
        for (std::size_t i = 0; i < presetButtons_.size(); ++i)
        {
            presetButtons_[i].setBounds(presetRow.removeFromLeft(btnW));
            if (i < 3)
                presetRow.removeFromLeft(gap);
        }

        area.removeFromTop(18);
        // Reserve space for progress & telemetry card (drawn in paint)
        area.removeFromTop(185);

        area.removeFromTop(16);
        actionButton_.setBounds(area.removeFromTop(42).withSizeKeepingCentre(240, 40));
    }

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();
        g.setColour(Colors::panelBg);
        g.fillRoundedRectangle(bounds, 8.0f);
        g.setColour(Colors::panelBorder);
        g.drawRoundedRectangle(bounds, 8.0f, 1.0f);

        auto area = getLocalBounds().reduced(16, 14);
        auto header = area.removeFromTop(42);
        g.setColour(Colors::textPrimary);
        g.setFont(juce::FontOptions(16.0f, juce::Font::bold));
        g.drawFittedText("AUTO LOUDNESS CALIBRATION", header.removeFromTop(22), juce::Justification::centredLeft, 1);

        g.setColour(Colors::textSecondary);
        g.setFont(juce::FontOptions(12.0f, juce::Font::plain));
        g.drawFittedText("Select a streaming/broadcast target and analyze your signal for 30 seconds to auto-set Gain & Ceiling.",
                         header, juce::Justification::centredLeft, 1);

        // Subtitle badges below preset buttons
        auto presetRow = area.removeFromTop(58);
        const int gap = 10;
        const int btnW = (presetRow.getWidth() - gap * 3) / 4;
        for (std::size_t i = 0; i < presetButtons_.size(); ++i)
        {
            auto cardRect = presetRow.removeFromLeft(btnW);
            if (static_cast<int>(i) == selectedPreset_)
            {
                g.setColour(Colors::accentCyan);
                g.drawRoundedRectangle(cardRect.toFloat(), 5.0f, 1.5f);
            }
            if (i < 3)
                presetRow.removeFromLeft(gap);
        }

        area.removeFromTop(18);

        // Analysis & Telemetry Box
        auto telemetryRect = area.removeFromTop(185);
        g.setColour(Colors::meterTrack);
        g.fillRoundedRectangle(telemetryRect.toFloat(), 8.0f);
        g.setColour(Colors::panelBorder);
        g.drawRoundedRectangle(telemetryRect.toFloat(), 8.0f, 1.0f);

        auto inner = telemetryRect.reduced(16, 14);
        const auto& preset = apex::dsp::kMasteringPresets[static_cast<std::size_t>(selectedPreset_)];

        // Target line
        auto targetRow = inner.removeFromTop(24);
        g.setColour(Colors::accentCyan);
        g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
        g.drawFittedText(juce::String("Target: ") + preset.name + "  (" + preset.subtitle + ")",
                         targetRow, juce::Justification::centredLeft, 1);

        inner.removeFromTop(10);

        // Progress bar
        auto progLabelRow = inner.removeFromTop(18);
        g.setColour(Colors::textSecondary);
        g.setFont(juce::FontOptions(11.5f, juce::Font::bold));

        juce::String stateText = "READY TO ANALYZE";
        if (currentStatus_.state == State::Analyzing)
            stateText = "ANALYZING INPUT SIGNAL...";
        else if (currentStatus_.state == State::Completed)
            stateText = "CALIBRATION APPLIED AUTOMATICALLY";

        g.drawFittedText(stateText, progLabelRow.removeFromLeft(280), juce::Justification::centredLeft, 1);
        g.setColour(Colors::textPrimary);
        g.drawFittedText(juce::String(currentStatus_.elapsedSeconds, 1) + "s / 30.0s",
                         progLabelRow, juce::Justification::centredRight, 1);

        inner.removeFromTop(6);
        auto barBounds = inner.removeFromTop(14).toFloat();
        g.setColour(Colors::background);
        g.fillRoundedRectangle(barBounds, 7.0f);
        if (currentStatus_.progress > 0.001f)
        {
            auto fill = barBounds.withWidth(barBounds.getWidth() * std::clamp(currentStatus_.progress, 0.0f, 1.0f));
            g.setColour(currentStatus_.state == State::Completed ? Colors::accentGreen : Colors::accentCyan);
            g.fillRoundedRectangle(fill, 7.0f);
        }

        inner.removeFromTop(16);

        // 3 Stat Cards inside telemetry box
        auto statsRow = inner;
        const int sGap = 10;
        const int sW = (statsRow.getWidth() - sGap * 2) / 3;

        auto c1 = statsRow.removeFromLeft(sW);
        statsRow.removeFromLeft(sGap);
        auto c2 = statsRow.removeFromLeft(sW);
        statsRow.removeFromLeft(sGap);
        auto c3 = statsRow;

        const juce::String inLufsStr = (currentStatus_.measuredInputLufs <= -69.5f)
            ? "-inf LUFS"
            : juce::String(currentStatus_.measuredInputLufs, 1) + " LUFS";
        const juce::String inPeakStr = (currentStatus_.measuredInputPeakDb <= -99.0f)
            ? "-inf dBFS"
            : juce::String(currentStatus_.measuredInputPeakDb, 1) + " dBFS";

        const float previewGain = (currentStatus_.state == State::Completed)
            ? currentStatus_.appliedGainDb
            : std::clamp(preset.targetLufs - currentStatus_.measuredInputLufs, -12.0f, 24.0f);

        const juce::String gainStr = (currentStatus_.measuredInputLufs <= -69.5f && currentStatus_.state == State::Idle)
            ? "-- dB"
            : ((previewGain >= 0.0f ? "+" : "") + juce::String(previewGain, 1) + " dB");

        drawStatBox(g, c1, "INPUT INTEGRATED", inLufsStr, Colors::textPrimary);
        drawStatBox(g, c2, "INPUT PEAK MAX", inPeakStr, Colors::textPrimary);
        drawStatBox(g, c3, currentStatus_.state == State::Completed ? "APPLIED GAIN" : "EST. GAIN ADJ",
                    gainStr, currentStatus_.state == State::Completed ? Colors::accentGreen : Colors::accentAmber);
    }

private:
    static void drawStatBox(juce::Graphics& g, juce::Rectangle<int> rect,
                            const juce::String& label, const juce::String& value, juce::Colour valCol)
    {
        g.setColour(Colors::panelBg);
        g.fillRoundedRectangle(rect.toFloat(), 6.0f);
        g.setColour(Colors::panelBorder);
        g.drawRoundedRectangle(rect.toFloat(), 6.0f, 1.0f);

        auto r = rect.reduced(10, 6);
        g.setColour(Colors::textSecondary);
        g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        g.drawFittedText(label, r.removeFromTop(14), juce::Justification::centredLeft, 1);

        g.setColour(valCol);
        g.setFont(juce::FontOptions(17.0f, juce::Font::bold));
        g.drawFittedText(value, r, juce::Justification::centredLeft, 1);
    }

    std::function<void(int)> onStart_;
    std::function<void()> onCancel_;
    std::function<void(int)> onPresetSelected_;

    std::array<juce::TextButton, 4> presetButtons_;
    juce::TextButton actionButton_;

    int selectedPreset_ = 1; // Spotify default
    Status currentStatus_;
};

} // namespace apex::ui
