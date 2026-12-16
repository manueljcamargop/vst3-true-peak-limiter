#pragma once

#include "PluginProcessor.h"
#include "UI/CreditsOverlay.h"
#include "UI/LookAndFeel.h"
#include "UI/MetersPanel.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>

class ApexLimiterAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                             private juce::Timer
{
public:
    static constexpr int kBaseWidth = 900;
    static constexpr int kBaseHeight = 600;

    explicit ApexLimiterAudioProcessorEditor(ApexLimiterAudioProcessor&);
    ~ApexLimiterAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    class ContentView;

    void timerCallback() override;

    ApexLimiterAudioProcessor& audioProcessor_;
    apex::ui::ApexLookAndFeel lookAndFeel_;
    std::unique_ptr<ContentView> contentView_;
    bool isInitialized_ = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ApexLimiterAudioProcessorEditor)
};
