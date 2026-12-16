#pragma once

#include "CircularBuffer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace apex::dsp
{

/**
 * Lookahead Brickwall Limiter Engine (pure C++17, zero allocations in process).
 *
 * Uses a lookahead delay line paired with a monotonic sliding-window peak
 * detector and a dual-stage (fast attack-ramp / smooth release) gain computer
 * so transients are caught before they hit the ceiling without hard clipping.
 */
class LimiterEngine
{
public:
    static constexpr double kMaxLookaheadMs = 15.0;
    static constexpr std::size_t kMaxChannels = 2;

    void prepare(double sampleRate, std::size_t numChannels)
    {
        sampleRate_ = std::max(8000.0, sampleRate);
        numChannels_ = std::min(numChannels, kMaxChannels);

        const auto maxDelaySamples = static_cast<std::size_t>(
            std::ceil(kMaxLookaheadMs * 0.001 * sampleRate_)) + 4;

        for (std::size_t ch = 0; ch < kMaxChannels; ++ch)
        {
            delayLines_[ch].prepare(maxDelaySamples);
        }

        // Pre-allocate sliding window buffer for lookahead peak hold
        peakWindowCapacity_ = maxDelaySamples + 2;
        for (std::size_t ch = 0; ch < kMaxChannels; ++ch)
        {
            peakDequeIndices_[ch].assign(peakWindowCapacity_, 0);
            peakDequeValues_[ch].assign(peakWindowCapacity_, 0.0f);
        }

        reset();
        updateLookaheadCoefficients();
        updateReleaseCoefficients();
        autoEnvCoeff_ = timeConstantToCoeff(150.0f, sampleRate_);
    }

    void reset()
    {
        for (std::size_t ch = 0; ch < kMaxChannels; ++ch)
        {
            delayLines_[ch].reset();
            gainEnvelope_[ch] = 1.0f;
            smoothGain_[ch] = 1.0f;
            dequeHead_[ch] = 0;
            dequeTail_[ch] = 0;
        }
        sampleCounter_ = 0;
        crestFactorEnv_ = 0.0f;
        lastMaxGainReductionDb_ = 0.0f;
    }

    void setInputGainDb(float gainDb) noexcept
    {
        inputGainLinear_ = dbToLinear(gainDb);
    }

    void setCeilingDb(float ceilingDb) noexcept
    {
        ceilingLinear_ = dbToLinear(std::min(0.0f, ceilingDb));
    }

    void setLookaheadMs(float lookaheadMs) noexcept
    {
        const float clamped = std::clamp(lookaheadMs, 0.5f, static_cast<float>(kMaxLookaheadMs));
        if (std::abs(clamped - lookaheadMs_) > 1e-5f)
        {
            lookaheadMs_ = clamped;
            updateLookaheadCoefficients();
        }
    }

    void setReleaseMs(float releaseMs) noexcept
    {
        const float clamped = std::clamp(releaseMs, 5.0f, 2000.0f);
        if (std::abs(clamped - releaseMs_) > 1e-5f)
        {
            releaseMs_ = clamped;
            updateReleaseCoefficients();
        }
    }

    void setAutoRelease(bool enabled) noexcept
    {
        autoRelease_ = enabled;
    }

    void setStereoLink(float linkNormalized) noexcept
    {
        stereoLink_ = std::clamp(linkNormalized, 0.0f, 1.0f);
    }

    std::size_t getLatencySamples() const noexcept
    {
        return lookaheadSamples_;
    }

    float getLastGainReductionDb() const noexcept
    {
        return lastMaxGainReductionDb_;
    }

    /**
     * Process audio in-place. `channels` must have `numChannels` pointers,
     * each pointing to `numSamples` floats.
     */
    void process(float* const* channels, std::size_t numChannels, std::size_t numSamples) noexcept
    {
        const std::size_t activeChannels = std::min(numChannels, numChannels_);
        if (activeChannels == 0 || numSamples == 0)
            return;

        float blockMaxGrLinear = 1.0f;
        float releaseCoeff = baseReleaseCoeff_;

        for (std::size_t i = 0; i < numSamples; ++i)
        {
            std::array<float, kMaxChannels> requiredGain { 1.0f, 1.0f };

            // 1. Apply input gain, push into delay line, and compute sliding-window peak
            for (std::size_t ch = 0; ch < activeChannels; ++ch)
            {
                const float inSample = channels[ch][i] * inputGainLinear_;
                delayLines_[ch].push(inSample);

                const float absSample = std::abs(inSample);
                const float windowPeak = pushAndGetWindowMax(ch, absSample, sampleCounter_);

                if (windowPeak > ceilingLinear_ && windowPeak > 1e-12f)
                    requiredGain[ch] = ceilingLinear_ / windowPeak;
                else
                    requiredGain[ch] = 1.0f;
            }

            // 2. Stereo linking
            if (activeChannels == 2)
            {
                const float minGain = std::min(requiredGain[0], requiredGain[1]);
                requiredGain[0] = requiredGain[0] * (1.0f - stereoLink_) + minGain * stereoLink_;
                requiredGain[1] = requiredGain[1] * (1.0f - stereoLink_) + minGain * stereoLink_;
            }

            // 3. Auto-release adaptation based on instantaneous gain reduction depth
            if (autoRelease_)
            {
                const float minReq = (activeChannels == 2)
                    ? std::min(requiredGain[0], requiredGain[1])
                    : requiredGain[0];
                const float grAmount = 1.0f - minReq; // 0..1
                crestFactorEnv_ = crestFactorEnv_ * autoEnvCoeff_ + grAmount * (1.0f - autoEnvCoeff_);
                if ((i & 15) == 0)
                {
                    // Deeper sustained limiting -> slower release; brief transients -> faster release
                    const float dynamicReleaseMs = releaseMs_ * (0.35f + 1.65f * std::clamp(crestFactorEnv_ * 2.5f, 0.0f, 1.0f));
                    releaseCoeff = timeConstantToCoeff(dynamicReleaseMs, sampleRate_);
                }
            }
            else
            {
                releaseCoeff = baseReleaseCoeff_;
            }

            // 4. Smooth gain envelope (fast attack over lookahead, smooth release) and apply to delayed signal
            for (std::size_t ch = 0; ch < activeChannels; ++ch)
            {
                const float target = requiredGain[ch];
                if (target < gainEnvelope_[ch])
                    gainEnvelope_[ch] = target + attackCoeff_ * (gainEnvelope_[ch] - target);
                else
                    gainEnvelope_[ch] = target + releaseCoeff * (gainEnvelope_[ch] - target);

                // Second smoothing stage for ultra-clean gain transitions
                smoothGain_[ch] = gainEnvelope_[ch] + smoothCoeff_ * (smoothGain_[ch] - gainEnvelope_[ch]);
                const float finalGain = std::clamp(smoothGain_[ch], 0.0f, 1.0f);

                float delayed = delayLines_[ch].readDelayed() * finalGain;

                // Safety brickwall clamp at ceiling (catches any residual numerical overshoot)
                if (delayed > ceilingLinear_)
                    delayed = ceilingLinear_;
                else if (delayed < -ceilingLinear_)
                    delayed = -ceilingLinear_;

                channels[ch][i] = delayed;
                blockMaxGrLinear = std::min(blockMaxGrLinear, finalGain);
            }

            ++sampleCounter_;
        }

        lastMaxGainReductionDb_ = linearToDb(std::max(1e-6f, blockMaxGrLinear));
    }

    static inline float dbToLinear(float db) noexcept
    {
        return std::pow(10.0f, db * 0.05f);
    }

    static inline float linearToDb(float linear) noexcept
    {
        return 20.0f * std::log10(std::max(1e-9f, linear));
    }

private:
    void updateLookaheadCoefficients() noexcept
    {
        lookaheadSamples_ = static_cast<std::size_t>(
            std::max(1.0, std::round(lookaheadMs_ * 0.001 * sampleRate_)));

        for (std::size_t ch = 0; ch < kMaxChannels; ++ch)
            delayLines_[ch].setDelaySamples(lookaheadSamples_);

        // Attack reaches >99% within lookahead window to avoid hard-clipping transients
        const double attackTimeMs = std::max(0.08, static_cast<double>(lookaheadMs_) * 0.20);
        attackCoeff_ = timeConstantToCoeff(static_cast<float>(attackTimeMs), sampleRate_);
        smoothCoeff_ = timeConstantToCoeff(std::max(0.03f, lookaheadMs_ * 0.08f), sampleRate_);
    }

    void updateReleaseCoefficients() noexcept
    {
        baseReleaseCoeff_ = timeConstantToCoeff(releaseMs_, sampleRate_);
    }

    static inline float timeConstantToCoeff(float timeMs, double sampleRate) noexcept
    {
        const double samples = std::max(1.0, static_cast<double>(timeMs) * 0.001 * sampleRate);
        return static_cast<float>(std::exp(-1.0 / samples));
    }

    // Monotonic decreasing deque in fixed-size ring buffer (O(1) amortized, zero alloc)
    inline float pushAndGetWindowMax(std::size_t ch, float value, std::size_t index) noexcept
    {
        auto& indices = peakDequeIndices_[ch];
        auto& values = peakDequeValues_[ch];
        std::size_t& head = dequeHead_[ch];
        std::size_t& tail = dequeTail_[ch];

        // Pop smaller elements from back
        while (head != tail)
        {
            const std::size_t prevTail = (tail + peakWindowCapacity_ - 1) % peakWindowCapacity_;
            if (values[prevTail] <= value)
                tail = prevTail;
            else
                break;
        }

        indices[tail] = index;
        values[tail] = value;
        tail = (tail + 1) % peakWindowCapacity_;

        // Pop expired elements from front
        const std::size_t windowSize = lookaheadSamples_ + 1;
        while (head != tail && (index - indices[head]) >= windowSize)
        {
            head = (head + 1) % peakWindowCapacity_;
        }

        return (head != tail) ? values[head] : value;
    }

    double sampleRate_ = 48000.0;
    std::size_t numChannels_ = 2;

    float inputGainLinear_ = 1.0f;
    float ceilingLinear_ = dbToLinear(-0.3f);
    float lookaheadMs_ = 5.0f;
    float releaseMs_ = 100.0f;
    float stereoLink_ = 1.0f;
    bool autoRelease_ = true;

    std::size_t lookaheadSamples_ = 240;
    float attackCoeff_ = 0.9f;
    float baseReleaseCoeff_ = 0.999f;
    float smoothCoeff_ = 0.5f;
    float autoEnvCoeff_ = 0.999f;
    float crestFactorEnv_ = 0.0f;
    float lastMaxGainReductionDb_ = 0.0f;

    std::array<CircularBuffer<float>, kMaxChannels> delayLines_;
    std::array<float, kMaxChannels> gainEnvelope_ { 1.0f, 1.0f };
    std::array<float, kMaxChannels> smoothGain_ { 1.0f, 1.0f };

    std::size_t peakWindowCapacity_ = 1024;
    std::array<std::vector<std::size_t>, kMaxChannels> peakDequeIndices_;
    std::array<std::vector<float>, kMaxChannels> peakDequeValues_;
    std::array<std::size_t, kMaxChannels> dequeHead_ { 0, 0 };
    std::array<std::size_t, kMaxChannels> dequeTail_ { 0, 0 };
    std::size_t sampleCounter_ = 0;
};

} // namespace apex::dsp
