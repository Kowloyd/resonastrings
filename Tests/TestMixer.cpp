// Phases 9-10: stage, mixer, effects, master bus, reverb and GRIT.

#include "TestHarness.h"
#include "TestSignals.h"
#include "engine/ResonaEngine.h"
#include "engine/SectionDefinitions.h"
#include "mix/MasterBus.h"
#include "mix/Reverb.h"
#include "mix/SectionStrip.h"

#include <algorithm>
#include <vector>

using namespace resona;
using namespace resona::mix;
using namespace resona::test;

namespace
{
constexpr double kSr = 48000.0;
constexpr int kBlock = 256;

double energy (const std::vector<float>& x, size_t a, size_t b)
{
    double e = 0.0;
    for (size_t i = a; i < std::min (b, x.size()); ++i)
        e += x[i] * x[i];
    return e;
}
double rmsOf (const std::vector<float>& x, size_t a, size_t b)
{
    return std::sqrt (energy (x, a, b) / static_cast<double> (std::max<size_t> (1, std::min (b, x.size()) - a)));
}
double db (double a, double b) { return 20.0 * std::log10 ((a + 1e-15) / (b + 1e-15)); }

std::vector<float> sine (double hz, double seconds, float amp)
{
    std::vector<float> x (static_cast<size_t> (seconds * kSr));
    for (size_t i = 0; i < x.size(); ++i)
        x[i] = amp * static_cast<float> (std::sin (dsp::kTwoPi * hz * static_cast<double> (i) / kSr));
    return x;
}

/** Runs a strip over a stereo signal (block-wise). */
void runStrip (SectionStrip& s, std::vector<float>& l, std::vector<float>& r, std::vector<float>& sl, std::vector<float>& sr)
{
    sl.assign (l.size(), 0.0f);
    sr.assign (l.size(), 0.0f);
    for (size_t i = 0; i < l.size(); i += kBlock)
    {
        const int n = static_cast<int> (std::min<size_t> (kBlock, l.size() - i));
        s.process (l.data() + i, r.data() + i, sl.data() + i, sr.data() + i, n);
    }
}

std::vector<float> stripMono (const StripSettings& st, std::vector<float> x, int section = 2)
{
    SectionStrip s;
    s.prepare (kSr, section);
    s.setSettings (st, false);
    s.prepare (kSr, section); // snap the smoothers to the settings
    auto r = x;
    std::vector<float> sl, sr;
    runStrip (s, x, r, sl, sr);
    for (size_t i = 0; i < x.size(); ++i)
        x[i] = 0.5f * (x[i] + r[i]);
    return x;
}

/** Engine with all sections set up (Physical, few players). */
void setupEngine (ResonaEngine& e, std::initializer_list<int> on)
{
    GlobalParameters g;
    g.quality = Quality::Normal;
    e.setGlobalParameters (g);
    e.prepare (kSr, kBlock);
    for (int i = 0; i < kNumSections; ++i)
    {
        const auto& d = getSectionDefinition (i);
        SectionParameters p;
        p.stiffness = d.defaultStiffness;
        p.bowPosition = d.defaultBowPosition;
        p.players = 2;
        p.soundMode = SoundMode::Physical;
        p.enabled = std::find (on.begin(), on.end(), i) != on.end();
        e.setSectionParameters (i, p);
    }
}

void renderEngine (ResonaEngine& e, double seconds, std::vector<float>& l, std::vector<float>& r,
                   std::vector<float>* auxL = nullptr, std::vector<float>* auxR = nullptr)
{
    const auto blocks = static_cast<int> (seconds * kSr / kBlock);
    std::vector<float> bl (kBlock), br (kBlock), al (kBlock), ar (kBlock);
    for (int b = 0; b < blocks; ++b)
    {
        std::fill (bl.begin(), bl.end(), 0.0f);
        std::fill (br.begin(), br.end(), 0.0f);
        std::fill (al.begin(), al.end(), 0.0f);
        std::fill (ar.begin(), ar.end(), 0.0f);
        std::array<float*, 8> aux {};
        if (auxL != nullptr)
        {
            aux[0] = al.data();
            aux[1] = ar.data();
        }
        e.setAuxOutputs (aux);
        e.beginBlock ({}, kBlock);
        e.render (bl.data(), br.data(), 0, kBlock);
        l.insert (l.end(), bl.begin(), bl.end());
        r.insert (r.end(), br.begin(), br.end());
        if (auxL != nullptr)
        {
            auxL->insert (auxL->end(), al.begin(), al.end());
            auxR->insert (auxR->end(), ar.begin(), ar.end());
        }
    }
}
}

// --- Mixer channel -------------------------------------------------------------------

TEST ("Mixer: mute, solo and output routing")
{
    auto play = [] (auto configure, std::vector<float>* auxL = nullptr)
    {
        ResonaEngine e;
        setupEngine (e, { 0, 2 });
        configure (e);
        e.noteOn (1, 60, 0.8f); // violins and cellos
        std::vector<float> l, r, ar;
        renderEngine (e, 1.0, l, r, auxL, auxL != nullptr ? &ar : nullptr);
        return rmsOf (l, 24000, 48000);
    };
    const double both = play ([] (ResonaEngine&) {});
    const double mutedAll = play ([] (ResonaEngine& e) { StripSettings s; s.mute = true; e.setStripSettings (0, s); e.setStripSettings (2, s); });
    const double soloCellos = play ([] (ResonaEngine& e) { StripSettings s; s.solo = true; e.setStripSettings (2, s); });
    std::vector<float> aux;
    const double routedMain = play ([] (ResonaEngine& e) { StripSettings s; s.output = 1; e.setStripSettings (0, s); e.setStripSettings (2, s); }, &aux);
    std::printf ("    both %.4f, all muted %.6f, cellos solo %.4f, routed to out 2: main %.6f aux %.4f\n", both, mutedAll, soloCellos,
                 routedMain, rmsOf (aux, 24000, 48000));
    CHECK (mutedAll < both * 1.0e-3);
    CHECK (soloCellos > 0.2 * both && soloCellos < 0.95 * both);
    CHECK (routedMain < both * 1.0e-3);
    CHECK (rmsOf (aux, 24000, 48000) > 0.3 * both);
}

TEST ("Stage: width, distance (quieter, darker, more room send), early reflections from the section's position")
{
    // Width: a decorrelated stereo input; width 0 collapses it, 1.5 widens it.
    auto sideRatio = [] (float width)
    {
        SectionStrip s;
        s.prepare (kSr, 0);
        StripSettings st;
        st.stageWidth = width;
        s.setSettings (st, false);
        s.prepare (kSr, 0);
        auto l = sine (440.0, 0.5, 0.3f), r = sine (660.0, 0.5, 0.3f);
        std::vector<float> sl, sr;
        runStrip (s, l, r, sl, sr);
        double side = 0.0, mid = 0.0;
        for (size_t i = 4800; i < l.size(); ++i)
        {
            side += (l[i] - r[i]) * (l[i] - r[i]);
            mid += (l[i] + r[i]) * (l[i] + r[i]);
        }
        return side / mid;
    };
    CHECK (sideRatio (0.0f) < 1.0e-6);
    CHECK (sideRatio (1.5f) > 1.8 * sideRatio (1.0f));

    // Distance: direct level falls, highs fall, the room send rises.
    auto measure = [] (float distance, double& level, double& send, double& high)
    {
        SectionStrip s;
        s.prepare (kSr, 2);
        StripSettings st;
        st.distance = distance;
        st.reverbSend = 0.5f;
        s.setSettings (st, false);
        s.prepare (kSr, 2);
        auto l = sine (500.0, 0.5, 0.3f), h = sine (12000.0, 0.5, 0.3f);
        for (size_t i = 0; i < l.size(); ++i) l[i] += h[i];
        auto r = l;
        std::vector<float> sl, sr;
        runStrip (s, l, r, sl, sr);
        level = rmsOf (l, 4800, l.size());
        send = rmsOf (sl, 4800, sl.size());
        high = harmonicAmplitude (std::vector<float> (l.begin() + 4800, l.end()), 12000.0, 1, kSr)
               / harmonicAmplitude (std::vector<float> (l.begin() + 4800, l.end()), 500.0, 1, kSr);
    };
    double nearL, nearS, nearH, farL, farS, farH;
    measure (0.0f, nearL, nearS, nearH);
    measure (1.0f, farL, farS, farH);
    std::printf ("    far vs near: direct %+.1f dB, send %+.1f dB, highs %+.1f dB\n", db (farL, nearL), db (farS, nearS), db (farH, nearH));
    CHECK (db (farL, nearL) < -6.0);
    CHECK (farS > nearS);
    CHECK (db (farH, nearH) < -3.0);

    // Early reflections: an impulse from the left of the stage returns first
    // from the left wall (left channel) and later from the right wall.
    SectionStrip s;
    s.prepare (kSr, 0);
    StripSettings st;
    st.pan = -0.9f;
    st.early = 1.0f;
    st.direct = 0.0f;
    s.setSettings (st, false);
    s.prepare (kSr, 0);
    std::vector<float> l (14400, 0.0f), r (14400, 0.0f), sl, sr;
    l[0] = r[0] = 1.0f;
    runStrip (s, l, r, sl, sr);
    auto firstAbove = [] (const std::vector<float>& x, float t) { for (size_t i = 0; i < x.size(); ++i) if (std::abs (x[i]) > t) return i; return x.size(); };
    const auto fl = firstAbove (l, 0.01f), fr = firstAbove (r, 0.01f);
    const double el = energy (l, 0, l.size()), er = energy (r, 0, r.size());
    std::printf ("    reflections of a section on the left: first at %.1f / %.1f ms, energy L/R %+.1f dB\n", fl / 48.0, fr / 48.0,
                 10.0 * std::log10 (el / er));
    CHECK (el > 1.2 * er);
    CHECK (el > 1.0e-3);
}

TEST ("Section effects: EQ, resonance shaper, saturation, ensemble and widener do what they say")
{
    StripSettings flat;
    const auto low = sine (100.0, 0.5, 0.2f), mid1k = sine (1000.0, 0.5, 0.2f);
    StripSettings lc; lc.lowCutHz = 400.0f;
    CHECK (db (rmsOf (stripMono (lc, low), 4800, 24000), rmsOf (stripMono (flat, low), 4800, 24000)) < -15.0);
    StripSettings peak; peak.midDb = 12.0f; peak.midHz = 1000.0f;
    const double boost = db (rmsOf (stripMono (peak, mid1k), 4800, 24000), rmsOf (stripMono (flat, mid1k), 4800, 24000));
    CHECK (std::abs (boost - 12.0) < 1.0);
    StripSettings res; res.resonance = 1.0f; // cellos: body resonance near 110 Hz
    CHECK (db (rmsOf (stripMono (res, sine (110.0, 0.5, 0.2f)), 4800, 24000), rmsOf (stripMono (flat, sine (110.0, 0.5, 0.2f)), 4800, 24000)) > 6.0);

    // Saturation: odd harmonics appear, the output stays bounded.
    StripSettings sat; sat.saturation = 0.8f;
    const auto clean = stripMono (flat, sine (220.0, 0.5, 0.4f)), driven = stripMono (sat, sine (220.0, 0.5, 0.4f));
    const std::vector<float> c (clean.begin() + 4800, clean.end()), d (driven.begin() + 4800, driven.end());
    const double h3c = harmonicAmplitude (c, 220.0, 3, kSr) / harmonicAmplitude (c, 220.0, 1, kSr);
    const double h3d = harmonicAmplitude (d, 220.0, 3, kSr) / harmonicAmplitude (d, 220.0, 1, kSr);
    float pk = 0.0f;
    for (float v : driven) pk = std::max (pk, std::abs (v));
    std::printf ("    saturation 3rd harmonic: %.5f -> %.4f, peak %.2f\n", h3c, h3d, pk);
    CHECK (h3d > 20.0 * h3c);
    CHECK (pk < 1.0f);

    // Widener: a mono signal gains a side component; ensemble decorrelates.
    auto sideOf = [] (StripSettings st)
    {
        SectionStrip s;
        s.prepare (kSr, 0);
        s.setSettings (st, false);
        s.prepare (kSr, 0);
        auto l = sine (900.0, 0.5, 0.3f);
        auto r = l;
        std::vector<float> sl, sr;
        runStrip (s, l, r, sl, sr);
        double side = 0.0;
        for (size_t i = 4800; i < l.size(); ++i) side += (l[i] - r[i]) * (l[i] - r[i]);
        return side;
    };
    StripSettings w; w.widener = 1.0f;
    StripSettings en; en.ensemble = 1.0f;
    CHECK (sideOf (flat) < 1.0e-9);
    CHECK (sideOf (w) > 1.0);
    CHECK (sideOf (en) > 0.1);
}

// --- Master bus ---------------------------------------------------------------------

TEST ("Master: tempo-synced delay, compressor, limiter ceiling, spectral shaper")
{
    MasterBus m;
    m.prepare (kSr);
    MasterSettings s;
    s.delayOn = true;
    s.delaySync = true;
    s.delayDivision = 2; // 1/8 at 120 BPM = 0.25 s
    s.delayFeedback = 0.5f;
    s.delayMix = 1.0f;
    s.delayPingPong = false;
    s.limiterOn = false;
    m.setSettings (s, 120.0);
    m.reset();
    std::vector<float> l (48000, 0.0f), r (48000, 0.0f);
    l[0] = r[0] = 0.5f;
    for (size_t i = 0; i < l.size(); i += kBlock)
        m.process (l.data() + i, r.data() + i, static_cast<int> (std::min<size_t> (kBlock, l.size() - i)));
    size_t echo = 0;
    for (size_t i = 1000; i < l.size(); ++i)
        if (std::abs (l[i]) > 0.05f) { echo = i; break; }
    std::printf ("    first echo at %.1f ms\n", echo / 48.0);
    // The first spike is the dry impulse after the constant look-ahead latency.
    size_t dry = 0;
    for (size_t i = 0; i < 200; ++i)
        if (std::abs (l[i]) > 0.05f) { dry = i; break; }
    CHECK (dry == static_cast<size_t> (m.getLatencySamples()));
    CHECK (std::abs (static_cast<double> (echo) - 12000.0 - dry) < 60.0);

    // Compressor: 4:1 at -20 dB on a loud tone reduces it; the limiter holds the ceiling.
    auto level = [] (MasterSettings st, float amp, float& peakOut)
    {
        MasterBus b;
        b.prepare (kSr);
        b.setSettings (st, 120.0);
        auto l = sine (300.0, 1.0, amp), r = l;
        for (size_t i = 0; i < l.size(); i += kBlock)
            b.process (l.data() + i, r.data() + i, static_cast<int> (std::min<size_t> (kBlock, l.size() - i)));
        peakOut = 0.0f;
        for (size_t i = 24000; i < l.size(); ++i) peakOut = std::max (peakOut, std::abs (l[i]));
        return rmsOf (l, 24000, l.size());
    };
    MasterSettings comp; comp.limiterOn = false; comp.compOn = true; comp.compThresholdDb = -20.0f; comp.compRatio = 4.0f;
    MasterSettings off; off.limiterOn = false;
    float p1, p2, p3;
    const double reduction = db (level (comp, 0.7f, p1), level (off, 0.7f, p2));
    MasterSettings lim; lim.limiterOn = true; lim.limiterCeilingDb = -6.0f;
    level (lim, 1.8f, p3);
    std::printf ("    compressor %.1f dB, limiter peak %.3f (ceiling 0.501)\n", reduction, p3);
    CHECK (reduction < -8.0);
    CHECK (p3 <= 0.502f);

    MasterSettings air; air.limiterOn = false; air.shaperAir = 6.0f;
    float p4;
    const double airBoost = db (level (air, 0.2f, p4), level (off, 0.2f, p4));
    (void) airBoost;
    MasterBus b;
    b.prepare (kSr);
    b.setSettings (air, 120.0);
    auto hi = sine (15000.0, 0.5, 0.2f), hr = hi;
    for (size_t i = 0; i < hi.size(); i += kBlock)
        b.process (hi.data() + i, hr.data() + i, static_cast<int> (std::min<size_t> (kBlock, hi.size() - i)));
    CHECK (db (rmsOf (hi, 4800, hi.size()), 0.2 / std::sqrt (2.0)) > 4.5);
}

// --- Reverb ----------------------------------------------------------------------------

namespace
{
struct Impulse
{
    std::vector<float> l, r;
};

Impulse impulseResponse (ReverbSettings s, double seconds = 4.0, float amp = 0.5f, double toneHz = 0.0)
{
    Reverb rv;
    rv.prepare (kSr);
    s.mix = 1.0f;
    rv.setSettings (s);
    const auto n = static_cast<size_t> (seconds * kSr);
    std::vector<float> in (n, 0.0f);
    if (toneHz > 0.0)
        for (size_t i = 0; i < static_cast<size_t> (0.5 * kSr); ++i)
            in[i] = amp * static_cast<float> (std::sin (dsp::kTwoPi * toneHz * static_cast<double> (i) / kSr));
    else
        in[0] = amp;
    Impulse ir { std::vector<float> (n, 0.0f), std::vector<float> (n, 0.0f) };
    for (size_t i = 0; i < n; i += kBlock)
    {
        const int b = static_cast<int> (std::min<size_t> (kBlock, n - i));
        rv.process (in.data() + i, in.data() + i, ir.l.data() + i, ir.r.data() + i, b);
    }
    return ir;
}

/** T60 from the backward-integrated energy curve (-5 to -25 dB, extrapolated). */
double t60 (const Impulse& ir)
{
    std::vector<double> edc (ir.l.size());
    double acc = 0.0;
    for (size_t i = ir.l.size(); i-- > 0;)
    {
        acc += ir.l[i] * ir.l[i] + ir.r[i] * ir.r[i];
        edc[i] = acc;
    }
    const double total = edc[0];
    size_t a = 0, b = 0;
    for (size_t i = 0; i < edc.size(); ++i)
    {
        const double d = 10.0 * std::log10 (edc[i] / total + 1e-30);
        if (a == 0 && d < -5.0) a = i;
        if (d < -25.0) { b = i; break; }
    }
    return b > a ? 3.0 * static_cast<double> (b - a) / kSr : 0.0;
}

double correlation (const Impulse& ir, size_t from, size_t to)
{
    double lr = 0.0, ll = 0.0, rr = 0.0;
    for (size_t i = from; i < to; ++i)
    {
        lr += ir.l[i] * ir.r[i];
        ll += ir.l[i] * ir.l[i];
        rr += ir.r[i] * ir.r[i];
    }
    return lr / std::sqrt (ll * rr + 1e-30);
}
}

TEST ("Reverb: Room, Chamber and Lush Hall are structurally different spaces")
{
    double centre[3], decay[3], density[3], tilt[3];
    for (int m = 0; m < 3; ++m)
    {
        ReverbSettings s;
        s.mode = static_cast<ReverbMode> (m);
        s.decay = 2.0f;
        s.predelayMs = 0.0f;
        s.lowCutHz = 20.0f;
        s.highCutHz = 20000.0f;
        const auto ir = impulseResponse (s);
        // Energy-weighted arrival time of the first 100 ms (early structure).
        double et = 0.0, e = 0.0;
        for (size_t i = 0; i < 4800; ++i)
        {
            const double v = ir.l[i] * ir.l[i] + ir.r[i] * ir.r[i];
            et += v * static_cast<double> (i);
            e += v;
        }
        centre[m] = et / e / 48.0;
        decay[m] = t60 (ir);
        float pk = 0.0f;
        for (size_t i = 0; i < 2400; ++i) pk = std::max (pk, std::abs (ir.l[i]));
        int count = 0;
        for (size_t i = 0; i < 2400; ++i) count += std::abs (ir.l[i]) > 0.1f * pk ? 1 : 0;
        density[m] = count;
        // Tail colour: low (< 500 Hz) vs high (> 4 kHz) energy, 0.2-1.2 s.
        const std::vector<float> tail (ir.l.begin() + 9600, ir.l.begin() + 57600);
        double lo = 0.0, hi = 0.0;
        for (double f = 100.0; f < 500.0; f += 50.0) lo += std::pow (harmonicAmplitude (tail, f, 1, kSr), 2.0);
        for (double f = 4000.0; f < 8000.0; f += 500.0) hi += std::pow (harmonicAmplitude (tail, f, 1, kSr), 2.0);
        tilt[m] = 10.0 * std::log10 (lo / hi);
        std::printf ("    %-9s early centre %.1f ms, early density %3d, T60 %.2f s, tail low/high %+.1f dB\n",
                     m == 0 ? "Room" : (m == 1 ? "Chamber" : "LushHall"), centre[m], count, decay[m], tilt[m]);
    }
    CHECK (centre[0] < centre[1] && centre[1] < centre[2]); // close room reflections .. late hall ones
    CHECK (density[0] > density[1] && density[1] > density[2]);
    CHECK (tilt[1] > tilt[2]);                               // the chamber is warmer than the hall
    for (double d : decay)
        CHECK (d > 1.2 && d < 2.8);                          // the Decay control holds in every mode
}

TEST ("Reverb: GRIT changes character (harmonics, roughness) without changing level or clipping; GRIT TONE moves it")
{
    // Two tones (300 Hz + 5 kHz) at a typical send level; products measured in the tail.
    auto run = [] (float grit, float tone, double& low3, double& high3, double& level, float& peak)
    {
        ReverbSettings s;
        s.mode = ReverbMode::Chamber;
        s.decay = 2.5f;
        s.grit = grit;
        s.gritTone = tone;
        s.mix = 1.0f;
        Reverb rv;
        rv.prepare (kSr);
        rv.setSettings (s);
        const size_t n = static_cast<size_t> (2.0 * kSr);
        std::vector<float> in (n, 0.0f), l (n, 0.0f), r (n, 0.0f);
        for (size_t i = 0; i < static_cast<size_t> (1.2 * kSr); ++i)
            in[i] = 0.08f * static_cast<float> (std::sin (dsp::kTwoPi * 300.0 * static_cast<double> (i) / kSr)
                                                + 0.5 * std::sin (dsp::kTwoPi * 5000.0 * static_cast<double> (i) / kSr));
        for (size_t i = 0; i < n; i += kBlock)
            rv.process (in.data() + i, in.data() + i, l.data() + i, r.data() + i, static_cast<int> (std::min<size_t> (kBlock, n - i)));
        const std::vector<float> w (l.begin() + 24000, l.begin() + 57600);
        low3 = harmonicAmplitude (w, 300.0, 3, kSr) / harmonicAmplitude (w, 300.0, 1, kSr);
        high3 = harmonicAmplitude (w, 5000.0, 3, kSr) / harmonicAmplitude (w, 5000.0, 1, kSr);
        level = rmsOf (l, 24000, 57600);
        peak = 0.0f;
        for (float v : l) peak = std::max (peak, std::abs (v));
    };
    double lo[5], hi[5], lv[5];
    float pk[5];
    const float grits[5] = { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f };
    for (int i = 0; i < 5; ++i)
    {
        run (grits[i], 0.3f, lo[i], hi[i], lv[i], pk[i]);
        std::printf ("    GRIT %3.0f%%: 3rd-harmonic ratio %.4f, level %+.1f dB, peak %.3f\n", grits[i] * 100.0f, lo[i], db (lv[i], lv[0]), pk[i]);
    }
    CHECK (lo[1] > lo[0] && lo[2] > lo[1] && lo[3] > lo[2]);
    CHECK (lo[4] > 10.0 * lo[0]);
    for (int i = 0; i < 5; ++i)
    {
        CHECK (std::abs (db (lv[i], lv[0])) < 4.0);  // character, not volume
        CHECK (pk[i] < 1.0f);
    }
    double loLow, hiLow, loHigh, hiHigh, l1, l2;
    float p1, p2;
    run (0.8f, 0.15f, loLow, hiLow, l1, p1);   // GRIT TONE low: acts on the 300 Hz tone
    run (0.8f, 0.95f, loHigh, hiHigh, l2, p2); // GRIT TONE high: acts on the 5 kHz tone
    std::printf ("    GRIT TONE low: low products %.4f, high %.4f; high: low %.4f, high %.4f\n", loLow, hiLow, loHigh, hiHigh);
    CHECK (loLow > 2.0 * loHigh);
    CHECK (hiHigh > 2.0 * hiLow);
}

TEST ("Reverb sends are independent per section; mode switching while playing stays clean")
{
    auto wetOnly = [] (float violinsSend, float cellosSend)
    {
        ResonaEngine e;
        setupEngine (e, { 0, 2 });
        StripSettings v; v.reverbSend = violinsSend; v.direct = 0.0f;
        StripSettings c; c.reverbSend = cellosSend; c.direct = 0.0f;
        e.setStripSettings (0, v);
        e.setStripSettings (2, c);
        ReverbSettings rs;
        rs.mix = 1.0f;
        e.setReverbSettings (rs);
        e.noteOn (1, 60, 0.8f);
        std::vector<float> l, r;
        renderEngine (e, 1.0, l, r);
        return rmsOf (l, 24000, 48000);
    };
    const double none = wetOnly (0.0f, 0.0f), cellos = wetOnly (0.0f, 1.0f), violins = wetOnly (1.0f, 0.0f);
    std::printf ("    wet only: no sends %.6f, cellos send %.4f, violins send %.4f\n", none, cellos, violins);
    CHECK (none < 1.0e-5);
    CHECK (cellos > 1.0e-3);
    CHECK (violins > 1.0e-3);
    CHECK (std::abs (db (cellos, violins)) > 0.1); // different sources, independently sent

    ResonaEngine e;
    setupEngine (e, { 2 });
    StripSettings c; c.reverbSend = 0.8f;
    e.setStripSettings (2, c);
    ReverbSettings rs;
    rs.mix = 0.5f;
    e.setReverbSettings (rs);
    e.noteOn (1, 48, 0.8f);
    std::vector<float> l, r;
    for (int m = 0; m < 6; ++m)
    {
        rs.mode = static_cast<ReverbMode> (m % 3);
        rs.grit = m * 0.2f;
        e.setReverbSettings (rs);
        renderEngine (e, 0.3, l, r);
    }
    bool finite = true;
    float pk = 0.0f;
    for (float v : l) { finite = finite && std::isfinite (v); pk = std::max (pk, std::abs (v)); }
    CHECK (finite);
    CHECK (pk < 1.0f);
}

TEST ("Convolution reverb: matches direct convolution; kernels swap safely")
{
    // A short synthetic impulse response: decaying noise.
    dsp::Random rnd (99);
    std::vector<float> irL (3000), irR (3000);
    for (size_t i = 0; i < irL.size(); ++i)
    {
        const float env = std::exp (-static_cast<float> (i) / 600.0f);
        irL[i] = env * rnd.nextBipolar();
        irR[i] = env * rnd.nextBipolar();
    }
    ConvolutionReverb conv;
    conv.prepare (kSr);
    auto kernel = ConvolutionKernel::build (irL, irR, kSr);
    const int parts = kernel->numPartitions;
    // Reference: direct convolution with the same normalisation.
    double energyIr = 0.0;
    for (size_t i = 0; i < irL.size(); ++i) energyIr += 0.5 * (irL[i] * irL[i] + irR[i] * irR[i]);
    const float norm = static_cast<float> (0.5 / std::sqrt (energyIr));
    CHECK (conv.setKernel (std::move (kernel)));
    const size_t n = 8192;
    std::vector<float> in (n, 0.0f), outL (n, 0.0f), outR (n, 0.0f);
    for (size_t i = 0; i < 2000; ++i)
        in[i] = static_cast<float> (std::sin (0.05 * static_cast<double> (i)));
    for (size_t i = 0; i < n; i += 100)
        conv.process (in.data() + i, in.data() + i, outL.data() + i, outR.data() + i, static_cast<int> (std::min<size_t> (100, n - i)), 1.0f);
    double maxErr = 0.0, maxRef = 0.0;
    for (size_t t = 400; t < 6000; ++t)
    {
        double ref = 0.0;
        for (size_t k = 0; k < irL.size() && k + ConvolutionKernel::kBlock <= t; ++k)
            ref += in[t - ConvolutionKernel::kBlock - k] * irL[k] * norm;
        maxErr = std::max (maxErr, std::abs (ref - outL[t]));
        maxRef = std::max (maxRef, std::abs (ref));
    }
    std::printf ("    %d partitions, max error %.2e (peak %.3f)\n", parts, maxErr, maxRef);
    CHECK (maxErr < 1.0e-4 * std::max (1.0, maxRef * 100.0));
    CHECK (conv.setKernel (nullptr));
    conv.process (in.data(), in.data(), outL.data(), outR.data(), 64, 1.0f); // swaps out
    CHECK (! conv.hasKernel());
    CHECK (conv.takeRetired() != nullptr);
}
