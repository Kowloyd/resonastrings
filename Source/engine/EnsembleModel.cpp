#include "EnsembleModel.h"
#include "dsp/DspMath.h"

namespace resona::ensemble
{
PerformerProfile makeProfile (SectionId section, int index) noexcept
{
    PerformerProfile p;
    if (index == 0)
        return p; // principal: reference player

    dsp::Random rng (0xA5F1523Du ^ (static_cast<std::uint32_t> (section) * 0x9E3779B1u)
                     ^ (static_cast<std::uint32_t> (index) * 0x85EBCA77u));
    rng.nextUInt(); // decorrelate nearby seeds

    // Sum of two uniforms: a softer, roughly triangular distribution, so most
    // players are close to the reference and few are far off.
    auto soft = [&rng] { return 0.5f * (rng.nextBipolar() + rng.nextBipolar()); };
    auto unit = [&rng] { return 0.5f * (rng.nextBipolar() + 1.0f); };

    p.tuning = soft();
    p.drift = 0.3f + 0.7f * unit();
    p.driftRate = unit();
    p.pressure = soft();
    p.speed = soft();
    p.position = soft();
    p.attack = soft();
    p.release = soft();
    p.timing = std::sqrt (unit()); // more players a little late than very late
    p.releaseTiming = unit();
    p.timbre = soft();
    p.vibratoRate = soft();
    p.vibratoDepth = soft();
    p.startsDownBow = (rng.nextUInt() & 1u) != 0u; // bowings are not synchronised
    return p;
}

EnsembleAmounts computeAmounts (EnsembleMode mode, float tightness, float timingVariation) noexcept
{
    // Natural is the reference: deviations typical of a good orchestral
    // section (a few cents of intonation spread, entries within ~25 ms).
    EnsembleAmounts natural;
    natural.tuningCents = 4.0f;
    natural.driftCents = 3.0f;
    natural.pressure = 0.08f;
    natural.speed = 0.10f;
    natural.position = 0.004f;
    natural.attack = 0.25f;
    natural.release = 0.25f;
    natural.timingMs = 25.0f;
    natural.releaseTimingMs = 30.0f;
    natural.timbre = 0.08f;

    float character = 1.0f, timing = 1.0f;
    switch (mode)
    {
        case EnsembleMode::Tight:   character = 0.4f; timing = 0.35f; break;
        case EnsembleMode::Natural: break;
        case EnsembleMode::Loose:   character = 1.8f; timing = 2.0f; break;
    }

    const float t = character * dsp::lerp (1.6f, 0.4f, dsp::clampValue (tightness, 0.0f, 1.0f));
    const float tv = timing * 2.0f * dsp::clampValue (timingVariation, 0.0f, 1.0f);

    EnsembleAmounts a;
    a.tuningCents = natural.tuningCents * t;
    a.driftCents = natural.driftCents * t;
    a.pressure = natural.pressure * t;
    a.speed = natural.speed * t;
    a.position = natural.position * t;
    a.attack = std::min (0.6f, natural.attack * t);
    a.release = std::min (0.6f, natural.release * t);
    a.timbre = natural.timbre * t;
    a.timingMs = natural.timingMs * tv;
    a.releaseTimingMs = natural.releaseTimingMs * tv;
    return a;
}

int modeledPerformerCap (Quality q) noexcept
{
    switch (q)
    {
        case Quality::Eco:    return 2;
        case Quality::Normal: return 6;
        case Quality::High:   return 12;
        case Quality::Ultra:  return 24;
    }
    return 6;
}

int stringBudget (Quality q) noexcept
{
    switch (q)
    {
        case Quality::Eco:    return 48;
        case Quality::Normal: return 128;
        case Quality::High:   return 256;
        case Quality::Ultra:  return 512;
    }
    return 128;
}
} // namespace resona::ensemble
