// Phase 12: long-run stability with every engine module active.

#include "TestHarness.h"
#include "engine/ResonaEngine.h"
#include "engine/SectionDefinitions.h"

using namespace resona;
using namespace resona::test;

TEST ("Stability: 40 s of random playing with arpeggiator, sequencer, conductor, effects, reverb and GRIT")
{
    constexpr double sr = 48000.0;
    constexpr int block = 192;
    ResonaEngine e;
    GlobalParameters g;
    g.quality = Quality::Eco;
    e.setGlobalParameters (g);
    e.prepare (sr, block);
    dsp::Random rng (77);
    for (int i = 0; i < kNumSections; ++i)
    {
        const auto& d = getSectionDefinition (i);
        SectionParameters p;
        p.stiffness = d.defaultStiffness;
        p.bowPosition = d.defaultBowPosition;
        p.players = std::max (1, d.defaultPlayers / 2);
        e.setSectionParameters (i, p);
    }
    perf::PerformanceSettings ps;
    ps.clock = perf::ClockSource::Host;
    ConductorSettings cs;
    cs.phrasing = 0.5f;
    cs.phraseEnding = 0.5f;
    mix::ReverbSettings rs;
    rs.mix = 0.4f;
    mix::MasterSettings ms;
    ms.delayOn = true;
    ms.compOn = true;
    perf::TransportInfo t { true, true, 128.0, 0.0 };

    std::vector<float> l (block), r (block);
    bool finite = true;
    float peak = 0.0f;
    std::vector<int> down;
    const int blocks = static_cast<int> (40.0 * sr / block);
    for (int b = 0; b < blocks; ++b)
    {
        if (b % 25 == 0)
        {
            const float x = rng.nextUnipolar();
            if (x < 0.4f && down.size() < 10)
            {
                const int n = 30 + static_cast<int> (rng.nextUnipolar() * 70.0f);
                e.noteOn (1 + static_cast<int> (rng.nextUnipolar() * 4.0f), n, 0.3f + 0.7f * rng.nextUnipolar());
                down.push_back (n);
            }
            else if (x < 0.7f && ! down.empty())
            {
                for (int ch = 1; ch <= 4; ++ch)
                    e.noteOff (ch, down.back());
                down.pop_back();
            }
            else if (x < 0.75f) ps.arpGlobal.enabled = ! ps.arpGlobal.enabled;
            else if (x < 0.8f) ps.seq.enabled = ! ps.seq.enabled;
            else if (x < 0.83f) ps.divisi = static_cast<perf::DivisiMode> (static_cast<int> (rng.nextUnipolar() * 3.0f) % 3);
            else if (x < 0.86f) { rs.mode = static_cast<mix::ReverbMode> (static_cast<int> (rng.nextUnipolar() * 3.0f) % 3); rs.grit = rng.nextUnipolar(); }
            else if (x < 0.88f) e.startHairpin (rng.nextUnipolar() < 0.5f ? 1 : -1);
            else if (x < 0.90f) t.playing = ! t.playing;
            else if (x < 0.92f) e.controller (1, 1, static_cast<int> (rng.nextUnipolar() * 127.0f));
            else if (x < 0.94f) e.setSectionArticulation (static_cast<int> (rng.nextUnipolar() * 4.0f) % 4,
                                                          static_cast<Articulation> (static_cast<int> (rng.nextUnipolar() * 19.0f) % 19));
            else if (x < 0.96f)
            {
                mix::StripSettings st;
                st.saturation = rng.nextUnipolar();
                st.ensemble = rng.nextUnipolar();
                st.widener = rng.nextUnipolar();
                st.early = rng.nextUnipolar();
                st.reverbSend = rng.nextUnipolar();
                st.depth = rng.nextUnipolar();
                e.setStripSettings (static_cast<int> (rng.nextUnipolar() * 4.0f) % 4, st);
            }
        }
        e.setPerformanceSettings (ps);
        e.setConductorSettings (cs);
        e.setReverbSettings (rs);
        e.setMasterSettings (ms);
        e.beginBlock (t, block);
        std::fill (l.begin(), l.end(), 0.0f);
        std::fill (r.begin(), r.end(), 0.0f);
        e.render (l.data(), r.data(), 0, block);
        for (int i = 0; i < block; ++i)
        {
            finite = finite && std::isfinite (l[static_cast<size_t> (i)]) && std::isfinite (r[static_cast<size_t> (i)]);
            peak = std::max (peak, std::max (std::abs (l[static_cast<size_t> (i)]), std::abs (r[static_cast<size_t> (i)])));
        }
        if (t.playing)
            t.ppq += block * t.bpm / (60.0 * sr);
    }
    e.allNotesOff();
    for (int b = 0; b < static_cast<int> (12.0 * sr / block); ++b)
    {
        e.beginBlock (t, block);
        std::fill (l.begin(), l.end(), 0.0f);
        std::fill (r.begin(), r.end(), 0.0f);
        e.render (l.data(), r.data(), 0, block);
    }
    std::printf ("    finite %d, peak %.3f, voices after release %d\n", finite, peak, e.getTotalActiveVoices());
    CHECK (finite);
    CHECK (peak <= 1.0f);
    CHECK (e.getTotalActiveVoices() == 0);
}
