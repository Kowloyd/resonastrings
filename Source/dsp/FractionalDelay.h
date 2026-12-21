#pragma once

#include "DspMath.h"
#include <vector>

namespace resona::dsp
{
/** Delay line with 3rd-order Lagrange interpolation.

    Lagrange interpolation is stateless, so the delay can be modulated (pitch
    bend, vibrato, glides) without the transients an allpass interpolator
    produces, and it is far flatter in magnitude than linear interpolation,
    which matters because the read happens every sample inside a feedback loop.

    Usage per sample: read() first, then write(). With that order a delay of
    k samples returns the value written k calls earlier. The minimum delay is 2
    samples because the interpolator needs one sample on either side.

    Memory is allocated only in prepare(); read/write never allocate. */
class FractionalDelay
{
public:
    void prepare (int maximumDelaySamples)
    {
        const int size = nextPowerOfTwo (std::max (8, maximumDelaySamples + 4));
        buffer.assign (static_cast<size_t> (size), 0.0f);
        mask = size - 1;
        maxDelay = static_cast<float> (size - 3);
        writePos = 0;
        delay = 2.0f;
    }

    void clear() noexcept { std::fill (buffer.begin(), buffer.end(), 0.0f); }

    void setDelay (float samples) noexcept { delay = clampValue (samples, 2.0f, maxDelay); }
    float getDelay() const noexcept        { return delay; }
    float getMaximumDelay() const noexcept { return maxDelay; }

    float read() const noexcept
    {
        const int i = static_cast<int> (delay);
        const float f = delay - static_cast<float> (i);

        // Points at t = -1, 0, 1, 2 relative to the integer delay i
        // (t = -1 is the more recent sample). Evaluate the cubic at t = f.
        const float xm1 = at (i - 1);
        const float x0  = at (i);
        const float x1  = at (i + 1);
        const float x2  = at (i + 2);

        const float fm1 = f - 1.0f, fm2 = f - 2.0f, fp1 = f + 1.0f;
        const float cm1 = -f * fm1 * fm2 * (1.0f / 6.0f);
        const float c0  = fp1 * fm1 * fm2 * 0.5f;
        const float c1  = -fp1 * f * fm2 * 0.5f;
        const float c2  = fp1 * f * fm1 * (1.0f / 6.0f);

        return cm1 * xm1 + c0 * x0 + c1 * x1 + c2 * x2;
    }

    void write (float x) noexcept
    {
        buffer[static_cast<size_t> (writePos)] = x;
        writePos = (writePos + 1) & mask;
    }

private:
    float at (int samplesAgo) const noexcept
    {
        return buffer[static_cast<size_t> ((writePos - samplesAgo) & mask)];
    }

    std::vector<float> buffer;
    int mask = 0, writePos = 0;
    float delay = 2.0f, maxDelay = 2.0f;
};
} // namespace resona::dsp
