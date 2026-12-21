// CPU benchmark of the JUCE-free engine (one core). Built with the tests:
//   cmake --build build-tests --target resona_benchmark && ./build-tests/resona_benchmark
// Scenarios: each quality mode with a 4-note chord in all four sections
// (default section sizes, Hybrid sound), full mixer, stage and reverb.

#include "engine/ResonaEngine.h"
#include "engine/SectionDefinitions.h"

#include <chrono>
#include <cstdio>
#include <vector>
#if defined(__SSE__) || defined(_M_X64)
 #include <xmmintrin.h>
#endif

using namespace resona;

namespace
{
double run (Quality q, SoundMode mode, int reverbMode, bool arp, int& strings)
{
    constexpr double sr = 48000.0;
    constexpr int block = 256;
    ResonaEngine e;
    GlobalParameters g;
    g.quality = q;
    e.setGlobalParameters (g);
    e.prepare (sr, block);
    for (int i = 0; i < kNumSections; ++i)
    {
        const auto& d = getSectionDefinition (i);
        SectionParameters p;
        p.stiffness = d.defaultStiffness;
        p.bowPosition = d.defaultBowPosition;
        p.soundMode = mode;
        e.setSectionParameters (i, p);
        mix::StripSettings st;
        const auto place = mix::stagePlacement (mix::StageLayout::Traditional, i);
        st.pan = place.pan; st.depth = place.depth; st.distance = place.distance;
        st.early = place.early; st.reverbSend = place.reverbSend; st.stageWidth = place.width;
        e.setStripSettings (i, st);
    }
    mix::ReverbSettings rs;
    rs.mode = static_cast<mix::ReverbMode> (reverbMode);
    rs.mix = 0.3f;
    e.setReverbSettings (rs);
    perf::PerformanceSettings ps;
    ps.clock = perf::ClockSource::Internal;
    ps.arpGlobal.enabled = arp;
    e.setPerformanceSettings (ps);
    e.beginBlock ({}, 0);
    for (int n : { 48, 55, 60, 64 })
        e.noteOn (1, n, 0.8f);

    std::vector<float> l (block), r (block);
    const int blocks = static_cast<int> (4.0 * sr / block);
    for (int b = 0; b < 40; ++b) // warm-up
    {
        e.beginBlock ({}, block);
        e.render (l.data(), r.data(), 0, block);
    }
    strings = e.getTotalActiveVoices();
    const auto t0 = std::chrono::steady_clock::now();
    for (int b = 0; b < blocks; ++b)
    {
        std::fill (l.begin(), l.end(), 0.0f);
        std::fill (r.begin(), r.end(), 0.0f);
        e.beginBlock ({}, block);
        e.render (l.data(), r.data(), 0, block);
    }
    const double seconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    return 100.0 * seconds / 4.0;
}
}

int main()
{
#if defined(__SSE__) || defined(_M_X64)
    _MM_SET_FLUSH_ZERO_MODE (_MM_FLUSH_ZERO_ON);
#endif
    const char* names[4] = { "ECO", "NORMAL", "HIGH", "ULTRA" };
    std::printf ("%-8s %-9s %-10s %7s %9s\n", "Quality", "Sound", "Reverb", "Strings", "Core load");
    for (int q = 0; q < 4; ++q)
    {
        int strings = 0;
        const double load = run (static_cast<Quality> (q), SoundMode::Hybrid, 2, false, strings);
        std::printf ("%-8s %-9s %-10s %7d %8.1f%%\n", names[q], "Hybrid", "Lush Hall", strings, load);
    }
    int strings = 0;
    double load = run (Quality::Normal, SoundMode::Physical, 0, false, strings);
    std::printf ("%-8s %-9s %-10s %7d %8.1f%%\n", "NORMAL", "Physical", "Room", strings, load);
    load = run (Quality::Normal, SoundMode::Hybrid, 1, true, strings);
    std::printf ("%-8s %-9s %-10s %7d %8.1f%%  (arpeggiator on, strings at the measuring moment)\n", "NORMAL", "Hybrid", "Chamber", strings, load);
    // Idle: no notes, everything on.
    {
        ResonaEngine e;
        e.prepare (48000.0, 256);
        mix::ReverbSettings rs;
        rs.mix = 0.3f;
        e.setReverbSettings (rs);
        std::vector<float> l (256), r (256);
        const auto t0 = std::chrono::steady_clock::now();
        for (int b = 0; b < 750; ++b)
            e.render (l.data(), r.data(), 0, 256);
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("%-8s %-9s %-10s %7d %8.2f%%  (idle)\n", "-", "-", "-", 0, 100.0 * s / 4.0);
    }
    return 0;
}
