#include "TestHarness.h"
#include "TestSignals.h"
#include "engine/ResonaEngine.h"

#include <vector>

using namespace resona;
using namespace resona::test;

namespace
{
constexpr double kSampleRate = 48000.0;
constexpr int kBlock = 128;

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

std::vector<float> slice (const std::vector<float>& x, double fromSec, double toSec)
{
    const auto a = static_cast<size_t> (fromSec * kSampleRate);
    const auto b = std::min (x.size(), static_cast<size_t> (toSec * kSampleRate));
    return { x.begin() + static_cast<long> (a), x.begin() + static_cast<long> (b) };
}

/** One section on, Physical mode, one modeled player (clean measurements),
    unless `ensemble` is set. */
void setup (ResonaEngine& engine, SectionId solo, bool ensemble = false)
{
    GlobalParameters g;
    g.quality = Quality::High;
    engine.setGlobalParameters (g);
    engine.prepare (kSampleRate, kBlock);
    for (int i = 0; i < kNumSections; ++i)
    {
        const auto& def = getSectionDefinition (i);
        SectionParameters p;
        p.stiffness = def.defaultStiffness;
        p.bowPosition = def.defaultBowPosition;
        p.players = ensemble ? def.defaultPlayers : 1;
        p.soundMode = SoundMode::Physical;
        p.vibrato.depthCents = 0.0f; // measurements of pitch and spectrum without vibrato
        p.vibrato.timbreVibrato = 0.0f;
        p.enabled = i == static_cast<int> (solo);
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
}

TEST ("Articulations: every available articulation sounds, stays bounded and ends cleanly in every section")
{
    for (int s = 0; s < kNumSections; ++s)
    {
        const auto& def = getSectionDefinition (s);
        const int note = (def.lowestNote + def.highestNote) / 2;
        for (int a = 0; a < kNumArticulations; ++a)
        {
            const auto art = static_cast<Articulation> (a);
            if (! articulation::isAvailable (static_cast<SectionId> (s), art))
                continue;
            ResonaEngine engine;
            setup (engine, static_cast<SectionId> (s), true);
            engine.setSectionArticulation (s, art);
            engine.noteOn (1, note, 0.8f);
            const auto held = renderMono (engine, 0.6);
            engine.noteOff (1, note);
            const auto tail = renderMono (engine, 4.0);

            float peak = 0.0f;
            bool finite = true;
            for (float x : held) { peak = std::max (peak, std::abs (x)); finite = finite && std::isfinite (x); }
            const bool sounded = rms (held, 0.0, 0.6) > 1.0e-4;
            const bool ended = engine.getTotalActiveVoices() == 0;
            if (! sounded || ! ended || ! finite || peak > 1.0f)
                std::printf ("    %s / %s: sounded %d ended %d finite %d peak %.2f\n", def.name,
                             articulation::name (art), sounded, ended, finite, peak);
            CHECK (sounded);
            CHECK (ended);
            CHECK (finite);
            CHECK (peak <= 1.0f);
        }
    }
}

TEST ("Articulations: basses do not offer trills or flutter bow")
{
    ResonaEngine engine;
    setup (engine, SectionId::Basses);
    engine.setSectionArticulation (static_cast<int> (SectionId::Basses), Articulation::Pizzicato);
    engine.setSectionArticulation (static_cast<int> (SectionId::Basses), Articulation::Trill);
    CHECK (engine.getSectionArticulation (static_cast<int> (SectionId::Basses)) == Articulation::Pizzicato);
}

TEST ("Pizzicato: plucked string in tune, decaying, damped by the note-off; Bartok is stronger")
{
    auto play = [] (Articulation a, bool releaseEarly)
    {
        ResonaEngine engine;
        setup (engine, SectionId::Cellos);
        engine.setSectionArticulation (static_cast<int> (SectionId::Cellos), a);
        engine.noteOn (1, 50, 0.8f);
        auto x = renderMono (engine, releaseEarly ? 0.15 : 1.2);
        if (releaseEarly)
        {
            engine.noteOff (1, 50);
            const auto rest = renderMono (engine, 1.05);
            x.insert (x.end(), rest.begin(), rest.end());
        }
        return x;
    };
    const double hz = dsp::midiNoteToHz (50);
    const auto held = play (Articulation::Pizzicato, false);
    const auto damped = play (Articulation::Pizzicato, true);
    const auto bartok = play (Articulation::BartokPizzicato, false);

    CHECK_NEAR (centsBetween (measureFundamental (slice (held, 0.0, 0.5), hz, kSampleRate), hz), 0.0, 3.0);
    CHECK (rms (held, 0.0, 0.1) > 3.0 * rms (held, 0.8, 1.2));  // it decays
    CHECK (rms (damped, 0.8, 1.2) < 0.5 * rms (held, 0.8, 1.2)); // finger lift damps
    CHECK (rms (bartok, 0.0, 0.05) > 1.5 * rms (held, 0.0, 0.05));
}

TEST ("Spiccato: a short bounced stroke; Note Length lengthens it; repeated notes vary")
{
    auto play = [] (float length, int repeats, std::vector<double>* peaks)
    {
        ResonaEngine engine;
        setup (engine, SectionId::Violas);
        auto st = engine.getArticulationSettings();
        st.spiccato.length = length;
        st.spiccato.humanize = 1.0f;
        engine.setArticulationSettings (st);
        engine.setSectionArticulation (static_cast<int> (SectionId::Violas), Articulation::Spiccato);
        std::vector<float> all;
        for (int r = 0; r < repeats; ++r)
        {
            engine.noteOn (1, 62, 0.8f);
            const auto x = renderMono (engine, 0.25);
            engine.noteOff (1, 62);
            if (peaks != nullptr)
                peaks->push_back (rms (x, 0.0, 0.25));
            all.insert (all.end(), x.begin(), x.end());
        }
        return all;
    };
    const auto shortStroke = play (0.0f, 1, nullptr);
    const auto longStroke = play (1.0f, 1, nullptr);
    // Most energy is in the stroke itself, the string then rings down.
    CHECK (rms (shortStroke, 0.0, 0.06) > 2.0 * rms (shortStroke, 0.18, 0.25));
    // A longer contact keeps more energy later in the note.
    CHECK (rms (longStroke, 0.08, 0.16) > 1.3 * rms (shortStroke, 0.08, 0.16));

    std::vector<double> peaks;
    play (0.4f, 8, &peaks);
    const auto [lo, hi] = std::minmax_element (peaks.begin(), peaks.end());
    CHECK (*hi > *lo * 1.03); // each repetition is different
    CHECK (*hi < *lo * 2.5);  // but stays musically consistent
}

TEST ("Staccato is shorter than Sustain")
{
    auto play = [] (Articulation a)
    {
        ResonaEngine engine;
        setup (engine, SectionId::Violins);
        engine.setSectionArticulation (static_cast<int> (SectionId::Violins), a);
        engine.noteOn (1, 76, 0.8f);
        return renderMono (engine, 0.6);
    };
    const auto stacc = play (Articulation::Staccato);
    const auto sus = play (Articulation::Sustain);
    CHECK (rms (stacc, 0.35, 0.6) < 0.3 * rms (sus, 0.35, 0.6));
}

TEST ("Harmonics: the written note sounds from a finger touch, without the string's fundamental")
{
    ResonaEngine engine;
    setup (engine, SectionId::Violins);
    engine.setSectionArticulation (static_cast<int> (SectionId::Violins), Articulation::Harmonics);
    engine.noteOn (1, 81, 0.8f); // A5 written
    const auto x = renderMono (engine, 1.5);
    const double hz = dsp::midiNoteToHz (81);
    // Measure at the true sounding frequency: a fixed-frequency analysis over
    // a long window would penalise even a few cents of offset.
    const double f = measureFundamental (x, hz, kSampleRate);
    const auto tail = slice (x, 0.5, 1.5);
    CHECK (harmonicAmplitude (tail, f, 1, kSampleRate) > 50.0 * harmonicAmplitude (tail, f * 0.5, 1, kSampleRate));
    // The intonation servo tunes the sounding harmonic.
    CHECK_NEAR (centsBetween (f, hz), 0.0, 1.0);
}

TEST ("Trill: both notes of the trill sound")
{
    ResonaEngine engine;
    setup (engine, SectionId::Violins);
    engine.setSectionArticulation (static_cast<int> (SectionId::Violins), Articulation::Trill);
    engine.noteOn (1, 76, 0.8f);
    const auto x = slice (renderMono (engine, 1.5), 0.3, 1.5);
    const double main = harmonicAmplitude (x, dsp::midiNoteToHz (76), 1, kSampleRate);
    const double upper = harmonicAmplitude (x, dsp::midiNoteToHz (78), 1, kSampleRate);
    CHECK (main > 0.001 && upper > 0.001);
    CHECK (upper > 0.3 * main && upper < 3.0 * main);
}

TEST ("Measured tremolo follows the tempo")
{
    ResonaEngine engine;
    setup (engine, SectionId::Cellos);
    auto st = engine.getArticulationSettings();
    st.tempoBpm = 120.0; // 16ths -> 8 strokes per second
    st.measuredDivision = TremoloDivision::Sixteenth;
    engine.setArticulationSettings (st);
    engine.setSectionArticulation (static_cast<int> (SectionId::Cellos), Articulation::MeasuredTremolo);
    engine.noteOn (1, 48, 0.8f);
    const auto x = renderMono (engine, 3.0);

    // Envelope (5 ms RMS) and its strongest modulation frequency.
    std::vector<float> env;
    const size_t hop = static_cast<size_t> (0.005 * kSampleRate);
    for (size_t i = static_cast<size_t> (0.5 * kSampleRate); i + hop < x.size(); i += hop)
    {
        double e = 0.0;
        for (size_t k = i; k < i + hop; ++k)
            e += x[k] * x[k];
        env.push_back (static_cast<float> (std::sqrt (e / hop)));
    }
    double mean = 0.0;
    for (float v : env) mean += v;
    mean /= static_cast<double> (env.size());
    for (auto& v : env) v -= static_cast<float> (mean);
    double bestHz = 0.0, best = 0.0;
    for (double f = 3.0; f <= 20.0; f += 0.25)
    {
        const double a = harmonicAmplitude (env, f, 1, 200.0);
        if (a > best) { best = a; bestHz = f; }
    }
    std::printf ("    tremolo modulation at %.2f Hz (expected 8)\n", bestHz);
    CHECK_NEAR (bestHz, 8.0, 0.75);
}

TEST ("Sul ponticello is brighter than sul tasto")
{
    auto play = [] (Articulation a)
    {
        ResonaEngine engine;
        setup (engine, SectionId::Cellos);
        engine.setSectionArticulation (static_cast<int> (SectionId::Cellos), a);
        engine.noteOn (1, 48, 0.8f);
        return slice (renderMono (engine, 1.5), 0.6, 1.5);
    };
    const double hz = dsp::midiNoteToHz (48);
    const double pont = centroid (play (Articulation::SulPonticello), hz);
    const double tasto = centroid (play (Articulation::SulTasto), hz);
    std::printf ("    centroid: ponticello %.2f, tasto %.2f harmonics\n", pont, tasto);
    CHECK (pont > 1.3 * tasto);
}

TEST ("Legato connects notes with a finger change: no new strings, no gap, arrives in tune")
{
    ResonaEngine engine;
    setup (engine, SectionId::Violas, true);
    engine.setSectionArticulation (static_cast<int> (SectionId::Violas), Articulation::Legato);
    auto& violas = engine.getSection (static_cast<int> (SectionId::Violas));
    engine.noteOn (1, 60, 0.8f);
    renderMono (engine, 0.6);
    const int strings = violas.getNumActiveVoices();
    engine.noteOn (1, 64, 0.8f);  // overlapping: legato step
    const auto during = renderMono (engine, 0.15);
    engine.noteOff (1, 60);       // old note-off must not end the line
    const auto after = renderMono (engine, 1.0);
    CHECK (violas.getNumActiveVoices() == strings);
    CHECK (rms (during, 0.0, 0.15) > 0.3 * rms (after, 0.5, 1.0)); // no gap
    const double hz = dsp::midiNoteToHz (64);
    CHECK (harmonicAmplitude (after, hz, 1, kSampleRate) > 5.0 * harmonicAmplitude (after, dsp::midiNoteToHz (60), 1, kSampleRate));
    engine.noteOff (1, 64);
    renderMono (engine, 4.0);
    CHECK (violas.getNumActiveVoices() == 0);
}

TEST ("Without auto legato, sustained chords stay chords")
{
    ResonaEngine engine;
    setup (engine, SectionId::Cellos);
    auto& cellos = engine.getSection (static_cast<int> (SectionId::Cellos));
    engine.noteOn (1, 48, 0.8f);
    renderMono (engine, 0.3);
    engine.noteOn (1, 55, 0.8f); // added later, overlapping
    renderMono (engine, 0.1);
    CHECK (cellos.getNumActiveVoices() == 2);
}

TEST ("Keyswitches and the articulation CC select articulations without sounding")
{
    ResonaEngine engine;
    setup (engine, SectionId::Violins);
    const auto& ks = engine.getArticulationSettings().keyswitchNotes;
    engine.noteOn (1, ks[static_cast<size_t> (Articulation::Spiccato)], 0.8f);
    CHECK (engine.getSectionArticulation (0) == Articulation::Spiccato);
    CHECK (engine.getTotalActiveVoices() == 0);

    const int cc = engine.getArticulationSettings().articulationCC;
    const int value = static_cast<int> (Articulation::Pizzicato) * 128 / kNumArticulations + 1;
    engine.controller (1, cc, value);
    CHECK (engine.getSectionArticulation (0) == Articulation::Pizzicato);
}

TEST ("Short-note detection: fast repetitions in Sustain become detache strokes")
{
    ResonaEngine engine;
    setup (engine, SectionId::Violins);
    auto& violins = engine.getSection (0);
    engine.noteOn (1, 72, 0.8f);
    renderMono (engine, 0.05);
    engine.noteOff (1, 72);
    engine.noteOn (1, 74, 0.8f); // 50 ms later
    renderMono (engine, 0.02);
    CHECK (violins.countVoicesWithArticulation (Articulation::Detache) >= 1);
}

TEST ("Live switch from sustain to sul ponticello on a held note is click-free and brightens")
{
    ResonaEngine engine;
    setup (engine, SectionId::Cellos);
    engine.noteOn (1, 48, 0.8f);
    const auto before = renderMono (engine, 1.2);
    engine.setSectionArticulation (static_cast<int> (SectionId::Cellos), Articulation::SulPonticello);
    const auto after = renderMono (engine, 1.2);
    CHECK (engine.getTotalActiveVoices() > 0);

    auto maxStep = [] (const std::vector<float>& x, size_t from, size_t to)
    {
        float m = 0.0f;
        for (size_t i = from + 1; i < to; ++i)
            m = std::max (m, std::abs (x[i] - x[i - 1]));
        return m;
    };
    std::vector<float> joined (before);
    joined.insert (joined.end(), after.begin(), after.end());
    const size_t sw = before.size();
    // A click would exceed both steady states; a brighter tone alone raises
    // the steady "after" level, so compare the transition against both.
    const float steady = std::max (maxStep (joined, sw - 24000, sw), maxStep (joined, sw + 24000, sw + 48000));
    CHECK (maxStep (joined, sw, sw + 4800) < 1.5f * steady);

    const double hz = dsp::midiNoteToHz (48);
    CHECK (centroid (slice (after, 0.6, 1.2), hz) > centroid (slice (before, 0.6, 1.2), hz));
}
