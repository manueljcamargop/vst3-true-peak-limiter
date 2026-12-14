#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

namespace
{
inline float peakLinearToDb(float linear) noexcept
{
    return linear > 1e-6f ? 20.0f * std::log10(linear) : -100.0f;
}

inline float measureBufferPeak(const float* data, int numSamples) noexcept
{
    float peak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
        peak = std::max(peak, std::abs(data[i]));
    return peak;
}
} // namespace

ApexLimiterAudioProcessor::ApexLimiterAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts_(*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

ApexLimiterAudioProcessor::~ApexLimiterAudioProcessor()
{
    cancelPendingUpdate();
}

juce::AudioProcessorValueTreeState::ParameterLayout ApexLimiterAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "gain", 1 },
        "Input Gain",
        juce::NormalisableRange<float>(-12.0f, 24.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "ceiling", 1 },
        "Output Ceiling",
        juce::NormalisableRange<float>(-24.0f, 0.0f, 0.1f),
        -0.3f,
        juce::AudioParameterFloatAttributes().withLabel("dBTP")));

    auto releaseRange = juce::NormalisableRange<float>(10.0f, 1000.0f, 1.0f);
    releaseRange.setSkewForCentre(150.0f);
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "release", 1 },
        "Release",
        releaseRange,
        100.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "lookahead", 1 },
        "Lookahead",
        juce::NormalisableRange<float>(0.5f, 10.0f, 0.1f),
        5.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "stereoLink", 1 },
        "Stereo Link",
        juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f),
        100.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "oversampling", 1 },
        "Oversampling",
        juce::StringArray { "1x (Off)", "2x", "4x (True Peak)" },
        2));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "autoRelease", 1 },
        "Auto Release",
        true));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "bypass", 1 },
        "Bypass",
        false));

    return { params.begin(), params.end() };
}

const juce::String ApexLimiterAudioProcessor::getName() const { return JucePlugin_Name; }
bool ApexLimiterAudioProcessor::acceptsMidi() const { return false; }
bool ApexLimiterAudioProcessor::producesMidi() const { return false; }
bool ApexLimiterAudioProcessor::isMidiEffect() const { return false; }
double ApexLimiterAudioProcessor::getTailLengthSeconds() const { return 0.02; }

int ApexLimiterAudioProcessor::getNumPrograms() { return 1; }
int ApexLimiterAudioProcessor::getCurrentProgram() { return 0; }
void ApexLimiterAudioProcessor::setCurrentProgram(int) {}
const juce::String ApexLimiterAudioProcessor::getProgramName(int) { return "Default"; }
void ApexLimiterAudioProcessor::changeProgramName(int, const juce::String&) {}

void ApexLimiterAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate_ = std::max(8000.0, sampleRate);
    const auto numChannels = static_cast<std::size_t>(std::max(1, getTotalNumOutputChannels()));

    for (std::size_t idx = 0; idx < 3; ++idx)
    {
        const int factorOrder = static_cast<int>(idx); // 0 -> 1x, 1 -> 2x, 2 -> 4x
        oversamplers_[idx] = std::make_unique<juce::dsp::Oversampling<float>>(
            static_cast<int>(numChannels),
            factorOrder,
            juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR,
            true);

        oversamplers_[idx]->initProcessing(static_cast<std::size_t>(samplesPerBlock));
        oversamplers_[idx]->reset();

        const double osSampleRate = currentSampleRate_ * static_cast<double>(1 << factorOrder);
        limiterEngines_[idx].prepare(osSampleRate, numChannels);
    }

    lufsMeter_.prepare(currentSampleRate_, numChannels);
    autoAnalysisMeter_.prepare(currentSampleRate_, numChannels);
    autoTargetSamples_ = static_cast<std::size_t>(std::round(currentSampleRate_ * kAutoAnalysisDurationSeconds));
    autoElapsedSamples_ = 0;
    truePeakHoldLinear_ = 0.0f;

    const int osChoice = static_cast<int>(apvts_.getRawParameterValue("oversampling")->load());
    const int osIdx = std::clamp(osChoice, 0, 2);
    const int osLatency = static_cast<int>(std::round(oversamplers_[static_cast<std::size_t>(osIdx)]->getLatencyInSamples()));
    const int limLatency = static_cast<int>(limiterEngines_[static_cast<std::size_t>(osIdx)].getLatencySamples() / static_cast<std::size_t>(1 << osIdx));
    setLatencySamples(osLatency + limLatency);
}

void ApexLimiterAudioProcessor::releaseResources()
{
    for (auto& engine : limiterEngines_)
        engine.reset();
    lufsMeter_.reset();
    autoAnalysisMeter_.reset();
}

bool ApexLimiterAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;

    return true;
}

void ApexLimiterAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int totalNumInputChannels = getTotalNumInputChannels();
    const int totalNumOutputChannels = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    for (int i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear(i, 0, numSamples);

    if (numSamples == 0 || totalNumOutputChannels == 0)
        return;

    if (resetRequested_.exchange(false, std::memory_order_acq_rel))
    {
        lufsMeter_.resetIntegratedAndPeaks();
        truePeakHoldLinear_ = 0.0f;
        truePeakHoldDb_.store(-100.0f, std::memory_order_relaxed);
    }

    // Handle Auto Analysis state transitions
    if (autoCancelRequested_.exchange(false, std::memory_order_acq_rel))
    {
        autoState_.store(0, std::memory_order_relaxed);
        autoElapsedSamples_ = 0;
        autoProgress_.store(0.0f, std::memory_order_relaxed);
        autoElapsedSec_.store(0.0f, std::memory_order_relaxed);
    }

    if (autoStartRequested_.exchange(false, std::memory_order_acq_rel))
    {
        autoAnalysisMeter_.reset();
        autoElapsedSamples_ = 0;
        autoProgress_.store(0.0f, std::memory_order_relaxed);
        autoElapsedSec_.store(0.0f, std::memory_order_relaxed);
        autoMeasuredLufs_.store(-70.0f, std::memory_order_relaxed);
        autoMeasuredPeakDb_.store(-100.0f, std::memory_order_relaxed);
        autoState_.store(1, std::memory_order_relaxed);
    }

    // Feed pre-limiter input signal to Auto Analyzer when active
    if (autoState_.load(std::memory_order_relaxed) == 1)
    {
        std::array<const float*, 2> inPtrs {
            buffer.getReadPointer(0),
            totalNumOutputChannels > 1 ? buffer.getReadPointer(1) : nullptr
        };
        const std::size_t chCount = static_cast<std::size_t>(std::min(totalNumOutputChannels, 2));
        autoAnalysisMeter_.process(inPtrs.data(), chCount, static_cast<std::size_t>(numSamples));

        autoElapsedSamples_ += static_cast<std::size_t>(numSamples);
        const float elapsedSec = static_cast<float>(static_cast<double>(autoElapsedSamples_) / currentSampleRate_);
        const float progress = std::clamp(static_cast<float>(autoElapsedSamples_) / static_cast<float>(autoTargetSamples_), 0.0f, 1.0f);

        autoElapsedSec_.store(std::min(30.0f, elapsedSec), std::memory_order_relaxed);
        autoProgress_.store(progress, std::memory_order_relaxed);
        autoMeasuredLufs_.store(autoAnalysisMeter_.getIntegratedLufs(), std::memory_order_relaxed);
        autoMeasuredPeakDb_.store(autoAnalysisMeter_.getPeakHoldDb(), std::memory_order_relaxed);

        if (autoElapsedSamples_ >= autoTargetSamples_)
        {
            const int presetIdx = std::clamp(autoPresetIndex_.load(std::memory_order_relaxed),
                                             0, static_cast<int>(apex::dsp::kMasteringPresets.size()) - 1);
            const auto& preset = apex::dsp::kMasteringPresets[static_cast<std::size_t>(presetIdx)];
            const float measuredLufs = autoAnalysisMeter_.getIntegratedLufs();

            float recommendedGain = 0.0f;
            if (measuredLufs > -69.0f)
                recommendedGain = std::clamp(preset.targetLufs - measuredLufs, -12.0f, 24.0f);

            autoPendingGainDb_.store(std::round(recommendedGain * 10.0f) * 0.1f, std::memory_order_relaxed);
            autoPendingCeilingDb_.store(preset.ceilingDbTp, std::memory_order_relaxed);
            autoPendingReleaseMs_.store(preset.recommendedReleaseMs, std::memory_order_relaxed);
            autoState_.store(2, std::memory_order_relaxed);
            triggerAsyncUpdate();
        }
    }

    // Measure input peak
    const float inPeakL = measureBufferPeak(buffer.getReadPointer(0), numSamples);
    const float inPeakR = (totalNumOutputChannels > 1)
        ? measureBufferPeak(buffer.getReadPointer(1), numSamples)
        : inPeakL;

    inputPeakDbL_.store(peakLinearToDb(inPeakL), std::memory_order_relaxed);
    inputPeakDbR_.store(peakLinearToDb(inPeakR), std::memory_order_relaxed);

    const bool bypassed = apvts_.getRawParameterValue("bypass")->load() >= 0.5f;
    const float gainDb = apvts_.getRawParameterValue("gain")->load();
    const float ceilingDb = apvts_.getRawParameterValue("ceiling")->load();
    const float releaseMs = apvts_.getRawParameterValue("release")->load();
    const float lookaheadMs = apvts_.getRawParameterValue("lookahead")->load();
    const float stereoLinkPct = apvts_.getRawParameterValue("stereoLink")->load();
    const bool autoRelease = apvts_.getRawParameterValue("autoRelease")->load() >= 0.5f;
    const int osChoice = std::clamp(static_cast<int>(apvts_.getRawParameterValue("oversampling")->load()), 0, 2);

    float blockTruePeak = 0.0f;

    if (!bypassed)
    {
        const auto osIdx = static_cast<std::size_t>(osChoice);
        auto& os = *oversamplers_[osIdx];
        auto& limiter = limiterEngines_[osIdx];

        limiter.setInputGainDb(gainDb);
        limiter.setCeilingDb(ceilingDb);
        limiter.setReleaseMs(releaseMs);
        limiter.setLookaheadMs(lookaheadMs);
        limiter.setStereoLink(stereoLinkPct * 0.01f);
        limiter.setAutoRelease(autoRelease);

        juce::dsp::AudioBlock<float> block(buffer);
        auto osBlock = os.processSamplesUp(block);

        std::array<float*, 2> osChannelPtrs { nullptr, nullptr };
        const std::size_t osChCount = std::min<std::size_t>(osBlock.getNumChannels(), 2);
        for (std::size_t ch = 0; ch < osChCount; ++ch)
            osChannelPtrs[ch] = osBlock.getChannelPointer(ch);

        limiter.process(osChannelPtrs.data(), osChCount, osBlock.getNumSamples());

        // Measure True Peak on oversampled output
        for (std::size_t ch = 0; ch < osChCount; ++ch)
            blockTruePeak = std::max(blockTruePeak, measureBufferPeak(osChannelPtrs[ch], static_cast<int>(osBlock.getNumSamples())));

        os.processSamplesDown(block);
        gainReductionDb_.store(limiter.getLastGainReductionDb(), std::memory_order_relaxed);
    }
    else
    {
        gainReductionDb_.store(0.0f, std::memory_order_relaxed);
        blockTruePeak = std::max(inPeakL, inPeakR);
    }

    // Measure output peak
    const float outPeakL = measureBufferPeak(buffer.getReadPointer(0), numSamples);
    const float outPeakR = (totalNumOutputChannels > 1)
        ? measureBufferPeak(buffer.getReadPointer(1), numSamples)
        : outPeakL;

    outputPeakDbL_.store(peakLinearToDb(outPeakL), std::memory_order_relaxed);
    outputPeakDbR_.store(peakLinearToDb(outPeakR), std::memory_order_relaxed);

    truePeakHoldLinear_ = std::max(truePeakHoldLinear_, blockTruePeak);
    truePeakDb_.store(peakLinearToDb(blockTruePeak), std::memory_order_relaxed);
    truePeakHoldDb_.store(peakLinearToDb(truePeakHoldLinear_), std::memory_order_relaxed);

    // Feed ITU-R BS.1770-4 LUFS meter at base sample rate
    std::array<const float*, 2> outPtrs {
        buffer.getReadPointer(0),
        totalNumOutputChannels > 1 ? buffer.getReadPointer(1) : nullptr
    };
    lufsMeter_.process(outPtrs.data(),
                       static_cast<std::size_t>(std::min(totalNumOutputChannels, 2)),
                       static_cast<std::size_t>(numSamples));

    momentaryLufs_.store(lufsMeter_.getMomentaryLufs(), std::memory_order_relaxed);
    shortTermLufs_.store(lufsMeter_.getShortTermLufs(), std::memory_order_relaxed);
    integratedLufs_.store(lufsMeter_.getIntegratedLufs(), std::memory_order_relaxed);
    lraLu_.store(lufsMeter_.getLoudnessRangeLu(), std::memory_order_relaxed);
}

void ApexLimiterAudioProcessor::handleAsyncUpdate()
{
    auto setParam = [this](const char* paramId, float plainValue)
    {
        if (auto* param = apvts_.getParameter(paramId))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost(param->convertTo0to1(plainValue));
            param->endChangeGesture();
        }
    };

    setParam("gain", autoPendingGainDb_.load(std::memory_order_relaxed));
    setParam("ceiling", autoPendingCeilingDb_.load(std::memory_order_relaxed));
    setParam("release", autoPendingReleaseMs_.load(std::memory_order_relaxed));
    setParam("autoRelease", 1.0f);
    setParam("oversampling", 2.0f); // 4x True Peak
    setParam("bypass", 0.0f);

    resetMeters();
}

void ApexLimiterAudioProcessor::startAutoAnalysis(int presetIndex) noexcept
{
    autoPresetIndex_.store(std::clamp(presetIndex, 0, static_cast<int>(apex::dsp::kMasteringPresets.size()) - 1),
                           std::memory_order_relaxed);
    autoStartRequested_.store(true, std::memory_order_release);
}

void ApexLimiterAudioProcessor::cancelAutoAnalysis() noexcept
{
    autoCancelRequested_.store(true, std::memory_order_release);
}

void ApexLimiterAudioProcessor::setSelectedAutoPreset(int presetIndex) noexcept
{
    autoPresetIndex_.store(std::clamp(presetIndex, 0, static_cast<int>(apex::dsp::kMasteringPresets.size()) - 1),
                           std::memory_order_relaxed);
}

ApexLimiterAudioProcessor::MeteringSnapshot ApexLimiterAudioProcessor::getMeteringSnapshot() const noexcept
{
    MeteringSnapshot snap;
    snap.inputPeakDbL = inputPeakDbL_.load(std::memory_order_relaxed);
    snap.inputPeakDbR = inputPeakDbR_.load(std::memory_order_relaxed);
    snap.outputPeakDbL = outputPeakDbL_.load(std::memory_order_relaxed);
    snap.outputPeakDbR = outputPeakDbR_.load(std::memory_order_relaxed);
    snap.gainReductionDb = gainReductionDb_.load(std::memory_order_relaxed);
    snap.momentaryLufs = momentaryLufs_.load(std::memory_order_relaxed);
    snap.shortTermLufs = shortTermLufs_.load(std::memory_order_relaxed);
    snap.integratedLufs = integratedLufs_.load(std::memory_order_relaxed);
    snap.lraLu = lraLu_.load(std::memory_order_relaxed);
    snap.truePeakDb = truePeakDb_.load(std::memory_order_relaxed);
    snap.truePeakHoldDb = truePeakHoldDb_.load(std::memory_order_relaxed);
    return snap;
}

ApexLimiterAudioProcessor::AutoAnalysisSnapshot ApexLimiterAudioProcessor::getAutoAnalysisSnapshot() const noexcept
{
    AutoAnalysisSnapshot snap;
    snap.state = autoState_.load(std::memory_order_relaxed);
    snap.presetIndex = autoPresetIndex_.load(std::memory_order_relaxed);
    snap.progress = autoProgress_.load(std::memory_order_relaxed);
    snap.elapsedSeconds = autoElapsedSec_.load(std::memory_order_relaxed);
    snap.measuredInputLufs = autoMeasuredLufs_.load(std::memory_order_relaxed);
    snap.measuredInputPeakDb = autoMeasuredPeakDb_.load(std::memory_order_relaxed);
    snap.appliedGainDb = autoPendingGainDb_.load(std::memory_order_relaxed);
    snap.appliedCeilingDb = autoPendingCeilingDb_.load(std::memory_order_relaxed);
    return snap;
}

void ApexLimiterAudioProcessor::resetMeters() noexcept
{
    resetRequested_.store(true, std::memory_order_release);
}

bool ApexLimiterAudioProcessor::hasEditor() const { return true; }

juce::AudioProcessorEditor* ApexLimiterAudioProcessor::createEditor()
{
    return new ApexLimiterAudioProcessorEditor(*this);
}

void ApexLimiterAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts_.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void ApexLimiterAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts_.state.getType()))
        apvts_.replaceState(juce::ValueTree::fromXml(*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ApexLimiterAudioProcessor();
}
