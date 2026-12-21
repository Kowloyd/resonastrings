#pragma once

#include "EngineTypes.h"
#include "dsp/BodyResonator.h"

namespace resona
{
/** How a section's players translate dynamics (pp..ff) into bow gesture.
    Tuned per section by measurement so every note stays in stable Helmholtz
    motion (see docs/PROGRESS.md, "Playability"). */
struct BowResponse
{
    float pressureBase  = 0.55f; ///< normalised bow force at pp
    float pressureRange = 0.30f; ///< added force from pp to ff
    float positionShift = 0.15f; ///< fraction the contact point moves toward the bridge at ff
};

/** Static, physically motivated description of one orchestral section. */
struct SectionDefinition
{
    SectionId id;
    const char* name;
    const char* paramPrefix;   ///< Stable parameter-ID prefix, never rename.
    int lowestNote;            ///< Sounding MIDI pitch of the lowest open string.
    int highestNote;           ///< Practical upper limit for orchestral writing.
    float defaultPan;
    float defaultStiffness;
    float defaultBowPosition;
    float decayScale;          ///< Larger strings ring longer.
    BowResponse bowResponse;
    int maxPlayers;            ///< design capacity (spec: 24 / 12 / 12 / 8)
    int defaultPlayers;
    int voicePoolSize;         ///< modeled strings available to the section at once
    std::array<dsp::BodyMode, 6> bodyModes;
};

const SectionDefinition& getSectionDefinition (SectionId id) noexcept;
const SectionDefinition& getSectionDefinition (int index) noexcept;
} // namespace resona
