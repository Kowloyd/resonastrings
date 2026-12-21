#pragma once

#include "FractionalDelay.h"
#include "Biquad.h"
#include <array>

namespace resona::dsp
{
/** Control-rate description of one bowed string. All values are physical or
    normalised quantities; mapping from MIDI/dynamics happens in StringVoice. */
struct BowedStringControl
{
    double frequencyHz   = 440.0; ///< Sounding pitch (finger position folded in).
    float  bowPosition   = 0.11f; ///< Bow-bridge distance as fraction of string length (beta).
    float  bowVelocity   = 0.1f;  ///< Signed; sign is bow direction (down/up).
    float  bowPressure   = 0.5f;  ///< 0..1 normalised bow force.
    float  friction      = 0.5f;  ///< 0..1, shape of the friction curve (rosin grip).
    float  bowNoise      = 0.2f;  ///< 0..1, rosin / hair noise injected at the contact.
    float  decaySeconds  = 1.5f;  ///< T60 of a free (unbowed) string.
    float  lossCutoffHz  = 4000.0f; ///< Corner of the frequency-dependent string loss.
    float  stiffness     = 0.2f;  ///< 0..1, dispersion -> inharmonic, stretched partials.
    bool   bowInContact  = true;  ///< False = bow lifted, string rings freely.
    float  fingerTouch   = 0.0f;  ///< Light finger touch, as fraction of the string from the nut (0 = none). 0.5 = octave harmonic.
    float  touchStrength = 0.5f;  ///< 0..1 damping of the touching finger (1 = rigid stop)
    double servoReferenceHz = 0.0; ///< pitch the intonation servo aims for (0 = frequencyHz). With vibrato: the centre pitch.
    float  servoTimeConstant = 0.05f; ///< seconds; slower with vibrato so only the mean pitch is corrected
};

/** Digital-waveguide bowed string with a stick-slip friction junction.

    Topology (velocity waves):

        nut  <-- neck delay -->  [BOW]  <-- bridge delay -->  bridge
         -1 reflection                                 loss + dispersion, -1

    At the bow, the incoming wave velocities from both sides are summed to get
    the string velocity under the bow. Its difference to the bow velocity drives
    a friction characteristic: small differences -> high friction (sticking,
    the string is dragged along), large differences -> low friction (slipping).
    The alternation of these two regimes is the Helmholtz motion. Bow pressure
    widens the sticking region, so higher pressure gives a brighter, more
    "grabbed" sound and, at extremes, raucous/crunchy tone - pressure and
    velocity shape timbre, not only level.

    This is the well-known textbook waveguide formulation (McIntyre, Schumacher
    & Woodhouse; Smith) implemented from first principles here. It is the
    Phase 2 foundation: string coupling, torsional waves and a hysteretic
    (thermal) friction model are planned refinements (see docs). */
class BowedString
{
public:
    void prepare (double sampleRate, double lowestFrequencyHz);
    void reset() noexcept;

    /** Control-rate update. Cheap when nothing changed; recomputes tuning
        compensation only when pitch, position, loss or stiffness move. */
    void setControl (const BowedStringControl& c) noexcept;

    /** Renders one sample: the velocity wave arriving at the bridge, which is
        proportional to the force driving the instrument body. */
    float process() noexcept;

    /** Pluck or strike: injects a raised-cosine velocity pulse at the contact
        point (pizzicato, col legno). Shorter pulses are brighter. */
    void startPulse (float amplitude, float widthSamples, float delaySamples = 0.0f) noexcept;

    /** Smoothed signal energy, used to free voices after the release tail. */
    float getEnergy() const noexcept { return energy; }

    bool hasBlownUp() const noexcept { return blownUp; }

    /** Current intonation-servo correction in cents (0 = no correction). */
    double getIntonationCorrectionCents() const noexcept { return 1200.0 * std::log2 (intonation); }

    /** Phase reference for coherent layers: true once the fundamental's
        zero crossings are being tracked (and the last one is recent). */
    bool hasPhaseReference() const noexcept
    {
        return lastCrossing >= 0.0 && sampleClock - lastCrossing < 2.0 * targetPeriod;
    }
    /** Samples since the last upward zero crossing of the (band-passed)
        fundamental; the band-pass has zero phase at the fundamental, so this
        marks the fundamental's phase in the output. */
    double getSamplesSinceCrossing() const noexcept { return sampleClock - lastCrossing; }

    /** Enables the intonation servo (default on). Off = raw model pitch. */
    void setIntonationServoEnabled (bool shouldBeEnabled) noexcept { servoEnabled = shouldBeEnabled; }

    /** Feed-forward part of the pitch correction: extra loop delay (samples)
        that offsets most of the pitch rise caused by the sticking bow, so
        notes start close to pitch before the servo takes over. */
    static double junctionDelayCompensation (float pressure, double periodSamples) noexcept;

private:
    void updateIntonationServo (float output) noexcept;
    void updateLoopGeometry() noexcept;
    static float frictionCoefficient (float deltaV, float slope) noexcept;

    double sampleRate = 44100.0;
    FractionalDelay neckDelay, bridgeDelay;
    // Finger-touch path (harmonics): bow -> finger, finger -> nut -> finger,
    // finger -> bow. Used instead of neckDelay while a finger touches.
    FractionalDelay touchToFinger, touchNutLoop, touchToBow;
    bool touchActive = false;
    float touchNutShare = 0.0f;   // share of the neck round trip between finger and nut

    // Pluck / strike pulses (two slots: e.g. pluck + Bartok snap)
    struct Pulse { float amplitude = 0.0f, length = 0.0f, position = 0.0f; };
    std::array<Pulse, 2> pulses {};

    BowedStringControl control;
    double lastFrequency = -1.0;
    float lastPosition = -1.0f, lastCutoff = -1.0f, lastStiffness = -1.0f, lastDecay = -1.0f;
    float lastCompPressure = -1.0f;
    bool lastContact = true;
    double lastReference = -1.0;

    // Loop filter state and coefficients
    float lossPole = 0.5f, lossState = 0.0f, loopGain = 0.99f;
    float allpassCoeff = 0.0f, allpassX1 = 0.0f, allpassY1 = 0.0f;

    // Smoothed per-sample values
    OnePoleSmoother bowVelocitySmoother, bowPressureSmoother, neckSmoother, bridgeSmoother;

    // Bow noise
    Random random;
    float noiseState = 0.0f, noisePole = 0.7f;

    float energy = 0.0f, energyCoeff = 0.001f;
    bool blownUp = false;

    // Intonation servo ("the player's ear"): measures the period of the
    // fundamental from zero crossings of a band-passed output and slowly
    // scales the loop length so the bowed pitch lands on target.
    Biquad pitchFilter;
    double targetPeriod = 100.0;    // samples
    double intonation = 1.0;        // loop-length multiplier
    double sampleClock = 0.0;       // samples since reset
    double lastCrossing = -1.0;
    float lastFiltered = 0.0f;
    // (servo time constant: BowedStringControl::servoTimeConstant)
    bool servoEnabled = true;
};
} // namespace resona::dsp
