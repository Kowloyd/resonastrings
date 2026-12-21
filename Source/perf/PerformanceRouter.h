#pragma once

#include "Arpeggiator.h"
#include "PerformanceTypes.h"
#include <bitset>

namespace resona::perf
{
/** What the router drives: implemented by ResonaEngine. */
class NoteSink
{
public:
    virtual ~NoteSink() = default;
    virtual bool sectionAccepts (int section, int note, int channel) const noexcept = 0;
    virtual void sectionNoteOn (int section, int note, float velocity, int channel) noexcept = 0;
    virtual void sectionNoteOff (int section, int note, int channel) noexcept = 0;
    virtual void sectionModulation (int section, const PerformanceModulation& m) noexcept = 0;
    virtual void sectionArticulationOverride (int section, int articulation) noexcept = 0;
};

/** Musical clock: internal tempo, host position or MIDI clock. Positions are
    in quarter notes (ppq) at absolute sample times. */
class PerformanceClock
{
public:
    void prepare (double sampleRate) noexcept { sr = sampleRate; }
    void setSource (ClockSource s, double internalTempo) noexcept;
    /** Start of an audio block at absolute sample `abs`. Returns true if
        the transport stopped, started or jumped (generated notes must be
        released and the patterns restarted). */
    bool beginBlock (const TransportInfo& t, std::int64_t abs, int numSamples) noexcept;

    double ppqAt (std::int64_t abs) const noexcept;
    double getBpm() const noexcept { return bpm; }
    /** Restarts the free-running clock at `abs` (first note after silence). */
    void restartFree (std::int64_t abs) noexcept;
    bool isFreeRunning() const noexcept { return ! locked; }

    // MIDI clock messages at absolute sample times.
    void midiClockTick (std::int64_t abs) noexcept;
    void midiStart (std::int64_t abs) noexcept;
    void midiContinue (std::int64_t abs) noexcept;
    void midiStop (std::int64_t abs) noexcept;
    void midiSongPosition (int sixteenths) noexcept;
    /** True once after a MIDI Start / Stop / Continue / Song Position. */
    bool takeMidiTransportChange() noexcept { const bool c = midiChanged; midiChanged = false; return c; }

private:
    double samplesToQuarters (double samples) const noexcept { return samples * bpm / (60.0 * sr); }

    double sr = 48000.0;
    ClockSource source = ClockSource::Host;
    double internalTempo = 120.0;
    double bpm = 120.0;
    bool locked = false;            // following host / MIDI position (else free running)

    // Host
    bool hostWasPlaying = false;
    double hostPpq = 0.0;
    std::int64_t hostAbs = 0;
    double expectedNextPpq = -1.0;

    // Free running
    double freePpq = 0.0;
    std::int64_t freeAbs = 0;

    // MIDI clock
    bool midiRunning = false, midiChanged = false, skipNextTick = false;
    std::int64_t midiTicks = 0;
    std::int64_t lastTickAbs = -1;
    double tickInterval = 0.0;      // smoothed samples per tick
};

/** Between MIDI input and the sections: arpeggiators (global or per
    section), the 16-step performance sequencer and the note-ownership table
    that guarantees every generated note-on gets its note-off (mode changes,
    latch release, transport stop, All Notes Off). Real-time safe. */
class PerformanceRouter
{
public:
    explicit PerformanceRouter (NoteSink& sink);

    void prepare (double sampleRate) noexcept;
    void setSettings (const PerformanceSettings& s) noexcept;
    const PerformanceSettings& getSettings() const noexcept { return settings; }
    PatternBank& getPatternBank() noexcept { return bank; }
    ArpCustomPattern& getCustomPattern (int block) noexcept { return customPatterns[static_cast<size_t> (block < 0 ? 0 : (block > kNumSections ? kNumSections : block))]; }

    void beginBlock (const TransportInfo& t, std::int64_t abs, int numSamples) noexcept;

    // Input from MIDI (after keyswitches and the sustain pedal).
    void inputNoteOn (int note, float velocity, int channel, std::int64_t abs) noexcept;
    void inputNoteOff (int note, int channel) noexcept;
    void allNotesOff() noexcept;

    // MIDI clock
    PerformanceClock& getClock() noexcept { return clock; }

    /** Finds steps in [abs0, abs1) and queues their events. */
    void scheduleSteps (std::int64_t abs0, std::int64_t abs1) noexcept;
    /** Time of the earliest queued event (INT64_MAX if none). */
    std::int64_t nextEventTime() const noexcept;
    /** Applies every queued event at or before `abs`. */
    void dispatchUntil (std::int64_t abs) noexcept;
    /** Auto divisi gathers a chord for this long before voicing it. */
    static constexpr double kDivisiWindowSeconds = 0.02;

    // Inspection (GUI, tests)
    int getSequencerStep (int section) const noexcept { return lanes[static_cast<size_t> (section)].displayStep; }
    bool isArpeggiated (int section) const noexcept;
    bool isSequenced (int section) const noexcept;
    int getGeneratedNotes (int section) const noexcept;
    int getPendingEvents() const noexcept { return numEvents; }

private:
    enum class LaneMode { Direct, ArpShared, ArpOwn, SeqTrigger };

    /** A held key as a section plays it: input note / channel (for the
        note-off) and the note / channel the section plays (divisi can move
        the bass an octave down or play Violins II via its channel). */
    struct Input { int note; float velocity; int channel; int playNote; int playChannel; };

    struct Lane
    {
        LaneMode mode = LaneMode::Direct;
        bool seqMod = false;
        Arpeggiator arp;                      // used in Independent routing
        Input inputs[Arpeggiator::kMaxNotes] {};
        int numInputs = 0;
        std::array<std::bitset<128>, kNumMidiChannels + 1> direct {};
        std::array<std::uint8_t, 128> genCount {};
        std::array<std::uint8_t, 128> genChannel {};
        std::uint32_t epoch = 0;
        double lastArpPpq = -1.0e18, lastSeqPpq = -1.0e18; // last step fired (quarter notes)
        bool modulating = false;
        int displayStep = -1;
        dsp::Random rng;
    };

    enum class EventType : std::uint8_t { NoteOff = 0, Articulation, Modulation, NoteOn };

    struct Event
    {
        std::int64_t time = 0;
        EventType type = EventType::NoteOn;
        std::int8_t section = 0;
        std::uint8_t note = 0, channel = 1;
        std::uint32_t epoch = 0;
        float velocity = 0.0f;
        int articulation = -1;
        PerformanceModulation mod;
    };

    LaneMode computeMode (int section) const noexcept;
    bool computeSeqMod (int section) const noexcept;
    const ArpSettings& arpSettingsFor (int section) const noexcept;
    const SeqPattern* patternFor (int section, const SeqPattern** morphTarget, float& morph) const noexcept;
    SeqMode patternMode (int section) const noexcept;
    bool laneActive (int section) const noexcept;
    bool anythingSounding() const noexcept;

    void changeMode (int section, LaneMode newMode) noexcept;
    void releaseGenerated (int section) noexcept;
    void neutraliseModulation (int section) noexcept;
    void resetPatterns() noexcept;
    void push (const Event& e) noexcept;
    void apply (const Event& e) noexcept;

    void scheduleArp (int section, const ArpSettings& s, Arpeggiator& arp, std::int64_t abs0, std::int64_t abs1,
                      double ppq0, double ppq1, bool shared) noexcept;
    void scheduleSeq (int section, std::int64_t abs0, std::int64_t abs1, double ppq0, double ppq1) noexcept;
    void queueNote (int section, int note, float velocity, int channel, std::int64_t on, std::int64_t lengthSamples) noexcept;

    // Divisi
    void laneNoteOn (int section, int note, float velocity, int channel, int playNote, int playChannel) noexcept;
    void assignDivisi (std::int64_t abs) noexcept;  ///< voices the gathered notes (Auto)
    struct Pending { int note; float velocity; int channel; };
    static constexpr int kMaxPending = 32;
    Pending pending[kMaxPending] {};
    int numPending = 0;
    std::int64_t pendingDeadline = -1;

    NoteSink& sink;
    PerformanceSettings settings;
    PatternBank bank;
    std::array<ArpCustomPattern, kNumSections + 1> customPatterns; // [0] global, [1..4] sections
    PerformanceClock clock;
    double sampleRate = 48000.0;

    std::array<Lane, kNumSections> lanes;
    Arpeggiator sharedArp;
    double lastSharedArpPpq = -1.0e18;
    dsp::Random sharedRng { 0x51ed270bu };
    std::int64_t now = 0;

    static constexpr int kMaxEvents = 1024;
    std::array<Event, kMaxEvents> events {};
    int numEvents = 0;
};
} // namespace resona::perf
