#pragma once

// Plain data passed from the plugin layer to the engine. Kept as trivially
// copyable structs so a parameter snapshot can be taken once per block with no
// locking and no allocation.

#include <array>
#include <cstdint>
#include "dsp/SpectralResidual.h"

namespace resona
{
enum class SectionId : int { Violins = 0, Violas, Cellos, Basses };
inline constexpr int kNumSections = 4;
inline constexpr int kNumMidiChannels = 16;

enum class DynamicsSource : int { Velocity = 0, ModWheel = 1, Breath = 2 };

/** Sound generation mode (spec section 4).
    Physical: waveguide only.
    Hybrid:   waveguide + spectral residual noise layers (Residual Mix).
    Spectral: additive harmonic layer dominant + residual noise, with an
              adjustable physical contribution (Physical Blend). */
enum class SoundMode : int { Physical = 0, Hybrid = 1, Spectral = 2 };

/** Ensemble behaviour (spec section 5). */
enum class EnsembleMode : int { Tight = 0, Natural = 1, Loose = 2 };

/** CPU quality: how many modeled strings play each note, and the total
    string budget across the instrument (spec section 17). */
enum class Quality : int { Eco = 0, Normal = 1, High = 2, Ultra = 3 };

/** Section ADSR (spec section 7). It shapes the bow gesture: attack = how
    fast the bow speeds up, decay/sustain = the held bow speed, release = how
    the bow slows and how long the string rings after the note-off. */
enum class EnvelopeRetrigger : int { FromCurrent = 0, FromZero = 1 };
enum class LegatoEnvelope : int { Continue = 0, Retrigger = 1 };

struct EnvelopeSettings
{
    float attackMs = 100.0f;
    float decayMs = 300.0f;
    float sustain = 1.0f;        ///< 0..1 held bow level
    float releaseMs = 800.0f;    ///< bow deceleration + ring-out after note-off
    float attackCurve = 0.0f;    ///< -1 slow start .. 0 linear .. +1 fast start
    float decayCurve = 0.0f;
    float releaseCurve = 0.0f;
    float velocitySensitivity = 0.6f;
    float amount = 0.5f;         ///< 0 = natural gesture only, 1 = fully shaped by the ADSR
    LegatoEnvelope legatoBehaviour = LegatoEnvelope::Continue;
    EnvelopeRetrigger retrigger = EnvelopeRetrigger::FromCurrent;
    bool bypass = false;

    float effectiveAmount() const noexcept { return bypass ? 0.0f : amount; }
};

/** Vibrato (spec section 10), per section, with per-performer variation. */
struct VibratoSettings
{
    float rateHz = 5.5f;
    float depthCents = 15.0f;
    float delayMs = 200.0f;
    float attackMs = 400.0f;
    float irregularity = 0.3f;   ///< random variation of rate and depth from cycle to cycle
    float pitchDrift = 0.3f;     ///< scales the performers' slow intonation drift (0.3 = reference)
    float timbreVibrato = 0.3f;  ///< brightness follows the vibrato
    float ensembleSpread = 0.5f; ///< how different the players' vibratos are
};

/** Legato transitions and glides (spec section 10). */
enum class LegatoType : int { Natural = 0, Expressive, Portamento, Glissando };

struct LegatoSettings
{
    LegatoType type = LegatoType::Natural;
    float portamentoMs = 250.0f;
    float glissandoMs = 600.0f;
    float bowChange = 0.0f;      ///< probability of a bow change on a legato step
    float glideSpread = 0.4f;    ///< ensemble glissando spread (timing and speed of each player's slide)
    float glideTimbre = 0.4f;    ///< tension / harmonic / spectral colour change during a slide
};

/** What channel / poly aftertouch controls. */
enum class PressureTarget : int { Off = 0, Vibrato, Dynamics, Brightness };

/** Per-section parameter snapshot (implemented parameters only). */
struct SectionParameters
{
    bool  enabled      = true;
    float volumeDb     = -6.0f;
    float pan          = 0.0f;   ///< -1 (left) .. +1 (right)
    int   midiChannel  = 0;      ///< 0 = omni, 1..16
    float bowPressure  = 0.5f;   ///< 0..1, scales the dynamics-derived pressure
    float bowSpeed     = 0.5f;   ///< 0..1, scales the dynamics-derived velocity
    float bowPosition  = 0.11f;  ///< fraction of string length from the bridge
    float bowNoise     = 0.2f;
    float bowFriction  = 0.5f;
    float damping      = 0.4f;
    float stiffness    = 0.2f;
    float bodyAmount   = 0.6f;
    float tuneCents    = 0.0f;

    // Phase 3: spectral residual
    SoundMode soundMode     = SoundMode::Hybrid;
    float residualMix       = 0.35f; ///< level of the residual noise layers
    float physicalBlend     = 0.3f;  ///< Spectral mode: physical-model contribution
    float bodyLayer         = 0.5f;  ///< how much residual noise excites the body resonator
    dsp::ResidualSettings residual;

    // Phase 4: ensemble
    int   players          = 8;     ///< virtual players in the section
    EnsembleMode ensembleMode = EnsembleMode::Natural;
    float tightness        = 0.5f;  ///< 0 = loose within the mode .. 1 = tight
    float timingVariation  = 0.5f;  ///< spread of entries and releases
    float spread           = 0.6f;  ///< stereo spread of the players around the section pan

    // Phase 6
    EnvelopeSettings envelope;
    VibratoSettings vibrato;
    LegatoSettings legato;
};

struct GlobalParameters
{
    float          masterVolumeDb = -3.0f;
    DynamicsSource dynamicsSource = DynamicsSource::ModWheel;
    int            pitchBendRange = 2; ///< semitones

    // Phase 4
    Quality quality        = Quality::Normal;
    bool    violinsDivided = false; ///< split violins into Violins I and II
    int     violins2Channel = 2;    ///< MIDI channel that plays Violins II when divided

    // Phase 6: expression
    PressureTarget pressureTarget = PressureTarget::Vibrato;
    float timbreAmount = 1.0f;      ///< depth of CC74 (brightness)
    bool  mpeEnabled = false;       ///< MPE lower zone: master channel 1, member channels 2..16
    int   mpeBendRange = 48;        ///< per-note pitch bend range in MPE
};

/** Live MIDI controller state for one channel. */
struct ChannelState
{
    float pitchBend  = 0.0f; ///< -1..1 normalised
    float modWheel   = 0.5f; ///< CC1, 0..1 (defaults to mezzo-forte until received)
    float breath     = 0.5f; ///< CC2, 0..1
    float expression = 1.0f; ///< CC11, 0..1
    float timbre     = 0.5f; ///< CC74 (MPE: per-note timbre), 0.5 = neutral
    float pressure   = 0.0f; ///< channel aftertouch (MPE: per-note pressure)
    bool  sustain    = false; ///< CC64
};
} // namespace resona
