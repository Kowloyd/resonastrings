#pragma once

#include "Articulation.h"
#include "dsp/DspMath.h"

namespace resona
{
/** What the gesture asks of the string for one control block. */
struct GestureFrame
{
    float bowLevel = 0.0f;        ///< 0..1 bow speed envelope (multiplies the dynamics-derived speed)
    float speedMul = 1.0f;
    float pressureMul = 1.0f;
    bool  contact = false;        ///< bow hair on the string
    float positionOverride = -1.0f; ///< absolute bow/pluck position, -1 = section setting
    float lossMul = 1.0f;         ///< multiplies the loss corner (brightness)
    float decayOverride = -1.0f;  ///< seconds; shorter free decay (pizz, staccato stop), -1 = none
    float morphOffset = 0.0f;     ///< spectral morph offset for the residual
    float noiseMul = 1.0f;        ///< residual noise level multiplier
    float pitchOffset = 0.0f;     ///< semitones (trill)
    float fingerTouch = 0.0f;     ///< harmonic node (fraction from nut), 0 = none
    float touchStrength = 0.3f;
    bool  servo = true;           ///< intonation servo allowed
    bool  flipDirection = false;  ///< a bow change happens in this block
    bool  finished = false;       ///< no more bow or pluck activity: the string rings out
    float releaseT60 = 0.8f;      ///< damping of the string after a note-off (finger, resting bow), seconds
};

/** How a legato step is played (Phase 6). */
struct LegatoTransition
{
    float dip = 0.15f;            ///< brief easing of the bow (0..1)
    float swell = 0.0f;           ///< expressive lean into the new note
    bool  retriggerEnvelope = false;
};

/** Excitation events produced at gesture start or during it. */
struct GestureEvents
{
    struct Pulse { float amplitude = 0.0f, widthSeconds = 0.0f, delaySeconds = 0.0f; };
    struct Burst { float centreHz = 0.0f, q = 1.0f, tauSeconds = 0.0f, level = 0.0f, delaySeconds = 0.0f; };
    std::array<Pulse, 2> pulses {};
    int numPulses = 0;
    Burst burst;
    bool hasBurst = false;
};

/** Per-note inputs that make each stroke unique. */
struct GestureStart
{
    Articulation articulation = Articulation::Sustain;
    float velocity = 0.8f;
    float dynamics = 0.5f;
    float attackScale = 1.0f;      ///< performer tendency
    float rateScale = 1.0f;        ///< performer tremolo/trill speed tendency
    std::uint32_t seed = 1;        ///< fresh randomness for this stroke
    float spiccatoDrift = 0.0f;    ///< section's slow performance variation (-0.25..0.25)
    float shortNoteSeconds = 0.0f; ///< short-note detection threshold (0 = off)
    float startLevel = 0.0f;       ///< bow level the attack starts from (retrigger "from current")
    EnvelopeSettings envelope;     ///< section ADSR at note start
};

/** Articulation as a physical bow / finger gesture.

    Bowed articulations drive bow speed, pressure, contact and contact point
    over time; plucked and struck ones excite the string with pulses and let
    it ring; harmonics add a light finger touch at a node; trills move the
    finger; tremolos change bow direction at the stroke rate. Nothing is an
    amplitude envelope on top of the sound: the string's response to the
    gesture is the sound. */
class BowGesture
{
public:
    void prepare (double sampleRate) noexcept;

    /** Begins a stroke; returns the excitation events of its first moment. */
    GestureEvents start (const GestureStart& s, const ArticulationSettings& settings) noexcept;

    /** Note-off. `heldSeconds`: how long the key was held (short-note detection). */
    void release (float heldSeconds) noexcept;

    /** Legato finger change on a sounding string. */
    GestureEvents fingerChange (const LegatoTransition& t = {}) noexcept;

    /** Switches tone colour / bowing motion on a held note (live-switchable
        articulations only); modifiers glide over ~50 ms. */
    void setLiveArticulation (Articulation a) noexcept;

    /** Advances by `samples` and returns the frame for this block. Events
        produced during the block (trill finger clicks) go to `events`. */
    GestureFrame advance (int samples, const ArticulationSettings& settings, GestureEvents& events,
                          const EnvelopeSettings& envelope) noexcept;

    /** Current bow level (for retriggering from the current level). */
    float getLevel() const noexcept { return lastLevel; }

    /** Segment shape: curve -1 (slow start) .. 0 (linear) .. +1 (fast start). */
    static float shape (float x, float curve) noexcept;

    Articulation getArticulation() const noexcept { return art; }
    bool isReleased() const noexcept { return released; }

private:
    struct Modifiers
    {
        float position = -1.0f, lossMul = 1.0f, pressureMul = 1.0f, speedMul = 1.0f;
        float morph = 0.0f, noise = 1.0f, touch = 0.0f;
    };
    static Modifiers modifiersFor (Articulation a) noexcept;
    float tremoloRate (const ArticulationSettings& settings) const noexcept;

    double sampleRate = 44100.0;
    Articulation art = Articulation::Sustain;
    GestureStart startInfo;
    dsp::Random random;

    double time = 0.0;              ///< seconds since start
    bool released = false;
    double releaseTime = 0.0;       ///< seconds since release
    float releaseDuration = 0.08f;  ///< bow deceleration time
    bool shortStroke = false;
    float levelAtRelease = 1.0f;

    float attackSeconds = 0.05f;
    float accent = 0.0f, accentDecay = 0.1f;

    // Short strokes
    float strokeLength = 0.1f;      ///< staccato hold / spiccato contact
    float intensity = 1.0f;
    float sharpness = 1.0f;
    float bounceLevel = 0.0f;
    float ringDecay = 0.3f;

    // Tremolo / trill
    double strokePhase = 0.0, trillPhase = 0.0;
    float strokeRateJitter = 1.0f;
    bool trillUpper = false;

    // Legato finger change
    float fingerDip = 0.0f, dipDepth = 0.15f, swell = 0.0f;

    // Envelope
    float startLevel = 0.0f;
    float lastLevel = 0.0f;
    double envelopeTime = 0.0;      ///< time since the (re)start of the ADSR
    float envelopeStartLevel = 0.0f;

    Modifiers current, target;
};
} // namespace resona
