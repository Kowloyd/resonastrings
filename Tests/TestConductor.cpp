// Phase 8: conductor engine and divisi.

#include "TestHarness.h"
#include "engine/ResonaEngine.h"
#include "engine/SectionDefinitions.h"
#include "perf/PerformanceRouter.h"

#include <algorithm>
#include <set>
#include <tuple>
#include <vector>

using namespace resona;
using namespace resona::test;

namespace
{
constexpr double kSr = 48000.0;
constexpr int kBlock = 128;

std::vector<float> render (ResonaEngine& e, double seconds)
{
    std::vector<float> out, l (kBlock), r (kBlock);
    const auto blocks = static_cast<int> (seconds * kSr / kBlock);
    for (int b = 0; b < blocks; ++b)
    {
        std::fill (l.begin(), l.end(), 0.0f);
        std::fill (r.begin(), r.end(), 0.0f);
        e.beginBlock ({}, kBlock);
        e.render (l.data(), r.data(), 0, kBlock);
        for (int i = 0; i < kBlock; ++i)
            out.push_back (l[static_cast<size_t> (i)] + r[static_cast<size_t> (i)]);
    }
    return out;
}

double rms (const std::vector<float>& x, double a, double b)
{
    double s = 0.0;
    const auto i0 = static_cast<size_t> (a * kSr), i1 = std::min (x.size(), static_cast<size_t> (b * kSr));
    for (auto i = i0; i < i1; ++i)
        s += x[i] * x[i];
    return std::sqrt (s / static_cast<double> (std::max<size_t> (1, i1 - i0)));
}

double db (double a, double b) { return 20.0 * std::log10 ((a + 1e-12) / (b + 1e-12)); }

size_t onset (const std::vector<float>& x, float threshold)
{
    for (size_t i = 0; i < x.size(); ++i)
        if (std::abs (x[i]) > threshold)
            return i;
    return x.size();
}

/** One section on (Physical, one player unless `players`), conductor settings applied. */
void setup (ResonaEngine& e, int solo, const ConductorSettings& c = {}, int players = 1, int channel = 0)
{
    GlobalParameters g;
    g.quality = Quality::High;
    e.setGlobalParameters (g);
    e.prepare (kSr, kBlock);
    for (int i = 0; i < kNumSections; ++i)
    {
        const auto& d = getSectionDefinition (i);
        SectionParameters p;
        p.stiffness = d.defaultStiffness;
        p.bowPosition = d.defaultBowPosition;
        p.players = players;
        p.soundMode = SoundMode::Physical;
        p.vibrato.depthCents = 0.0f;
        p.enabled = i == solo;
        p.midiChannel = channel;
        e.setSectionParameters (i, p);
    }
    e.setConductorSettings (c);
}
}

TEST ("Conductor: shared dynamics make a section follow the master dynamics")
{
    auto level = [] (float shared)
    {
        ResonaEngine e;
        ConductorSettings c;
        c.sharedDynamics = shared;
        setup (e, 2, c, 1, 4);           // cellos listen to channel 4
        e.controller (4, 1, 15);          // their own mod wheel: soft
        e.controller (1, 1, 120);         // the master (latest from any channel): loud
        e.noteOn (4, 48, 0.8f);
        const auto x = render (e, 1.5);
        return rms (x, 0.8, 1.5);
    };
    const double own = level (0.0f), shared = level (1.0f);
    std::printf ("    shared dynamics: %+.1f dB\n", db (shared, own));
    CHECK (db (shared, own) > 4.0);
}

TEST ("Conductor: swell, crescendo gesture and section balance")
{
    auto play = [] (ConductorSettings c, int hairpin, double seconds)
    {
        ResonaEngine e;
        setup (e, 2, c);
        e.controller (1, 1, 50);
        if (hairpin != 0)
            e.startHairpin (hairpin);
        e.noteOn (1, 48, 0.8f);
        return render (e, seconds);
    };
    ConductorSettings neutral, up, down, quiet;
    up.swell = 1.0f;
    down.swell = -1.0f;
    quiet.balanceDb[2] = -12.0f;
    const auto n = play (neutral, 0, 1.5), u = play (up, 0, 1.5), d = play (down, 0, 1.5), q = play (quiet, 0, 1.5);
    const double ref = rms (n, 0.8, 1.5);
    std::printf ("    swell +1 %+.1f dB, -1 %+.1f dB, balance -12 dB -> %+.1f dB\n", db (rms (u, 0.8, 1.5), ref),
                 db (rms (d, 0.8, 1.5), ref), db (rms (q, 0.8, 1.5), ref));
    CHECK (db (rms (u, 0.8, 1.5), ref) > 2.0);
    CHECK (db (rms (d, 0.8, 1.5), ref) < -2.0);
    CHECK (db (rms (q, 0.8, 1.5), ref) < -6.0);

    ConductorSettings cresc;
    cresc.hairpinBeats = 4.0f;            // 2 s at 120 BPM
    const auto c = play (cresc, +1, 3.0);
    const double early = rms (c, 0.4, 0.6), late = rms (c, 2.4, 2.9);
    std::printf ("    crescendo over 4 beats: %+.1f dB\n", db (late, early));
    CHECK (db (late, early) > 3.0);
}

TEST ("Conductor: inter-section timing delays a section's entry; Common Attack tightens entries")
{
    auto entry = [] (float offsetMs)
    {
        ResonaEngine e;
        ConductorSettings c;
        c.timingOffsetMs[3] = offsetMs;
        setup (e, 3, c);
        e.noteOn (1, 40, 0.9f);
        return onset (render (e, 0.3), 1.0e-4f);
    };
    const auto a = entry (0.0f), b = entry (30.0f);
    std::printf ("    basses entry: %zu vs %zu samples (+%.1f ms)\n", a, b, (static_cast<double> (b) - static_cast<double> (a)) / 48.0);
    CHECK (b > a);
    CHECK (std::abs ((static_cast<double> (b) - static_cast<double> (a)) / 48.0 - 30.0) < 5.0); // entry measured at a level threshold

    auto waiting = [] (float common)
    {
        ResonaEngine e;
        ConductorSettings c;
        c.commonAttack = common;
        setup (e, 0, c, 14);
        SectionParameters p = e.getSection (0).getParameters();
        p.ensembleMode = EnsembleMode::Loose;
        e.setSectionParameters (0, p);
        e.noteOn (1, 67, 0.8f);
        render (e, 0.012);
        return e.getSection (0).getNumWaitingVoices();
    };
    const int loose = waiting (0.0f), tight = waiting (1.0f);
    std::printf ("    performers still waiting 12 ms after the note: %d (free) vs %d (common attack)\n", loose, tight);
    CHECK (tight < loose);
}

TEST ("Conductor: phrase endings taper and lengthen the release; the phrase arc dips then swells")
{
    auto tail = [] (float ending)
    {
        ResonaEngine e;
        ConductorSettings c;
        c.phraseEnding = ending;
        setup (e, 2, c);
        e.noteOn (1, 48, 0.8f);
        render (e, 1.0);
        e.noteOff (1, 48);
        const auto x = render (e, 1.5);
        return rms (x, 0.5, 0.9);
    };
    const double plain = tail (0.0f), shaped = tail (1.0f);
    std::printf ("    0.5-0.9 s after the last note-off: %+.1f dB with phrase ending\n", db (shaped, plain));
    CHECK (shaped > plain * 1.3);

    Conductor c;
    c.prepare (kSr);
    ConductorSettings s;
    s.phrasing = 1.0f;
    c.setSettings (s);
    c.phraseStart();
    const float start = c.getEnsembleOffset();
    c.advance (static_cast<int> (0.6 * kSr), 120.0);
    const float middle = c.getEnsembleOffset();
    c.advance (static_cast<int> (1.5 * kSr), 120.0);
    CHECK (start < -0.03f);
    CHECK (middle > 0.04f);
    CHECK (std::abs (c.getEnsembleOffset()) < 1.0e-6f);
}

TEST ("Conductor: articulation link applies one change to every section")
{
    ResonaEngine e;
    ConductorSettings c;
    c.articulationLink = true;
    setup (e, -1, c);
    e.setSectionArticulation (0, Articulation::Pizzicato);
    bool all = true;
    for (int s = 0; s < kNumSections; ++s)
        all = all && e.getSectionArticulation (s) == Articulation::Pizzicato;
    CHECK (all);
    e.noteOn (1, 9, 0.8f); // keyswitch 9 = Pizzicato is already; use Spiccato (7)
    e.noteOn (1, 7, 0.8f);
    for (int s = 0; s < kNumSections; ++s)
        CHECK (e.getSectionArticulation (s) == Articulation::Spiccato);
}

// --- Divisi ----------------------------------------------------------------------

namespace
{
using namespace resona::perf;

class DivisiSink final : public NoteSink
{
public:
    std::vector<std::tuple<int, int, int>> ons;   // section, note, channel
    std::set<std::tuple<int, int, int>> sounding;
    std::int64_t firstOn = -1, now = 0;
    bool sectionAccepts (int s, int note, int) const noexcept override
    {
        const auto& d = getSectionDefinition (s);
        return note >= d.lowestNote && note <= d.highestNote;
    }
    void sectionNoteOn (int s, int note, float, int ch) noexcept override
    {
        if (firstOn < 0) firstOn = now;
        ons.emplace_back (s, note, ch);
        sounding.insert ({ s, note, ch });
    }
    void sectionNoteOff (int s, int note, int ch) noexcept override { sounding.erase ({ s, note, ch }); }
    void sectionModulation (int, const PerformanceModulation&) noexcept override {}
    void sectionArticulationOverride (int, int) noexcept override {}
    bool has (int s, int note, int ch) const { return std::find (ons.begin(), ons.end(), std::make_tuple (s, note, ch)) != ons.end(); }
};

void drive (PerformanceRouter& r, DivisiSink& sink, std::int64_t& abs, int blocks)
{
    for (int b = 0; b < blocks; ++b)
    {
        r.beginBlock ({}, abs, 256);
        const auto end = abs + 256;
        r.scheduleSteps (abs, end);
        for (auto t = r.nextEventTime(); t < end; t = r.nextEventTime())
        {
            sink.now = std::max (t, abs);
            r.dispatchUntil (t);
        }
        abs = end;
    }
}
}

TEST ("Divisi Auto: a chord is voiced over the sections; Violins II via its channel; bass octave")
{
    DivisiSink sink;
    PerformanceRouter r (sink);
    r.prepare (kSr);
    PerformanceSettings ps;
    ps.clock = ClockSource::Internal;
    ps.divisi = DivisiMode::Auto;
    ps.violinsDivided = true;
    ps.violins2Channel = 2;
    ps.divisiBassOctave = true;
    r.setSettings (ps);
    std::int64_t abs = 0;
    drive (r, sink, abs, 1);
    const auto start = abs;
    for (int n : { 64, 72, 60, 67 }) // arrives in any order
        r.inputNoteOn (n, 0.8f, 1, abs);
    drive (r, sink, abs, 20);
    CHECK (sink.has (0, 72, 1));     // Violins I: top
    CHECK (sink.has (0, 67, 2));     // Violins II: second
    CHECK (sink.has (1, 64, 1));     // Violas: third
    CHECK (sink.has (2, 60, 1));     // Cellos: bass
    CHECK (sink.has (3, 48, 1));     // Basses: bass an octave below
    CHECK (sink.ons.size() == 5);
    const double latencyMs = static_cast<double> (sink.firstOn - start) * 1000.0 / kSr;
    std::printf ("    voiced 4 notes to 5 parts, latency %.1f ms\n", latencyMs);
    CHECK (latencyMs <= 21.0);
    for (int n : { 64, 72, 60, 67 })
        r.inputNoteOff (n, 1);
    drive (r, sink, abs, 2);
    CHECK (sink.sounding.empty());
}

TEST ("Divisi Channels: each part on its own channel; a short note in Auto still sounds")
{
    DivisiSink sink;
    PerformanceRouter r (sink);
    r.prepare (kSr);
    PerformanceSettings ps;
    ps.clock = ClockSource::Internal;
    ps.divisi = DivisiMode::Channels;
    r.setSettings (ps);
    std::int64_t abs = 0;
    drive (r, sink, abs, 1);
    r.inputNoteOn (60, 0.8f, 3, abs);  // channel 3 = violas only
    r.inputNoteOn (43, 0.8f, 5, abs);  // channel 5 = basses only
    drive (r, sink, abs, 2);
    CHECK (sink.ons.size() == 2);
    CHECK (sink.has (1, 60, 3));
    CHECK (sink.has (3, 43, 5));

    ps.divisi = DivisiMode::Auto;
    r.setSettings (ps);
    r.inputNoteOff (60, 3);
    r.inputNoteOff (43, 5);
    drive (r, sink, abs, 1);
    sink.ons.clear();
    r.inputNoteOn (55, 0.8f, 1, abs);
    r.inputNoteOff (55, 1);             // released inside the gathering window
    drive (r, sink, abs, 4);
    CHECK (! sink.ons.empty());
    CHECK (sink.sounding.empty());
}
