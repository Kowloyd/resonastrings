#include "Conductor.h"
#include "dsp/DspMath.h"
#include <cmath>

namespace resona
{
using dsp::clampValue;

void Conductor::reset() noexcept
{
    inPhrase = false;
    phraseTime = endTime = 10.0;
    hairpin = hairpinTarget = hairpinRate = 0.0f;
}

void Conductor::phraseStart() noexcept
{
    inPhrase = true;
    phraseTime = 0.0;
}

void Conductor::phraseEnd() noexcept
{
    inPhrase = false;
    endTime = 0.0;
}

void Conductor::startHairpin (int direction) noexcept
{
    hairpinTarget = direction > 0 ? 0.4f : (direction < 0 ? -0.4f : 0.0f);
    hairpinRate = -1.0f; // computed at the next advance() from the tempo
}

void Conductor::advance (int samples, double bpm) noexcept
{
    const double dt = samples / sr;
    phraseTime += dt;
    endTime += dt;
    if (hairpinRate < 0.0f)
    {
        const double seconds = std::max (0.05, settings.hairpinBeats * 60.0 / std::max (20.0, bpm));
        hairpinRate = static_cast<float> (std::abs (hairpinTarget - hairpin) / seconds);
    }
    const float step = static_cast<float> (hairpinRate * dt);
    if (hairpin < hairpinTarget)
        hairpin = std::min (hairpinTarget, hairpin + step);
    else if (hairpin > hairpinTarget)
        hairpin = std::max (hairpinTarget, hairpin - step);
}

float Conductor::getEnsembleOffset() const noexcept
{
    float offset = 0.35f * clampValue (settings.swell, -1.0f, 1.0f) + hairpin;
    // Coordinated phrasing: every section shares one phrase arc - a brief
    // settling of the bow at the start, a gentle swell to ~0.6 s, then neutral.
    if (settings.phrasing > 0.0f && phraseTime < 1.5)
    {
        const double t = phraseTime;
        const double arc = 0.07 * std::sin (dsp::kPi * std::min (t, 1.2) / 1.2) - 0.06 * std::exp (-t / 0.12);
        offset += settings.phrasing * static_cast<float> (arc);
    }
    // Phrase ending: the releasing notes taper (diminuendo over ~0.8 s).
    if (! inPhrase && settings.phraseEnding > 0.0f)
        offset -= 0.12f * settings.phraseEnding * static_cast<float> (std::min (1.0, endTime / 0.8));
    return offset;
}

ConductorFrame Conductor::frameFor (int section) const noexcept
{
    const auto s = static_cast<size_t> (clampValue (section, 0, kNumSections - 1));
    ConductorFrame f;
    const float balance = clampValue (settings.balanceDb[s], -12.0f, 6.0f);
    // Balance acts partly on playing strength (a softer section is also
    // darker, like a real section asked to play down) and partly on level.
    f.dynamicsOffset = getEnsembleOffset() + 0.012f * balance;
    f.gain = static_cast<float> (std::pow (10.0, 0.6 * balance / 20.0));
    f.sharedDynamics = clampValue (settings.sharedDynamics, 0.0f, 1.0f);
    f.sharedExpression = clampValue (settings.sharedExpression, 0.0f, 1.0f);
    f.commonAttack = clampValue (settings.commonAttack, 0.0f, 1.0f);
    f.releaseStretch = inPhrase ? 1.0f : 1.0f + 1.5f * clampValue (settings.phraseEnding, 0.0f, 1.0f);
    // Natural stagger: the lower and farther sections speak a little later.
    constexpr float kStaggerMs[kNumSections] = { 0.0f, 4.0f, 8.0f, 14.0f };
    const float ms = clampValue (settings.interSectionTiming, 0.0f, 1.0f) * kStaggerMs[s]
                     + clampValue (settings.timingOffsetMs[s], 0.0f, 40.0f);
    f.delaySamples = static_cast<int> (ms * 0.001 * sr);
    return f;
}
} // namespace resona
