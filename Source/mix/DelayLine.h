#pragma once

#include <cmath>
#include <vector>

namespace resona::mix
{
/** Ring-buffer delay with linear interpolation. Sized in prepare(). */
class DelayLine
{
public:
    void prepare (int maxSamples)
    {
        int size = 1;
        while (size < maxSamples + 4)
            size <<= 1;
        buffer.assign (static_cast<size_t> (size), 0.0f);
        mask = size - 1;
        write = 0;
    }
    void reset() noexcept { std::fill (buffer.begin(), buffer.end(), 0.0f); }
    void push (float x) noexcept
    {
        buffer[static_cast<size_t> (write)] = x;
        write = (write + 1) & mask;
    }
    /** Sample written `delay` samples ago (delay >= 1 after push). */
    float read (float delay) const noexcept
    {
        const float d = std::max (1.0f, std::min (delay, static_cast<float> (mask - 2)));
        const int i = static_cast<int> (d);
        const float f = d - static_cast<float> (i);
        const float a = buffer[static_cast<size_t> ((write - i) & mask)];
        const float b = buffer[static_cast<size_t> ((write - i - 1) & mask)];
        return a + (b - a) * f;
    }
    float readInt (int delay) const noexcept { return buffer[static_cast<size_t> ((write - delay) & mask)]; }
    int capacity() const noexcept { return mask - 2; }

private:
    std::vector<float> buffer { 0.0f, 0.0f, 0.0f, 0.0f };
    int mask = 3, write = 0;
};
} // namespace resona::mix
