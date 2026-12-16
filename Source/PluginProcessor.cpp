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
        "Ganancia",
        juce::NormalisableRange<float>(-12.0f, 24.0f, 0.05f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "ceiling", 1 },
        "Techo",
        juce::NormalisableRange<float>(-12.0f, 0.0f, 0.1f),
        -1.0f,
        juce::AudioParameterFloatAttributes().withLabel("dBTP")));

    auto releaseRange = juce::NormalisableRange<float>(10.0f, 1000.0f, 1.0f);
    releaseRange.setSkewForCentre(150.0f);
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "release", 1 },
        "Liberacion",
        releaseRange,
        120.0f,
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

    juce::StringArray platformNames;
    for (const auto& preset : apex::dsp::kMasteringPresets)
        platformNames.add(preset.name);

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "platform", 1 },
        "Plataforma",
        platformNames,
        0));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "customTarget", 1 },
        "Objetivo personalizado",
        juce::NormalisableRange<float>(-30.0f, -6.0f, 0.5f),
        -14.0f,
        juce::AudioParameterFloatAttributes().withLabel("LUFS")));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "learnTime", 1 },
        "Tiempo de escucha",
        juce::StringArray { "10 s", "20 s", "30 s", "60 s" },
        2));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "compare", 1 },
        "Comparar original",
        false));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "delta", 1 },
        "Escuchar diferencia",
        false));

    return { params.begin(), params.end() };
}

const juce::String ApexLimiterAudioProcessor::getName() const { return JucePlugin_Name; }
bool ApexLimiterAudioProcessor::acceptsMidi() const { return false; }
bool ApexLimiterAudioProcessor::producesMidi() const { return false; }
bool ApexLimiterAudioProcessor::isMidiEffect() const { return false; }
double ApexLimiterAudioProcessor::getTailLengthSeconds() const { return 0.02; }
juce::AudioProcessorParameter* ApexLimiterAudioProcessor::getBypassParameter() const { return apvts_.getParameter("bypass"); }

int ApexLimiterAudioProcessor::getNumPrograms() { return 1; }
int ApexLimiterAudioProcessor::getCurrentProgram() { return 0; }
void ApexLimiterAudioProcessor::setCurrentProgram(int) {}
const juce::String ApexLimiterAudioProcessor::getProgramName(int) { return "Default"; }
void ApexLimiterAudioProcessor::changeProgramName(int, const juce::String&) {}

void ApexLimiterAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate_ = std::max(8000.0, sampleRate);
    preparedMaxBlockSize_ = std::max(1, samplesPerBlock);
    const auto numChannels = static_cast<std::size_t>(std::max(1, getTotalNumOutputChannels()));
    const float currentLookaheadMs = apvts_.getRawParameterValue("lookahead")->load();

    for (std::size_t idx = 0; idx < 3; ++idx)
    {
        const int factorOrder = static_cast<int>(idx); // 0 -> 1x, 1 -> 2x, 2 -> 4x
        oversamplers_[idx] = std::make_unique<juce::dsp::Oversampling<float>>(
            static_cast<int>(numChannels),
            factorOrder,
            juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR,
            true);

        oversamplers_[idx]->initProcessing(static_cast<std::size_t>(preparedMaxBlockSize_));
        oversamplers_[idx]->reset();

        const double osSampleRate = currentSampleRate_ * static_cast<double>(1 << factorOrder);
        limiterEngines_[idx].prepare(osSampleRate, numChannels);
        limiterEngines_[idx].setLookaheadMs(currentLookaheadMs);
    }

    const std::size_t maxDryDelay = static_cast<std::size_t>(std::ceil(0.025 * currentSampleRate_)) + 128;
    for (auto& dl : dryDelayLines_)
        dl.prepare(maxDryDelay);

    dryScratchL_.assign(static_cast<std::size_t>(preparedMaxBlockSize_), 0.0f);
    dryScratchR_.assign(static_cast<std::size_t>(preparedMaxBlockSize_), 0.0f);

    inputLufsMeter_.prepare(currentSampleRate_, numChannels);
    lufsMeter_.prepare(currentSampleRate_, numChannels);
    autoAnalysisMeter_.prepare(currentSampleRate_, numChannels);

    const int durSec = autoDurationSec_.load(std::memory_order_relaxed);
    autoTargetSamples_ = static_cast<std::size_t>(std::round(currentSampleRate_ * static_cast<double>(durSec)));
    autoElapsedSamples_ = 0;
    truePeakHoldLinear_ = 0.0f;
    compareMakeupLinear_ = 1.0f;
    uiInPeakLLinear_ = 0.0f;
    uiInPeakRLinear_ = 0.0f;
    uiOutPeakLLinear_ = 0.0f;
    uiOutPeakRLinear_ = 0.0f;
    uiTruePeakLinear_ = 0.0f;
    uiMinGrLinear_ = 1.0f;
    wasBypassed_ = false;

    const int osChoice = static_cast<int>(apvts_.getRawParameterValue("oversampling")->load());
    const int osIdx = std::clamp(osChoice, 0, 2);
    const int osLatency = static_cast<int>(std::round(oversamplers_[static_cast<std::size_t>(osIdx)]->getLatencyInSamples()));
    const int limLatency = static_cast<int>(limiterEngines_[static_cast<std::size_t>(osIdx)].getLatencySamples() / static_cast<std::size_t>(1 << osIdx));
    lastReportedLatency_ = osLatency + limLatency;
    for (auto& dl : dryDelayLines_)
        dl.setDelaySamples(static_cast<std::size_t>(std::max(0, lastReportedLatency_)));
    setLatencySamples(lastReportedLatency_);
}

void ApexLimiterAudioProcessor::releaseResources()
{
    for (auto& engine : limiterEngines_)
        engine.reset();
    for (auto& dl : dryDelayLines_)
        dl.reset();
    inputLufsMeter_.reset();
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
        inputLufsMeter_.reset();
        lufsMeter_.reset();
        truePeakHoldLinear_ = 0.0f;
        truePeakHoldDb_.store(-100.0f, std::memory_order_relaxed);
        inputShortTermLufs_.store(-70.0f, std::memory_order_relaxed);
        momentaryLufs_.store(-70.0f, std::memory_order_relaxed);
        shortTermLufs_.store(-70.0f, std::memory_order_relaxed);
        integratedLufs_.store(-70.0f, std::memory_order_relaxed);
        lraLu_.store(0.0f, std::memory_order_relaxed);
    }

    // Feed live pre-limiter input LUFS meter
    {
        std::array<const float*, 2> inPtrs {
            buffer.getReadPointer(0),
            totalNumOutputChannels > 1 ? buffer.getReadPointer(1) : nullptr
        };
        const std::size_t chCount = static_cast<std::size_t>(std::min(totalNumOutputChannels, 2));
        inputLufsMeter_.process(inPtrs.data(), chCount, static_cast<std::size_t>(numSamples));
        inputShortTermLufs_.store(inputLufsMeter_.getShortTermLufs(), std::memory_order_relaxed);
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
        const int durSec = autoDurationSec_.load(std::memory_order_relaxed);
        autoTargetSamples_ = static_cast<std::size_t>(std::round(currentSampleRate_ * static_cast<double>(durSec)));
        autoAnalysisMeter_.reset();
        autoElapsedSamples_ = 0;
        autoProgress_.store(0.0f, std::memory_order_relaxed);
        autoElapsedSec_.store(0.0f, std::memory_order_relaxed);
        autoMeasuredLufs_.store(-70.0f, std::memory_order_relaxed);
        autoMeasuredPeakDb_.store(-100.0f, std::memory_order_relaxed);
        autoTargetUnreachable_.store(false, std::memory_order_relaxed);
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
        const float durSec = static_cast<float>(autoDurationSec_.load(std::memory_order_relaxed));
        const float elapsedSec = static_cast<float>(static_cast<double>(autoElapsedSamples_) / currentSampleRate_);
        const float progress = std::clamp(static_cast<float>(autoElapsedSamples_) / static_cast<float>(std::max<std::size_t>(1, autoTargetSamples_)), 0.0f, 1.0f);

        autoElapsedSec_.store(std::min(durSec, elapsedSec), std::memory_order_relaxed);
        autoProgress_.store(progress, std::memory_order_relaxed);
        autoMeasuredLufs_.store(autoAnalysisMeter_.getIntegratedLufs(), std::memory_order_relaxed);
        autoMeasuredPeakDb_.store(autoAnalysisMeter_.getPeakHoldDb(), std::memory_order_relaxed);

        if (autoElapsedSamples_ >= autoTargetSamples_)
        {
            const int presetIdx = std::clamp(autoPresetIndex_.load(std::memory_order_relaxed),
                                             0, static_cast<int>(apex::dsp::kMasteringPresets.size()) - 1);
            const auto& preset = apex::dsp::kMasteringPresets[static_cast<std::size_t>(presetIdx)];
            const float targetLufs = autoTargetLufs_.load(std::memory_order_relaxed);
            const float targetCeiling = autoTargetCeilingDb_.load(std::memory_order_relaxed);
            const float measuredLufs = autoAnalysisMeter_.getIntegratedLufs();
            const float measuredPeakDb = autoAnalysisMeter_.getPeakHoldDb();

            if (measuredLufs > -69.0f)
            {
                const float rawGain = targetLufs - measuredLufs;
                const float clampedGain = std::clamp(rawGain, -12.0f, 24.0f);
                const bool unreachable = (rawGain > 24.0f);

                // Estimate output loudness accounting for ceiling compression
                const float estOutPeak = measuredPeakDb + clampedGain;
                const float overshoot = std::max(0.0f, estOutPeak - targetCeiling);
                const float estOutLufs = std::min(targetLufs, measuredLufs + clampedGain - overshoot * 0.25f);
                const float estPlr = std::max(0.0f, targetCeiling - estOutLufs);

                autoPendingGainDb_.store(std::round(clampedGain * 20.0f) * 0.05f, std::memory_order_relaxed);
                autoPendingCeilingDb_.store(targetCeiling, std::memory_order_relaxed);
                autoPendingReleaseMs_.store(preset.recommendedReleaseMs, std::memory_order_relaxed);
                autoEstimatedOutLufs_.store(estOutLufs, std::memory_order_relaxed);
                autoEstimatedPlrLu_.store(estPlr, std::memory_order_relaxed);
                autoTargetUnreachable_.store(unreachable, std::memory_order_relaxed);
                autoState_.store(2, std::memory_order_relaxed);
                autoApplyPending_.store(true, std::memory_order_release);
                triggerAsyncUpdate();
            }
            else
            {
                autoState_.store(3, std::memory_order_relaxed);
            }
        }
    }

    // Measure input peak
    const float inPeakL = measureBufferPeak(buffer.getReadPointer(0), numSamples);
    const float inPeakR = (totalNumOutputChannels > 1)
        ? measureBufferPeak(buffer.getReadPointer(1), numSamples)
        : inPeakL;

    const float blockDecay = static_cast<float>(std::exp(-static_cast<double>(numSamples) / (0.065 * currentSampleRate_)));
    uiInPeakLLinear_ = std::max(inPeakL, uiInPeakLLinear_ * blockDecay);
    uiInPeakRLinear_ = std::max(inPeakR, uiInPeakRLinear_ * blockDecay);
    inputPeakDbL_.store(peakLinearToDb(uiInPeakLLinear_), std::memory_order_relaxed);
    inputPeakDbR_.store(peakLinearToDb(uiInPeakRLinear_), std::memory_order_relaxed);

    const bool bypassed = apvts_.getRawParameterValue("bypass")->load() >= 0.5f;
    const float gainDb = apvts_.getRawParameterValue("gain")->load();
    const float ceilingDb = apvts_.getRawParameterValue("ceiling")->load();
    const float releaseMs = apvts_.getRawParameterValue("release")->load();
    const float lookaheadMs = apvts_.getRawParameterValue("lookahead")->load();
    const float stereoLinkPct = apvts_.getRawParameterValue("stereoLink")->load();
    const bool autoRelease = apvts_.getRawParameterValue("autoRelease")->load() >= 0.5f;
    const int osChoice = std::clamp(static_cast<int>(apvts_.getRawParameterValue("oversampling")->load()), 0, 2);
    const bool compareMode = apvts_.getRawParameterValue("compare")->load() >= 0.5f;
    const bool deltaMode = apvts_.getRawParameterValue("delta")->load() >= 0.5f;

    float blockTruePeak = 0.0f;
    float blockMinGrLinear = 1.0f;

    if (!bypassed)
    {
        const auto osIdx = static_cast<std::size_t>(osChoice);
        auto& os = *oversamplers_[osIdx];
        auto& limiter = limiterEngines_[osIdx];

        if (wasBypassed_)
        {
            os.reset();
            limiter.reset();
            for (auto& dl : dryDelayLines_)
                dl.reset();
            wasBypassed_ = false;
        }

        limiter.setInputGainDb(gainDb);
        limiter.setCeilingDb(ceilingDb);
        limiter.setReleaseMs(releaseMs);
        limiter.setLookaheadMs(lookaheadMs);
        limiter.setStereoLink(stereoLinkPct * 0.01f);
        limiter.setAutoRelease(autoRelease);

        // Update host PDC latency on message thread when oversampling or lookahead changes
        const int osLatency = static_cast<int>(std::round(os.getLatencyInSamples()));
        const int limLatency = static_cast<int>(limiter.getLatencySamples() / static_cast<std::size_t>(1 << osIdx));
        const int totalLatency = osLatency + limLatency;
        if (totalLatency != lastReportedLatency_)
        {
            lastReportedLatency_ = totalLatency;
            for (auto& dl : dryDelayLines_)
                dl.setDelaySamples(static_cast<std::size_t>(std::max(0, totalLatency)));
            pendingLatencySamples_.store(totalLatency, std::memory_order_relaxed);
            latencyUpdatePending_.store(true, std::memory_order_release);
            triggerAsyncUpdate();
        }

        // Capture dry delayed input if compare/delta is needed (kept warm continuously to avoid switch clicks)
        const bool needDry = (compareMode || deltaMode) && numSamples <= static_cast<int>(dryScratchL_.size());
        if (totalNumOutputChannels >= 1)
        {
            auto* in0 = buffer.getReadPointer(0);
            auto* in1 = totalNumOutputChannels > 1 ? buffer.getReadPointer(1) : nullptr;
            for (int i = 0; i < numSamples; ++i)
            {
                const float d0 = dryDelayLines_[0].processSample(in0[i]);
                if (needDry)
                    dryScratchL_[static_cast<std::size_t>(i)] = d0;
                if (in1 != nullptr)
                {
                    const float d1 = dryDelayLines_[1].processSample(in1[i]);
                    if (needDry)
                        dryScratchR_[static_cast<std::size_t>(i)] = d1;
                }
            }
        }

        // Process limiter in chunks <= preparedMaxBlockSize_
        int offset = 0;
        while (offset < numSamples)
        {
            const int chunk = std::min(numSamples - offset, preparedMaxBlockSize_);
            juce::dsp::AudioBlock<float> fullBlock(buffer);
            auto subBlock = fullBlock.getSubBlock(static_cast<std::size_t>(offset), static_cast<std::size_t>(chunk));
            auto osBlock = os.processSamplesUp(subBlock);

            std::array<float*, 2> osChannelPtrs { nullptr, nullptr };
            const std::size_t osChCount = std::min<std::size_t>(osBlock.getNumChannels(), 2);
            for (std::size_t ch = 0; ch < osChCount; ++ch)
                osChannelPtrs[ch] = osBlock.getChannelPointer(ch);

            limiter.process(osChannelPtrs.data(), osChCount, osBlock.getNumSamples());

            for (std::size_t ch = 0; ch < osChCount; ++ch)
                blockTruePeak = std::max(blockTruePeak, measureBufferPeak(osChannelPtrs[ch], static_cast<int>(osBlock.getNumSamples())));

            os.processSamplesDown(subBlock);
            blockMinGrLinear = std::min(blockMinGrLinear, apex::dsp::LimiterEngine::dbToLinear(limiter.getLastGainReductionDb()));
            offset += chunk;
        }

        uiMinGrLinear_ = std::min(blockMinGrLinear, 1.0f - (1.0f - uiMinGrLinear_) * blockDecay);
        gainReductionDb_.store(apex::dsp::LimiterEngine::linearToDb(std::max(1e-6f, uiMinGrLinear_)), std::memory_order_relaxed);

        // Update LUFS/TruePeak meters on the actual limited output BEFORE Compare/Delta auditioning
        const float limPeakL = measureBufferPeak(buffer.getReadPointer(0), numSamples);
        const float limPeakR = (totalNumOutputChannels > 1)
            ? measureBufferPeak(buffer.getReadPointer(1), numSamples)
            : limPeakL;

        blockTruePeak = std::max(blockTruePeak, std::max(limPeakL, limPeakR));

        uiOutPeakLLinear_ = std::max(limPeakL, uiOutPeakLLinear_ * blockDecay);
        uiOutPeakRLinear_ = std::max(limPeakR, uiOutPeakRLinear_ * blockDecay);
        uiTruePeakLinear_ = std::max(blockTruePeak, uiTruePeakLinear_ * blockDecay);

        outputPeakDbL_.store(peakLinearToDb(uiOutPeakLLinear_), std::memory_order_relaxed);
        outputPeakDbR_.store(peakLinearToDb(uiOutPeakRLinear_), std::memory_order_relaxed);

        truePeakHoldLinear_ = std::max(truePeakHoldLinear_, blockTruePeak);
        truePeakDb_.store(peakLinearToDb(uiTruePeakLinear_), std::memory_order_relaxed);
        truePeakHoldDb_.store(peakLinearToDb(truePeakHoldLinear_), std::memory_order_relaxed);

        std::array<const float*, 2> outPtrs {
            buffer.getReadPointer(0),
            totalNumOutputChannels > 1 ? buffer.getReadPointer(1) : nullptr
        };
        lufsMeter_.process(outPtrs.data(),
                           static_cast<std::size_t>(std::min(totalNumOutputChannels, 2)),
                           static_cast<std::size_t>(numSamples));

        const float outShort = lufsMeter_.getShortTermLufs();
        const float inShort = inputLufsMeter_.getShortTermLufs();
        momentaryLufs_.store(lufsMeter_.getMomentaryLufs(), std::memory_order_relaxed);
        shortTermLufs_.store(outShort, std::memory_order_relaxed);
        integratedLufs_.store(lufsMeter_.getIntegratedLufs(), std::memory_order_relaxed);
        lraLu_.store(lufsMeter_.getLoudnessRangeLu(), std::memory_order_relaxed);

        if (outShort > -55.0f && inShort > -55.0f && !compareMode)
        {
            const float targetMakeupDb = std::clamp(outShort - inShort, -12.0f, 24.0f);
            const float targetMakeup = apex::dsp::LimiterEngine::dbToLinear(targetMakeupDb);
            compareMakeupLinear_ = compareMakeupLinear_ * 0.9f + targetMakeup * 0.1f;
        }

        // Audition overrides: Delta ("Escuchar solo lo que se quita") or Compare ("Comparar original al mismo volumen")
        if (deltaMode && needDry)
        {
            const float inGainLin = apex::dsp::LimiterEngine::dbToLinear(gainDb);
            auto* out0 = buffer.getWritePointer(0);
            for (int i = 0; i < numSamples; ++i)
                out0[i] = dryScratchL_[static_cast<std::size_t>(i)] * inGainLin - out0[i];

            if (totalNumOutputChannels > 1)
            {
                auto* out1 = buffer.getWritePointer(1);
                for (int i = 0; i < numSamples; ++i)
                    out1[i] = dryScratchR_[static_cast<std::size_t>(i)] * inGainLin - out1[i];
            }
        }
        else if (compareMode && needDry)
        {
            auto* out0 = buffer.getWritePointer(0);
            for (int i = 0; i < numSamples; ++i)
                out0[i] = dryScratchL_[static_cast<std::size_t>(i)] * compareMakeupLinear_;

            if (totalNumOutputChannels > 1)
            {
                auto* out1 = buffer.getWritePointer(1);
                for (int i = 0; i < numSamples; ++i)
                    out1[i] = dryScratchR_[static_cast<std::size_t>(i)] * compareMakeupLinear_;
            }
        }
    }
    else
    {
        wasBypassed_ = true;
        uiMinGrLinear_ = 1.0f;
        gainReductionDb_.store(0.0f, std::memory_order_relaxed);
        blockTruePeak = std::max(inPeakL, inPeakR);

        uiOutPeakLLinear_ = uiInPeakLLinear_;
        uiOutPeakRLinear_ = uiInPeakRLinear_;
        uiTruePeakLinear_ = std::max(blockTruePeak, uiTruePeakLinear_ * blockDecay);
        outputPeakDbL_.store(peakLinearToDb(uiOutPeakLLinear_), std::memory_order_relaxed);
        outputPeakDbR_.store(peakLinearToDb(uiOutPeakRLinear_), std::memory_order_relaxed);
        truePeakHoldLinear_ = std::max(truePeakHoldLinear_, blockTruePeak);
        truePeakDb_.store(peakLinearToDb(uiTruePeakLinear_), std::memory_order_relaxed);
        truePeakHoldDb_.store(peakLinearToDb(truePeakHoldLinear_), std::memory_order_relaxed);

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
}

void ApexLimiterAudioProcessor::handleAsyncUpdate()
{
    if (latencyUpdatePending_.exchange(false, std::memory_order_acq_rel))
    {
        setLatencySamples(pendingLatencySamples_.load(std::memory_order_relaxed));
    }

    if (autoApplyPending_.exchange(false, std::memory_order_acq_rel))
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
}

void ApexLimiterAudioProcessor::startAutoAnalysis(int presetIndex, float targetLufs, float ceilingDbTp, int durationSeconds) noexcept
{
    autoPresetIndex_.store(std::clamp(presetIndex, 0, static_cast<int>(apex::dsp::kMasteringPresets.size()) - 1),
                           std::memory_order_relaxed);
    autoTargetLufs_.store(std::clamp(targetLufs, -30.0f, -6.0f), std::memory_order_relaxed);
    autoTargetCeilingDb_.store(std::clamp(ceilingDbTp, -12.0f, 0.0f), std::memory_order_relaxed);
    autoDurationSec_.store(std::clamp(durationSeconds, 10, 60), std::memory_order_relaxed);
    autoStartRequested_.store(true, std::memory_order_release);
}

void ApexLimiterAudioProcessor::cancelAutoAnalysis() noexcept
{
    autoCancelRequested_.store(true, std::memory_order_release);
}

void ApexLimiterAudioProcessor::applyPlatformDefaults(int presetIndex, bool updateGainOnlyIfNotCustom)
{
    const int idx = std::clamp(presetIndex, 0, static_cast<int>(apex::dsp::kMasteringPresets.size()) - 1);
    autoPresetIndex_.store(idx, std::memory_order_relaxed);
    const auto& preset = apex::dsp::kMasteringPresets[static_cast<std::size_t>(idx)];
    if (!preset.isCustom && !updateGainOnlyIfNotCustom)
    {
        if (auto* p = apvts_.getParameter("ceiling"))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(preset.ceilingDbTp));
            p->endChangeGesture();
        }
        if (auto* p = apvts_.getParameter("release"))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(preset.recommendedReleaseMs));
            p->endChangeGesture();
        }
    }
}

ApexLimiterAudioProcessor::MeteringSnapshot ApexLimiterAudioProcessor::getMeteringSnapshot() const noexcept
{
    MeteringSnapshot snap;
    snap.inputPeakDbL = inputPeakDbL_.load(std::memory_order_relaxed);
    snap.inputPeakDbR = inputPeakDbR_.load(std::memory_order_relaxed);
    snap.inputShortTermLufs = inputShortTermLufs_.load(std::memory_order_relaxed);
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
    snap.durationSeconds = autoDurationSec_.load(std::memory_order_relaxed);
    snap.progress = autoProgress_.load(std::memory_order_relaxed);
    snap.elapsedSeconds = autoElapsedSec_.load(std::memory_order_relaxed);
    snap.targetLufs = autoTargetLufs_.load(std::memory_order_relaxed);
    snap.targetCeilingDb = autoTargetCeilingDb_.load(std::memory_order_relaxed);
    snap.measuredInputLufs = autoMeasuredLufs_.load(std::memory_order_relaxed);
    snap.measuredInputPeakDb = autoMeasuredPeakDb_.load(std::memory_order_relaxed);
    snap.appliedGainDb = autoPendingGainDb_.load(std::memory_order_relaxed);
    snap.appliedCeilingDb = autoPendingCeilingDb_.load(std::memory_order_relaxed);
    snap.estimatedOutputLufs = autoEstimatedOutLufs_.load(std::memory_order_relaxed);
    snap.estimatedPlrLu = autoEstimatedPlrLu_.load(std::memory_order_relaxed);
    snap.targetUnreachable = autoTargetUnreachable_.load(std::memory_order_relaxed);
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
    xml->setAttribute("editorWidth", getEditorWidth());
    xml->setAttribute("editorHeight", getEditorHeight());
    copyXmlToBinary(*xml, destData);
}

void ApexLimiterAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts_.state.getType()))
    {
        const int w = xmlState->getIntAttribute("editorWidth", 1050);
        const int h = xmlState->getIntAttribute("editorHeight", 700);
        setEditorSize(w, h);
        apvts_.replaceState(juce::ValueTree::fromXml(*xmlState));
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ApexLimiterAudioProcessor();
}
