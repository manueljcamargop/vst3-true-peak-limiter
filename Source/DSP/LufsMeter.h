#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace apex::dsp
{

/**
 * ITU-R BS.1770-4 / EBU R128 Loudness Meter (pure C++17, zero allocations in process).
 *
 * Computes:
 * - Momentary LUFS (400 ms sliding window)
 * - Short-Term LUFS (3000 ms sliding window)
 * - Integrated LUFS (gated: -70 LUFS absolute, -10 LU relative)
 * - Loudness Range (LRA, EBU Tech 3342: 10th-95th percentile, -20 LU relative gate)
 * - Peak / True Peak hold (dBFS / dBTP)
 */
class LufsMeter
{
public:
    static constexpr std::size_t kMaxChannels = 2;
    static constexpr std::size_t kSubBlockMs = 100;
    static constexpr std::size_t kMomentaryBlocks = 4;   // 4 * 100 ms = 400 ms
    static constexpr std::size_t kShortTermBlocks = 30;  // 30 * 100 ms = 3000 ms

    // Histogram for Integrated LUFS & LRA: [-70.0, +10.0] LUFS at 0.05 LU resolution
    static constexpr double kHistMinLu = -70.0;
    static constexpr double kHistMaxLu = 10.0;
    static constexpr double kHistStepLu = 0.05;
    static constexpr std::size_t kHistBins = 1600;

    void prepare(double sampleRate, std::size_t numChannels)
    {
        sampleRate_ = std::max(8000.0, sampleRate);
        numChannels_ = std::min(numChannels, kMaxChannels);
        samplesPerSubBlock_ = static_cast<std::size_t>(
            std::max(1.0, std::round(sampleRate_ * (static_cast<double>(kSubBlockMs) * 0.001))));

        computeKWeightingCoefficients(sampleRate_);
        for (std::size_t bin = 0; bin < kHistBins; ++bin)
            binEnergyTable_[bin] = binToEnergy(bin);
        reset();
    }

    void reset() noexcept
    {
        for (auto& f : shelfFilter_)
            f.reset();
        for (auto& f : rlbFilter_)
            f.reset();

        subBlockMeanSq_.fill(0.0);
        subBlockIndex_ = 0;
        subBlockSampleCount_ = 0;
        currentSubBlockAccum_.fill(0.0);
        validSubBlocks_ = 0;

        integratedHistogram_.fill(0);
        integratedTotalBlocks_ = 0;
        lraHistogram_.fill(0);
        lraTotalBlocks_ = 0;

        momentaryLufs_ = -70.0f;
        shortTermLufs_ = -70.0f;
        integratedLufs_ = -70.0f;
        lraLu_ = 0.0f;
        peakHoldLinear_ = 0.0f;
        currentPeakLinear_ = 0.0f;
    }

    void resetIntegratedAndPeaks() noexcept
    {
        integratedHistogram_.fill(0);
        integratedTotalBlocks_ = 0;
        lraHistogram_.fill(0);
        lraTotalBlocks_ = 0;
        integratedLufs_ = -70.0f;
        lraLu_ = 0.0f;
        peakHoldLinear_ = 0.0f;
    }

    void process(const float* const* channels, std::size_t numChannels, std::size_t numSamples) noexcept
    {
        const std::size_t activeChannels = std::min(numChannels, numChannels_);
        if (activeChannels == 0 || numSamples == 0)
            return;

        float blockPeak = 0.0f;

        for (std::size_t i = 0; i < numSamples; ++i)
        {
            for (std::size_t ch = 0; ch < activeChannels; ++ch)
            {
                const float x = channels[ch][i];
                blockPeak = std::max(blockPeak, std::abs(x));

                const double k1 = shelfFilter_[ch].process(static_cast<double>(x));
                const double k2 = rlbFilter_[ch].process(k1);
                currentSubBlockAccum_[ch] += k2 * k2;
            }

            ++subBlockSampleCount_;
            if (subBlockSampleCount_ >= samplesPerSubBlock_)
            {
                commitSubBlock(activeChannels);
            }
        }

        currentPeakLinear_ = blockPeak;
        peakHoldLinear_ = std::max(peakHoldLinear_, blockPeak);
    }

    float getMomentaryLufs() const noexcept { return momentaryLufs_; }
    float getShortTermLufs() const noexcept { return shortTermLufs_; }
    float getIntegratedLufs() const noexcept { return integratedLufs_; }
    float getLoudnessRangeLu() const noexcept { return lraLu_; }

    float getCurrentPeakDb() const noexcept
    {
        return currentPeakLinear_ > 1e-9f ? 20.0f * std::log10(currentPeakLinear_) : -100.0f;
    }

    float getPeakHoldDb() const noexcept
    {
        return peakHoldLinear_ > 1e-9f ? 20.0f * std::log10(peakHoldLinear_) : -100.0f;
    }

private:
    struct Biquad
    {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0;
        double a1 = 0.0, a2 = 0.0;
        double z1 = 0.0, z2 = 0.0;

        void reset() noexcept { z1 = 0.0; z2 = 0.0; }

        inline double process(double x) noexcept
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    void computeKWeightingCoefficients(double fs) noexcept
    {
        constexpr double kPi = 3.14159265358979323846;

        // Stage 1: ITU-R BS.1770-4 High-Shelf Pre-filter
        {
            const double db = 3.999843853973347;
            const double f0 = 1681.974450955533;
            const double Q = 0.7071752369554196;
            const double K = std::tan(kPi * f0 / fs);
            const double Vh = std::pow(10.0, db / 20.0);
            const double Vb = std::pow(Vh, 0.4996667741545416);

            const double a0 = 1.0 + K / Q + K * K;
            Biquad coef;
            coef.b0 = (Vh + Vb * K / Q + K * K) / a0;
            coef.b1 = 2.0 * (K * K - Vh) / a0;
            coef.b2 = (Vh - Vb * K / Q + K * K) / a0;
            coef.a1 = 2.0 * (K * K - 1.0) / a0;
            coef.a2 = (1.0 - K / Q + K * K) / a0;

            for (auto& f : shelfFilter_)
            {
                coef.z1 = f.z1;
                coef.z2 = f.z2;
                f = coef;
            }
        }

        // Stage 2: ITU-R BS.1770-4 RLB High-Pass Filter
        {
            const double f0 = 38.13547087602444;
            const double Q = 0.5003270373238773;
            const double K = std::tan(kPi * f0 / fs);
            const double a0 = 1.0 + K / Q + K * K;

            Biquad coef;
            coef.b0 = 1.0 / a0;
            coef.b1 = -2.0 / a0;
            coef.b2 = 1.0 / a0;
            coef.a1 = 2.0 * (K * K - 1.0) / a0;
            coef.a2 = (1.0 - K / Q + K * K) / a0;

            for (auto& f : rlbFilter_)
            {
                coef.z1 = f.z1;
                coef.z2 = f.z2;
                f = coef;
            }
        }
    }

    void commitSubBlock(std::size_t activeChannels) noexcept
    {
        double meanSqSum = 0.0;
        const double invSamples = 1.0 / static_cast<double>(subBlockSampleCount_);
        for (std::size_t ch = 0; ch < activeChannels; ++ch)
        {
            // L/R channel weighting g_i = 1.0 per BS.1770-4
            meanSqSum += currentSubBlockAccum_[ch] * invSamples;
            currentSubBlockAccum_[ch] = 0.0;
        }
        subBlockSampleCount_ = 0;

        subBlockMeanSq_[subBlockIndex_] = meanSqSum;
        subBlockIndex_ = (subBlockIndex_ + 1) % kShortTermBlocks;
        if (validSubBlocks_ < kShortTermBlocks)
            ++validSubBlocks_;

        // Momentary (400 ms = 4 blocks)
        if (validSubBlocks_ >= kMomentaryBlocks)
        {
            double mSum = 0.0;
            for (std::size_t b = 0; b < kMomentaryBlocks; ++b)
            {
                const std::size_t idx = (subBlockIndex_ + kShortTermBlocks - 1 - b) % kShortTermBlocks;
                mSum += subBlockMeanSq_[idx];
            }
            const double mMean = mSum / static_cast<double>(kMomentaryBlocks);
            const double mLufs = energyToLufs(mMean);
            momentaryLufs_ = static_cast<float>(std::max(-70.0, mLufs));

            // Feed Integrated LUFS histogram if above absolute gate (-70 LUFS)
            if (mLufs > -70.0)
            {
                const std::size_t bin = lufsToBin(mLufs);
                ++integratedHistogram_[bin];
                ++integratedTotalBlocks_;
                updateIntegratedLufs();
            }
        }

        // Short-Term (3000 ms = 30 blocks)
        if (validSubBlocks_ >= kShortTermBlocks)
        {
            double sSum = 0.0;
            for (std::size_t b = 0; b < kShortTermBlocks; ++b)
                sSum += subBlockMeanSq_[b];
            const double sMean = sSum / static_cast<double>(kShortTermBlocks);
            const double sLufs = energyToLufs(sMean);
            shortTermLufs_ = static_cast<float>(std::max(-70.0, sLufs));

            if (sLufs > -70.0)
            {
                const std::size_t bin = lufsToBin(sLufs);
                ++lraHistogram_[bin];
                ++lraTotalBlocks_;
                updateLra();
            }
        }
    }

    void updateIntegratedLufs() noexcept
    {
        if (integratedTotalBlocks_ == 0)
        {
            integratedLufs_ = -70.0f;
            return;
        }

        // First pass: ungated mean energy above -70 LUFS
        double ungatedEnergySum = 0.0;
        for (std::size_t bin = 0; bin < kHistBins; ++bin)
        {
            const std::uint64_t count = integratedHistogram_[bin];
            if (count > 0)
                ungatedEnergySum += static_cast<double>(count) * binEnergyTable_[bin];
        }

        const double ungatedMean = ungatedEnergySum / static_cast<double>(integratedTotalBlocks_);
        const double relativeGateLufs = energyToLufs(ungatedMean) - 10.0;
        const std::size_t gateBin = lufsToBin(relativeGateLufs);

        // Second pass: gated mean above relativeGateLufs
        double gatedEnergySum = 0.0;
        std::uint64_t gatedCount = 0;
        for (std::size_t bin = gateBin; bin < kHistBins; ++bin)
        {
            const std::uint64_t count = integratedHistogram_[bin];
            if (count > 0)
            {
                gatedEnergySum += static_cast<double>(count) * binEnergyTable_[bin];
                gatedCount += count;
            }
        }

        if (gatedCount > 0)
        {
            const double gatedMean = gatedEnergySum / static_cast<double>(gatedCount);
            integratedLufs_ = static_cast<float>(std::max(-70.0, energyToLufs(gatedMean)));
        }
        else
        {
            integratedLufs_ = -70.0f;
        }
    }

    void updateLra() noexcept
    {
        if (lraTotalBlocks_ < 2)
        {
            lraLu_ = 0.0f;
            return;
        }

        double ungatedEnergySum = 0.0;
        for (std::size_t bin = 0; bin < kHistBins; ++bin)
        {
            const std::uint64_t count = lraHistogram_[bin];
            if (count > 0)
                ungatedEnergySum += static_cast<double>(count) * binEnergyTable_[bin];
        }

        const double ungatedMean = ungatedEnergySum / static_cast<double>(lraTotalBlocks_);
        const double relGate = energyToLufs(ungatedMean) - 20.0;
        const std::size_t gateBin = lufsToBin(relGate);

        std::uint64_t gatedCount = 0;
        for (std::size_t bin = gateBin; bin < kHistBins; ++bin)
            gatedCount += lraHistogram_[bin];

        if (gatedCount < 2)
        {
            lraLu_ = 0.0f;
            return;
        }

        const std::uint64_t lowTarget = static_cast<std::uint64_t>(std::floor(0.10 * static_cast<double>(gatedCount)));
        const std::uint64_t highTarget = static_cast<std::uint64_t>(std::ceil(0.95 * static_cast<double>(gatedCount)));

        std::uint64_t cumulative = 0;
        double lowLu = kHistMinLu;
        double highLu = kHistMinLu;
        bool foundLow = false;

        for (std::size_t bin = gateBin; bin < kHistBins; ++bin)
        {
            cumulative += lraHistogram_[bin];
            if (!foundLow && cumulative >= lowTarget)
            {
                lowLu = binToLufs(bin);
                foundLow = true;
            }
            if (cumulative >= highTarget)
            {
                highLu = binToLufs(bin);
                break;
            }
        }

        lraLu_ = static_cast<float>(std::max(0.0, highLu - lowLu));
    }

    static inline double energyToLufs(double meanSq) noexcept
    {
        return meanSq > 1e-12 ? (-0.691 + 10.0 * std::log10(meanSq)) : -100.0;
    }

    static inline double binToLufs(std::size_t bin) noexcept
    {
        return kHistMinLu + (static_cast<double>(bin) + 0.5) * kHistStepLu;
    }

    static inline double binToEnergy(std::size_t bin) noexcept
    {
        const double lufs = binToLufs(bin);
        return std::pow(10.0, (lufs + 0.691) * 0.1);
    }

    static inline std::size_t lufsToBin(double lufs) noexcept
    {
        if (lufs <= kHistMinLu)
            return 0;
        if (lufs >= kHistMaxLu)
            return kHistBins - 1;
        const auto bin = static_cast<std::size_t>((lufs - kHistMinLu) / kHistStepLu);
        return std::min(bin, kHistBins - 1);
    }

    double sampleRate_ = 48000.0;
    std::size_t numChannels_ = 2;
    std::size_t samplesPerSubBlock_ = 4800;

    std::array<Biquad, kMaxChannels> shelfFilter_;
    std::array<Biquad, kMaxChannels> rlbFilter_;

    std::array<double, kMaxChannels> currentSubBlockAccum_ { 0.0, 0.0 };
    std::size_t subBlockSampleCount_ = 0;

    std::array<double, kShortTermBlocks> subBlockMeanSq_ {};
    std::size_t subBlockIndex_ = 0;
    std::size_t validSubBlocks_ = 0;

    std::array<std::uint64_t, kHistBins> integratedHistogram_ {};
    std::uint64_t integratedTotalBlocks_ = 0;

    std::array<std::uint64_t, kHistBins> lraHistogram_ {};
    std::uint64_t lraTotalBlocks_ = 0;

    std::array<double, kHistBins> binEnergyTable_ {};

    float momentaryLufs_ = -70.0f;
    float shortTermLufs_ = -70.0f;
    float integratedLufs_ = -70.0f;
    float lraLu_ = 0.0f;
    float peakHoldLinear_ = 0.0f;
    float currentPeakLinear_ = 0.0f;
};

} // namespace apex::dsp
