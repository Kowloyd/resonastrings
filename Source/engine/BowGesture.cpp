#include "BowGesture.h"

namespace resona
{
using namespace dsp;

namespace
{
    /** sin(pi * x) for x in [0, 1], never negative. With float pi slightly
        above the true pi, sin() can return a tiny negative value near x = 1,
        and pow() of a negative base is NaN, which would poison the string. */
    float halfSine (float x) noexcept
    {
        return std::max (0.0f, std::sin (static_cast<float> (kPi) * clampValue (x, 0.0f, 1.0f)));
    }
}

float BowGesture::shape (float x, float curve) noexcept
{
    x = clampValue (x, 0.0f, 1.0f);
    const float k = 1.0f + 3.0f * std::abs (clampValue (curve, -1.0f, 1.0f));
    return curve >= 0.0f ? 1.0f - std::pow (1.0f - x, k) : std::pow (x, k);
}

void BowGesture::prepare (double newSampleRate) noexcept
{
    sampleRate = newSampleRate;
}

BowGesture::Modifiers BowGesture::modifiersFor (Articulation a) noexcept
{
    Modifiers m;
    switch (a)
    {
        case Articulation::SulPonticello:
            // At the stable edge near the bridge with a much brighter loop and
            // a lighter, glassy bow.
            m.position = 0.09f; m.lossMul = 4.0f; m.pressureMul = 0.85f; m.morph = 0.4f; m.noise = 1.6f;
            break;
        case Articulation::SulTasto:
            // Over the fingerboard: darker, lighter and slower, airy.
            m.position = 0.125f; m.lossMul = 0.4f; m.pressureMul = 0.8f; m.speedMul = 0.9f; m.morph = -0.35f; m.noise = 1.2f;
            break;
        case Articulation::Harmonics:
            // Light finger at the octave node, light bow (see BowedString).
            m.touch = 0.5f; m.pressureMul = 0.55f; m.speedMul = 0.9f; m.morph = -0.2f; m.noise = 0.8f;
            break;
        case Articulation::FlutterBow:
            m.position = 0.125f; m.lossMul = 0.7f; m.pressureMul = 0.6f; m.speedMul = 0.7f; m.noise = 1.8f; m.morph = -0.15f;
            break;
        case Articulation::UnmeasuredTremolo:
            m.pressureMul = 0.85f;
            break;
        default:
            break;
    }
    return m;
}

float BowGesture::tremoloRate (const ArticulationSettings& settings) const noexcept
{
    switch (art)
    {
        case Articulation::Tremolo:           return settings.tremoloRateHz * startInfo.rateScale;
        case Articulation::MeasuredTremolo:   return static_cast<float> (articulation::measuredTremoloRate (settings.measuredDivision, settings.tempoBpm));
        // As fast as each player can: ~19 Hz with a strong individual
        // tendency (rateScale^3: about +-18 %) and per-stroke irregularity.
        case Articulation::UnmeasuredTremolo: return 19.0f * std::pow (startInfo.rateScale, 3.0f) * strokeRateJitter;
        case Articulation::FlutterBow:        return 21.0f * startInfo.rateScale * strokeRateJitter;
        default:                              return 0.0f;
    }
}

GestureEvents BowGesture::start (const GestureStart& s, const ArticulationSettings& settings) noexcept
{
    GestureEvents ev;
    startInfo = s;
    art = s.articulation;
    random.setSeed (s.seed);
    time = 0.0;
    released = false;
    shortStroke = false;
    releaseTime = 0.0;
    fingerDip = 0.0f;
    strokePhase = 0.0;
    trillPhase = 0.0;
    trillUpper = false;
    strokeRateJitter = 1.0f;
    accent = 0.0f;

    const float v = clampValue (s.velocity, 0.0f, 1.0f);
    const float dyn = clampValue (s.dynamics, 0.0f, 1.0f);

    // Velocity sets attack speed: soft notes swell in (~180 ms), hard notes
    // bite (~25 ms); each performer is a little faster or slower.
    const float naturalAttack = lerp (0.18f, 0.025f, v);
    // Section ADSR: the bow's acceleration time blends from the natural
    // attack toward the envelope attack (Envelope Amount); velocity
    // sensitivity makes harder notes faster.
    const auto& env = s.envelope;
    const float amount = env.effectiveAmount();
    const float envelopeAttack = env.attackMs * 0.001f * lerp (1.0f, lerp (1.6f, 0.4f, v), env.velocitySensitivity);
    attackSeconds = std::max (0.004f, lerp (naturalAttack, envelopeAttack, amount)) * std::max (0.2f, s.attackScale);
    releaseDuration = 0.08f;
    startLevel = clampValue (s.startLevel, 0.0f, 1.0f);
    envelopeTime = 0.0;
    envelopeStartLevel = startLevel;
    lastLevel = startLevel;

    target = modifiersFor (art);
    current = target; // a new stroke starts with its own colour immediately

    switch (art)
    {
        case Articulation::Detache:
            attackSeconds *= 0.6f; accent = 0.12f; accentDecay = 0.08f; releaseDuration = 0.05f;
            break;
        case Articulation::Tenuto:
            attackSeconds *= 1.3f; releaseDuration = 0.15f;
            break;
        case Articulation::Portato:
            attackSeconds *= 0.9f; releaseDuration = 0.1f;
            break;
        case Articulation::Marcato:
            attackSeconds = 0.012f; accent = 0.35f; accentDecay = 0.15f; releaseDuration = 0.06f;
            break;
        case Articulation::Harmonics:
            attackSeconds *= 1.2f;
            break;
        case Articulation::Staccato:
            attackSeconds = 0.015f * (1.2f - 0.6f * v);
            accent = 0.15f; accentDecay = 0.05f;
            strokeLength = 0.09f + 0.04f * (1.0f - v);
            ringDecay = 0.25f;
            break;
        case Articulation::Spiccato:
        {
            const auto& sp = settings.spiccato;
            const float h = sp.humanize;
            // Contact time 20..150 ms, intensity, sharpness of the landing,
            // with per-note randomness (humanize) and the section's slow
            // drift (performance variation).
            strokeLength = (0.02f + 0.13f * sp.length) * (1.0f + 0.15f * h * random.nextBipolar()) * (1.0f + s.spiccatoDrift * 0.6f);
            intensity = (0.6f + 0.8f * sp.intensity) * (1.0f + 0.12f * h * random.nextBipolar()) * (1.0f + s.spiccatoDrift);
            sharpness = lerp (2.0f, 0.5f, sp.attack);
            bounceLevel = sp.bounce;
            ringDecay = (0.08f + 0.5f * sp.release) * (1.0f + 0.1f * h * random.nextBipolar());
            break;
        }
        case Articulation::Pizzicato:
        case Articulation::BartokPizzicato:
        case Articulation::ColLegno:
        {
            // Pulse amplitude: harder plucks are louder and shorter (brighter).
            const float amp = (0.25f + 0.55f * v) * (0.6f + 0.6f * dyn) * 0.6f;
            if (art == Articulation::Pizzicato)
            {
                ev.pulses[0] = { amp, lerp (0.004f, 0.0012f, v), 0.0f };
                ev.numPulses = 1;
                ev.burst = { 1800.0f, 1.2f, 0.006f, 0.05f * amp, 0.0f };
                ringDecay = -1.0f;
            }
            else if (art == Articulation::BartokPizzicato)
            {
                // Pulled up and released: a strong pluck, then the snap of the
                // string against the fingerboard a moment later.
                ev.pulses[0] = { amp * 2.2f, 0.0012f, 0.0f };
                ev.pulses[1] = { -amp * 1.3f, 0.0003f, 0.0025f };
                ev.numPulses = 2;
                ev.burst = { 3500.0f, 0.8f, 0.008f, 0.25f * amp, 0.0025f };
                ringDecay = 0.5f;
            }
            else
            {
                // Col legno battuto: the stick strikes; very short contact,
                // woody impact, quickly damped by the bouncing wood.
                ev.pulses[0] = { amp * 0.7f, 0.0005f, 0.0f };
                ev.numPulses = 1;
                ev.burst = { 1200.0f, 2.5f, 0.015f, 0.2f * amp, 0.0f };
                ringDecay = 0.35f;
            }
            ev.hasBurst = true;
            break;
        }
        case Articulation::UnmeasuredTremolo:
        case Articulation::FlutterBow:
            strokeRateJitter = 1.0f + 0.1f * random.nextBipolar();
            break;
        default:
            break;
    }
    return ev;
}

void BowGesture::release (float heldSeconds) noexcept
{
    if (released)
        return;
    released = true;
    releaseTime = 0.0;
    // Short-note detection: a sustained stroke released very quickly ends
    // like a short stroke (bow stops and lifts crisply).
    shortStroke = startInfo.shortNoteSeconds > 0.0f && heldSeconds < startInfo.shortNoteSeconds
                  && articulation::isSustainedBowing (art);
}

GestureEvents BowGesture::fingerChange (const LegatoTransition& t) noexcept
{
    fingerDip = 1.0f;
    dipDepth = t.dip;
    swell = t.swell;
    if (t.retriggerEnvelope)
    {
        // Legato envelope "retrigger": each legato note leans in again from
        // slightly below the current level.
        envelopeTime = 0.0;
        envelopeStartLevel = lastLevel * 0.85f;
    }
    GestureEvents ev;
    ev.burst = { 2500.0f, 1.5f, 0.004f, 0.004f, 0.0f };
    ev.hasBurst = true;
    return ev;
}

void BowGesture::setLiveArticulation (Articulation a) noexcept
{
    if (a == art || ! articulation::isLiveSwitchable (a) || ! articulation::isLiveSwitchable (art))
        return;
    art = a;
    target = modifiersFor (a);
}

GestureFrame BowGesture::advance (int samples, const ArticulationSettings& settings, GestureEvents& events,
                                  const EnvelopeSettings& env) noexcept
{
    const double dt = samples / sampleRate;
    time += dt;
    envelopeTime += dt;
    const float amount = env.effectiveAmount();
    // Release: bow deceleration blends toward the envelope release; the ring
    // after the note-off (finger and resting bow damping) follows it too.
    const float envelopeRelease = std::max (0.01f, env.releaseMs * 0.001f);
    if (released)
        releaseTime += dt;

    // Glide tone-colour modifiers (live switching) over ~50 ms. Finger touch
    // is never glided (it is set per note).
    const float g = static_cast<float> (1.0 - std::exp (-dt / 0.05));
    current.position = target.position < 0.0f || current.position < 0.0f ? target.position
                                                                          : current.position + (target.position - current.position) * g;
    current.lossMul += (target.lossMul - current.lossMul) * g;
    current.pressureMul += (target.pressureMul - current.pressureMul) * g;
    current.speedMul += (target.speedMul - current.speedMul) * g;
    current.morph += (target.morph - current.morph) * g;
    current.noise += (target.noise - current.noise) * g;
    current.touch = target.touch;

    GestureFrame f;
    f.positionOverride = current.position;
    f.lossMul = current.lossMul;
    f.pressureMul = current.pressureMul;
    f.speedMul = current.speedMul;
    f.morphOffset = current.morph;
    f.noiseMul = current.noise;
    f.fingerTouch = current.touch;
    f.servo = true; // with harmonics the servo aims at the sounding harmonic (see StringVoice)

    const auto fam = articulation::family (art);
    const float t = static_cast<float> (time);

    // --- Plucked and struck: no bow at all --------------------------------
    if (fam == ArticulationFamily::Plucked)
    {
        f.contact = false;
        f.bowLevel = 0.0f;
        f.positionOverride = art == Articulation::ColLegno ? -1.0f : 0.2f; // fingers pluck over the fingerboard end
        f.decayOverride = released ? lerp (0.25f, envelopeRelease, amount) : ringDecay;
        f.releaseT60 = f.decayOverride;
        f.finished = true;
        f.servo = false;
        return f;
    }

    // --- Staccato: on-string, bow stops on the string ---------------------
    if (art == Articulation::Staccato)
    {
        const float hold = released ? std::min (strokeLength, static_cast<float> (time - releaseTime)) : strokeLength;
        if (t < attackSeconds)
            f.bowLevel = t / attackSeconds;
        else if (t < hold)
            f.bowLevel = 1.0f;
        else
            f.bowLevel = std::max (0.0f, 1.0f - (t - hold) / 0.02f);  // bow stops in 20 ms
        f.pressureMul *= 1.0f + accent * std::exp (-t / accentDecay);
        // The stopped bow rests briefly on the string (damping it), then lifts.
        f.contact = t < hold + 0.06f;
        if (! f.contact)
        {
            f.decayOverride = ringDecay * lerp (1.0f, envelopeRelease / 0.8f, 0.5f * amount);
            f.finished = true;
        }
        return f;
    }

    // --- Spiccato: the bow lands, bounces off, and the string rings -------
    if (art == Articulation::Spiccato)
    {
        const float T = strokeLength;
        if (t < T)
        {
            const float s = halfSine (t / T);
            f.contact = true;
            f.bowLevel = std::pow (s, 0.8f);
            f.pressureMul *= 0.5f + 0.9f * intensity * std::pow (s, sharpness);
            f.speedMul *= 0.7f + 0.6f * std::min (1.5f, intensity);
        }
        else if (bounceLevel > 0.05f && t > 1.25f * T && t < 1.7f * T)
        {
            // Rebound: a second, lighter touch of the bouncing bow.
            const float s = halfSine ((t - 1.25f * T) / (0.45f * T));
            f.contact = true;
            f.bowLevel = 0.3f * s;
            f.pressureMul *= 0.4f + 0.5f * bounceLevel * s;
        }
        else
        {
            f.contact = false;
            f.bowLevel = 0.0f;
            f.decayOverride = ringDecay * lerp (1.0f, envelopeRelease / 0.8f, 0.5f * amount);
            f.finished = t >= 1.7f * T || bounceLevel <= 0.05f;
        }
        return f;
    }

    // --- Sustained bowing (incl. tremolos, trill, colours) ----------------
    // ADSR on the bow level: attack from the start level (0, or the current
    // level when retriggering "from current"), decay toward the held
    // sustain level, then hold.
    const float et = static_cast<float> (envelopeTime);
    const float sustainLevel = lerp (1.0f, clampValue (env.sustain, 0.0f, 1.0f), amount);
    const float decaySeconds = std::max (0.005f, env.decayMs * 0.001f);
    float level;
    if (et < attackSeconds)
        level = envelopeStartLevel + (1.0f - envelopeStartLevel) * shape (et / attackSeconds, lerp (0.0f, env.attackCurve, amount));
    else if (et < attackSeconds + decaySeconds)
        level = 1.0f + (sustainLevel - 1.0f) * shape ((et - attackSeconds) / decaySeconds, lerp (0.0f, env.decayCurve, amount));
    else
        level = sustainLevel;
    // Velocity sensitivity also scales the bowing level a little.
    level *= lerp (1.0f, 0.55f + 0.45f * startInfo.velocity, env.velocitySensitivity * amount);

    if (art == Articulation::Portato && t > attackSeconds)
        level *= 0.72f + 0.28f * std::exp (-(t - attackSeconds) / 0.25f); // louré: each note leans and relaxes
    if (accent > 0.0f)
    {
        const float a = accent * std::exp (-t / accentDecay);
        f.pressureMul *= 1.0f + a;
        f.speedMul *= 1.0f + 0.8f * a;
    }
    if (art == Articulation::Marcato && t > attackSeconds)
        level *= 0.85f + 0.15f * std::exp (-(t - attackSeconds) / 0.15f);

    // Tremolo family: the bow changes direction at the stroke rate; speed
    // follows each stroke (fast in the middle, slowing at the turns).
    const float rate = tremoloRate (settings);
    if (rate > 0.0f)
    {
        const double before = strokePhase;
        strokePhase += rate * dt;
        if (std::floor (strokePhase) != std::floor (before))
        {
            f.flipDirection = true;
            if (art == Articulation::UnmeasuredTremolo || art == Articulation::FlutterBow)
                strokeRateJitter = 1.0f + (art == Articulation::FlutterBow ? 0.25f : 0.1f) * random.nextBipolar();
        }
        const float phase = static_cast<float> (strokePhase - std::floor (strokePhase));
        level *= 1.15f * (0.25f + 0.75f * std::pow (halfSine (phase), 0.6f));
    }

    // Trill: the finger alternates between the note and the upper neighbour.
    if (art == Articulation::Trill)
    {
        trillPhase += settings.trillRateHz * startInfo.rateScale * dt;
        const bool upper = (trillPhase - std::floor (trillPhase)) >= 0.5;
        if (upper && ! trillUpper)
        {
            events.burst = { 2500.0f, 1.5f, 0.003f, 0.003f, 0.0f }; // finger landing
            events.hasBurst = true;
        }
        trillUpper = upper;
        f.pitchOffset = upper ? static_cast<float> (settings.trillInterval) : 0.0f;
    }

    // Legato finger change: brief easing of the bow (deeper on a string
    // crossing), and an expressive lean into the new note.
    if (fingerDip > 0.0f)
    {
        f.pressureMul *= 1.0f - dipDepth * fingerDip;
        level *= 1.0f - 0.5f * dipDepth * fingerDip;
        fingerDip = std::max (0.0f, fingerDip - static_cast<float> (dt / 0.04));
    }
    if (swell > 0.001f)
    {
        f.pressureMul *= 1.0f + swell;
        f.speedMul *= 1.0f + 0.6f * swell;
        swell *= static_cast<float> (std::exp (-dt / 0.15));
    }

    f.releaseT60 = lerp (0.8f, envelopeRelease, amount);
    if (released)
    {
        const float rel = shortStroke ? 0.025f : lerp (releaseDuration, std::min (envelopeRelease, 2.0f), amount);
        if (releaseTime <= dt)
            levelAtRelease = level;
        level = (1.0f - shape (static_cast<float> (releaseTime) / rel, lerp (0.0f, env.releaseCurve, amount))) * levelAtRelease;
        if (releaseTime >= rel)
            level = 0.0f;
        // Short strokes rest the stopped bow briefly on the string.
        f.contact = level > 0.0f || (shortStroke && releaseTime < rel + 0.03);
        if (! f.contact)
            f.finished = true;
    }
    else
    {
        f.contact = true;
    }
    f.bowLevel = level;
    lastLevel = level;
    return f;
}
} // namespace resona
