#pragma once

#include "Biquad.h"
#include <array>

namespace resona::dsp
{
/** User-facing residual settings (per section, all 0..1). */
struct ResidualSettings
{
    float spectralDensity = 0.5f; ///< narrow, tonal noise bands (0) .. diffuse, breathy noise (1)
    float harmonicDetail  = 0.5f; ///< number of partials and their micro-fluctuation
    float bowNoiseLayer   = 0.4f; ///< overall level of the bow/rosin noise layer
    float attackResidual  = 0.5f; ///< bow-contact "scrape" at note start
    float sustainResidual = 0.4f; ///< noise level while the bow moves
    float releaseResidual = 0.4f; ///< noise burst when the bow leaves the string
    float spectralMorph   = 0.5f; ///< warm / sul tasto (0) .. neutral (0.5) .. bright / sul ponticello (1)
    float dynamicResponse = 0.5f; ///< how strongly spectrum and noise follow dynamics
};

/** Control-rate state of the bow and string the residual follows. */
struct ResidualControl
{
    double frequencyHz  = 440.0;
    float  dynamics     = 0.5f;  ///< 0..1
    float  bowLevel     = 1.0f;  ///< 0..1 bow gesture (0 = bow at rest or lifted)
    float  bowPressure  = 0.5f;  ///< 0..1
    float  bowPosition  = 0.12f; ///< beta, fraction from the bridge
    bool   bowInContact = true;
    float  physicalRms  = 0.0f;  ///< current RMS of the physical string output
};

/** Spectral residual engine: a model-driven complement to the waveguide.

    Not sample playback. Three layers, all driven by the live bow and string
    state, so they follow pitch, register, dynamics and articulation:

    1. Harmonic layer: an additive bank (up to 32 partials) whose spectral
       envelope follows dynamics (spectral tilt), bow position (node dips),
       a warm-to-bright morph, and slow per-partial fluctuation. Its level
       tracks the RMS of the physical string, so it inherits the physical
       attack and decay and the two engines can be cross-faded continuously.
    2. Bow noise layer: noise filtered into bands at the first harmonics
       (bowed-string noise clusters around the partials) plus a broadband
       rosin hiss, scaled by bow speed and pressure.
    3. Attack and release residuals: short noise bursts at bow contact and
       bow lift.

    The noise output is kept separate so the section can feed it through the
    body resonator ("Body Resonance Layer").

    The spectral envelope is computed by partialEnvelope(); legally sourced
    analysis data (per register and dynamic) can later replace that function
    without changing the voice or section code. */
class SpectralResidual
{
public:
    static constexpr int kMaxPartials = 32;
    static constexpr int kNoiseBands = 8;

    void prepare (double sampleRate, std::uint32_t seed);
    void reset() noexcept;

    void noteOn (float velocity) noexcept;
    void noteOff() noexcept;

    /** Control-rate update (call every few samples). */
    void setControl (const ResidualControl& control, const ResidualSettings& settings, int samplesUntilNextUpdate) noexcept;

    /** A short filtered noise burst with its own colour: finger pluck,
        Bartok snap, wood impact, finger click on a trill. Overrides any burst
        of this kind still decaying. */
    void triggerBurst (float centreHz, float q, float tauSeconds, float level, float delaySeconds = 0.0f) noexcept;

    /** Phase-locks the harmonic layer to the physical string (call at
        control rate, before setControl's sub-block is processed).
        `samplesSinceCrossing`: time since the string's fundamental crossed
        zero upward; `downBow`: bow direction, which selects the Helmholtz
        phase pattern of the partials (alternating for down-bow, aligned for
        up-bow). Without a lock, the two layers would add with arbitrary
        relative phases and partly cancel. */
    void setPhaseReference (double samplesSinceCrossing, bool downBow) noexcept;

    /** One sample of each layer. A layer whose output is not needed (its
        gain is zero) can be skipped; skipped layers output 0. */
    void process (float& harmonic, float& noise, bool computeHarmonic = true, bool computeNoise = true) noexcept;

    /** Analytic relative amplitude of partial k (1-based) for given settings,
        exposed for tests and for the GUI spectrum display later. */
    static float partialEnvelope (int k, float dynamics, float bowPosition, const ResidualSettings& s) noexcept;

private:
    double sampleRate = 44100.0;
    Random random;

    // Additive bank: recursive (rotating phasor) oscillators.
    std::array<float, kMaxPartials> re {}, im {}, stepCos {}, stepSin {};
    std::array<float, kMaxPartials> amplitude {}, amplitudeStep {};
    std::array<float, kMaxPartials> shimmer {};
    // Cached spectral envelope: recomputed only when its inputs move.
    std::array<float, kMaxPartials> envelope {};
    float cachedDynamics = -1.0f, cachedPosition = -1.0f;
    ResidualSettings cachedSettings;
    bool envelopeValid = false;
    int activePartials = 0;
    double currentFrequency = -1.0;
    bool phaseLocked = false;
    bool lockedDownBow = true;
    float pendingFlip = 0.0f; ///< remaining rotation (radians) of even partials after a bow change

    // Noise layer.
    std::array<Biquad, kNoiseBands> bands;
    std::array<float, kNoiseBands> bandGain {}, bandGainStep {};
    Biquad hissFilter, burstFilter;
    float hissGain = 0.0f, hissGainStep = 0.0f;
    float lastQ = -1.0f;
    double noiseFrequency = -1.0;

    // Bursts.
    float attackEnv = 0.0f, attackDecay = 0.999f;
    float releaseEnv = 0.0f, releaseDecay = 0.999f;
    float attackLevel = 0.0f, releaseLevel = 0.0f, attackScale = 0.0f;
    float lastRms = 0.0f;

    // Custom bursts (articulation events)
    Biquad eventFilter;
    float eventEnv = 0.0f, eventDecay = 0.99f, eventLevel = 0.0f;
    int eventDelay = 0;
    bool wasInContact = false;
};
} // namespace resona::dsp
