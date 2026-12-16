#include "DSP/LimiterEngine.h"
#include "DSP/LufsMeter.h"

#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>

namespace
{
constexpr double kSampleRate = 48000.0;
constexpr double kPi = 3.14159265358979323846;

void testBrickwallCeiling()
{
    apex::dsp::LimiterEngine limiter;
    limiter.prepare(kSampleRate, 2);
    limiter.setInputGainDb(12.0f);
    limiter.setCeilingDb(-1.0f);
    limiter.setLookaheadMs(5.0f);
    limiter.setReleaseMs(50.0f);

    const float ceilingLinear = apex::dsp::LimiterEngine::dbToLinear(-1.0f);
    const std::size_t numSamples = 48000;
    std::vector<float> left(numSamples), right(numSamples);

    for (std::size_t i = 0; i < numSamples; ++i)
    {
        const float s = 0.8f * std::sin(2.0 * kPi * 440.0 * static_cast<double>(i) / kSampleRate);
        left[i] = s;
        right[i] = s * 0.9f;
    }

    float* ptrs[2] = { left.data(), right.data() };
    limiter.process(ptrs, 2, numSamples);

    float maxOut = 0.0f;
    for (std::size_t i = 0; i < numSamples; ++i)
    {
        maxOut = std::max(maxOut, std::abs(left[i]));
        maxOut = std::max(maxOut, std::abs(right[i]));
    }

    assert(maxOut <= ceilingLinear + 1e-5f);
    assert(limiter.getLastGainReductionDb() < -1.0f);
    std::cout << "[PASS] testBrickwallCeiling (maxOut=" << maxOut
              << ", ceiling=" << ceilingLinear << ")\n";
}

void testLufsCalibration1kHzStereo()
{
    // ITU-R BS.1770-4 reference: 1 kHz stereo sine at 0 dBFS (peak 1.0)
    // Mean square per channel = 0.5, summed = 1.0 -> -0.691 + 10*log10(1.0) ≈ -0.691 LUFS
    apex::dsp::LufsMeter meter;
    meter.prepare(kSampleRate, 2);

    const std::size_t numSamples = 48000 * 4; // 4 seconds
    std::vector<float> left(numSamples), right(numSamples);
    for (std::size_t i = 0; i < numSamples; ++i)
    {
        const float s = static_cast<float>(std::sin(2.0 * kPi * 997.0 * static_cast<double>(i) / kSampleRate));
        left[i] = s;
        right[i] = s;
    }

    const float* ptrs[2] = { left.data(), right.data() };
    meter.process(ptrs, 2, numSamples);

    const float momentary = meter.getMomentaryLufs();
    const float shortTerm = meter.getShortTermLufs();
    const float integrated = meter.getIntegratedLufs();

    assert(std::abs(momentary - (-0.691f)) < 0.25f);
    assert(std::abs(shortTerm - (-0.691f)) < 0.25f);
    assert(std::abs(integrated - (-0.691f)) < 0.25f);
    assert(std::abs(meter.getPeakHoldDb() - 0.0f) < 0.05f);

    std::cout << "[PASS] testLufsCalibration1kHzStereo (M=" << momentary
              << ", S=" << shortTerm << ", I=" << integrated << " LUFS)\n";
}

void testLufsReset()
{
    apex::dsp::LufsMeter meter;
    meter.prepare(kSampleRate, 2);

    std::vector<float> buf(48000, 0.5f);
    const float* ptrs[2] = { buf.data(), buf.data() };
    meter.process(ptrs, 2, buf.size());

    assert(meter.getPeakHoldDb() > -10.0f);
    meter.resetIntegratedAndPeaks();
    assert(meter.getIntegratedLufs() <= -69.5f);
    assert(meter.getPeakHoldDb() <= -99.0f);

    std::cout << "[PASS] testLufsReset\n";
}

void testAutoReleaseAndLookahead()
{
    apex::dsp::LimiterEngine limiter;
    limiter.prepare(kSampleRate, 2);
    limiter.setInputGainDb(6.0f);
    limiter.setCeilingDb(-1.0f);
    limiter.setLookaheadMs(8.0f);
    limiter.setReleaseMs(80.0f);
    limiter.setAutoRelease(true);

    const std::size_t expectedLatency = static_cast<std::size_t>(std::round(8.0 * 0.001 * kSampleRate));
    assert(limiter.getLatencySamples() == expectedLatency);

    const float ceilingLinear = apex::dsp::LimiterEngine::dbToLinear(-1.0f);
    const std::size_t numSamples = 4800;
    std::vector<float> left(numSamples), right(numSamples);
    for (std::size_t i = 0; i < numSamples; ++i)
    {
        const float s = 0.9f * std::sin(2.0 * kPi * 1000.0 * static_cast<double>(i) / kSampleRate);
        left[i] = s;
        right[i] = -s;
    }

    float* ptrs[2] = { left.data(), right.data() };
    limiter.process(ptrs, 2, numSamples);

    float maxOut = 0.0f;
    for (std::size_t i = 0; i < numSamples; ++i)
    {
        assert(std::isfinite(left[i]) && std::isfinite(right[i]));
        maxOut = std::max(maxOut, std::max(std::abs(left[i]), std::abs(right[i])));
    }
    assert(maxOut <= ceilingLinear + 1e-5f);

    limiter.reset();
    assert(limiter.getLastGainReductionDb() == 0.0f);
    std::cout << "[PASS] testAutoReleaseAndLookahead\n";
}
} // namespace

int main()
{
    testBrickwallCeiling();
    testLufsCalibration1kHzStereo();
    testLufsReset();
    testAutoReleaseAndLookahead();
    std::cout << "All ApexLimiter DSP tests passed!\n";
    return 0;
}
