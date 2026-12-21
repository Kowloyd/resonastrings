#include "BodyResonator.h"

namespace resona::dsp
{
void BodyResonator::prepare (double sampleRate, std::span<const BodyMode> modes, float frequencyScale)
{
    numModes = static_cast<int> (std::min<size_t> (modes.size(), kMaxModes));

    float gainSum = 0.0f;
    for (int i = 0; i < numModes; ++i)
    {
        const auto& m = modes[static_cast<size_t> (i)];
        filters[static_cast<size_t> (i)].setBandpass (sampleRate, m.frequencyHz * frequencyScale, m.q);
        filters[static_cast<size_t> (i)].reset();
        gains[static_cast<size_t> (i)] = decibelsToGain (m.gainDb);
        gainSum += gains[static_cast<size_t> (i)];
    }

    // Each band-pass peaks at 0 dB, so the sum of gains is a safe upper bound of
    // the wet path. Normalise so the body never adds more than ~+6 dB at a peak.
    wetNormalisation = gainSum > 0.0f ? 2.0f / gainSum : 1.0f;
    mixSmoothing = static_cast<float> (1.0 - std::exp (-1.0 / (0.02 * sampleRate)));
}

void BodyResonator::reset() noexcept
{
    for (auto& f : filters)
        f.reset();
    mix = targetMix;
}
} // namespace resona::dsp
