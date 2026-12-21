#include "SectionStrip.h"
#include <cmath>

namespace resona::mix
{
using dsp::clampValue;

namespace
{
    constexpr float kResonances[kNumSections][2] = { { 290.0f, 470.0f }, { 230.0f, 380.0f }, { 110.0f, 210.0f }, { 65.0f, 120.0f } };

    /** log(cosh(x)), the antiderivative of tanh, without overflow. */
    inline float logCosh (float x) noexcept
    {
        const float a = std::abs (x);
        return a + std::log1p (std::exp (-2.0f * a)) - 0.6931471805599453f;
    }

    inline float allpass (float x, std::array<float, 2>& st, float a) noexcept
    {
        const float y = -a * x + st[0] + a * st[1];
        st[0] = x;
        st[1] = y;
        return y;
    }
}

void SectionStrip::prepare (double sampleRate, int sectionIndex)
{
    sr = sampleRate;
    section = clampValue (sectionIndex, 0, kNumSections - 1);
    resonanceHz[0] = kResonances[section][0];
    resonanceHz[1] = kResonances[section][1];
    for (auto& d : ensembleDelay)
        d.prepare (static_cast<int> (0.05 * sr));
    for (auto& d : stageDelay)
        d.prepare (static_cast<int> (0.16 * sr));
    for (auto& dc : satDc)
        dc.prepare (sr);
    widenerHp.setHighpass (sr, 300.0);
    gain.prepare (sr, 0.01);
    directGain.prepare (sr, 0.03);
    sendGain.prepare (sr, 0.03);
    widthSmoother.prepare (sr, 0.03);
    earlyGain.prepare (sr, 0.03);
    predelay.prepare (sr, 0.15);
    coefficientsValid = false;
    reset();
    setSettings (settings, false);
    for (auto* sm : { &gain, &directGain, &sendGain, &widthSmoother, &earlyGain, &predelay })
        sm->snapTo (sm->getTarget());
}

void SectionStrip::reset() noexcept
{
    for (auto* group : { &lowCut, &lowShelf, &mid, &highShelf, &res1, &res2, &satPre, &satPost })
        for (auto& b : *group)
            b.reset();
    for (auto& d : ensembleDelay) d.reset();
    for (auto& d : stageDelay) d.reset();
    for (auto& dc : satDc) dc.reset();
    widenerHp.reset();
    apState = {};
    satPrev[0] = satPrev[1] = 0.0f;
    airState[0] = airState[1] = erState[0] = erState[1] = 0.0f;
    gain.snapTo (1.0f);
    peak = 0.0f;
}

void SectionStrip::updateFilters() noexcept
{
    const auto& s = settings;
    eqActive = s.lowCutHz > 20.5f || std::abs (s.lowDb) > 0.05f || std::abs (s.midDb) > 0.05f || std::abs (s.highDb) > 0.05f;
    resActive = std::abs (s.resonance) > 0.01f;
    for (int c = 0; c < 2; ++c)
    {
        lowCut[c].setHighpass (sr, clampValue (s.lowCutHz, 20.0f, 400.0f));
        lowShelf[c].setLowShelf (sr, 180.0, s.lowDb);
        mid[c].setPeak (sr, clampValue (s.midHz, 200.0f, 8000.0f), 0.8, s.midDb);
        highShelf[c].setHighShelf (sr, 6000.0, s.highDb);
        // Body resonances: narrow peaks, +-9 dB, moved by Resonance Focus.
        const double focus = clampValue (s.resonanceFocus, 0.7f, 1.4f);
        res1[c].setPeak (sr, resonanceHz[0] * focus, 4.0, 9.0 * s.resonance);
        res2[c].setPeak (sr, resonanceHz[1] * focus, 3.0, 7.0 * s.resonance);
        // Saturation tone: tilt before the shaper, the opposite tilt after it.
        const double tilt = 8.0 * (s.saturationTone - 0.5);
        satPre[c].setHighShelf (sr, 1500.0, tilt);
        satPost[c].setHighShelf (sr, 1500.0, -0.6 * tilt);
    }
    // Air absorption: farther and deeper sections lose highs.
    const double cutoff = 20000.0 * (1.0 - 0.6 * s.depth) * (1.0 - 0.55 * s.distance);
    airCoeff = s.depth < 0.005f && s.distance < 0.005f ? 1.0f
                                                       : static_cast<float> (1.0 - std::exp (-dsp::kTwoPi * std::max (2000.0, cutoff) / sr));
    updateReflections();
    applied = settings;
    coefficientsValid = true;
}

void SectionStrip::updateReflections() noexcept
{
    // Image sources in a 24 m wide hall with a 12 m ceiling. The section sits
    // at x = pan * 8 m, 6..16 m in front of the listener (depth).
    const float x = clampValue (settings.pan, -1.0f, 1.0f) * 8.0f;
    const float y = 6.0f + 10.0f * clampValue (settings.depth, 0.0f, 1.0f);
    const float direct = std::sqrt (x * x + y * y);
    struct Image { float ix, iy, dz, gain; };
    const Image images[8] = {
        { -24.0f - x, y, 0.0f, 0.75f }, { 24.0f - x, y, 0.0f, 0.75f },          // side walls
        { x, 40.0f - y, 0.0f, 0.7f },                                          // stage back wall
        { x, y, 2.4f, 0.6f },                                                  // floor
        { x, y, 21.6f, 0.65f },                                                // ceiling
        { x, -12.0f - y, 0.0f, 0.55f },                                        // wall behind the listener
        { -24.0f - x, 40.0f - y, 0.0f, 0.5f }, { 24.0f - x, 40.0f - y, 0.0f, 0.5f }, // corners
    };
    for (size_t i = 0; i < taps.size(); ++i)
    {
        const auto& im = images[i];
        const float horizontal = std::sqrt (im.ix * im.ix + im.iy * im.iy);
        const float path = std::sqrt (horizontal * horizontal + im.dz * im.dz);
        const float angle = clampValue (im.ix / std::max (1.0f, horizontal), -1.0f, 1.0f); // -1 left .. +1 right
        const float p = (angle + 1.0f) * 0.25f * static_cast<float> (dsp::kPi);
        const float g = im.gain * direct / path;
        taps[i] = { static_cast<float> ((path - direct) / 343.0 * sr), g * std::cos (p), g * std::sin (p) };
    }
}

void SectionStrip::setSettings (const StripSettings& s, bool soloedOut) noexcept
{
    settings = s;
    const bool changed = ! coefficientsValid || s.lowCutHz != applied.lowCutHz || s.lowDb != applied.lowDb || s.midHz != applied.midHz
                         || s.midDb != applied.midDb || s.highDb != applied.highDb || s.resonance != applied.resonance
                         || s.resonanceFocus != applied.resonanceFocus || s.saturationTone != applied.saturationTone
                         || s.depth != applied.depth || s.distance != applied.distance || s.pan != applied.pan;
    if (changed)
        updateFilters();

    gain.setTarget (s.mute || soloedOut ? 0.0f : 1.0f);
    const float distanceGain = 1.0f / (1.0f + 2.5f * clampValue (s.distance, 0.0f, 1.0f));
    directGain.setTarget (clampValue (s.direct, 0.0f, 1.0f) * distanceGain * (1.0f - 0.3f * clampValue (s.depth, 0.0f, 1.0f)));
    sendGain.setTarget (clampValue (s.reverbSend, 0.0f, 1.0f) * (1.0f + 0.8f * clampValue (s.distance, 0.0f, 1.0f)));
    widthSmoother.setTarget (clampValue (s.stageWidth, 0.0f, 1.5f));
    earlyGain.setTarget (0.6f * clampValue (s.early, 0.0f, 1.0f));
    predelay.setTarget (static_cast<float> ((0.010 * s.depth + 0.008 * s.distance) * sr) + 1.0f);
}

float SectionStrip::saturate (float x, float& previous) noexcept
{
    const float d = x - previous;
    const float y = std::abs (d) > 1.0e-5f ? (logCosh (x) - logCosh (previous)) / d : std::tanh (0.5f * (x + previous));
    previous = x;
    return y;
}

void SectionStrip::process (float* left, float* right, float* sendLeft, float* sendRight, int n) noexcept
{
    // CPU: a silent section costs nothing once its delays (stage, ensemble,
    // reflections: < 0.25 s) have emptied.
    float inPeak = 0.0f;
    for (int i = 0; i < n; ++i)
        inPeak = std::max (inPeak, std::max (std::abs (left[i]), std::abs (right[i])));
    if (inPeak < 1.0e-9f)
    {
        idleSamples += n;
        if (idleSamples > static_cast<int> (0.25 * sr))
        {
            peak = 0.0f;
            return;
        }
    }
    else
        idleSamples = 0;

    const auto& s = settings;
    const bool fx = ! s.fxBypass;
    const float drive = clampValue (s.saturation, 0.0f, 1.0f);
    const float g = 1.0f + 15.0f * std::pow (drive, 1.5f);
    const float satNorm = 1.0f / std::pow (g, 0.75f);
    const float satWet = clampValue (drive * 4.0f, 0.0f, 1.0f);
    const float bias = 0.15f * drive;
    const float ens = clampValue (s.ensemble, 0.0f, 1.0f);
    const float wid = clampValue (s.widener, 0.0f, 1.0f);
    const double ensInc = dsp::kTwoPi * 0.31 / sr;
    float blockPeak = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        float io[2] = { left[i], right[i] };
        if (fx)
        {
            for (int c = 0; c < 2; ++c)
            {
                float v = io[c];
                if (eqActive)
                    v = highShelf[c].process (mid[c].process (lowShelf[c].process (lowCut[c].process (v))));
                if (resActive)
                    v = res2[c].process (res1[c].process (v));
                if (drive > 0.0f)
                {
                    const float pre = satPre[c].process (v);
                    const float shaped = satDc[c].process (saturate (g * pre + bias, satPrev[c]) - std::tanh (bias)) * satNorm;
                    v = v + (satPost[c].process (shaped) - v) * satWet;
                }
                io[c] = v;
            }
            if (ens > 0.0f)
            {
                // Two slowly modulated voices per side, a few ms apart: the
                // thickening of extra desks, not a chorus wobble.
                ensemblePhase += ensInc;
                if (ensemblePhase > dsp::kTwoPi)
                    ensemblePhase -= dsp::kTwoPi;
                const float msToS = static_cast<float> (sr * 0.001);
                for (int c = 0; c < 2; ++c)
                {
                    ensembleDelay[c].push (io[c]);
                    const double ph = ensemblePhase + c * 1.7;
                    const float d1 = (9.0f + 2.5f * ens * static_cast<float> (std::sin (ph))) * msToS;
                    const float d2 = (14.0f + 3.0f * ens * static_cast<float> (std::sin (1.52 * ph + 2.1))) * msToS;
                    const float wet = 0.5f * (ensembleDelay[c].read (d1) + ensembleDelay[c].read (d2));
                    io[c] = io[c] * (1.0f - 0.35f * ens) + wet * 0.55f * ens;
                }
            }
            if (wid > 0.0f)
            {
                const float mono = 0.5f * (io[0] + io[1]);
                // Two all-pass chains with very different phase curves: their
                // difference is a decorrelated side signal (no comb filtering
                // in mono, since it cancels in L+R).
                const float a = allpass (allpass (mono, apState[0], 0.65f), apState[1], 0.75f);
                const float b = allpass (allpass (mono, apState[2], -0.5f), apState[3], -0.3f);
                const float add = widenerHp.process (0.5f * (a - b)) * wid;
                io[0] += add;
                io[1] -= add;
            }
        }

        // Stage: image width.
        const float w = widthSmoother.next();
        const float m = 0.5f * (io[0] + io[1]), sd = 0.5f * (io[0] - io[1]) * w;
        stageDelay[0].push (m + sd);
        stageDelay[1].push (m - sd);

        // Distance / depth: arrival delay and air absorption.
        const float pd = predelay.next();
        float dl = stageDelay[0].read (pd), dr = stageDelay[1].read (pd);
        airState[0] += (dl - airState[0]) * airCoeff;
        airState[1] += (dr - airState[1]) * airCoeff;
        dl = airState[0];
        dr = airState[1];

        // Early reflections from the section's place in the hall.
        float el = 0.0f, er = 0.0f;
        const float eg = earlyGain.next();
        if (eg > 1.0e-4f)
        {
            for (const auto& t : taps)
            {
                const float v = 0.5f * (stageDelay[0].read (pd + t.delay) + stageDelay[1].read (pd + t.delay));
                el += v * t.gainL;
                er += v * t.gainR;
            }
            erState[0] += (el - erState[0]) * 0.45f; // wall absorption
            erState[1] += (er - erState[1]) * 0.45f;
            el = erState[0] * eg;
            er = erState[1] * eg;
        }

        const float cg = gain.next();
        const float dg = directGain.next() * cg;
        const float sg = sendGain.next() * cg;
        left[i] = dl * dg + el * cg;
        right[i] = dr * dg + er * cg;
        sendLeft[i] += (dl + el) * sg;
        sendRight[i] += (dr + er) * sg;
        blockPeak = std::max (blockPeak, std::max (std::abs (left[i]), std::abs (right[i])));
    }
    peak = blockPeak;
}
} // namespace resona::mix
