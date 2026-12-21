#pragma once

#include "engine/EngineTypes.h"
#include <array>

namespace resona::mix
{
inline constexpr int kNumOutputs = 5; ///< 0 = main, 1..4 = section outputs 2..5

/** One section's mixer channel: effects, stage placement, routing (Phase 9).
    The channel's volume and pan are the section's own Volume and Pan
    parameters (applied inside the section, per player seat). */
struct StripSettings
{
    // EQ
    float lowCutHz = 20.0f;        ///< 20 (off) .. 400 Hz
    float lowDb = 0.0f;            ///< low shelf 180 Hz, +-12 dB
    float midHz = 1000.0f;         ///< 200 .. 8000 Hz
    float midDb = 0.0f;            ///< +-12 dB
    float highDb = 0.0f;           ///< high shelf 6 kHz, +-12 dB
    // Resonance shaper: emphasise or tame the instrument-body resonances
    float resonance = 0.0f;        ///< -1 .. +1
    float resonanceFocus = 1.0f;   ///< 0.7 .. 1.4 (moves the resonances)
    // Saturation
    float saturation = 0.0f;       ///< 0 .. 1 drive
    float saturationTone = 0.5f;   ///< 0 dark .. 1 bright
    // Ensemble (chorus-like thickening) and widener (decorrelation)
    float ensemble = 0.0f;
    float widener = 0.0f;
    bool  fxBypass = false;
    // Channel
    bool  mute = false;
    bool  solo = false;
    int   output = 0;              ///< 0 main, 1..4 section outputs
    // Stage (spatial engine)
    float pan = 0.0f;              ///< the section's pan (stage x position), read for the reflections
    float stageWidth = 1.0f;       ///< 0 (mono) .. 1.5: width of the section image
    float depth = 0.0f;            ///< 0 front of the stage .. 1 back
    float distance = 0.0f;         ///< 0 close .. 1 far from the listener
    float early = 0.0f;            ///< early reflections level
    float direct = 1.0f;           ///< direct sound level
    float reverbSend = 0.0f;       ///< room send
    // Engine defaults are neutral (the section's sound passes unchanged);
    // the plugin's parameter defaults place the sections on a stage.
};

struct MasterSettings
{
    // Delay (global insert)
    bool  delayOn = false;
    bool  delaySync = true;
    int   delayDivision = 2;       ///< perf::Division index (1/8)
    float delayMs = 350.0f;
    float delayFeedback = 0.3f;
    float delayTone = 0.5f;        ///< damping of the repeats
    float delayMix = 0.2f;
    bool  delayPingPong = true;
    // Spectral shaper
    float shaperLow = 0.0f, shaperBody = 0.0f, shaperPresence = 0.0f, shaperAir = 0.0f; ///< +-6 dB
    float shaperTame = 0.0f;       ///< 0..1: dynamic presence (2-5 kHz) control when it gets harsh
    // Master compressor
    bool  compOn = false;
    float compThresholdDb = -18.0f, compRatio = 2.0f, compAttackMs = 20.0f, compReleaseMs = 200.0f, compMakeupDb = 0.0f;
    // Limiter
    bool  limiterOn = true;
    float limiterCeilingDb = -0.3f, limiterReleaseMs = 80.0f;
};

/** Virtual stage layouts (applied by the GUI to the stage parameters). */
enum class StageLayout : int { Traditional = 0, Modern, Chamber, WideCinematic, Surround, Experimental };
inline constexpr int kNumStageLayouts = 6;

struct StagePlacement
{
    float pan, width, depth, distance, early, reverbSend, spread;
};

StagePlacement stagePlacement (StageLayout layout, int section) noexcept;
const char* stageLayoutName (StageLayout layout) noexcept;
} // namespace resona::mix
