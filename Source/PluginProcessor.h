#pragma once

#include "DSP/AutoPreset.h"
#include "DSP/CircularBuffer.h"
#include "DSP/LimiterEngine.h"
#include "DSP/LufsMeter.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include <array>
#include <atomic>
#include <memory>

class ApexLimiterAudioProcessor final : public juce::AudioProcessor,
                                        private juce::AsyncUpdater
{
public:
    ApexLimiterAudioProcessor();
    ~ApexLimiterAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;
    juce::AudioProcessorParameter* getBypassParameter() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts_; }

    struct MeteringSnapshot
    {
        float inputPeakDbL = -100.0f;
        float inputPeakDbR = -100.0f;
        float inputShortTermLufs = -70.0f;
        float outputPeakDbL = -100.0f;
        float outputPeakDbR = -100.0f;
        float gainReductionDb = 0.0f;
        float momentaryLufs = -70.0f;
        float shortTermLufs = -70.0f;
        float integratedLufs = -70.0f;
        float lraLu = 0.0f;
        float truePeakDb = -100.0f;
        float truePeakHoldDb = -100.0f;
    };

    struct AutoAnalysisSnapshot
    {
        int state = 0; // 0 = Idle, 1 = Analyzing, 2 = Completed, 3 = NoSignal
        int presetIndex = 0;
        int durationSeconds = 30;
        float progress = 0.0f;
        float elapsedSeconds = 0.0f;
        float targetLufs = -14.0f;
        float targetCeilingDb = -1.0f;
        float measuredInputLufs = -70.0f;
        float measuredInputPeakDb = -100.0f;
        float appliedGainDb = 0.0f;
        float appliedCeilingDb = -1.0f;
        float estimatedOutputLufs = -70.0f;
        float estimatedPlrLu = 0.0f;
        bool targetUnreachable = false;
    };

    MeteringSnapshot getMeteringSnapshot() const noexcept;
    AutoAnalysisSnapshot getAutoAnalysisSnapshot() const noexcept;
    void resetMeters() noexcept;

    void startAutoAnalysis(int presetIndex, float targetLufs, float ceilingDbTp, int durationSeconds) noexcept;
    void cancelAutoAnalysis() noexcept;
    void applyPlatformDefaults(int presetIndex, bool updateGainOnlyIfNotCustom = false);

    int getEditorWidth() const noexcept { return editorWidth_.load(std::memory_order_relaxed); }
    int getEditorHeight() const noexcept { return editorHeight_.load(std::memory_order_relaxed); }
    void setEditorSize(int width, int height) noexcept
    {
        editorWidth_.store(std::clamp(width, 660, 2100), std::memory_order_relaxed);
        editorHeight_.store(std::clamp(height, 440, 1400), std::memory_order_relaxed);
    }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    void handleAsyncUpdate() override;

    juce::AudioProcessorValueTreeState apvts_;

    // 3 limiter engines (for 1x, 2x, 4x oversampling)
    std::array<apex::dsp::LimiterEngine, 3> limiterEngines_;
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 3> oversamplers_;
    std::array<apex::dsp::CircularBuffer<float>, 2> dryDelayLines_;
    std::vector<float> dryScratchL_;
    std::vector<float> dryScratchR_;

    apex::dsp::LufsMeter inputLufsMeter_;
    apex::dsp::LufsMeter lufsMeter_;
    apex::dsp::LufsMeter autoAnalysisMeter_;

    std::atomic<float> inputPeakDbL_ { -100.0f };
    std::atomic<float> inputPeakDbR_ { -100.0f };
    std::atomic<float> inputShortTermLufs_ { -70.0f };
    std::atomic<float> outputPeakDbL_ { -100.0f };
    std::atomic<float> outputPeakDbR_ { -100.0f };
    std::atomic<float> gainReductionDb_ { 0.0f };
    std::atomic<float> momentaryLufs_ { -70.0f };
    std::atomic<float> shortTermLufs_ { -70.0f };
    std::atomic<float> integratedLufs_ { -70.0f };
    std::atomic<float> lraLu_ { 0.0f };
    std::atomic<float> truePeakDb_ { -100.0f };
    std::atomic<float> truePeakHoldDb_ { -100.0f };
    std::atomic<bool> resetRequested_ { false };

    // Auto analysis state
    std::atomic<int> autoState_ { 0 }; // 0=Idle, 1=Analyzing, 2=Completed, 3=NoSignal
    std::atomic<int> autoPresetIndex_ { 0 };
    std::atomic<int> autoDurationSec_ { 30 };
    std::atomic<float> autoTargetLufs_ { -14.0f };
    std::atomic<float> autoTargetCeilingDb_ { -1.0f };
    std::atomic<bool> autoStartRequested_ { false };
    std::atomic<bool> autoCancelRequested_ { false };
    std::atomic<bool> autoApplyPending_ { false };
    std::atomic<bool> latencyUpdatePending_ { false };
    std::atomic<int> pendingLatencySamples_ { 0 };
    std::atomic<float> autoProgress_ { 0.0f };
    std::atomic<float> autoElapsedSec_ { 0.0f };
    std::atomic<float> autoMeasuredLufs_ { -70.0f };
    std::atomic<float> autoMeasuredPeakDb_ { -100.0f };
    std::atomic<float> autoPendingGainDb_ { 0.0f };
    std::atomic<float> autoPendingCeilingDb_ { -1.0f };
    std::atomic<float> autoPendingReleaseMs_ { 120.0f };
    std::atomic<float> autoEstimatedOutLufs_ { -70.0f };
    std::atomic<float> autoEstimatedPlrLu_ { 0.0f };
    std::atomic<bool> autoTargetUnreachable_ { false };

    std::atomic<int> editorWidth_ { 1050 };
    std::atomic<int> editorHeight_ { 700 };

    double currentSampleRate_ = 48000.0;
    int preparedMaxBlockSize_ = 512;
    int lastReportedLatency_ = -1;
    bool wasBypassed_ = false;
    std::size_t autoElapsedSamples_ = 0;
    std::size_t autoTargetSamples_ = 48000 * 30;
    float truePeakHoldLinear_ = 0.0f;
    float compareMakeupLinear_ = 1.0f;

    // Smoothed UI peak envelopes (prevents 30Hz polling from missing short transients)
    float uiInPeakLLinear_ = 0.0f;
    float uiInPeakRLinear_ = 0.0f;
    float uiOutPeakLLinear_ = 0.0f;
    float uiOutPeakRLinear_ = 0.0f;
    float uiTruePeakLinear_ = 0.0f;
    float uiMinGrLinear_ = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ApexLimiterAudioProcessor)
};
