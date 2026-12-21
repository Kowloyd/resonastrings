#include "TestHarness.h"
#include "TestSignals.h"
#include "dsp/SpectralResidual.h"
#include "engine/StringVoice.h"
#include "engine/SectionDefinitions.h"

#include <vector>

using namespace resona;
using namespace resona::dsp;
using namespace resona::test;

namespace
{
constexpr double kSampleRate = 48000.0;

struct Layers
{
    std::vector<float> harmonic, noise;
};

/** Runs the residual alone with a steady control state. */
Layers runResidual (const ResidualControl& control, const ResidualSettings& settings, double seconds,
                    bool liftBowHalfway = false)
{
    SpectralResidual r;
    r.prepare (kSampleRate, 7u);
    r.noteOn (0.8f);
    Layers out;
    const auto total = static_cast<size_t> (seconds * kSampleRate);
    out.harmonic.resize (total);
    out.noise.resize (total);
    constexpr int block = 16;
    auto c = control;
    for (size_t pos = 0; pos < total; pos += block)
    {
        if (liftBowHalfway && pos >= total / 2)
            c.bowInContact = false;
        r.setControl (c, settings, block);
        for (size_t i = pos; i < std::min (total, pos + block); ++i)
            r.process (out.harmonic[i], out.noise[i]);
    }
    return out;
}

double rmsOf (const std::vector<float>& x, size_t from, size_t to)
{
    double e = 0.0;
    for (size_t i = from; i < to; ++i)
        e += x[i] * x[i];
    return std::sqrt (e / static_cast<double> (std::max<size_t> (1, to - from)));
}
}

TEST ("Residual: spectral tilt flattens from pp to ff")
{
    ResidualSettings s;
    const float ppRatio = SpectralResidual::partialEnvelope (8, 0.0f, 0.12f, s) / SpectralResidual::partialEnvelope (1, 0.0f, 0.12f, s);
    const float ffRatio = SpectralResidual::partialEnvelope (8, 1.0f, 0.12f, s) / SpectralResidual::partialEnvelope (1, 1.0f, 0.12f, s);
    CHECK (ffRatio > ppRatio * 1.5f);

    // Higher Dynamic Response widens the difference.
    ResidualSettings strong = s;
    strong.dynamicResponse = 1.0f;
    const float strongPp = SpectralResidual::partialEnvelope (8, 0.0f, 0.12f, strong) / SpectralResidual::partialEnvelope (1, 0.0f, 0.12f, strong);
    CHECK (strongPp < ppRatio);
}

TEST ("Residual: morph moves energy between warm and bright")
{
    ResidualSettings warm, neutral, bright;
    warm.spectralMorph = 0.0f;
    bright.spectralMorph = 1.0f;
    auto upperShare = [] (const ResidualSettings& s)
    {
        double upper = 0.0, total = 0.0;
        for (int k = 1; k <= 24; ++k)
        {
            const double a = SpectralResidual::partialEnvelope (k, 0.5f, 0.12f, s);
            total += a;
            if (k >= 6)
                upper += a;
        }
        return upper / total;
    };
    CHECK (upperShare (warm) < upperShare (neutral));
    CHECK (upperShare (bright) > upperShare (neutral));
}

TEST ("Residual: harmonic layer follows the physical RMS and sits exactly on pitch")
{
    ResidualControl c;
    c.frequencyHz = 330.0;
    c.physicalRms = 0.1f;
    ResidualSettings s;
    s.harmonicDetail = 0.0f; // no shimmer, for an exact level check
    const auto out = runResidual (c, s, 1.0);
    CHECK_NEAR (rmsOf (out.harmonic, out.harmonic.size() / 2, out.harmonic.size()), 0.1, 0.012);
    CHECK_NEAR (centsBetween (measureFundamental (out.harmonic, 330.0, kSampleRate), 330.0), 0.0, 0.5);
}

TEST ("Residual: no partials above Nyquist for high notes")
{
    ResidualControl c;
    c.frequencyHz = 4000.0;
    c.physicalRms = 0.1f;
    ResidualSettings s;
    s.harmonicDetail = 1.0f; // asks for 32 partials
    const auto out = runResidual (c, s, 0.5);
    // Only partials 1..5 fit below 0.45 * 48 kHz; partial 6 (24 kHz) must be absent.
    CHECK (harmonicAmplitude (out.harmonic, 4000.0, 5, kSampleRate) > 1.0e-4);
    double total = 0.0;
    for (int k = 1; k <= 5; ++k)
        total += harmonicAmplitude (out.harmonic, 4000.0, k, kSampleRate);
    CHECK (total > 0.05);
}

TEST ("Residual: low density concentrates noise at the harmonics")
{
    ResidualControl c;
    c.frequencyHz = 220.0;
    c.physicalRms = 0.1f;
    ResidualSettings narrow, diffuse;
    narrow.spectralDensity = 0.0f;
    diffuse.spectralDensity = 1.0f;
    narrow.attackResidual = diffuse.attackResidual = 0.0f;

    auto peakToValley = [] (const std::vector<float>& x)
    {
        // Energy at harmonics 2..4 vs halfway between them.
        double atHarmonics = 0.0, between = 0.0;
        for (int k = 2; k <= 4; ++k)
        {
            atHarmonics += harmonicAmplitude (x, 220.0, k, kSampleRate);
            between += harmonicAmplitude (x, 110.0, 2 * k + 1, kSampleRate); // (k + 0.5) * 220
        }
        return atHarmonics / (between + 1.0e-12);
    };
    const auto a = runResidual (c, narrow, 2.0);
    const auto b = runResidual (c, diffuse, 2.0);
    CHECK (peakToValley (a.noise) > peakToValley (b.noise));
}

TEST ("Residual: attack and release bursts")
{
    ResidualControl c;
    c.frequencyHz = 196.0;
    c.physicalRms = 0.1f;
    ResidualSettings s;
    s.sustainResidual = 0.05f;
    s.attackResidual = 1.0f;
    s.releaseResidual = 1.0f;
    const auto out = runResidual (c, s, 1.0, true);
    const size_t ms = static_cast<size_t> (kSampleRate / 1000.0);
    const double attack = rmsOf (out.noise, 0, 30 * ms);
    const double sustain = rmsOf (out.noise, 300 * ms, 480 * ms);
    const double release = rmsOf (out.noise, 500 * ms, 540 * ms);
    const double after = rmsOf (out.noise, 900 * ms, 1000 * ms);
    CHECK (attack > 2.0 * sustain);
    CHECK (release > 2.0 * after);
}

TEST ("Voice: modes cross-fade without clicks and Physical mode has no residual")
{
    const auto& def = getSectionDefinition (static_cast<int> (SectionId::Violas));
    SectionParameters p;
    p.stiffness = def.defaultStiffness;
    p.bowPosition = def.defaultBowPosition;
    p.soundMode = SoundMode::Physical;

    StringVoice v;
    v.prepare (kSampleRate, 3u);
    PerformerNote performer;
    performer.note = 62;
    v.startNote (performer);
    VoiceContext ctx;
    ctx.params = &p;
    ctx.dynamics = 0.6f;
    ctx.decayScale = def.decayScale;
    ctx.bowResponse = def.bowResponse;

    std::vector<float> dry (static_cast<size_t> (3.0 * kSampleRate), 0.0f), noise (dry.size(), 0.0f);
    std::vector<float> dryR (dry.size(), 0.0f), noiseR (dry.size(), 0.0f);
    constexpr int block = 128;
    double physicalNoise = 0.0;
    for (size_t pos = 0; pos < dry.size(); pos += block)
    {
        const double t = static_cast<double> (pos) / kSampleRate;
        p.soundMode = t < 1.0 ? SoundMode::Physical : (t < 2.0 ? SoundMode::Spectral : SoundMode::Hybrid);
        v.render (dry.data() + pos, dryR.data() + pos, noise.data() + pos, noiseR.data() + pos, block, ctx);
        if (t > 0.5 && t < 1.0)
            for (size_t i = pos; i < pos + block; ++i)
                physicalNoise += std::abs (noise[i]);
    }
    CHECK (physicalNoise == 0.0);

    // Largest sample-to-sample step around each switch vs typical steps.
    auto maxStep = [&] (size_t from, size_t to)
    {
        float m = 0.0f;
        for (size_t i = from + 1; i < to; ++i)
            m = std::max (m, std::abs ((dry[i] + noise[i]) - (dry[i - 1] + noise[i - 1])));
        return m;
    };
    const size_t s = static_cast<size_t> (kSampleRate);
    const float steady = maxStep (s / 2, s - 100);
    CHECK (maxStep (s - 100, s + 4800) < steady * 2.5f);
    CHECK (maxStep (2 * s - 100, 2 * s + 4800) < steady * 2.5f);

    // Spectral mode stays within ~3 dB of Physical mode level.
    const double physicalRms = rmsOf (dry, s / 2, s);
    const double spectralRms = rmsOf (dry, s + s / 2, 2 * s);
    std::printf ("    physical RMS %.4f, spectral RMS %.4f\n", physicalRms, spectralRms);
    CHECK (spectralRms > physicalRms * 0.7 && spectralRms < physicalRms * 1.42);
}

TEST ("Voice: harmonic layer is phase-locked, so the Physical Blend keeps its level for both bow directions")
{
    const auto& def = getSectionDefinition (static_cast<int> (SectionId::Cellos));
    for (bool downBow : { true, false })
    {
        double reference = 0.0;
        for (float blend : { 1.0f, 0.75f, 0.5f, 0.25f, 0.0f })
        {
            SectionParameters p;
            p.stiffness = def.defaultStiffness;
            p.bowPosition = def.defaultBowPosition;
            p.soundMode = SoundMode::Spectral;
            p.physicalBlend = blend;
            p.residualMix = 0.0f;
            p.residual.harmonicDetail = 0.0f;

            StringVoice v;
            v.prepare (kSampleRate, 11u);
            PerformerNote n;
            n.note = 50;
            n.downBow = downBow;
            v.startNote (n);
            VoiceContext ctx;
            ctx.params = &p;
            ctx.dynamics = 0.6f;
            ctx.decayScale = def.decayScale;
            ctx.bowResponse = def.bowResponse;

            const auto total = static_cast<size_t> (1.5 * kSampleRate);
            std::vector<float> l (total, 0.0f), r (total, 0.0f), nl (total, 0.0f), nr (total, 0.0f);
            for (size_t pos = 0; pos + 128 <= total; pos += 128)
                v.render (l.data() + pos, r.data() + pos, nl.data() + pos, nr.data() + pos, 128, ctx);

            const double level = rmsOf (l, total / 2, total);
            if (blend == 1.0f)
                reference = level;
            const double db = 20.0 * std::log10 (level / reference);
            if (std::abs (db) > 2.0)
                std::printf ("    %s-bow, blend %.2f: %.2f dB\n", downBow ? "down" : "up", blend, db);
            CHECK (std::abs (db) <= 2.0);
        }
    }
}
