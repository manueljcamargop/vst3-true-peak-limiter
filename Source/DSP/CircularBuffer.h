#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

namespace apex::dsp
{

/**
 * Fixed-capacity circular delay line for real-time audio processing.
 * Zero heap allocations after prepare().
 */
template <typename SampleType = float>
class CircularBuffer
{
public:
    void prepare(std::size_t maxDelaySamples)
    {
        // Power-of-two sizing or simple modulo; add +1 for safety
        capacity_ = maxDelaySamples + 2;
        buffer_.assign(capacity_, SampleType(0));
        writeIndex_ = 0;
        delaySamples_ = 0;
    }

    void reset()
    {
        std::fill(buffer_.begin(), buffer_.end(), SampleType(0));
        writeIndex_ = 0;
    }

    void setDelaySamples(std::size_t delay)
    {
        delaySamples_ = std::min(delay, capacity_ > 1 ? capacity_ - 1 : 0);
    }

    std::size_t getDelaySamples() const noexcept { return delaySamples_; }

    inline void push(SampleType sample) noexcept
    {
        buffer_[writeIndex_] = sample;
        writeIndex_ = (writeIndex_ + 1) % capacity_;
    }

    inline SampleType readDelayed() const noexcept
    {
        const std::size_t readIndex = (writeIndex_ + capacity_ - 1 - delaySamples_) % capacity_;
        return buffer_[readIndex];
    }

    inline SampleType processSample(SampleType input) noexcept
    {
        push(input);
        return readDelayed();
    }

private:
    std::vector<SampleType> buffer_;
    std::size_t capacity_ = 2;
    std::size_t writeIndex_ = 0;
    std::size_t delaySamples_ = 0;
};

} // namespace apex::dsp
