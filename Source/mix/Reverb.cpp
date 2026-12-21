#include "Reverb.h"
#include <cmath>

namespace resona::mix
{
using dsp::clampValue;

const Reverb::ModeShape& Reverb::shape (ReverbMode m) noexcept
{
    static const ModeShape room { 8, { 7.3f, 9.1f, 10.7f, 12.3f, 13.9f, 15.7f, 17.3f, 19.1f },
                                  2, { 1.3f, 2.9f }, 16, 2.0f, 28.0f, 0.9f, 0.04f, 0.0f, 0.1f };
    static const ModeShape chamber { 8, { 17.1f, 20.3f, 23.9f, 27.1f, 30.7f, 33.9f, 37.3f, 41.1f },
                                     4, { 2.1f, 3.7f, 5.3f, 7.9f }, 32, 4.0f, 70.0f, 0.75f, 0.25f, 2.5f, 0.3f };
    static const ModeShape hall { 16, { 29.3f, 33.1f, 37.9f, 41.3f, 45.7f, 50.3f, 54.1f, 58.9f, 63.7f, 68.3f, 72.1f, 77.9f, 82.3f, 87.1f, 91.9f, 97.3f },
                                  6, { 3.1f, 4.7f, 6.9f, 9.3f, 12.1f, 15.7f }, 10, 12.0f, 95.0f, 0.45f, 1.1f, 0.5f, 0.8f };
    switch (m)
    {
        case ReverbMode::Room: return room;
        case ReverbMode::LushHall: return hall;
        default: return chamber;
    }
}

void Reverb::prepare (double sampleRate)
{
    sr = sampleRate;
    for (auto& p : predelayLine)
        p.prepare (static_cast<int> (0.26 * sr));
    for (auto& ch : diffuser)
        for (auto& d : ch)
            d.prepare (static_cast<int> (0.025 * sr));
    earlyLine.prepare (static_cast<int> (0.16 * sr));
    for (auto& l : line)
        l.prepare (static_cast<int> (0.16 * sr));
    for (int i = 0; i < kMaxLines; ++i)
    {
        lfoRate[i] = 0.11f + 1.2f * static_cast<float> ((i * 7) % kMaxLines) / kMaxLines;
        lfoPhase[i] = 0.37 * i;
    }
    earlyGainS.prepare (sr, 0.05);
    lateGainS.prepare (sr, 0.05);
    configuredOnce = false;
    reset();
    configure();
}

void Reverb::reset() noexcept
{
    for (auto& p : predelayLine) p.reset();
    for (auto& ch : diffuser)
        for (auto& d : ch)
            d.reset();
    earlyLine.reset();
    for (auto& l : line) l.reset();
    for (int i = 0; i < kMaxLines; ++i)
        lpState[i] = bandLo[i] = bandHi[i] = randomWalk[i] = modNow[i] = modStep[i] = 0.0f;
    for (auto* g : { &inLowCut, &inHighCut, &outLowCut, &outHighCut, &warmth, &gritBand })
        for (auto& b : *g)
            b.reset();
    roughState = roughTarget = 0.0f;
    decorState[0] = decorState[1] = 0.0f;
}

void Reverb::configure() noexcept
{
    const auto& s = settings;
    const auto& sh = shape (s.mode);
    const bool modeChanged = ! configuredOnce || s.mode != configured.mode;
    const float scale = 0.55f + 0.9f * clampValue (s.size, 0.0f, 1.0f);
    const float msToSamples = static_cast<float> (sr * 0.001);

    numLines = sh.lines;
    const float decay = clampValue (s.decay, 0.1f, 30.0f);
    for (int i = 0; i < numLines; ++i)
    {
        lineLen[i] = sh.lineMs[i] * scale * msToSamples;
        lineGain[i] = static_cast<float> (std::pow (10.0, -3.0 * lineLen[i] / (decay * sr)));
    }
    for (int d = 0; d < sh.diffusers; ++d)
        diffuserLen[d] = std::max (2.0f, sh.diffuserMs[d] * scale * msToSamples);

    // Early reflections: a fixed, mode-specific pattern scaled by size.
    // GRIT adds a second, interleaved set (denser reflections).
    dsp::Random r (0x51a7u + static_cast<std::uint32_t> (s.mode) * 977u);
    numTaps = sh.earlyTaps;
    gritTaps = std::min (kMaxTaps - numTaps, 16);
    for (int k = 0; k < numTaps + gritTaps; ++k)
    {
        const bool extra = k >= numTaps;
        const float pos = extra ? (static_cast<float> (k - numTaps) + 0.5f) / static_cast<float> (gritTaps)
                                : (static_cast<float> (k) + 0.5f) / static_cast<float> (numTaps);
        const float t = sh.earlyMinMs + (sh.earlyMaxMs - sh.earlyMinMs) * std::pow (pos, 1.4f) * (1.0f + 0.15f * r.nextBipolar());
        const float g = sh.earlyLevel * (1.0f - 0.6f * pos) * (r.nextBipolar() < 0.0f ? -1.0f : 1.0f) * (extra ? 0.7f : 1.0f);
        const float p = 0.5f + 0.5f * r.nextBipolar();
        taps[k] = { std::max (1.0f, t * scale * msToSamples), g * std::cos (p * 1.5708f), g * std::sin (p * 1.5708f) };
    }

    // Tail colour per mode: the room is darkest at the top, the hall the most open.
    const float modeBright = s.mode == ReverbMode::Room ? 0.8f : (s.mode == ReverbMode::Chamber ? 0.7f : 0.95f);
    dampCoeff = clampValue ((1.0f - 0.85f * clampValue (s.damping, 0.0f, 1.0f)) * modeBright, 0.05f, 1.0f);
    modDepth = sh.modDepthMs * msToSamples * clampValue (s.modulation, 0.0f, 1.0f);
    diffCoeff = (0.25f + 0.5f * clampValue (s.diffusion, 0.0f, 1.0f)) * (sh.diffusers > 0 ? 1.0f : 0.0f);

    const double gritHz = 200.0 * std::pow (40.0, clampValue (s.gritTone, 0.0f, 1.0f));
    gritLo = static_cast<float> (1.0 - std::exp (-dsp::kTwoPi * 0.5 * gritHz / sr));
    gritHi = static_cast<float> (1.0 - std::exp (-dsp::kTwoPi * std::min (2.0 * gritHz, 0.4 * sr) / sr));
    for (int c = 0; c < 2; ++c)
    {
        inLowCut[c].setHighpass (sr, clampValue (s.lowCutHz, 20.0f, 1000.0f));
        inHighCut[c].setLowpass (sr, clampValue (s.highCutHz, 1000.0f, 20000.0f));
        outLowCut[c].setHighpass (sr, clampValue (s.lowCutHz, 20.0f, 1000.0f));
        outHighCut[c].setLowpass (sr, clampValue (s.highCutHz, 1000.0f, 20000.0f));
        warmth[c].setLowShelf (sr, 250.0, sh.warmthDb);
        gritBand[c].setBandpass (sr, gritHz, 0.8);
    }
    if (modeChanged)
        for (auto& l : line)
            l.reset(); // a different network: start clean rather than ring through the old one
    configured = settings;
    configuredOnce = true;
}

void Reverb::setSettings (const ReverbSettings& s) noexcept
{
    settings = s;
    const auto& c = configured;
    if (! configuredOnce || s.mode != c.mode || s.size != c.size || s.decay != c.decay || s.diffusion != c.diffusion
        || s.damping != c.damping || s.modulation != c.modulation || s.lowCutHz != c.lowCutHz || s.highCutHz != c.highCutHz
        || s.gritTone != c.gritTone)
        configure();
    const auto& sh = shape (s.mode);
    const float balance = clampValue (s.earlyLate, -1.0f, 1.0f);
    earlyGainS.setTarget (sh.earlyLevel * (1.0f - std::max (0.0f, balance)));
    lateGainS.setTarget (1.0f - std::max (0.0f, -balance));
}

void Reverb::process (const float* inL, const float* inR, float* outL, float* outR, int n) noexcept
{
    const auto& s = settings;
    const auto& sh = shape (s.mode);
    const float g = clampValue (s.grit, 0.0f, 1.0f);
    const float predelay = std::max (1.0f, clampValue (s.predelayMs, 0.0f, 250.0f) * static_cast<float> (sr * 0.001));
    const float injection = 0.6f / std::sqrt (static_cast<float> (numLines) / 8.0f);
    const float outScale = 0.9f / std::sqrt (static_cast<float> (numLines));
    const float householder = 2.0f / static_cast<float> (numLines);
    // Drives are calibrated for musical send levels (tail signals of -40 to
    // -20 dBFS), so GRIT is audible in use; tanh keeps every stage bounded.
    const float satDrive = 1.0f + 120.0f * g * g;
    const float tailDrive = 1.0f + 40.0f * g;
    const float compensation = 1.0f / (1.0f + 0.15f * g);
    const float width = clampValue (s.width, 0.0f, 1.5f);
    const int roughPeriod = std::max (1, static_cast<int> (sr / 55.0));
    const float roughCoeff = static_cast<float> (1.0 - std::exp (-1.0 / (0.002 * sr)));
    const float walkRate = 0.0005f + 0.01f * g;           // GRIT: irregular modulation
    const float diffOdd = -(diffCoeff + 0.2f * g);         // GRIT: grainier diffusion
    float y[kMaxLines];

    for (int i = 0; i < n; ++i)
    {
        // Input: band limits, pre-delay.
        float xl = inHighCut[0].process (inLowCut[0].process (inL[i]));
        float xr = inHighCut[1].process (inLowCut[1].process (inR[i]));
        predelayLine[0].push (xl);
        predelayLine[1].push (xr);
        xl = predelayLine[0].read (predelay);
        xr = predelayLine[1].read (predelay);

        // Early reflections (from the pre-delayed input).
        earlyLine.push (0.5f * (xl + xr));
        float el = 0.0f, er = 0.0f;
        const int activeTaps = numTaps + (g > 0.0f ? gritTaps : 0);
        for (int k = 0; k < activeTaps; ++k)
        {
            const float v = earlyLine.read (taps[k].delay) * (k >= numTaps ? g : 1.0f);
            el += v * taps[k].gainL;
            er += v * taps[k].gainR;
        }

        // Input diffusion.
        float dl = xl, dr = xr;
        for (int d = 0; d < sh.diffusers; ++d)
        {
            const float c = (d & 1) ? diffOdd : diffCoeff + 0.1f * g;
            const float vl = diffuser[0][d].read (diffuserLen[d]);
            const float vr = diffuser[1][d].read (diffuserLen[d] * 1.07f);
            const float yl = -c * dl + vl, yr = -c * dr + vr;
            diffuser[0][d].push (dl + c * yl);
            diffuser[1][d].push (dr + c * yr);
            dl = yl;
            dr = yr;
        }
        const float lateInL = dl + 0.3f * el, lateInR = dr + 0.3f * er;

        // Late tail: modulated delay lines -> damping -> GRIT saturation -> Householder.
        // Modulation is computed every 32 samples and interpolated (the
        // LFOs are below 2 Hz; this saves a sine per line per sample).
        if (--controlCounter <= 0)
        {
            controlCounter = kControlInterval;
            const double inc = dsp::kTwoPi * kControlInterval / sr;
            for (int k = 0; k < numLines; ++k)
            {
                lfoPhase[k] += inc * lfoRate[k];
                if (lfoPhase[k] > dsp::kTwoPi)
                    lfoPhase[k] -= dsp::kTwoPi;
                randomWalk[k] = clampValue (randomWalk[k] + walkRate * 5.6f * random.nextBipolar(), -1.0f, 1.0f) * 0.984f;
                const float target = modDepth * (static_cast<float> (std::sin (lfoPhase[k])) + 0.6f * randomWalk[k])
                                     + g * 0.3f * static_cast<float> (sr * 0.001) * randomWalk[k];
                modStep[k] = (target - modNow[k]) / kControlInterval;
            }
        }
        float sum = 0.0f;
        for (int k = 0; k < numLines; ++k)
        {
            modNow[k] += modStep[k];
            const float mod = modNow[k];
            const float raw = line[k].read (lineLen[k] + mod + 2.0f);
            lpState[k] += (raw - lpState[k]) * dampCoeff;
            float v = lpState[k] * lineGain[k];
            if (g > 0.0f)
            {
                bandLo[k] += (v - bandLo[k]) * gritLo;
                bandHi[k] += (v - bandHi[k]) * gritHi;
                const float band = bandHi[k] - bandLo[k];
                v += std::tanh (band * satDrive) / satDrive - band;
            }
            y[k] = v;
            sum += v;
        }
        sum *= householder;
        float lateL = 0.0f, lateR = 0.0f;
        for (int k = 0; k < numLines; ++k)
        {
            const float inj = ((k & 1) ? lateInR : lateInL) * injection * (((k >> 1) & 1) ? -1.0f : 1.0f);
            line[k].push (y[k] - sum + inj);
            lateL += y[k] * ((k & 2) ? -1.0f : 1.0f);
            lateR += y[k] * ((k & 1) ? -1.0f : 1.0f);
        }
        lateL *= outScale;
        lateR *= outScale;

        // GRIT on the tail: band-focused distortion and spectral roughness.
        if (g > 0.0f)
        {
            if (--roughCounter <= 0)
            {
                roughCounter = roughPeriod;
                roughTarget = random.nextBipolar();
            }
            roughState += (roughTarget - roughState) * roughCoeff;
            const float am = 0.9f * g * roughState;
            float* lr[2] = { &lateL, &lateR };
            for (int c = 0; c < 2; ++c)
            {
                const float band = gritBand[c].process (*lr[c]);
                const float t = std::tanh (band * tailDrive);
                const float shaped = (t + 0.25f * t * t) / tailDrive;
                *lr[c] += g * 1.2f * (shaped - band) + band * am;
            }
        }

        // Output decorrelation (wide modes) and width.
        decorState[1] += (lateR - decorState[1]) * (1.0f - 0.5f * sh.outputDecorrelation);
        lateR = lateR + (decorState[1] - lateR) * sh.outputDecorrelation * 0.5f;
        lateL = warmth[0].process (lateL);
        lateR = warmth[1].process (lateR);

        float wl = el * earlyGainS.next() + lateL * lateGainS.getCurrent();
        float wr = er * earlyGainS.getCurrent() + lateR * lateGainS.next();
        const float mid = 0.5f * (wl + wr), side = 0.5f * (wl - wr) * width;
        wl = outHighCut[0].process (outLowCut[0].process (mid + side)) * compensation;
        wr = outHighCut[1].process (outLowCut[1].process (mid - side)) * compensation;
        outL[i] += dsp::safetySoftClip (wl);
        outR[i] += dsp::safetySoftClip (wr);
    }
}
} // namespace resona::mix
