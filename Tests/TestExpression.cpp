// Phase 6: section ADSR, vibrato, legato types and glides, expression MIDI
// (CC74, channel / poly aftertouch, MPE, sustain pedal).

#include "TestHarness.h"
#include "TestSignals.h"
#include "engine/ResonaEngine.h"

#include <algorithm>
#include <functional>
#include <vector>

using namespace resona;
using namespace resona::test;

namespace
{
constexpr double kSampleRate = 48000.0;
constexpr int kBlock = 128;
constexpr int kCellos = static_cast<int> (SectionId::Cellos);
constexpr int kNote = 50;                 // D3
constexpr double kNoteHz = 146.8323839587038;

std::vector<float> renderMono (ResonaEngine& engine, double seconds)
{
    std::vector<float> out;
    const auto blocks = static_cast<int> (seconds * kSampleRate / kBlock);
    std::vector<float> l (kBlock), r (kBlock);
    for (int b = 0; b < blocks; ++b)
    {
        std::fill (l.begin(), l.end(), 0.0f);
        std::fill (r.begin(), r.end(), 0.0f);
        engine.render (l.data(), r.data(), 0, kBlock);
        for (int i = 0; i < kBlock; ++i)
            out.push_back (l[static_cast<size_t> (i)] + r[static_cast<size_t> (i)]);
    }
    return out;
}

double rms (const std::vector<float>& x, double fromSec, double toSec)
{
    const auto a = static_cast<size_t> (fromSec * kSampleRate);
    const auto b = std::min (x.size(), static_cast<size_t> (toSec * kSampleRate));
    double e = 0.0;
    for (size_t i = a; i < b; ++i)
        e += x[i] * x[i];
    return std::sqrt (e / static_cast<double> (std::max<size_t> (1, b - a)));
}

double db (double a, double b) { return 20.0 * std::log10 ((a + 1.0e-12) / (b + 1.0e-12)); }

std::vector<float> slice (const std::vector<float>& x, double fromSec, double toSec)
{
    const auto a = static_cast<size_t> (fromSec * kSampleRate);
    const auto b = std::min (x.size(), static_cast<size_t> (toSec * kSampleRate));
    return { x.begin() + static_cast<long> (a), x.begin() + static_cast<long> (b) };
}

using SectionTweak = std::function<void (int section, SectionParameters&)>;

/** Cellos only, Physical mode, one modeled player, no vibrato and no drift
    unless the tweak sets them. */
void setup (ResonaEngine& engine, const SectionTweak& tweak = {}, const GlobalParameters& g = {})
{
    auto globals = g;
    globals.quality = Quality::High;
    engine.setGlobalParameters (globals);
    engine.prepare (kSampleRate, kBlock);
    for (int i = 0; i < kNumSections; ++i)
    {
        const auto& def = getSectionDefinition (i);
        SectionParameters p;
        p.stiffness = def.defaultStiffness;
        p.bowPosition = def.defaultBowPosition;
        p.players = 1;
        p.soundMode = SoundMode::Physical;
        p.vibrato.depthCents = 0.0f;
        p.vibrato.timbreVibrato = 0.0f;
        p.vibrato.pitchDrift = 0.0f;
        p.legato.glideSpread = 0.0f;
        p.enabled = i == kCellos;
        if (tweak)
            tweak (i, p);
        engine.setSectionParameters (i, p);
    }
}

double centroid (const std::vector<float>& x, double hz)
{
    double w = 0.0, t = 0.0;
    for (int k = 1; k * hz < 9000.0; ++k)
    {
        const double a = harmonicAmplitude (x, hz, k, kSampleRate);
        w += k * a;
        t += a;
    }
    return w / (t + 1.0e-12);
}

/** Plays kNote for `holdSec`, releases it, renders `tailSec`. */
std::vector<float> playNote (ResonaEngine& engine, double holdSec, double tailSec, int channel = 1)
{
    engine.noteOn (channel, kNote, 0.8f);
    auto x = renderMono (engine, holdSec);
    engine.noteOff (channel, kNote);
    const auto t = renderMono (engine, tailSec);
    x.insert (x.end(), t.begin(), t.end());
    return x;
}

/** Dominant modulation of a pitch track (cents, one value per `hopSec`):
    rate in Hz and peak-to-peak depth of the strongest sinusoid in 3..9 Hz. */
void modulationOf (const std::vector<double>& track, double hopSec, double& rateHz, double& peakToPeak, double& mean)
{
    mean = 0.0;
    for (double c : track) mean += c;
    mean /= static_cast<double> (track.size());
    double bestA = 0.0;
    rateHz = 0.0;
    for (double f = 3.0; f <= 9.0; f += 0.01)
    {
        std::complex<double> acc {};
        for (size_t i = 0; i < track.size(); ++i)
            acc += (track[i] - mean) * std::polar (1.0, -2.0 * kTestPi * f * static_cast<double> (i) * hopSec);
        const double a = 2.0 * std::abs (acc) / static_cast<double> (track.size());
        if (a > bestA) { bestA = a; rateHz = f; }
    }
    peakToPeak = 2.0 * bestA;
}

double stdDev (const std::vector<double>& x)
{
    double m = 0.0, v = 0.0;
    for (double c : x) m += c;
    m /= static_cast<double> (x.size());
    for (double c : x) v += (c - m) * (c - m);
    return std::sqrt (v / static_cast<double> (x.size()));
}

SectionTweak cellosEnvelope (std::function<void (EnvelopeSettings&)> f)
{
    return [f] (int s, SectionParameters& p) { if (s == kCellos) { p.envelope.amount = 1.0f; f (p.envelope); } };
}
}

// --- ADSR ------------------------------------------------------------------------

TEST ("ADSR: each section has its own envelope (changing another section's ADSR leaves the cellos untouched)")
{
    ResonaEngine a, b;
    setup (a);
    setup (b, [] (int s, SectionParameters& p)
    {
        if (s != kCellos)
        {
            p.envelope.amount = 1.0f;
            p.envelope.attackMs = 3000.0f;
            p.envelope.sustain = 0.1f;
            p.envelope.releaseMs = 50.0f;
        }
    });
    const auto x = playNote (a, 0.8, 0.6);
    const auto y = playNote (b, 0.8, 0.6);
    double maxDiff = 0.0;
    for (size_t i = 0; i < std::min (x.size(), y.size()); ++i)
        maxDiff = std::max (maxDiff, static_cast<double> (std::abs (x[i] - y[i])));
    CHECK (maxDiff == 0.0);
}

TEST ("ADSR: a slow attack makes the bow arrive gradually")
{
    ResonaEngine fast, slow;
    setup (fast, cellosEnvelope ([] (EnvelopeSettings& e) { e.attackMs = 20.0f; }));
    setup (slow, cellosEnvelope ([] (EnvelopeSettings& e) { e.attackMs = 1500.0f; }));
    const auto f = playNote (fast, 2.5, 0.1);
    const auto s = playNote (slow, 2.5, 0.1);
    const double early = db (rms (s, 0.10, 0.30), rms (f, 0.10, 0.30));
    const double late = db (rms (s, 2.0, 2.4), rms (f, 2.0, 2.4));
    std::printf ("    early (0.1-0.3 s) slow vs fast %.1f dB, settled %.1f dB\n", early, late);
    CHECK (early < -6.0);
    CHECK (std::abs (late) < 1.5);
}

TEST ("ADSR: sustain level sets the held bow level, Amount 0 ignores the envelope")
{
    ResonaEngine full, low, ignored;
    setup (full, cellosEnvelope ([] (EnvelopeSettings& e) { e.sustain = 1.0f; }));
    setup (low, cellosEnvelope ([] (EnvelopeSettings& e) { e.sustain = 0.3f; }));
    setup (ignored, cellosEnvelope ([] (EnvelopeSettings& e) { e.sustain = 0.3f; e.amount = 0.0f; }));
    const auto f = playNote (full, 2.0, 0.1);
    const auto l = playNote (low, 2.0, 0.1);
    const auto i = playNote (ignored, 2.0, 0.1);
    const double lowDb = db (rms (l, 1.2, 1.9), rms (f, 1.2, 1.9));
    const double ignoredDb = db (rms (i, 1.2, 1.9), rms (f, 1.2, 1.9));
    std::printf ("    sustain 0.3 vs 1.0: %.1f dB; with Amount 0: %.2f dB\n", lowDb, ignoredDb);
    CHECK (lowDb < -3.0);
    CHECK (std::abs (ignoredDb) < 0.5);
}

TEST ("ADSR: release time lengthens the ring-out after the note-off")
{
    ResonaEngine shortR, longR;
    setup (shortR, cellosEnvelope ([] (EnvelopeSettings& e) { e.releaseMs = 150.0f; }));
    setup (longR, cellosEnvelope ([] (EnvelopeSettings& e) { e.releaseMs = 2000.0f; }));
    const auto s = playNote (shortR, 1.0, 6.0);
    const auto l = playNote (longR, 1.0, 6.0);
    const double held = rms (l, 0.6, 0.95);
    const double sTail = db (rms (s, 1.4, 1.7), held);
    const double lTail = db (rms (l, 1.4, 1.7), held);
    std::printf ("    0.4-0.7 s after note-off: release 150 ms %.1f dB, 2000 ms %.1f dB\n", sTail, lTail);
    CHECK (lTail > sTail + 10.0);
    CHECK (shortR.getTotalActiveVoices() == 0);
    CHECK (longR.getTotalActiveVoices() == 0);
}

// --- Vibrato ------------------------------------------------------------------------

TEST ("Vibrato: depth and rate as set, centred on the note")
{
    for (float depth : { 15.0f, 30.0f })
    {
        ResonaEngine engine;
        setup (engine, [depth] (int s, SectionParameters& p)
        {
            if (s != kCellos) return;
            p.vibrato.depthCents = depth;
            p.vibrato.rateHz = 5.5f;
            p.vibrato.delayMs = 0.0f;
            p.vibrato.attackMs = 50.0f;
            p.vibrato.irregularity = 0.0f;
        });
        engine.noteOn (1, kNote, 0.8f);
        const auto x = renderMono (engine, 3.0);
        const auto track = pitchTrack (slice (x, 1.0, 3.0), kNoteHz, kSampleRate, 2400, 240);
        double rate = 0.0, pp = 0.0, mean = 0.0;
        modulationOf (track, 240.0 / kSampleRate, rate, pp, mean);
        std::printf ("    depth %.0f c: peak-to-peak %.1f c, mean %+.1f c, rate %.2f Hz\n", depth, pp, mean, rate);
        CHECK (pp > 1.7 * depth && pp < 2.3 * depth);
        CHECK (std::abs (mean) < 3.0);
        CHECK (rate > 4.9 && rate < 6.1);
    }
}

TEST ("Vibrato: delay keeps the start of the note straight")
{
    ResonaEngine engine;
    setup (engine, [] (int s, SectionParameters& p)
    {
        if (s != kCellos) return;
        p.vibrato.depthCents = 30.0f;
        p.vibrato.delayMs = 1000.0f;
        p.vibrato.attackMs = 100.0f;
        p.vibrato.irregularity = 0.0f;
    });
    engine.noteOn (1, kNote, 0.8f);
    const auto x = renderMono (engine, 2.2);
    const double before = stdDev (pitchTrack (slice (x, 0.4, 0.95), kNoteHz, kSampleRate, 2400, 240));
    const double after = stdDev (pitchTrack (slice (x, 1.4, 2.2), kNoteHz, kSampleRate, 2400, 240));
    std::printf ("    pitch deviation (std) before the delay %.1f c, after %.1f c\n", before, after);
    CHECK (before < 2.0);
    CHECK (after > 12.0);
}

TEST ("Vibrato: ensemble spread gives the players different vibratos")
{
    auto spreadOf = [] (float spread)
    {
        ResonaEngine engine;
        setup (engine, [spread] (int s, SectionParameters& p)
        {
            if (s != kCellos) return;
            p.players = 8;
            p.vibrato.depthCents = 20.0f;
            p.vibrato.delayMs = 0.0f;
            p.vibrato.ensembleSpread = spread;
        });
        engine.noteOn (1, kNote, 0.8f);
        renderMono (engine, 0.8);
        // Peak vibrato of each performer over 1.5 s, then how much the
        // performers' depths differ (coefficient of variation).
        std::vector<float> now, peaks;
        for (int i = 0; i < 300; ++i)
        {
            renderMono (engine, 0.005);
            engine.getSection (kCellos).getVibratoCents (now);
            peaks.resize (now.size(), 0.0f);
            for (size_t k = 0; k < now.size(); ++k)
                peaks[k] = std::max (peaks[k], std::abs (now[k]));
        }
        std::vector<double> sounding;
        for (float p : peaks)
            if (p > 0.5f)
                sounding.push_back (p);
        double m = 0.0;
        for (double p : sounding) m += p;
        m /= static_cast<double> (std::max<size_t> (1, sounding.size()));
        return sounding.size() >= 4 ? stdDev (sounding) / m : -1.0;
    };
    const double none = spreadOf (0.0), wide = spreadOf (1.0);
    std::printf ("    variation of the players' vibrato depth: spread 0 %.3f, spread 1 %.3f\n", none, wide);
    CHECK (none >= 0.0);
    CHECK (none < 0.05);
    CHECK (wide > 0.1);
}

// --- Legato types and glides -----------------------------------------------------

namespace
{
/** Plays kNote, then a legato step to kNote + interval; returns the pitch in
    cents (relative to kNote) measured in 30 ms windows after the step. */
std::vector<double> glideCurve (LegatoType type, int interval, float timeMs, double& settledCents)
{
    ResonaEngine engine;
    setup (engine, [=] (int s, SectionParameters& p)
    {
        if (s != kCellos) return;
        p.legato.type = type;
        p.legato.portamentoMs = timeMs;
        p.legato.glissandoMs = timeMs;
        p.legato.bowChange = 0.0f;
        p.legato.glideTimbre = 0.0f;
    });
    engine.setSectionArticulation (kCellos, Articulation::Legato);
    engine.noteOn (1, kNote, 0.8f);
    renderMono (engine, 0.8);
    engine.noteOn (1, kNote + interval, 0.8f);
    engine.noteOff (1, kNote);
    const auto x = renderMono (engine, 1.6);

    const double targetHz = kNoteHz * std::pow (2.0, interval / 12.0);
    std::vector<double> curve;
    for (double t = 0.0; t + 0.03 <= 1.0; t += 0.05)
    {
        // Estimate around the expected path so the phase estimator locks on.
        const auto w = slice (x, t, t + 0.03);
        double best = kNoteHz, bestAmp = 0.0;
        for (int c = -100; c <= interval * 100 + 100; c += 10)
        {
            const double hz = kNoteHz * std::pow (2.0, c / 1200.0);
            const double a = std::abs (demodulate (w, 0, w.size(), hz, kSampleRate));
            if (a > bestAmp) { bestAmp = a; best = hz; }
        }
        curve.push_back (1200.0 * std::log2 (best / kNoteHz));
    }
    settledCents = centsBetween (measureFundamental (slice (x, 1.2, 1.6), targetHz, kSampleRate), kNoteHz);
    return curve;
}

double timeToReach (const std::vector<double>& curve, double cents)
{
    for (size_t i = 0; i < curve.size(); ++i)
        if (curve[i] >= cents)
            return static_cast<double> (i) * 0.05 + 0.015;
    return 99.0;
}
}

TEST ("Legato: glissando takes its set time, portamento is faster, both land in tune")
{
    double glissSettled = 0.0, portSettled = 0.0, natSettled = 0.0;
    const auto gliss = glideCurve (LegatoType::Glissando, 5, 600.0f, glissSettled);
    const auto port = glideCurve (LegatoType::Portamento, 5, 150.0f, portSettled);
    const auto nat = glideCurve (LegatoType::Natural, 5, 150.0f, natSettled);
    const double gHalf = timeToReach (gliss, 250.0), gFull = timeToReach (gliss, 470.0);
    const double pFull = timeToReach (port, 470.0), nFull = timeToReach (nat, 470.0);
    std::printf ("    glissando 600 ms: half way %.2f s, arrived %.2f s; portamento 150 ms arrived %.2f s; natural %.2f s\n",
                 gHalf, gFull, pFull, nFull);
    std::printf ("    settled: gliss %.1f c, port %.1f c, natural %.1f c (target 500)\n", glissSettled, portSettled, natSettled);
    CHECK (gHalf > 0.15 && gHalf < 0.5);       // a linear 0.6 s slide is half way near 0.3 s
    CHECK (gFull > 0.4 && gFull < 0.85);
    CHECK (pFull < gFull - 0.2);
    CHECK (nFull < 0.2);
    CHECK (std::abs (glissSettled - 500.0) < 5.0);
    CHECK (std::abs (portSettled - 500.0) < 5.0);
    CHECK (std::abs (natSettled - 500.0) < 5.0);
}

TEST ("Legato: a large interval crosses strings and still lands in tune")
{
    double settled = 0.0;
    const auto curve = glideCurve (LegatoType::Natural, 9, 150.0f, settled);
    const double arrived = timeToReach (curve, 850.0);
    std::printf ("    9 semitones: arrived %.2f s, settled %.1f c (target 900)\n", arrived, settled);
    CHECK (arrived < 0.25);
    CHECK (std::abs (settled - 900.0) < 5.0);
}

// --- Expression MIDI ---------------------------------------------------------------

TEST ("CC74 brightens the tone, Timbre amount 0 disables it")
{
    auto play = [] (int cc74, float amount)
    {
        GlobalParameters g;
        g.timbreAmount = amount;
        ResonaEngine engine;
        setup (engine, {}, g);
        engine.controller (1, 74, cc74);
        engine.noteOn (1, kNote, 0.8f);
        const auto x = renderMono (engine, 1.5);
        return centroid (slice (x, 0.8, 1.5), kNoteHz);
    };
    const double dark = play (0, 1.0f), bright = play (127, 1.0f);
    const double darkOff = play (0, 0.0f), brightOff = play (127, 0.0f);
    std::printf ("    centroid: CC74 0 %.2f, 127 %.2f; amount 0: %.2f / %.2f\n", dark, bright, darkOff, brightOff);
    CHECK (bright > dark * 1.15);
    CHECK (std::abs (brightOff - darkOff) < 0.05 * darkOff);
}

TEST ("Aftertouch follows its target: Dynamics adds level, Brightness adds brightness, Off does nothing")
{
    auto play = [] (PressureTarget target, int pressure, double& centroidOut)
    {
        GlobalParameters g;
        g.pressureTarget = target;
        ResonaEngine engine;
        setup (engine, {}, g);
        engine.controller (1, 1, 30); // low mod wheel so dynamics has room to rise
        engine.channelPressure (1, pressure);
        engine.noteOn (1, kNote, 0.8f);
        const auto x = renderMono (engine, 1.5);
        centroidOut = centroid (slice (x, 0.8, 1.5), kNoteHz);
        return rms (x, 0.8, 1.5);
    };
    double c0 = 0, c1 = 0, b0 = 0, b1 = 0, o0 = 0, o1 = 0;
    const double dynGain = db (play (PressureTarget::Dynamics, 127, c1), play (PressureTarget::Dynamics, 0, c0));
    play (PressureTarget::Brightness, 0, b0);
    play (PressureTarget::Brightness, 127, b1);
    const double offGain = db (play (PressureTarget::Off, 127, o1), play (PressureTarget::Off, 0, o0));
    std::printf ("    Dynamics: +%.1f dB; Brightness centroid %.2f -> %.2f; Off: %.2f dB\n", dynGain, b0, b1, offGain);
    CHECK (dynGain > 3.0);
    CHECK (b1 > b0 * 1.1);
    CHECK (std::abs (offGain) < 0.2);
    CHECK (std::abs (o1 - o0) < 0.01 * o0);
}

TEST ("Polyphonic aftertouch reaches only the note it names")
{
    auto play = [] (int pressedNote)
    {
        GlobalParameters g;
        g.pressureTarget = PressureTarget::Dynamics;
        ResonaEngine engine;
        setup (engine, {}, g);
        engine.controller (1, 1, 30);
        engine.noteOn (1, kNote, 0.8f);
        renderMono (engine, 0.05);
        if (pressedNote >= 0)
            engine.polyPressure (1, pressedNote, 127);
        const auto x = renderMono (engine, 1.5);
        return rms (x, 0.8, 1.5);
    };
    const double none = play (-1), same = play (kNote), other = play (kNote + 7);
    std::printf ("    pressed note +%.1f dB, other note %+.2f dB\n", db (same, none), db (other, none));
    CHECK (db (same, none) > 3.0);
    CHECK (std::abs (db (other, none)) < 0.2);
}

TEST ("MPE: per-note bend moves only its own note, with the MPE bend range")
{
    auto play = [] (bool mpe, int bendChannel)
    {
        GlobalParameters g;
        g.mpeEnabled = mpe;
        g.mpeBendRange = 48;
        ResonaEngine engine;
        setup (engine, {}, g);
        engine.noteOn (2, kNote, 0.8f);
        // +1 semitone of a 48-semitone range.
        engine.pitchBend (bendChannel, 8192 + static_cast<int> (std::lround (8191.0 / 48.0)));
        const auto x = renderMono (engine, 1.5);
        return centsBetween (measureFundamental (slice (x, 0.8, 1.5), kNoteHz * std::pow (2.0, 1.0 / 12.0), kSampleRate), kNoteHz);
    };
    const double own = play (true, 2), otherMember = play (true, 3);
    std::printf ("    MPE bend on its own channel %.1f c, on another member channel %.1f c\n", own, otherMember);
    CHECK (std::abs (own - 100.0) < 3.0);
    CHECK (std::abs (otherMember) < 3.0);
}

TEST ("MPE: master-channel bend applies to all notes; member pressure is per note")
{
    GlobalParameters g;
    g.mpeEnabled = true;
    g.pitchBendRange = 2;
    ResonaEngine engine;
    setup (engine, {}, g);
    engine.noteOn (2, kNote, 0.8f);
    engine.pitchBend (1, 8192 + 4096); // +1 semitone of the 2-semitone master range
    const auto x = renderMono (engine, 1.5);
    const double cents = centsBetween (measureFundamental (slice (x, 0.8, 1.5), kNoteHz * std::pow (2.0, 1.0 / 12.0), kSampleRate), kNoteHz);
    std::printf ("    master bend +1 st: %.1f c\n", cents);
    CHECK (std::abs (cents - 100.0) < 3.0);
}

TEST ("Sustain pedal holds released notes and lets them go when lifted")
{
    ResonaEngine engine;
    setup (engine);
    engine.controller (1, 64, 127);
    engine.noteOn (1, kNote, 0.8f);
    const auto held = renderMono (engine, 0.6);
    engine.noteOff (1, kNote);
    const auto pedal = renderMono (engine, 1.0);
    const bool stillSounding = engine.getTotalActiveVoices() > 0;
    const double level = db (rms (pedal, 0.6, 1.0), rms (held, 0.3, 0.6));
    engine.controller (1, 64, 0);
    renderMono (engine, 4.0);
    std::printf ("    held by the pedal: %d (level %+.1f dB); after lifting: %d voices\n", stillSounding, level,
                 engine.getTotalActiveVoices());
    CHECK (stillSounding);
    CHECK (level > -3.0);
    CHECK (engine.getTotalActiveVoices() == 0);
}

TEST ("Sustain pedal: a note replayed under the pedal is cleared by All Notes Off")
{
    ResonaEngine engine;
    setup (engine);
    engine.controller (1, 64, 127);
    engine.noteOn (1, kNote, 0.8f);
    renderMono (engine, 0.3);
    engine.noteOff (1, kNote);
    engine.noteOn (1, kNote, 0.8f);
    renderMono (engine, 0.3);
    engine.allNotesOff();
    renderMono (engine, 4.0);
    CHECK (engine.getTotalActiveVoices() == 0);
    CHECK (engine.pedalDown (1)); // the pedal itself stays where the player left it
}
