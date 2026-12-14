#pragma once

#include "PluginProcessor.h"
#include "UI/AutoPanel.h"
#include "UI/LevelMeter.h"
#include "UI/LookAndFeel.h"
#include "UI/LufsPanel.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>

class ApexLimiterAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                             private juce::Timer
{
public:
    explicit ApexLimiterAudioProcessorEditor(ApexLimiterAudioProcessor&);
    ~ApexLimiterAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void setActiveTab(int tabIndex);

    void configureKnob(juce::Slider& slider, juce::Label& label,
                       const juce::String& title, juce::Colour accent);

    ApexLimiterAudioProcessor& audioProcessor_;
    apex::ui::ApexLookAndFeel lookAndFeel_;

    // Header Tab Switcher (0 = LIMITER, 1 = AUTO)
    int activeTab_ = 0;
    juce::TextButton limiterTabButton_ { "LIMITER" };
    juce::TextButton autoTabButton_ { "AUTO" };

    // Main Limiter Controls
    juce::Slider gainSlider_, ceilingSlider_, releaseSlider_, lookaheadSlider_, stereoLinkSlider_;
    juce::Label gainLabel_, ceilingLabel_, releaseLabel_, lookaheadLabel_, stereoLinkLabel_;

    juce::ComboBox oversamplingBox_;
    juce::Label oversamplingLabel_;
    juce::ToggleButton autoReleaseButton_ { "AUTO REL" };
    juce::ToggleButton bypassButton_ { "BYPASS" };

    // APVTS Attachments
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::unique_ptr<SliderAttachment> gainAttachment_;
    std::unique_ptr<SliderAttachment> ceilingAttachment_;
    std::unique_ptr<SliderAttachment> releaseAttachment_;
    std::unique_ptr<SliderAttachment> lookaheadAttachment_;
    std::unique_ptr<SliderAttachment> stereoLinkAttachment_;
    std::unique_ptr<ComboAttachment> oversamplingAttachment_;
    std::unique_ptr<ButtonAttachment> autoReleaseAttachment_;
    std::unique_ptr<ButtonAttachment> bypassAttachment_;

    // Meters
    apex::ui::LevelMeter inputMeter_ { apex::ui::LevelMeter::Mode::StereoLevel, "IN" };
    apex::ui::LevelMeter grMeter_ { apex::ui::LevelMeter::Mode::GainReduction, "GR" };
    apex::ui::LevelMeter outputMeter_ { apex::ui::LevelMeter::Mode::StereoLevel, "OUT" };
    apex::ui::LufsPanel lufsPanel_;

    // Second Window / Tab: AUTO
    apex::ui::AutoPanel autoPanel_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ApexLimiterAudioProcessorEditor)
};
