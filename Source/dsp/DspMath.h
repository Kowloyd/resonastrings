#pragma once

// Small, dependency-free DSP helpers shared by every engine.
// Nothing in Source/dsp or Source/engine may include JUCE: this keeps the
// sound engine testable on its own and portable to any host wrapper.

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace resona::dsp
{
inline constexpr double kPi    = 3.14159265358979323846;
inline constexpr double kTwoPi = 2.0 * kPi;

template <typename T>
constexpr T clampValue (T v, T lo, T hi) noexcept { return std::min (std::max (v, lo), hi); }

template <typename T>
constexpr T lerp (T a, T b, T t) noexcept { return a + (b - a) * t; }

inline double midiNoteToHz (double note) noexcept
{
    return 440.0 * std::pow (2.0, (note - 69.0) / 12.0);
}

inline float decibelsToGain (float db) noexcept
{
    return db <= -100.0f ? 0.0f : std::pow (10.0f, db / 20.0f);
}

inline int nextPowerOfTwo (int v) noexcept
{
    int p = 1;
    while (p < v)
        p <<= 1;
    return p;
}

/** Phase delay in samples of y[n] = (1-p) x[n] + p y[n-1] at normalised
    angular frequency w (radians/sample). Used to keep the waveguide in tune
    when the loss filter changes. */
inline double onePoleLowpassPhaseDelay (double p, double w) noexcept
{
    return std::atan2 (p * std::sin (w), 1.0 - p * std::cos (w)) / w;
}

/** Phase delay in samples of the first-order allpass (a + z^-1) / (1 + a z^-1). */
inline double firstOrderAllpassPhaseDelay (double a, double w) noexcept
{
    const double phase = -std::atan2 (std::sin (w), a + std::cos (w))
                       + std::atan2 (a * std::sin (w), 1.0 + a * std::cos (w));
    return -phase / w;
}

/** One-pole exponential smoother for control signals (no allocation, no branches
    in the hot path). */
class OnePoleSmoother
{
public:
    void prepare (double sampleRate, double timeSeconds) noexcept
    {
        const double samples = std::max (1.0, timeSeconds * sampleRate);
        coeff = static_cast<float> (1.0 - std::exp (-1.0 / samples));
    }

    void setTarget (float t) noexcept { target = t; }
    void snapTo (float v) noexcept    { current = target = v; }
    float getTarget() const noexcept  { return target; }
    float getCurrent() const noexcept { return current; }

    float next() noexcept
    {
        current += (target - current) * coeff;
        return current;
    }

private:
    float current = 0.0f, target = 0.0f, coeff = 1.0f;
};

/** Linear ramp toward a target over a fixed time; used for gain changes where a
    predictable end point matters (fades, steals). */
class LinearRamp
{
public:
    void prepare (double sampleRate, double timeSeconds) noexcept
    {
        rampSamples = std::max (1, static_cast<int> (timeSeconds * sampleRate));
    }

    void setTarget (float t) noexcept
    {
        if (t == target)
            return;
        target = t;
        step = (target - current) / static_cast<float> (rampSamples);
        remaining = rampSamples;
    }

    void snapTo (float v) noexcept { current = target = v; remaining = 0; step = 0.0f; }

    float next() noexcept
    {
        if (remaining > 0)
        {
            current += step;
            if (--remaining == 0)
                current = target;
        }
        return current;
    }

    bool isRamping() const noexcept    { return remaining > 0; }
    float getCurrent() const noexcept  { return current; }

private:
    float current = 0.0f, target = 0.0f, step = 0.0f;
    int rampSamples = 1, remaining = 0;
};

/** Fast deterministic PRNG (xorshift32). Deterministic seeding makes tests
    reproducible; each voice gets its own seed. */
class Random
{
public:
    explicit Random (std::uint32_t seed = 0x9E3779B9u) noexcept : state (seed ? seed : 1u) {}
    void setSeed (std::uint32_t seed) noexcept { state = seed ? seed : 1u; }

    std::uint32_t nextUInt() noexcept
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }

    /** Uniform in [-1, 1). */
    float nextBipolar() noexcept
    {
        return static_cast<float> (nextUInt() >> 8) * (2.0f / 16777216.0f) - 1.0f;
    }

    /** Uniform in [0, 1). */
    float nextUnipolar() noexcept
    {
        return static_cast<float> (nextUInt() >> 8) * (1.0f / 16777216.0f);
    }

private:
    std::uint32_t state;
};

/** First-order DC blocker: y = x - x1 + R y1. */
class DcBlocker
{
public:
    void prepare (double sampleRate) noexcept
    {
        // ~10 Hz corner regardless of sample rate.
        r = static_cast<float> (std::exp (-kTwoPi * 10.0 / sampleRate));
    }
    void reset() noexcept { x1 = y1 = 0.0f; }

    float process (float x) noexcept
    {
        const float y = x - x1 + r * y1;
        x1 = x;
        y1 = y;
        return y;
    }

private:
    float r = 0.995f, x1 = 0.0f, y1 = 0.0f;
};

/** Transparent below 0.8, smoothly saturating to a hard ceiling of 1.0 above.
    This is an output safety stage, not a creative effect. Continuous in value
    and first derivative at the knee. */
inline float safetySoftClip (float x) noexcept
{
    constexpr float knee = 0.8f;
    constexpr float range = 1.0f - knee;
    const float a = std::abs (x);
    if (a <= knee)
        return x;
    const float shaped = knee + range * std::tanh ((a - knee) / range);
    return x < 0.0f ? -shaped : shaped;
}
} // namespace resona::dsp
