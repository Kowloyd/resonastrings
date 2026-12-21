#pragma once

#include "engine/EngineTypes.h"
#include <array>
#include <atomic>
#include <cstdint>

namespace resona::perf
{
// --- Timing -----------------------------------------------------------------------

/** Where musical time comes from. */
enum class ClockSource : int
{
    Internal = 0, ///< own tempo; the clock starts with the first note
    Host,         ///< locked to the host position while it plays; free at host tempo when stopped
    MidiClock,    ///< MIDI clock (24 ppq), Start / Stop / Continue / Song Position
};

/** Musical divisions for the arpeggiator and the sequencer. */
enum class Division : int
{
    Half = 0, Quarter, Eighth, Sixteenth, ThirtySecond,
    QuarterTriplet, EighthTriplet, SixteenthTriplet, ThirtySecondTriplet,
    QuarterDotted, EighthDotted, SixteenthDotted,
};
inline constexpr int kNumDivisions = 12;

/** Length of one step in quarter notes. */
double divisionInQuarters (Division d) noexcept;
const char* divisionName (Division d) noexcept;

/** What the host (or test) reports at the start of an audio block. */
struct TransportInfo
{
    bool   hostValid = false;  ///< false: no host position (e.g. standalone without transport)
    bool   playing = false;
    double bpm = 120.0;
    double ppq = 0.0;          ///< quarter notes at the first sample of the block
};

// --- Arpeggiator ----------------------------------------------------------------

enum class ArpMode : int { Up = 0, Down, UpDown, DownUp, OrderPlayed, Random, Chord, AsPlayed, Custom };
inline constexpr int kNumArpModes = 9;
enum class ArpRouting : int { Global = 0, Independent, Selective };
enum class ArpDirection : int { Forward = 0, Reverse };

struct ArpSettings
{
    bool   enabled = false;            ///< global block: master switch; section blocks: this section is arpeggiated (Independent / Selective)
    ArpMode mode = ArpMode::Up;
    Division division = Division::Sixteenth;
    int    octaves = 1;                ///< 1..4
    float  gate = 0.8f;                ///< fraction of the note length that sounds (0.05..1)
    float  swing = 0.0f;               ///< 0..1: off-beat steps are delayed by up to half a step
    int    velocity = 0;               ///< 0 = as played, 1..127 = fixed
    float  accent = 0.0f;              ///< extra velocity on the beat and on accented custom steps
    int    noteLength = 1;             ///< note length in steps (1..4); longer notes overlap
    bool   latch = false;              ///< a released chord keeps playing until a new chord starts
    bool   hold = false;               ///< released notes stay in the arpeggio (new notes add)
    bool   retrigger = true;           ///< every new note restarts the pattern
    ArpDirection direction = ArpDirection::Forward;
    int    patternLength = 16;         ///< 1..16 steps; restarts the sequence (16 = full for non-custom modes)
    float  humanize = 0.0f;            ///< timing (late, up to 20 ms) and velocity randomness
    float  probability = 1.0f;         ///< chance that a step plays
};

/** One step of the arpeggiator's custom pattern. Written by the GUI,
    read on the audio thread at step boundaries (lock-free). */
struct ArpCustomStep
{
    std::atomic<bool>    on { true };
    std::atomic<int>     degree { 0 };  ///< 0..7: note of the held chord (lowest first); beyond the chord size moves up an octave
    std::atomic<int>     octave { 0 };  ///< -1..2
    std::atomic<bool>    accent { false };
    std::atomic<bool>    tie { false }; ///< the note lasts into the next step
};

struct ArpCustomPattern
{
    std::array<ArpCustomStep, 16> steps;
    void setDefault() noexcept;   ///< a rising figure 1-2-3-4 with an accent on each beat
};

// --- Performance sequencer --------------------------------------------------------

enum class SeqMode : int { Trigger = 0, Modulation, Hybrid };
enum class SeqDirection : int { Forward = 0, Reverse, PingPong, Random };
enum class Groove : int { Straight = 0, Shuffle, LaidBack, Pulse, Drive };
inline constexpr int kNumGrooves = 5;
enum class SeqSectionRouting : int { Off = 0, Shared, Own };

inline constexpr int kNumSeqSteps = 16;
inline constexpr int kNumPatterns = 128;
inline constexpr int kNumPatternSlots = 4; // A..D

/** Per-step values (spec: on/off, velocity, gate, bow pressure, bow speed,
    expression, vibrato, articulation, pitch, probability, ensemble spread,
    plus ratchet and skip). Atomic so the GUI can edit while playing. */
struct SeqStep
{
    std::atomic<bool>  on { true };
    std::atomic<bool>  skip { false };      ///< skipped steps take no time
    std::atomic<float> velocity { 1.0f };   ///< 0..1.5 x the played velocity
    std::atomic<float> gate { 0.75f };      ///< 0.05..1 of the step
    std::atomic<float> pressure { 0.0f };   ///< -1..1 bow pressure offset
    std::atomic<float> speed { 0.0f };      ///< -1..1 bow speed offset
    std::atomic<float> expression { 0.0f }; ///< -1..1 level offset
    std::atomic<float> vibrato { 0.0f };    ///< -1 (none) .. +1 (double depth)
    std::atomic<int>   articulation { -1 }; ///< -1 = section's own, else Articulation index
    std::atomic<float> pitch { 0.0f };      ///< -12..12 semitones
    std::atomic<float> probability { 1.0f };
    std::atomic<float> spread { 0.0f };     ///< -1..1 ensemble spread offset (stereo width and intonation spread)
    std::atomic<int>   ratchet { 1 };       ///< 1..4 repeats inside the step (trigger)
};

struct SeqPattern
{
    std::atomic<int> mode { static_cast<int> (SeqMode::Trigger) };
    std::atomic<int> length { 16 };
    std::array<SeqStep, kNumSeqSteps> steps;

    void setInit() noexcept;                 ///< neutral pattern: all steps on, no modulation
    bool isInit() const noexcept;
    void copyFrom (const SeqPattern& other) noexcept;
};

/** The 128 pattern slots. Patterns 1-4 are the factory patterns of slots
    A-D (Rhythmic Bow, Articulation Sequence, Expression Modulation, Hybrid
    Performance); the rest start neutral. */
class PatternBank
{
public:
    PatternBank() { setFactory(); }
    SeqPattern& operator[] (int index) noexcept { return patterns[static_cast<size_t> (clampIndex (index))]; }
    const SeqPattern& operator[] (int index) const noexcept { return patterns[static_cast<size_t> (clampIndex (index))]; }
    void setFactory() noexcept;
    static void makeFactoryPattern (int index, SeqPattern& p) noexcept;
    static const char* factoryName (int index) noexcept;
    /** Randomises a pattern's steps (GUI action): rhythm, accents and light
        modulation around neutral; `amount` 0..1 scales how far it goes. */
    static void randomize (SeqPattern& p, std::uint32_t seed, float amount) noexcept;

private:
    static int clampIndex (int i) noexcept { return i < 0 ? 0 : (i >= kNumPatterns ? kNumPatterns - 1 : i); }
    std::array<SeqPattern, kNumPatterns> patterns;
};

struct SequencerSettings
{
    bool   enabled = false;
    int    activeSlot = 0;                                  ///< 0..3 = A..D
    std::array<int, kNumPatternSlots> slotPattern { 0, 1, 2, 3 }; ///< bank index per slot
    int    morphSlot = 1;                                   ///< slot morphed toward
    float  morph = 0.0f;                                    ///< 0..1
    Division division = Division::Sixteenth;
    float  swing = 0.0f;
    Groove groove = Groove::Straight;
    float  humanize = 0.0f;
    SeqDirection direction = SeqDirection::Forward;
    float  probability = 1.0f;                              ///< scales every step's probability
};

struct SectionSequencerSettings
{
    SeqSectionRouting routing = SeqSectionRouting::Shared;
    int   pattern = 0;      ///< bank index used with routing Own
    float depth = 1.0f;     ///< 0..2: section-specific modulation depth
    int   rotate = 0;       ///< 0..15: section-specific step offset
};

/** Divisi (Phase 8): how incoming notes are distributed over the sections. */
enum class DivisiMode : int
{
    Off = 0,    ///< every section plays the notes in its range (and on its MIDI channel)
    Channels,   ///< one MIDI channel per part: 1 Violins I, 2 Violins II, 3 Violas, 4 Cellos, 5 Basses
    Auto,       ///< chord notes are voiced over the sections, highest to Violins I, lowest to the basses
};

/** Everything the performance layer needs, delivered once per block. */
struct PerformanceSettings
{
    DivisiMode divisi = DivisiMode::Off;
    bool divisiBassOctave = false;     ///< Auto: basses double the lowest note an octave below
    bool violinsDivided = false;       ///< set by the engine from the global parameters
    int  violins2Channel = 2;
    ClockSource clock = ClockSource::Host;
    double internalTempo = 120.0;
    ArpRouting arpRouting = ArpRouting::Global;
    ArpSettings arpGlobal;
    std::array<ArpSettings, kNumSections> arpSection {};
    SequencerSettings seq;
    std::array<SectionSequencerSettings, kNumSections> seqSection {};
};

/** Rhythmic modulation the sequencer applies to a section (smoothed by the
    section). Neutral values change nothing. */
struct PerformanceModulation
{
    float pressure = 0.0f;   ///< -1..1
    float speed = 0.0f;      ///< -1..1
    float expression = 0.0f; ///< -1..1
    float vibrato = 0.0f;    ///< -1..1
    float pitch = 0.0f;      ///< semitones
    float spread = 0.0f;     ///< -1..1
};
} // namespace resona::perf
