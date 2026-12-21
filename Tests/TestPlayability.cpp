#include "TestHarness.h"
#include "TestSignals.h"
#include "engine/SectionDefinitions.h"
#include "engine/StringVoice.h"
#include "dsp/DspMath.h"

#include <vector>

using namespace resona;
using namespace resona::test;

namespace
{
constexpr double kSampleRate = 48000.0;

SectionParameters defaultsFor (int section)
{
    const auto& def = getSectionDefinition (section);
    SectionParameters p;
    p.pan = def.defaultPan;
    p.stiffness = def.defaultStiffness;
    p.bowPosition = def.defaultBowPosition;
    p.soundMode = SoundMode::Physical; // playability concerns the physical model
    p.vibrato.depthCents = 0.0f;       // vibrato is tested separately
    p.vibrato.timbreVibrato = 0.0f;
    return p;
}

std::vector<float> playNote (int section, const SectionParameters& params, int note, float dynamics, double seconds)
{
    StringVoice voice;
    voice.prepare (kSampleRate, 1234u);
    PerformerNote performer;
    performer.note = note;
    performer.velocity = 0.8f;
    voice.startNote (performer);

    VoiceContext ctx;
    ctx.params = &params;
    ctx.dynamics = dynamics;
    ctx.decayScale = getSectionDefinition (section).decayScale;
    ctx.bowResponse = getSectionDefinition (section).bowResponse;

    const auto total = static_cast<size_t> (seconds * kSampleRate);
    std::vector<float> left (total, 0.0f), right (total, 0.0f), noiseL (total, 0.0f), noiseR (total, 0.0f);
    constexpr int block = 256;
    for (size_t pos = 0; pos < total; pos += block)
        voice.render (left.data() + pos, right.data() + pos, noiseL.data() + pos, noiseR.data() + pos,
                      static_cast<int> (std::min<size_t> (block, total - pos)), ctx);
    // Centre seat: equal-power gains of 0.707 per side; fold back to mono.
    std::vector<float> out (total);
    for (size_t i = 0; i < total; ++i)
        out[i] = (left[i] + right[i]) * 0.70710678f;
    return out;
}
}

// Playability: through the real dynamics mapping, every section must stay in
// stable Helmholtz motion and in tune across its register from pp to ff.
// This guards against the "whistling"/octave flips and choked notes that a
// bowed-string model produces outside the Schelleng bow-force window.
TEST ("Playability: every section speaks cleanly and in tune from pp to ff")
{
    for (int section = 0; section < kNumSections; ++section)
    {
        const auto& def = getSectionDefinition (section);
        const auto params = defaultsFor (section);
        const int span = def.highestNote - def.lowestNote;
        for (int note : { def.lowestNote, def.lowestNote + span / 2, def.highestNote - 3 })
            for (float dyn : { 0.05f, 0.5f, 1.0f })
            {
                const auto out = playNote (section, params, note, dyn, 1.6);
                const double hz = dsp::midiNoteToHz (note);
                const bool clean = isHelmholtz (out, hz, kSampleRate);
                const double error = clean ? centsBetween (measureFundamental (out, hz, kSampleRate), hz) : 0.0;
                if (! clean || std::abs (error) > 4.0)
                    std::printf ("    %s note %d dyn %.2f: %s, %.2f cents\n", def.name, note, dyn,
                                 clean ? "clean" : "NOT CLEAN", error);
                CHECK (clean);
                CHECK (std::abs (error) <= 4.0);
            }
    }
}

TEST ("Playability: single knob extremes keep a mid-register note clean")
{
    struct Extreme { const char* name; float SectionParameters::* field; float value; };
    const Extreme extremes[] = {
        { "pressure 0", &SectionParameters::bowPressure, 0.0f }, { "pressure 1", &SectionParameters::bowPressure, 1.0f },
        { "speed 0", &SectionParameters::bowSpeed, 0.0f },       { "speed 1", &SectionParameters::bowSpeed, 1.0f },
        { "rosin 0", &SectionParameters::bowFriction, 0.0f },    { "rosin 1", &SectionParameters::bowFriction, 1.0f },
        { "position 9%", &SectionParameters::bowPosition, 0.09f }, { "position 12%", &SectionParameters::bowPosition, 0.12f },
    };

    const int section = static_cast<int> (SectionId::Violas);
    for (const auto& e : extremes)
        for (float dyn : { 0.1f, 0.9f })
        {
            auto params = defaultsFor (section);
            params.*(e.field) = e.value;
            const auto out = playNote (section, params, 62, dyn, 1.6);
            const bool clean = isHelmholtz (out, dsp::midiNoteToHz (62), kSampleRate);
            if (! clean)
                std::printf ("    %s, dyn %.1f: NOT CLEAN\n", e.name, dyn);
            CHECK (clean);
        }
}

TEST ("Playability: ff is louder and brighter than pp through the voice mapping")
{
    const int section = static_cast<int> (SectionId::Cellos);
    const auto params = defaultsFor (section);
    const double hz = dsp::midiNoteToHz (50);
    const auto pp = playNote (section, params, 50, 0.05f, 1.2);
    const auto ff = playNote (section, params, 50, 1.0f, 1.2);

    // Spectral centroid over the harmonic series up to ~10 kHz, in
    // harmonic numbers. The ff/pp difference sits mostly above harmonic 20
    // (bow-force corner rounding), so the whole series has to be included.
    auto centroid = [hz] (const std::vector<float>& x)
    {
        double weighted = 0.0, total = 0.0;
        for (int k = 1; k * hz < 10000.0; ++k)
        {
            const double a = harmonicAmplitude (x, hz, k, kSampleRate);
            weighted += k * a;
            total += a;
        }
        return weighted / total;
    };
    const double ppCentroid = centroid (pp), ffCentroid = centroid (ff);
    std::printf ("    spectral centroid: pp %.2f, ff %.2f harmonics\n", ppCentroid, ffCentroid);

    CHECK (harmonicAmplitude (ff, hz, 1, kSampleRate) > 2.0 * harmonicAmplitude (pp, hz, 1, kSampleRate));
    CHECK (ffCentroid > ppCentroid * 1.1);
}
