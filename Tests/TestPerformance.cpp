// Phase 7: arpeggiator, performance sequencer, clock and the note-ownership
// router. The router is driven exactly like ResonaEngine drives it, but into a
// recording sink, so timing is checked to the sample.

#include "TestHarness.h"
#include "engine/ResonaEngine.h"
#include "engine/SectionDefinitions.h"
#include "perf/PerformanceRouter.h"

#include <algorithm>
#include <map>
#include <vector>

using namespace resona;
using namespace resona::perf;
using namespace resona::test;

namespace
{
constexpr double kSr = 48000.0;
constexpr int kBlock = 256;
constexpr int kViolins = 0, kViolas = 1, kCellos = 2, kBasses = 3;

struct Rec
{
    std::int64_t time;
    int section;
    int note;
    bool on;
    float velocity;
};

class RecordingSink final : public NoteSink
{
public:
    std::int64_t now = 0;
    std::vector<Rec> notes;
    std::vector<std::pair<std::int64_t, PerformanceModulation>> mods[kNumSections];
    std::vector<std::pair<std::int64_t, int>> arts[kNumSections];
    std::array<bool, kNumSections> enabled { true, true, true, true };
    // (section, note) -> sounding. A repeated note-on re-bows the same voice
    // and one note-off ends it, as in SectionEngine.
    std::map<std::pair<int, int>, int> sounding;

    bool sectionAccepts (int s, int note, int) const noexcept override
    {
        const auto& d = getSectionDefinition (s);
        return enabled[static_cast<size_t> (s)] && note >= d.lowestNote && note <= d.highestNote;
    }
    void sectionNoteOn (int s, int note, float v, int) noexcept override
    {
        notes.push_back ({ now, s, note, true, v });
        sounding[{ s, note }] = 1;
    }
    void sectionNoteOff (int s, int note, int) noexcept override
    {
        notes.push_back ({ now, s, note, false, 0.0f });
        sounding[{ s, note }] = 0;
    }
    void sectionModulation (int s, const PerformanceModulation& m) noexcept override { mods[s].push_back ({ now, m }); }
    void sectionArticulationOverride (int s, int a) noexcept override { arts[s].push_back ({ now, a }); }

    std::vector<Rec> ons (int section) const
    {
        std::vector<Rec> r;
        for (const auto& n : notes)
            if (n.on && n.section == section)
                r.push_back (n);
        return r;
    }
    /** Nothing left sounding (direct and generated notes). */
    bool balanced() const
    {
        for (const auto& [k, v] : sounding)
            if (v != 0)
                return false;
        return true;
    }
    int soundingCount() const
    {
        int n = 0;
        for (const auto& [k, v] : sounding)
            n += std::max (0, v);
        return n;
    }
};

/** Router + sink + a clock of absolute samples, driven like ResonaEngine. */
struct Rig
{
    RecordingSink sink;
    PerformanceRouter router { sink };
    PerformanceSettings settings;
    TransportInfo transport;
    std::int64_t abs = 0;

    Rig()
    {
        router.prepare (kSr);
        settings.clock = ClockSource::Internal;
        settings.internalTempo = 120.0; // a 1/16 step is 6000 samples
    }

    void run (double seconds, bool advanceHost = true)
    {
        const auto blocks = static_cast<int> (seconds * kSr / kBlock);
        for (int b = 0; b < blocks; ++b)
        {
            router.setSettings (settings);
            router.beginBlock (transport, abs, kBlock);
            const std::int64_t end = abs + kBlock;
            router.scheduleSteps (abs, end);
            for (;;)
            {
                const auto t = router.nextEventTime();
                if (t >= end)
                    break;
                sink.now = std::max (t, abs);
                router.dispatchUntil (t);
            }
            abs = end;
            if (advanceHost && transport.playing)
                transport.ppq += kBlock * transport.bpm / (60.0 * kSr);
        }
        sink.now = abs;
    }
    /** Settings take effect at a block start, as in the plugin. */
    void apply()
    {
        router.setSettings (settings);
        router.beginBlock (transport, abs, 0);
    }
    void noteOn (int note, float v = 0.8f, int ch = 1) { apply(); sink.now = abs; router.inputNoteOn (note, v, ch, abs); }
    void noteOff (int note, int ch = 1) { sink.now = abs; router.inputNoteOff (note, ch); }
};

std::vector<int> sequence (Arpeggiator& arp, const ArpSettings& s, int steps)
{
    ArpCustomPattern custom;
    custom.setDefault();
    dsp::Random rng (7);
    std::vector<int> out;
    for (int i = 0; i < steps; ++i)
    {
        Arpeggiator::StepNote n[32];
        const int c = arp.nextStep (s, custom, false, rng, n, 32);
        out.push_back (c > 0 ? n[0].note : -1);
    }
    return out;
}

std::vector<int> arpOf (ArpMode mode, std::initializer_list<int> keys, int steps, int octaves = 1,
                        ArpDirection dir = ArpDirection::Forward, int patternLength = 16)
{
    ArpSettings s;
    s.mode = mode;
    s.octaves = octaves;
    s.direction = dir;
    s.patternLength = patternLength;
    Arpeggiator arp;
    for (int k : keys)
        arp.keyDown (k, 0.8f, 1, s);
    return sequence (arp, s, steps);
}

bool same (const std::vector<int>& a, std::initializer_list<int> b) { return a == std::vector<int> (b); }
}

// --- Arpeggiator note order -------------------------------------------------------

TEST ("Arp modes: Up, Down, Up/Down, Down/Up, octaves, direction, pattern length")
{
    CHECK (same (arpOf (ArpMode::Up, { 64, 60, 67 }, 6), { 60, 64, 67, 60, 64, 67 }));
    CHECK (same (arpOf (ArpMode::Down, { 64, 60, 67 }, 4), { 67, 64, 60, 67 }));
    CHECK (same (arpOf (ArpMode::UpDown, { 64, 60, 67 }, 6), { 60, 64, 67, 64, 60, 64 }));
    CHECK (same (arpOf (ArpMode::DownUp, { 64, 60, 67 }, 6), { 67, 64, 60, 64, 67, 64 }));
    CHECK (same (arpOf (ArpMode::Up, { 60, 64, 67 }, 7, 2), { 60, 64, 67, 72, 76, 79, 60 }));
    CHECK (same (arpOf (ArpMode::Up, { 60, 64, 67 }, 4, 1, ArpDirection::Reverse), { 67, 64, 60, 67 }));
    CHECK (same (arpOf (ArpMode::Up, { 60, 64, 67 }, 6, 1, ArpDirection::Forward, 2), { 60, 64, 60, 64, 60, 64 }));
}

TEST ("Arp modes: Order Played, As Played (with repeats), Chord, Custom")
{
    CHECK (same (arpOf (ArpMode::OrderPlayed, { 67, 60, 64 }, 4), { 67, 60, 64, 67 }));
    CHECK (same (arpOf (ArpMode::AsPlayed, { 64, 60, 64 }, 4), { 64, 60, 64, 64 }));

    ArpSettings s;
    s.mode = ArpMode::Chord;
    s.octaves = 2;
    Arpeggiator arp;
    for (int k : { 60, 64, 67 })
        arp.keyDown (k, 0.8f, 1, s);
    ArpCustomPattern custom;
    custom.setDefault();
    dsp::Random rng (1);
    Arpeggiator::StepNote n[32];
    CHECK (arp.nextStep (s, custom, false, rng, n, 32) == 3);
    CHECK (n[0].note == 60 && n[2].note == 67);
    CHECK (arp.nextStep (s, custom, false, rng, n, 32) == 3);
    CHECK (n[0].note == 72); // second step: next octave

    // Custom default: degrees 1-2-3-4 of a three-note chord: the 4th wraps up an octave.
    CHECK (same (arpOf (ArpMode::Custom, { 60, 64, 67 }, 5), { 60, 64, 67, 72, 60 }));
}

TEST ("Arp Random: only held notes, never the same note twice in a row, all notes used")
{
    const auto seq = arpOf (ArpMode::Random, { 60, 64, 67, 71 }, 400);
    std::map<int, int> counts;
    bool repeat = false;
    for (size_t i = 0; i < seq.size(); ++i)
    {
        ++counts[seq[i]];
        repeat = repeat || (i > 0 && seq[i] == seq[i - 1]);
    }
    CHECK (counts.size() == 4);
    CHECK (! repeat);
    for (const auto& [note, c] : counts)
        CHECK (c > 60);
}

TEST ("Arp Latch and Hold; probability 0 rests")
{
    ArpSettings s;
    s.latch = true;
    Arpeggiator arp;
    arp.keyDown (60, 0.8f, 1, s);
    arp.keyDown (64, 0.8f, 1, s);
    arp.keyUp (60, 1, s);
    arp.keyUp (64, 1, s);
    CHECK (arp.getNumActive() == 2);  // latched
    arp.keyDown (67, 0.8f, 1, s);     // new chord replaces it
    CHECK (arp.getNumActive() == 1);
    s.latch = false;
    arp.updateLatchHold (s);          // 67 still down
    CHECK (arp.getNumActive() == 1);
    arp.keyUp (67, 1, s);
    CHECK (arp.getNumActive() == 0);

    ArpSettings h;
    h.hold = true;
    Arpeggiator held;
    held.keyDown (60, 0.8f, 1, h);
    held.keyUp (60, 1, h);
    held.keyDown (64, 0.8f, 1, h);    // hold adds instead of replacing
    CHECK (held.getNumActive() == 2);
    h.hold = false;
    held.updateLatchHold (h);         // only 64 is still down
    CHECK (held.getNumActive() == 1);

    ArpSettings p;
    p.probability = 0.0f;
    Arpeggiator arpP;
    arpP.keyDown (60, 0.8f, 1, p);
    const auto seq = sequence (arpP, p, 16);
    CHECK (std::count (seq.begin(), seq.end(), -1) == 16);
}

// --- Timing ---------------------------------------------------------------------

TEST ("Arp timing: internal tempo, 1/16 steps exactly 6000 samples apart, first step with the note, gate")
{
    Rig r;
    r.settings.arpGlobal.enabled = true;
    r.settings.arpGlobal.gate = 0.5f;
    r.sink.enabled = { false, false, true, false };
    r.run (0.0213);                          // start mid-block
    const auto start = r.abs;
    r.noteOn (48);
    r.noteOn (52);
    r.run (1.0);
    const auto ons = r.sink.ons (kCellos);
    CHECK (ons.size() >= 7);
    bool spaced = true;
    for (size_t i = 0; i < ons.size(); ++i)
        spaced = spaced && ons[i].time == start + static_cast<std::int64_t> (i) * 6000;
    CHECK (spaced);
    // Gate 50 %: each note-off 3000 samples after its note-on.
    for (const auto& n : r.sink.notes)
        if (! n.on && n.section == kCellos)
        {
            CHECK (n.time == ons.front().time + 3000);
            break;
        }
    CHECK (ons[0].note == 48 && ons[1].note == 52);
}

TEST ("Arp timing: host sync locks steps to the host grid; triplets and swing")
{
    {
        Rig r;
        r.settings.clock = ClockSource::Host;
        r.settings.arpGlobal.enabled = true;
        r.transport = { true, true, 120.0, 0.1 }; // playing at beat 0.1
        r.sink.enabled = { false, false, true, false };
        r.noteOn (48);
        r.run (0.5);
        const auto ons = r.sink.ons (kCellos);
        CHECK (! ons.empty());
        // First step at beat 0.25: 0.15 beat = 3600 samples after the start.
        CHECK (ons.size() > 1 && ons[0].time == 3600 && ons[1].time == 9600);
    }
    {
        Rig r;
        r.settings.arpGlobal.enabled = true;
        r.settings.arpGlobal.division = Division::EighthTriplet; // 8000 samples
        r.sink.enabled = { false, false, true, false };
        r.noteOn (48);
        r.run (0.5);
        const auto ons = r.sink.ons (kCellos);
        CHECK (ons.size() >= 3 && ons[1].time - ons[0].time == 8000 && ons[2].time - ons[1].time == 8000);
    }
    {
        Rig r;
        r.settings.arpGlobal.enabled = true;
        r.settings.arpGlobal.swing = 0.5f;  // off-beats a quarter step late
        r.sink.enabled = { false, false, true, false };
        r.noteOn (48);
        r.run (0.5);
        const auto ons = r.sink.ons (kCellos);
        CHECK (ons.size() >= 3 && ons[1].time - ons[0].time == 7500 && ons[2].time - ons[0].time == 12000);
    }
}

TEST ("Arp note-off behaviour: releasing the keys stops it and every note ends")
{
    Rig r;
    r.settings.arpGlobal.enabled = true;
    r.settings.arpGlobal.noteLength = 3; // overlapping notes
    r.noteOn (60);
    r.noteOn (64);
    r.run (1.0);
    const auto released = r.abs;
    r.noteOff (60);
    r.noteOff (64);
    r.run (1.0);
    bool noLateOns = true;
    for (const auto& n : r.sink.notes)
        noLateOns = noLateOns && ! (n.on && n.time > released);
    CHECK (noLateOns);
    CHECK (r.sink.balanced());
    CHECK (r.router.getPendingEvents() == 0);
}

TEST ("Arp mode changes while notes are held never leave hanging notes")
{
    Rig r;
    r.settings.arpGlobal.enabled = true;
    r.noteOn (60);
    r.noteOn (67);
    r.run (0.4);
    r.settings.arpGlobal.enabled = false;     // arp off: held keys continue as sustained notes
    r.run (0.3);
    CHECK (r.sink.soundingCount() > 0);       // violins + violas + cellos sustain the held keys
    r.settings.arpGlobal.enabled = true;      // and back on
    r.settings.arpRouting = ArpRouting::Independent;
    r.settings.arpSection[kViolins].enabled = true;
    r.run (0.3);
    r.settings.arpGlobal.mode = ArpMode::Random;
    r.run (0.3);
    r.noteOff (60);
    r.noteOff (67);
    r.run (1.0);
    CHECK (r.sink.balanced());
    CHECK (r.sink.soundingCount() == 0);
}

TEST ("Transport stop, loop jump and All Notes Off release everything; latch stops with the transport")
{
    Rig r;
    r.settings.clock = ClockSource::Host;
    r.settings.arpGlobal.enabled = true;
    r.settings.arpGlobal.latch = true;
    r.settings.arpGlobal.noteLength = 4;
    r.transport = { true, true, 120.0, 0.0 };
    r.noteOn (60);
    r.noteOn (64);
    r.noteOff (60);
    r.noteOff (64);
    r.run (1.0);
    CHECK (r.sink.soundingCount() > 0);           // latched and playing

    // Loop: the host jumps back to beat 0. No burst of notes, no hanging notes.
    const auto before = r.sink.ons (kViolins).size();
    r.transport.ppq = 0.0;
    r.run (0.25);
    const auto after = r.sink.ons (kViolins).size();
    CHECK (after - before <= 3);

    // Stop: generated notes end at once; the latched chord is dropped.
    r.transport.playing = false;
    r.run (0.01);
    CHECK (r.sink.soundingCount() == 0);
    r.run (1.0);
    CHECK (r.sink.soundingCount() == 0);
    CHECK (r.sink.balanced());

    // All Notes Off in the middle of a pattern.
    r.transport.playing = true;
    r.settings.arpGlobal.latch = false;
    r.noteOn (62);
    r.run (0.3);
    r.router.allNotesOff();
    CHECK (r.sink.soundingCount() == 0);
    r.run (0.5);
    CHECK (r.sink.balanced());
    CHECK (r.router.getPendingEvents() == 0);
}

TEST ("Arp routing: Selective, Independent (own rate and mode per section) and Global")
{
    {
        // Selective: violins arpeggiate, cellos hold the chord.
        Rig r;
        r.settings.arpGlobal.enabled = true;
        r.settings.arpRouting = ArpRouting::Selective;
        r.settings.arpSection[kViolins].enabled = true;
        r.noteOn (60);
        r.noteOn (64);
        r.run (1.0);
        CHECK (r.sink.ons (kViolins).size() >= 7);
        CHECK (r.sink.ons (kCellos).size() == 2); // sustained, once each
    }
    {
        // Independent: violins Up 1/16, cellos Down 1/8.
        Rig r;
        r.settings.arpGlobal.enabled = true;
        r.settings.arpRouting = ArpRouting::Independent;
        auto& v = r.settings.arpSection[kViolins];
        v.enabled = true;
        v.mode = ArpMode::Up;
        v.division = Division::Sixteenth;
        auto& c = r.settings.arpSection[kCellos];
        c.enabled = true;
        c.mode = ArpMode::Down;
        c.division = Division::Eighth;
        r.noteOn (60);
        r.noteOn (64);
        r.run (0.99);
        const auto vo = r.sink.ons (kViolins), co = r.sink.ons (kCellos);
        CHECK (vo.size() == 8);
        CHECK (co.size() == 4);
        CHECK (vo.size() >= 2 && vo[0].note == 60 && vo[1].note == 64);
        CHECK (co.size() >= 2 && co[0].note == 64 && co[1].note == 60);
        CHECK (r.sink.ons (kViolas).size() == 2); // violas not arpeggiated: sustained chord
    }
    {
        // Global: one arpeggio, each section plays the notes in its range.
        Rig r;
        r.settings.arpGlobal.enabled = true;
        r.noteOn (40); // basses / cellos only
        r.noteOn (72); // violins / violas / cellos
        r.run (1.0);
        for (const auto& n : r.sink.ons (kBasses))
            CHECK (n.note == 40);
        for (const auto& n : r.sink.ons (kViolins))
            CHECK (n.note == 72);
        CHECK (r.sink.ons (kCellos).size() >= 7);
    }
}

// --- Performance sequencer -------------------------------------------------------

TEST ("Sequencer Trigger: rhythmic re-bowing of the held chord, accents, ratchet")
{
    Rig r;
    r.settings.seq.enabled = true;            // slot A = factory "Rhythmic Bow"
    r.sink.enabled = { false, false, true, false };
    r.noteOn (48, 0.8f);
    r.noteOn (55, 0.8f);
    r.run (2.0 - 0.001);                      // one 16-step bar at 120 BPM
    const auto ons = r.sink.ons (kCellos);
    // Rhythm 1011 1011 1011 1010 = 11 steps, step 14 ratchets twice: 12 strokes x 2 notes.
    CHECK (ons.size() == 24);
    CHECK (ons.size() >= 2 && ons[0].time == 0 && ons[1].time == 0);
    CHECK (ons.size() >= 3 && ons[2].time == 12000); // step 1 is silent, step 2 plays
    float beat = 0.0f, off = 0.0f;
    for (const auto& n : ons)
    {
        if (n.time == 0) beat = n.velocity;
        if (n.time == 12000) off = n.velocity;
    }
    CHECK (beat > off);
    CHECK (r.sink.arts[kCellos].size() >= 12);
    r.noteOff (48);
    r.noteOff (55);
    r.run (0.5);
    CHECK (r.sink.balanced());
}

TEST ("Sequencer Modulation: the note sustains while articulation and expression change per step")
{
    Rig r;
    r.settings.seq.enabled = true;
    r.settings.seq.activeSlot = 1;            // B: Articulation Sequence
    r.sink.enabled = { false, false, true, false };
    r.noteOn (48);
    r.run (2.0 - 0.001);
    CHECK (r.sink.ons (kCellos).size() == 1); // held, not re-bowed
    std::vector<int> artsAtBeats;
    for (const auto& [t, a] : r.sink.arts[kCellos])
        if (t % 24000 == 0)
            artsAtBeats.push_back (a);
    CHECK (artsAtBeats == std::vector<int> ({ static_cast<int> (Articulation::Sustain), static_cast<int> (Articulation::SulTasto),
                                              static_cast<int> (Articulation::SulPonticello), static_cast<int> (Articulation::Tremolo) }));
    r.noteOff (48);
    r.run (0.3);
    // After release: modulation back to neutral, own articulation restored.
    CHECK (! r.sink.arts[kCellos].empty() && r.sink.arts[kCellos].back().second == -1);
    CHECK (! r.sink.mods[kCellos].empty() && r.sink.mods[kCellos].back().second.expression == 0.0f);
    CHECK (r.sink.balanced());
}

TEST ("Sequencer Hybrid: strokes plus modulation; with the arpeggiator the sequencer only modulates")
{
    {
        Rig r;
        r.settings.seq.enabled = true;
        r.settings.seq.activeSlot = 3;        // D: Hybrid Performance
        r.sink.enabled = { false, false, true, false };
        r.noteOn (48);
        r.run (2.0 - 0.001);
        CHECK (r.sink.ons (kCellos).size() == 9); // 6 strokes + a triple ratchet on step 15
        CHECK (r.sink.mods[kCellos].size() >= 16);
    }
    {
        Rig r;
        r.settings.seq.enabled = true;        // slot A is a Trigger pattern...
        r.settings.arpGlobal.enabled = true;  // ...but the arpeggiator owns the notes
        r.settings.arpGlobal.division = Division::Eighth;
        r.sink.enabled = { false, false, true, false };
        r.noteOn (48);
        r.run (2.0 - 0.001);
        CHECK (r.sink.ons (kCellos).size() == 8);  // exactly the arp's 8 eighths, no extra strokes
        CHECK (r.sink.mods[kCellos].size() >= 16); // the pattern's pressure accents still apply
    }
}

TEST ("Sequencer: skip, reverse, ping-pong, rotation, depth, own pattern, morph, probability")
{
    auto pressures = [] (auto configure)
    {
        Rig r;
        r.settings.seq.enabled = true;
        r.settings.seq.slotPattern[0] = 10;
        auto& p = r.router.getPatternBank()[10];
        p.setInit();
        p.mode = static_cast<int> (SeqMode::Modulation);
        p.length = 4;
        for (int i = 0; i < 4; ++i)
            p.steps[static_cast<size_t> (i)].pressure = 0.1f * static_cast<float> (i + 1);
        r.sink.enabled = { false, false, true, false };
        configure (r);
        r.noteOn (48);
        r.run (8 * 0.125 - 0.001);
        std::vector<int> v;
        for (const auto& [t, m] : r.sink.mods[kCellos])
            v.push_back (static_cast<int> (std::lround (m.pressure * 10.0f)));
        return v;
    };
    CHECK (pressures ([] (Rig&) {}) == std::vector<int> ({ 1, 2, 3, 4, 1, 2, 3, 4 }));
    CHECK (pressures ([] (Rig& r) { r.settings.seq.direction = SeqDirection::Reverse; }) == std::vector<int> ({ 4, 3, 2, 1, 4, 3, 2, 1 }));
    CHECK (pressures ([] (Rig& r) { r.settings.seq.direction = SeqDirection::PingPong; }) == std::vector<int> ({ 1, 2, 3, 4, 3, 2, 1, 2 }));
    CHECK (pressures ([] (Rig& r) { r.router.getPatternBank()[10].steps[1].skip = true; }) == std::vector<int> ({ 1, 3, 4, 1, 3, 4, 1, 3 }));
    CHECK (pressures ([] (Rig& r) { r.settings.seqSection[kCellos].rotate = 1; }) == std::vector<int> ({ 2, 3, 4, 1, 2, 3, 4, 1 }));
    CHECK (pressures ([] (Rig& r) { r.settings.seqSection[kCellos].depth = 2.0f; }) == std::vector<int> ({ 2, 4, 6, 8, 2, 4, 6, 8 }));
    CHECK (pressures ([] (Rig& r) { r.settings.seqSection[kCellos].depth = 0.0f; }) == std::vector<int> ({ 0, 0, 0, 0, 0, 0, 0, 0 }));
    // Own pattern: the cellos ignore the shared slot.
    CHECK (pressures ([] (Rig& r)
    {
        r.settings.seqSection[kCellos].routing = SeqSectionRouting::Own;
        r.settings.seqSection[kCellos].pattern = 11;
        auto& own = r.router.getPatternBank()[11];
        own.setInit();
        own.mode = static_cast<int> (SeqMode::Modulation);
        own.length = 2;
        own.steps[0].pressure = 0.5f;
        own.steps[1].pressure = 0.7f;
    }) == std::vector<int> ({ 5, 7, 5, 7, 5, 7, 5, 7 }));
    // Morph fully to slot B (pattern 12): continuous values follow it.
    CHECK (pressures ([] (Rig& r)
    {
        r.settings.seq.slotPattern[1] = 12;
        auto& b = r.router.getPatternBank()[12];
        b.setInit();
        b.mode = static_cast<int> (SeqMode::Modulation);
        b.length = 4;
        for (int i = 0; i < 4; ++i)
            b.steps[static_cast<size_t> (i)].pressure = -0.1f * static_cast<float> (i + 1);
        r.settings.seq.morphSlot = 1;
        r.settings.seq.morph = 1.0f;
    }) == std::vector<int> ({ -1, -2, -3, -4, -1, -2, -3, -4 }));
    // Probability 0: no step happens.
    CHECK (pressures ([] (Rig& r) { r.settings.seq.probability = 0.0f; }).empty());
}

TEST ("MIDI clock: steps follow the clock ticks; Stop releases everything")
{
    Rig r;
    r.settings.clock = ClockSource::MidiClock;
    r.settings.arpGlobal.enabled = true;
    r.sink.enabled = { false, false, true, false };
    r.run (0.01);
    r.noteOn (48);
    // 100 BPM clock: one tick every 1200 samples. Start, then ticks.
    r.router.getClock().midiStart (r.abs);
    const auto start = r.abs;
    std::int64_t nextTick = start;
    for (int b = 0; b < 400; ++b)
    {
        const std::int64_t end = r.abs + kBlock;
        // Deliver the ticks inside this block at their sample positions.
        r.router.setSettings (r.settings);
        r.router.beginBlock (r.transport, r.abs, kBlock);
        std::int64_t pos = r.abs;
        while (pos < end)
        {
            const std::int64_t segEnd = std::min (end, nextTick >= pos ? nextTick : end);
            if (segEnd > pos)
            {
                r.router.scheduleSteps (pos, segEnd);
                for (auto t = r.router.nextEventTime(); t < segEnd; t = r.router.nextEventTime())
                {
                    r.sink.now = std::max (t, pos);
                    r.router.dispatchUntil (t);
                }
                pos = segEnd;
            }
            if (pos == nextTick && pos < end)
            {
                r.router.getClock().midiClockTick (pos);
                nextTick += 1200;
            }
        }
        r.abs = end;
    }
    const auto ons = r.sink.ons (kCellos);
    CHECK (ons.size() >= 10);
    bool onTicks = true;
    for (size_t i = 0; i < ons.size(); ++i)
        onTicks = onTicks && ons[i].time == start + static_cast<std::int64_t> (i) * 6 * 1200; // a 1/16 = 6 ticks
    CHECK (onTicks);
    r.router.getClock().midiStop (r.abs);
    r.run (0.01);
    CHECK (r.sink.soundingCount() <= 1); // only the held key may restart in free time
    r.noteOff (48);
    r.run (0.5);
    CHECK (r.sink.balanced());
}

TEST ("Stress: random notes, mode, routing and transport changes for 60 s leave no hanging notes")
{
    Rig r;
    dsp::Random rng (2024);
    r.settings.clock = ClockSource::Host;
    r.transport = { true, true, 132.0, 0.0 };
    std::vector<int> down;
    for (int step = 0; step < 600; ++step)
    {
        const float x = rng.nextUnipolar();
        if (x < 0.35f)
        {
            const int note = 36 + static_cast<int> (rng.nextUnipolar() * 48.0f);
            if (std::find (down.begin(), down.end(), note) != down.end())
                continue;
            r.noteOn (note, 0.3f + 0.7f * rng.nextUnipolar());
            down.push_back (note);
        }
        else if (x < 0.6f && ! down.empty())
        {
            const auto i = static_cast<size_t> (rng.nextUnipolar() * static_cast<float> (down.size())) % down.size();
            r.noteOff (down[i]);
            down.erase (down.begin() + static_cast<long> (i));
        }
        else if (x < 0.68f) r.settings.arpGlobal.enabled = ! r.settings.arpGlobal.enabled;
        else if (x < 0.72f) r.settings.arpRouting = static_cast<ArpRouting> (static_cast<int> (rng.nextUnipolar() * 3.0f) % 3);
        else if (x < 0.76f) r.settings.arpSection[static_cast<size_t> (step % 4)].enabled = rng.nextUnipolar() < 0.5f;
        else if (x < 0.80f) r.settings.arpGlobal.mode = static_cast<ArpMode> (static_cast<int> (rng.nextUnipolar() * 9.0f) % 9);
        else if (x < 0.84f) r.settings.seq.enabled = ! r.settings.seq.enabled;
        else if (x < 0.87f) r.settings.seq.activeSlot = static_cast<int> (rng.nextUnipolar() * 4.0f) % 4;
        else if (x < 0.89f) r.transport.playing = ! r.transport.playing;
        else if (x < 0.91f) r.transport.ppq = rng.nextUnipolar() * 16.0;
        else if (x < 0.93f) r.settings.arpGlobal.latch = ! r.settings.arpGlobal.latch;
        else if (x < 0.95f) r.settings.arpGlobal.noteLength = 1 + static_cast<int> (rng.nextUnipolar() * 4.0f) % 4;
        else if (x < 0.97f) r.settings.seqSection[static_cast<size_t> (step % 4)].routing = static_cast<SeqSectionRouting> (step % 3);
        else r.settings.arpGlobal.division = static_cast<Division> (static_cast<int> (rng.nextUnipolar() * 12.0f) % 12);
        r.run (0.1);
    }
    for (int n : down)
        r.noteOff (n);
    r.settings.arpGlobal.latch = false;
    r.settings.arpGlobal.hold = false;
    r.run (2.0);
    std::printf ("    %zu note events; still sounding %d, pending %d\n", r.sink.notes.size(), r.sink.soundingCount(),
                 r.router.getPendingEvents());
    CHECK (r.sink.notes.size() > 1000);
    CHECK (r.sink.soundingCount() == 0);
    CHECK (r.sink.balanced());
}

// --- Through the real engine --------------------------------------------------------

namespace
{
std::vector<float> renderEngine (ResonaEngine& e, double seconds, const TransportInfo& t = {})
{
    std::vector<float> out;
    std::vector<float> l (kBlock), rr (kBlock);
    const auto blocks = static_cast<int> (seconds * kSr / kBlock);
    for (int b = 0; b < blocks; ++b)
    {
        std::fill (l.begin(), l.end(), 0.0f);
        std::fill (rr.begin(), rr.end(), 0.0f);
        e.beginBlock (t, kBlock);
        e.render (l.data(), rr.data(), 0, kBlock);
        for (int i = 0; i < kBlock; ++i)
            out.push_back (l[static_cast<size_t> (i)] + rr[static_cast<size_t> (i)]);
    }
    return out;
}

void setupCellos (ResonaEngine& e)
{
    GlobalParameters g;
    g.quality = Quality::High;
    e.setGlobalParameters (g);
    e.prepare (kSr, kBlock);
    for (int i = 0; i < kNumSections; ++i)
    {
        const auto& def = getSectionDefinition (i);
        SectionParameters p;
        p.stiffness = def.defaultStiffness;
        p.bowPosition = def.defaultBowPosition;
        p.players = 1;
        p.soundMode = SoundMode::Physical;
        p.vibrato.depthCents = 0.0f;
        p.enabled = i == kCellos;
        e.setSectionParameters (i, p);
    }
}

double rmsOf (const std::vector<float>& x, double a, double b)
{
    double s = 0.0;
    const auto i0 = static_cast<size_t> (a * kSr), i1 = std::min (x.size(), static_cast<size_t> (b * kSr));
    for (auto i = i0; i < i1; ++i)
        s += x[i] * x[i];
    return std::sqrt (s / static_cast<double> (std::max<size_t> (1, i1 - i0)));
}
}

TEST ("Engine: the arpeggiator plays strokes in time and ends silent after the keys are released")
{
    ResonaEngine e;
    setupCellos (e);
    PerformanceSettings ps;
    ps.clock = ClockSource::Internal;
    ps.internalTempo = 120.0;
    ps.arpGlobal.enabled = true;
    ps.arpGlobal.division = Division::Eighth; // 0.25 s
    ps.arpGlobal.gate = 0.5f;
    e.setPerformanceSettings (ps);
    e.beginBlock ({}, 0);
    e.noteOn (1, 48, 0.8f);
    const auto x = renderEngine (e, 2.0);
    // Within each eighth the stroke sounds in the first half and decays in the second.
    double first = 0.0, second = 0.0;
    for (int k = 2; k < 7; ++k)
    {
        first += rmsOf (x, k * 0.25 + 0.05, k * 0.25 + 0.12);
        second += rmsOf (x, k * 0.25 + 0.20, k * 0.25 + 0.245);
    }
    std::printf ("    arp strokes: sounding half %.4f, gap %.4f\n", first / 5, second / 5);
    CHECK (first > 1.5 * second);
    e.noteOff (1, 48);
    renderEngine (e, 4.0);
    CHECK (e.getTotalActiveVoices() == 0);
}

TEST ("Engine: Expression Modulation pattern swells the held note's level")
{
    ResonaEngine e;
    setupCellos (e);
    PerformanceSettings ps;
    ps.clock = ClockSource::Internal;
    ps.seq.enabled = true;
    ps.seq.activeSlot = 2; // C: Expression Modulation, one swell per bar (2 s)
    e.setPerformanceSettings (ps);
    e.beginBlock ({}, 0);
    e.noteOn (1, 48, 0.8f);
    const auto x = renderEngine (e, 4.0);
    // Bar 2: step 8 (peak of the swell, 3.0 s) vs step 0 (trough, 2.0 s).
    const double peak = rmsOf (x, 3.02, 3.12), trough = rmsOf (x, 2.02, 2.12);
    std::printf ("    swell: peak %.4f, trough %.4f (%.1f dB)\n", peak, trough, 20.0 * std::log10 (peak / trough));
    CHECK (peak > trough * 1.3);
    e.noteOff (1, 48);
    renderEngine (e, 4.0);
    CHECK (e.getTotalActiveVoices() == 0);
}
