#pragma once

#include "EngineTypes.h"
#include <array>

namespace resona
{
/** Conductor settings (Phase 8). Amounts are 0..1 unless noted. */
struct ConductorSettings
{
    float sharedDynamics = 0.0f;      ///< sections follow the master dynamics instead of their own channel
    float sharedExpression = 0.0f;    ///< same for expression (CC11)
    float phrasing = 0.0f;            ///< coordinated phrase arc: a small dip and swell at each phrase start
    float commonAttack = 0.0f;        ///< tightens entries and attacks across the ensemble
    float phraseEnding = 0.0f;        ///< phrase ends: longer, tapering releases (diminuendo)
    float interSectionTiming = 0.0f;  ///< natural stagger: lower / farther sections speak slightly later
    float swell = 0.0f;               ///< -1..1: hairpin offset on the ensemble dynamics (automatable)
    float hairpinBeats = 4.0f;        ///< duration of a Crescendo / Diminuendo gesture
    bool  articulationLink = false;   ///< an articulation change on any section applies to all
    std::array<float, kNumSections> balanceDb {};     ///< -12..+6 dB section balance (level and playing strength)
    std::array<float, kNumSections> timingOffsetMs {}; ///< 0..40 ms extra entry delay per section
};

/** What the conductor asks of one section for the current block. */
struct ConductorFrame
{
    float dynamicsOffset = 0.0f;   ///< added to the section's dynamics (0..1 scale)
    float sharedDynamics = 0.0f;
    float sharedExpression = 0.0f;
    float gain = 1.0f;             ///< balance level (linear)
    float commonAttack = 0.0f;
    float releaseStretch = 1.0f;   ///< > 1 at phrase ends
    int   delaySamples = 0;        ///< entry and release delay of the section
};

/** Central coordination of the four sections: shared dynamics and
    expression, a common phrase arc, phrase endings, crescendo / diminuendo
    gestures, inter-section timing and balance. JUCE-free, no allocation. */
class Conductor
{
public:
    void prepare (double sampleRate) noexcept { sr = sampleRate; }
    void setSettings (const ConductorSettings& s) noexcept { settings = s; }
    const ConductorSettings& getSettings() const noexcept { return settings; }

    void phraseStart() noexcept;  ///< first key after silence
    void phraseEnd() noexcept;    ///< last key released
    /** Crescendo (+1), diminuendo (-1) or back to neutral (0) over Hairpin Beats. */
    void startHairpin (int direction) noexcept;
    void advance (int samples, double bpm) noexcept;
    void reset() noexcept;

    float getHairpin() const noexcept { return hairpin; }
    float getEnsembleOffset() const noexcept;   ///< swell + hairpin + phrase arc + ending
    bool  isPhraseActive() const noexcept { return inPhrase; }
    ConductorFrame frameFor (int section) const noexcept;

private:
    ConductorSettings settings;
    double sr = 48000.0;
    bool inPhrase = false;
    double phraseTime = 0.0, endTime = 0.0;
    float hairpin = 0.0f, hairpinTarget = 0.0f, hairpinRate = 0.0f;
};
} // namespace resona
