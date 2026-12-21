#include "MasterBus.h"
#include "perf/PerformanceTypes.h"
#include <cmath>

namespace resona::mix
{
using dsp::clampValue;

void MasterBus::prepare (double sampleRate)
{
    sr = sampleRate;
    for (auto& d : delay)
        d.prepare (static_cast<int> (2.6 * sr));
    delayTime.prepare (sr, 0.12);
    for (auto& h : fbHighpass)
        h.setHighpass (sr, 150.0);
    detector.setBandpass (sr, 3200.0, 0.9);
    limiterDelay = static_cast<int> (0.0015 * sr);
    for (auto& d : limitDelay)
        d.prepare (limiterDelay + 8);
    reset();
}

void MasterBus::reset() noexcept
{
    for (auto& d : delay) d.reset();
    for (auto& d : limitDelay) d.reset();
    for (auto* g : { &low, &body, &presence, &air })
        for (auto& b : *g)
            b.reset();
    detector.reset();
    fbState[0] = fbState[1] = 0.0f;
    presenceEnv = 0.0f;
    rmsState = 0.0f;
    compGainDb = 0.0f;
    limitGain = 1.0f;
    holdPeak = 0.0f;
    holdCount = 0;
    delayTime.snapTo (delayTime.getTarget() > 0.0f ? delayTime.getTarget() : static_cast<float> (0.35 * sr));
}

void MasterBus::updateShaper (float dynamicPresenceDb) noexcept
{
    const auto& s = settings;
    const float presenceDb = s.shaperPresence + dynamicPresenceDb;
    if (std::abs (presenceDb - appliedPresence) < 0.05f)
        return;
    for (int c = 0; c < 2; ++c)
    {
        low[c].setLowShelf (sr, 120.0, s.shaperLow);
        body[c].setPeak (sr, 350.0, 0.9, s.shaperBody);
        presence[c].setPeak (sr, 3200.0, 1.0, presenceDb);
        air[c].setHighShelf (sr, 11000.0, s.shaperAir);
    }
    appliedPresence = presenceDb;
}

void MasterBus::setSettings (const MasterSettings& s, double tempo) noexcept
{
    const bool shaperChanged = s.shaperLow != settings.shaperLow || s.shaperBody != settings.shaperBody
                               || s.shaperAir != settings.shaperAir || s.shaperPresence != settings.shaperPresence;
    settings = s;
    bpm = clampValue (tempo, 20.0, 400.0);
    shaperActive = std::abs (s.shaperLow) > 0.05f || std::abs (s.shaperBody) > 0.05f || std::abs (s.shaperPresence) > 0.05f
                   || std::abs (s.shaperAir) > 0.05f || s.shaperTame > 0.0f;
    if (shaperChanged)
        appliedPresence = 999.0f;
    const double seconds = s.delaySync ? perf::divisionInQuarters (static_cast<perf::Division> (clampValue (s.delayDivision, 0, perf::kNumDivisions - 1))) * 60.0 / bpm
                                       : s.delayMs * 0.001;
    delayTime.setTarget (static_cast<float> (clampValue (seconds, 0.01, 2.5) * sr));
}

void MasterBus::process (float* left, float* right, int n) noexcept
{
    const auto& s = settings;

    // --- Delay --------------------------------------------------------------
    if (s.delayOn)
    {
        const float fb = clampValue (s.delayFeedback, 0.0f, 0.92f);
        const float mix = clampValue (s.delayMix, 0.0f, 1.0f);
        const float damp = static_cast<float> (1.0 - std::exp (-dsp::kTwoPi * (2000.0 + 14000.0 * (1.0 - s.delayTone)) / sr));
        for (int i = 0; i < n; ++i)
        {
            const float t = delayTime.next();
            float wl = delay[0].read (t), wr = delay[1].read (t);
            fbState[0] += (wl - fbState[0]) * damp;
            fbState[1] += (wr - fbState[1]) * damp;
            wl = fbHighpass[0].process (fbState[0]);
            wr = fbHighpass[1].process (fbState[1]);
            if (s.delayPingPong)
            {
                // Mono input into the left line; the repeats cross sides.
                delay[0].push (0.5f * (left[i] + right[i]) + fb * wr);
                delay[1].push (fb * wl);
            }
            else
            {
                delay[0].push (left[i] + fb * wl);
                delay[1].push (right[i] + fb * wr);
            }
            left[i] += mix * wl;
            right[i] += mix * wr;
        }
    }

    // --- Spectral shaper ------------------------------------------------------
    if (shaperActive)
    {
        // Dynamic presence control: when the 2-5 kHz band gets hot, pull it
        // down by up to 6 dB x Tame (a spectral de-harsher).
        float envPeak = presenceEnv;
        const float att = static_cast<float> (1.0 - std::exp (-1.0 / (0.005 * sr)));
        const float rel = static_cast<float> (1.0 - std::exp (-1.0 / (0.12 * sr)));
        for (int i = 0; i < n; ++i)
        {
            const float b = std::abs (detector.process (0.5f * (left[i] + right[i])));
            envPeak += (b - envPeak) * (b > envPeak ? att : rel);
        }
        presenceEnv = envPeak;
        const float levelDb = 20.0f * std::log10 (presenceEnv + 1.0e-9f);
        const float over = clampValue ((levelDb + 30.0f) / 12.0f, 0.0f, 1.0f);
        updateShaper (-6.0f * s.shaperTame * over);
        for (int i = 0; i < n; ++i)
        {
            left[i] = air[0].process (presence[0].process (body[0].process (low[0].process (left[i]))));
            right[i] = air[1].process (presence[1].process (body[1].process (low[1].process (right[i]))));
        }
    }

    // --- Compressor (stereo-linked RMS, soft knee) -------------------------------
    reductionDb = 0.0f;
    if (s.compOn)
    {
        const float rmsCoeff = static_cast<float> (1.0 - std::exp (-1.0 / (0.005 * sr)));
        const float attack = static_cast<float> (1.0 - std::exp (-1.0 / (std::max (0.1f, s.compAttackMs) * 0.001 * sr)));
        const float release = static_cast<float> (1.0 - std::exp (-1.0 / (std::max (5.0f, s.compReleaseMs) * 0.001 * sr)));
        const float ratio = std::max (1.0f, s.compRatio), knee = 6.0f;
        const float makeup = std::pow (10.0f, s.compMakeupDb / 20.0f);
        for (int i = 0; i < n; ++i)
        {
            const float x2 = 0.5f * (left[i] * left[i] + right[i] * right[i]);
            rmsState += (x2 - rmsState) * rmsCoeff;
            const float levelDb = 10.0f * std::log10 (rmsState + 1.0e-12f);
            const float over = levelDb - s.compThresholdDb;
            float target = 0.0f;
            if (over > knee * 0.5f)
                target = over * (1.0f / ratio - 1.0f);
            else if (over > -knee * 0.5f)
            {
                const float k = over + knee * 0.5f;
                target = (1.0f / ratio - 1.0f) * k * k / (2.0f * knee);
            }
            compGainDb += (target - compGainDb) * (target < compGainDb ? attack : release);
            const float gain = std::pow (10.0f, compGainDb / 20.0f) * makeup;
            left[i] *= gain;
            right[i] *= gain;
        }
        reductionDb = compGainDb;
    }

    // --- Look-ahead limiter --------------------------------------------------------
    if (s.limiterOn)
    {
        const float ceiling = std::pow (10.0f, clampValue (s.limiterCeilingDb, -12.0f, 0.0f) / 20.0f);
        const float attack = static_cast<float> (1.0 - std::exp (-4.0 / std::max (1, limiterDelay)));
        const float release = static_cast<float> (1.0 - std::exp (-1.0 / (std::max (5.0f, s.limiterReleaseMs) * 0.001 * sr)));
        float minGain = 1.0f;
        for (int i = 0; i < n; ++i)
        {
            const float p = std::max (std::abs (left[i]), std::abs (right[i]));
            // Hold the peak for the look-ahead time so the gain is down before it arrives.
            if (p >= holdPeak || holdCount <= 0)
            {
                holdPeak = p;
                holdCount = limiterDelay;
            }
            else
                --holdCount;
            const float target = holdPeak > ceiling ? ceiling / holdPeak : 1.0f;
            limitGain += (target - limitGain) * (target < limitGain ? attack : release);
            limitDelay[0].push (left[i]);
            limitDelay[1].push (right[i]);
            const float g = limitGain;
            left[i] = clampValue (limitDelay[0].readInt (limiterDelay + 1) * g, -ceiling, ceiling);
            right[i] = clampValue (limitDelay[1].readInt (limiterDelay + 1) * g, -ceiling, ceiling);
            minGain = std::min (minGain, g);
        }
        reductionDb = std::min (reductionDb, 20.0f * std::log10 (minGain));
    }
    else
    {
        // Same latency with the limiter off, so the host's delay compensation
        // never changes while playing.
        for (int i = 0; i < n; ++i)
        {
            limitDelay[0].push (left[i]);
            limitDelay[1].push (right[i]);
            left[i] = limitDelay[0].readInt (limiterDelay + 1);
            right[i] = limitDelay[1].readInt (limiterDelay + 1);
        }
    }
}
} // namespace resona::mix
