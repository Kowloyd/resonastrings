#pragma once

#include "EngineTypes.h"
#include "SectionDefinitions.h"
#include "BowGesture.h"
#include "dsp/BowedString.h"
#include "dsp/SpectralResidual.h"

namespace resona
{
/** Everything a voice needs from its section for one control block. */
struct VoiceContext
{
    const SectionParameters* params = nullptr;
    float dynamics       = 0.5f;  ///< 0..1 continuous dynamic (pp..ff)
    float expression     = 1.0f;  ///< 0..1 CC11
    float pitchBendSemis = 0.0f;
    bool  dynamicsFromVelocity = false;
    float decayScale     = 1.0f;
    BowResponse bowResponse;
    float sectionPan     = 0.0f;  ///< -1..1
    float spread         = 0.6f;  ///< 0..1 width of the players around sectionPan
    const ArticulationSettings* articulationSettings = nullptr;
    Articulation liveArticulation = Articulation::Sustain; ///< section's current articulation

    // Phase 6: expression
    const std::array<ChannelState, kNumMidiChannels + 1>* channels = nullptr;
    const ChannelState* sectionChannel = nullptr;
    bool  mpe = false;
    int   mpeBendRange = 48;
    float masterBendSemis = 0.0f;  ///< MPE: master channel bend (global range)
    PressureTarget pressureTarget = PressureTarget::Vibrato;
    float timbreAmount = 1.0f;

    float dynamicsOffset = 0.0f;   ///< Phase 8: conductor (swell, hairpin, phrasing, balance)

    // Phase 7: performance-sequencer modulation (smoothed by the section)
    float perfPressure = 0.0f;   ///< -1..1
    float perfSpeed = 0.0f;      ///< -1..1
    float perfVibrato = 0.0f;    ///< -1..1
    float perfPitch = 0.0f;      ///< semitones
    float perfSpread = 0.0f;     ///< -1..1 (intonation spread of the players)
};

/** How a legato step is played by one performer (Phase 6). */
struct LegatoStep
{
    float seconds = 0.06f;
    bool  linear = false;        ///< glissando: even slide in pitch
    LegatoTransition transition;
    bool  bowChange = false;
    float glideTimbre = 0.4f;
};

/** One performer playing one note: who plays (deviations from the section's
    reference player), when (entry and release offsets) and where (seat). */
struct PerformerNote
{
    int note = 60;
    float velocity = 0.8f;
    int channel = 1;
    std::uint64_t age = 0;

    float tuningCents = 0.0f;
    float driftCents = 0.0f;
    float driftRateHz = 0.15f;
    float pressureScale = 1.0f;
    float speedScale = 1.0f;
    float positionOffset = 0.0f;
    float attackScale = 1.0f;
    float releaseScale = 1.0f;
    float timbreOffset = 0.0f;
    int   startDelaySamples = 0;
    int   releaseDelaySamples = 0;
    float seat = 0.0f;       ///< position across the section (-1..1), scaled by the section spread
    float panOffset = 0.0f;  ///< fixed offset (e.g. Violins II sit right of Violins I)
    float level = 1.0f;
    bool  downBow = true;

    // Phase 5: articulation
    Articulation articulation = Articulation::Sustain;
    float rateScale = 1.0f;          ///< performer's tremolo / trill speed tendency
    std::uint32_t noteSeed = 1;      ///< fresh randomness for this stroke
    float spiccatoDrift = 0.0f;
    float shortNoteSeconds = 0.0f;

    // Phase 6: vibrato personality
    float vibratoRateScale = 1.0f;
    float vibratoDepthScale = 1.0f;
};

/** One performer's bowed string: owns a BowedString, its spectral residual
    and the bow gesture that drives them.

    The bow gesture is deliberately physical rather than a synth envelope:
    note-on puts the bow on the string and accelerates it, note-off decelerates
    and lifts it, after which the string rings out with its own decay. The
    section ADSR (Phase 6) will shape this gesture, not a VCA.

    Ensemble timing: a performer may enter later than the note-on (startDelay)
    and release later than the note-off (releaseDelay). If the note-off comes
    before a late performer has entered, that performer still plays the full
    note length, shifted by its delay, as in a real section. */
class StringVoice
{
public:
    enum class State { Idle, Waiting, Attack, Sustain, Release, Stealing };

    void prepare (double sampleRate, std::uint32_t seed, double lowestFrequencyHz = 20.0);
    void reset() noexcept;

    /** Starts (or re-bows) a note, after the performer's entry delay. */
    void startNote (const PerformerNote& n) noexcept;
    /** Note-off (applied after the performer's release delay). */
    void releaseNote() noexcept;
    /** Legato: move this sounding string to a new note with a finger change
        (no new bow stroke), after `delaySamples`, gliding over `seconds`. */
    void legatoTo (int newNote, float newVelocity, std::uint64_t newAge, const LegatoStep& step, int delaySamples) noexcept;
    /** Polyphonic aftertouch for this voice's note (0..1). */
    void setPolyPressure (float value) noexcept { polyPressure = value; }
    /** Fades the current sound out over a few ms, then starts the new note. */
    void stealFor (const PerformerNote& n) noexcept;
    /** Immediate silence (all-sound-off). */
    void kill() noexcept;

    /** Adds numSamples of stereo output: `dry` receives the physical and
        harmonic layers (they go through the section body), `noise` receives
        the residual noise layer (the section decides how much of it excites
        the body, "Body Resonance Layer"). */
    void render (float* dryLeft, float* dryRight, float* noiseLeft, float* noiseRight,
                 int numSamples, const VoiceContext& ctx) noexcept;

    bool isActive() const noexcept     { return state != State::Idle; }
    /** The owning section's parameters; read at note-on (envelope, legato)
        before the voice has rendered its first block. */
    void bindParameters (const SectionParameters* p) noexcept { paramsPtr = p; }
    bool isReleasing() const noexcept  { return state == State::Release; }
    bool isStealing() const noexcept   { return state == State::Stealing; }
    /** True once a note-off has been accepted (applied now or scheduled). */
    bool hasReleaseRequest() const noexcept
    {
        return releaseRequested || releaseCountdown >= 0 || releaseAfterStart >= 0;
    }
    /** Held: sounding (or about to) and no note-off yet. */
    bool isHeld() const noexcept { return isActive() && ! isStealing() && ! hasReleaseRequest(); }
    Articulation getArticulation() const noexcept { return gesture.getArticulation(); }
    int getNote() const noexcept       { return startPending ? pending.note : current.note; }
    int getChannel() const noexcept    { return startPending ? pending.channel : current.channel; }
    std::uint64_t getAge() const noexcept { return startPending ? pending.age : current.age; }
    State getState() const noexcept    { return state; }
    float getCurrentTuningCents() const noexcept { return current.tuningCents + driftValue; }
    float getVibratoCents() const noexcept { return vibratoCents; }
    const PerformerNote& getCurrentNote() const noexcept { return current; }

private:
    void beginNote (const PerformerNote& n) noexcept;
    void doRelease() noexcept;
    void applyEvents (const GestureEvents& ev) noexcept;
    dsp::BowedStringControl computeControl (const VoiceContext& ctx) const noexcept;
    float effectiveDynamics (const VoiceContext& ctx) const noexcept;
    void updateModeGains (const SectionParameters& p) noexcept;
    void advanceSchedule (int samples) noexcept;

    double sampleRate = 44100.0;
    dsp::BowedString string;

    State state = State::Idle;
    PerformerNote current, pending;
    bool startPending = false;      ///< `pending` waits for its entry time or the steal fade
    int startCountdown = 0;
    int releaseCountdown = -1;      ///< samples until a scheduled release (-1 = none)
    int releaseAfterStart = -1;     ///< note-off before entry: release this long after entering
    int samplesSinceRequest = 0;    ///< since the pending note-on was received

    // Articulation gesture and its latest frame.
    BowGesture gesture;
    GestureFrame frame;
    bool bowDown = true;
    bool releaseRequested = false;
    int samplesSinceStart = 0;
    float lastDynamics = 0.5f;
    const ArticulationSettings* settings = nullptr;

    // Pitch (semitones): legato glides from current to target.
    float pitchCurrent = 60.0f, pitchTarget = 60.0f, glideSeconds = 0.06f;
    bool  glideLinear = false;
    float glideRate = 0.0f;          ///< semitones per second (linear glide)
    float glideSpan = 0.0f;          ///< initial distance of the running glide
    float glideTimbre = 0.0f;
    int legatoCountdown = -1;
    LegatoStep legatoStep;
    int legatoNote = 60;
    const SectionParameters* paramsPtr = nullptr;

    // Vibrato and expression (updated per control block before computeControl)
    double vibratoPhase = 0.0;
    double vibratoTime = 0.0;
    float vibratoCents = 0.0f, timbreVibrato = 0.0f;
    float perfPressure = 0.0f, perfSpeed = 0.0f, perfSpread = 0.0f; // sequencer modulation (Phase 7)
    float irregularRate = 0.0f, irregularDepth = 0.0f;
    float expressionDynamics = 0.5f, bendSemis = 0.0f;
    float pressureValue = 0.0f, timbreValue = 0.5f, polyPressure = 0.0f;
    float vibratoDepthNow = 0.0f;
    float timbreAmountCached = 1.0f;
    PressureTarget pressureTargetCached = PressureTarget::Vibrato;
    bool vibratoDepthActive() const noexcept { return vibratoDepthNow > 2.0f; }
    void updateExpressionAndVibrato (const VoiceContext& ctx, int samples) noexcept;

    // Slow intonation drift (two incommensurate sines: irregular, bounded).
    double driftPhase1 = 0.0, driftPhase2 = 0.0;
    float driftValue = 0.0f;
    dsp::Random random;

    dsp::SpectralResidual residual;
    dsp::OnePoleSmoother physicalGain, harmonicGain, noiseGain; // mode cross-fades
    float rmsState = 0.0f, rmsCoeff = 0.001f;

    dsp::LinearRamp stealFade;
    dsp::OnePoleSmoother expressionSmoother, leftGain, rightGain;
    int silentSamples = 0;
};
} // namespace resona
