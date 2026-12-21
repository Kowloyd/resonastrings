#pragma once

#include "Biquad.h"
#include <array>
#include <span>

namespace resona::dsp
{
/** One resonance of an instrument body (air cavity, plate modes, bridge hill). */
struct BodyMode
{
    float frequencyHz = 440.0f;
    float q = 8.0f;
    float gainDb = 0.0f;
};

/** Parallel modal body filter.

    The body is linear and time-invariant, so it runs once per section on the
    summed voice signal instead of once per voice - same result for a fraction
    of the CPU. (When per-player body variation arrives in Phase 4 it will be
    done with small per-player EQ offsets, not by duplicating this filter.) */
class BodyResonator
{
public:
    static constexpr int kMaxModes = 8;

    void prepare (double sampleRate, std::span<const BodyMode> modes, float frequencyScale);
    void reset() noexcept;

    /** 0 = bare string, 1 = full body colouration. */
    void setMix (float newMix) noexcept { targetMix = clampValue (newMix, 0.0f, 1.0f); }

    float process (float x) noexcept
    {
        mix += (targetMix - mix) * mixSmoothing;
        float wet = 0.0f;
        for (int i = 0; i < numModes; ++i)
            wet += gains[static_cast<size_t> (i)] * filters[static_cast<size_t> (i)].process (x);
        return x * (1.0f - mix) + wet * mix * wetNormalisation;
    }

private:
    std::array<Biquad, kMaxModes> filters {};
    std::array<float, kMaxModes> gains {};
    int numModes = 0;
    float mix = 0.5f, targetMix = 0.5f, mixSmoothing = 0.001f;
    float wetNormalisation = 1.0f;
};
} // namespace resona::dsp
