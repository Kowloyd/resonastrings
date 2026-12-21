#pragma once

#include "EngineTypes.h"

namespace resona
{
/** A performer's fixed "personality": unit-range deviations (-1..1, or 0..1
    for timing) generated once from a seed, so the same virtual player always
    behaves the same way (slightly sharp, a little late, heavier bow ...).
    They are scaled by the current ensemble mode at note time. */
struct PerformerProfile
{
    float tuning = 0.0f;     ///< static intonation tendency
    float drift = 0.0f;      ///< depth of slow intonation drift (0..1)
    float driftRate = 0.0f;  ///< speed of the drift (0..1)
    float pressure = 0.0f;   ///< heavier / lighter bow arm
    float speed = 0.0f;      ///< faster / slower bow
    float position = 0.0f;   ///< contact point nearer / further from the bridge
    float attack = 0.0f;     ///< sharper / softer attacks
    float release = 0.0f;    ///< shorter / longer releases
    float timing = 0.0f;     ///< entry lateness (0 = with the principal, 1 = latest)
    float releaseTiming = 0.0f;
    float timbre = 0.0f;     ///< warmer / brighter instrument
    float pan = 0.0f;        ///< seat position across the section (-1..1)
    float vibratoRate = 0.0f;  ///< faster / slower vibrato
    float vibratoDepth = 0.0f; ///< wider / narrower vibrato
    bool  startsDownBow = true;
};

/** Absolute variation amounts for the current ensemble behaviour. */
struct EnsembleAmounts
{
    float tuningCents = 0.0f;
    float driftCents = 0.0f;
    float pressure = 0.0f;     ///< relative (0.08 = +-8 %)
    float speed = 0.0f;
    float position = 0.0f;     ///< absolute beta offset
    float attack = 0.0f;       ///< relative
    float release = 0.0f;
    float timingMs = 0.0f;     ///< latest entry after the principal
    float releaseTimingMs = 0.0f;
    float timbre = 0.0f;       ///< spectral-morph offset
};

namespace ensemble
{
    /** Deterministic profile for performer `index` of a section. Performer 0
        is the principal: exactly on time and in tune. */
    PerformerProfile makeProfile (SectionId section, int index) noexcept;

    /** Mode sets the character (Tight / Natural / Loose); Tightness (0..1)
        scales pitch, bow and timbre variation within it; Timing Variation
        (0..1) scales entry and release spread. */
    EnsembleAmounts computeAmounts (EnsembleMode mode, float tightness, float timingVariation) noexcept;

    /** Modeled strings per note for a quality setting (before the CPU budget). */
    int modeledPerformerCap (Quality q) noexcept;

    /** Total string budget across all sections for a quality setting. */
    int stringBudget (Quality q) noexcept;
}
} // namespace resona
