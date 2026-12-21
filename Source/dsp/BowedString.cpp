#include "BowedString.h"

namespace resona::dsp
{
namespace
{
    // Shortest loop we allow. Both delay segments need >= 2 samples for the
    // Lagrange interpolator; the rest is headroom for the filter compensation.
    constexpr float kMinimumLoopSamples = 6.0f;

    // Maximum relative bow-velocity jitter at bowNoise = 1 (measured: keeps
    // E1 at pp within 2 cents).
    constexpr float kInLoopNoise = 0.15f;
}

void BowedString::prepare (double newSampleRate, double lowestFrequencyHz)
{
    sampleRate = newSampleRate;
    const int maxDelay = static_cast<int> (std::ceil (sampleRate / std::max (10.0, lowestFrequencyHz))) + 8;
    neckDelay.prepare (maxDelay);
    bridgeDelay.prepare (maxDelay);
    touchToFinger.prepare (maxDelay);
    touchNutLoop.prepare (maxDelay);
    touchToBow.prepare (maxDelay);

    bowVelocitySmoother.prepare (sampleRate, 0.004);
    bowPressureSmoother.prepare (sampleRate, 0.006);
    // Delay smoothing: fast enough for pitch bend / vibrato, slow enough to
    // avoid zipper noise from control-rate steps.
    neckSmoother.prepare (sampleRate, 0.002);
    bridgeSmoother.prepare (sampleRate, 0.002);

    // Bow noise is band-limited to roughly 3 kHz, independent of sample rate.
    noisePole = static_cast<float> (std::exp (-kTwoPi * 3000.0 / sampleRate));
    // Energy follower with ~20 ms time constant.
    energyCoeff = static_cast<float> (1.0 - std::exp (-1.0 / (0.02 * sampleRate)));

    lastFrequency = -1.0; // force geometry recalculation
    reset();
}

void BowedString::reset() noexcept
{
    neckDelay.clear();
    bridgeDelay.clear();
    touchToFinger.clear();
    touchNutLoop.clear();
    touchToBow.clear();
    for (auto& p : pulses)
        p = {};
    lossState = allpassX1 = allpassY1 = noiseState = 0.0f;
    energy = 0.0f;
    intonation = 1.0;
    sampleClock = 0.0;
    lastCrossing = -1.0;
    lastFiltered = 0.0f;
    pitchFilter.reset();
    blownUp = false;
    bowVelocitySmoother.snapTo (0.0f);
    bowPressureSmoother.snapTo (control.bowPressure);
    lastFrequency = -1.0;
    updateLoopGeometry();
    neckSmoother.snapTo (neckSmoother.getTarget());
    bridgeSmoother.snapTo (bridgeSmoother.getTarget());
}

void BowedString::startPulse (float amplitude, float widthSamples, float delaySamples) noexcept
{
    // Use a free slot, or the one closest to finishing.
    auto* slot = &pulses[0];
    for (auto& p : pulses)
        if (p.position >= p.length)
        {
            slot = &p;
            break;
        }
    slot->amplitude = amplitude;
    slot->length = std::max (2.0f, widthSamples);
    slot->position = -std::max (0.0f, delaySamples); // negative = still waiting
}

void BowedString::setControl (const BowedStringControl& input) noexcept
{
    // Defensive: a single non-finite control value would poison the delay
    // lines; replace it with a safe value instead.
    BowedStringControl c = input;
    if (! std::isfinite (c.frequencyHz) || c.frequencyHz <= 0.0) c.frequencyHz = lastFrequency > 0.0 ? lastFrequency : 440.0;
    if (! std::isfinite (c.bowVelocity)) c.bowVelocity = 0.0f;
    if (! std::isfinite (c.bowPressure)) c.bowPressure = 0.5f;
    if (! std::isfinite (c.bowPosition)) c.bowPosition = 0.11f;
    if (! std::isfinite (c.decaySeconds)) c.decaySeconds = 1.0f;
    if (! std::isfinite (c.lossCutoffHz)) c.lossCutoffHz = 4000.0f;
    control = c;

    // The finger-touch path is switched only while the string is silent
    // (note start); switching a sounding string between paths would click.
    const bool wantTouch = c.fingerTouch > 0.01f;
    if (wantTouch != touchActive && energy < 1.0e-9f)
    {
        touchActive = wantTouch;
        touchToFinger.clear();
        touchNutLoop.clear();
        touchToBow.clear();
        neckDelay.clear();
    }
    bowVelocitySmoother.setTarget (c.bowInContact ? c.bowVelocity : 0.0f);
    bowPressureSmoother.setTarget (clampValue (c.bowPressure, 0.0f, 1.0f));

    // Pitch changes below 0.02 cents (performer drift between control
    // blocks) are inaudible; skip the geometry update for them.
    if (std::abs (c.frequencyHz - lastFrequency) > 1.2e-5 * c.frequencyHz || c.bowPosition != lastPosition
        || c.lossCutoffHz != lastCutoff || c.stiffness != lastStiffness || std::abs (c.decaySeconds - lastDecay) > 1.0e-3f * c.decaySeconds
        || std::abs (c.bowPressure - lastCompPressure) > 0.005f || c.bowInContact != lastContact
        || std::abs (c.servoReferenceHz - lastReference) > 1.2e-5 * std::max (1.0, c.servoReferenceHz))
        updateLoopGeometry();
}

void BowedString::updateLoopGeometry() noexcept
{
    const double f0 = clampValue (control.frequencyHz, 10.0, 0.25 * sampleRate);
    const double w0 = kTwoPi * f0 / sampleRate;

    // Frequency-dependent loss: one-pole low-pass at the bridge reflection.
    //
    // Corner rounding (Cremer): the bow smooths the sharp corner of the
    // Helmholtz wave, and more bow force keeps the corner sharper. This is
    // the main reason a harder-pressed bow sounds brighter. It is modelled as
    // a bow-force-dependent corner frequency of the loop loss while the bow
    // is on the string; the free string after a bow lift uses the base value.
    const double p = clampValue (static_cast<double> (control.bowPressure), 0.0, 1.0);
    const double bowLoad = control.bowInContact ? 0.35 + 1.3 * p * p : 1.0;
    const double cutoff = clampValue (static_cast<double> (control.lossCutoffHz) * bowLoad, 200.0, 0.45 * sampleRate);
    lossPole = static_cast<float> (std::exp (-kTwoPi * cutoff / sampleRate));

    // Broadband loss per round trip from the desired free-string T60:
    // g^(f0 * T60) = 10^-3. Capped so the bowed loop always has some damping,
    // which keeps the Helmholtz regime stable at high pitches.
    const double t60 = std::max (0.05, static_cast<double> (control.decaySeconds));
    loopGain = static_cast<float> (std::min (0.9975, std::pow (10.0, -3.0 / (f0 * t60))));

    // Stiffness: a first-order allpass whose delay falls with frequency, so
    // upper partials complete the loop sooner and are pushed sharp, which is
    // the stretched (inharmonic) partial series of a stiff string.
    allpassCoeff = static_cast<float> (-0.55 * clampValue (control.stiffness, 0.0f, 1.0f));

    // Tune the loop: total delay = period - phase delay of the loop filters.
    const double filterDelay = onePoleLowpassPhaseDelay (lossPole, w0)
                             + firstOrderAllpassPhaseDelay (allpassCoeff, w0);
    // While the string sticks, the bow acts like an almost rigid extra
    // termination, so the bowed loop runs slightly short and the note goes
    // sharp. A measured feed-forward term removes most of it immediately; the
    // intonation servo (updateIntonationServo) removes the rest.
    const double junctionDelay = control.bowInContact ? junctionDelayCompensation (control.bowPressure, sampleRate / f0) : 0.0;
    const float total = std::max (kMinimumLoopSamples,
                                  static_cast<float> (sampleRate / f0 - filterDelay + junctionDelay));

    const float beta = clampValue (control.bowPosition, 0.02f, 0.5f);
    const float bridgeSide = clampValue (beta * total, 2.0f, total - 2.0f);
    const float neckSide = total - bridgeSide;

    bridgeSmoother.setTarget (std::min (bridgeSide, bridgeDelay.getMaximumDelay()));
    neckSmoother.setTarget (std::min (neckSide, neckDelay.getMaximumDelay()));

    // Finger touch at fraction x from the nut: the round trip finger <-> nut
    // is x * total (total = full round trip), i.e. a share x / (1 - beta) of
    // the neck round trip.
    const float x = clampValue (control.fingerTouch, 0.0f, 0.95f);
    touchNutShare = clampValue (x / std::max (0.05f, 1.0f - beta), 0.0f, 0.95f);

    lastFrequency = control.frequencyHz;
    lastPosition = control.bowPosition;
    lastCutoff = control.lossCutoffHz;
    lastStiffness = control.stiffness;
    lastDecay = control.decaySeconds;
    lastCompPressure = control.bowPressure;
    lastContact = control.bowInContact;
    lastReference = control.servoReferenceHz;

    // The servo aims at the reference pitch (the vibrato centre), so the
    // vibrato itself is never "corrected" away.
    const double reference = control.servoReferenceHz > 0.0 ? control.servoReferenceHz : f0;
    if (std::abs (sampleRate / reference - targetPeriod) > 1.0e-9)
    {
        targetPeriod = sampleRate / reference;
        pitchFilter.setBandpass (sampleRate, reference, 2.0);
    }
}

double BowedString::junctionDelayCompensation (float pressure, double periodSamples) noexcept
{
    // Measured at 48 kHz, moderate bow speed: the bowed loop is short by
    // roughly 0.09 + 0.25 * pressure samples, less for very short loops.
    const double p = clampValue (static_cast<double> (pressure), 0.0, 1.0);
    const double shortLoop = clampValue ((periodSamples - 8.0) / 30.0, 0.0, 1.0);
    return (0.09 + 0.25 * p) * (0.4 + 0.6 * shortLoop);
}

void BowedString::updateIntonationServo (float output) noexcept
{
    const float y = pitchFilter.process (output);
    sampleClock += 1.0;

    if (lastFiltered < 0.0f && y >= 0.0f)
    {
        // Sub-sample position of the upward zero crossing.
        const double frac = static_cast<double> (lastFiltered) / static_cast<double> (lastFiltered - y);
        const double crossing = sampleClock - 1.0 + frac;

        if (lastCrossing >= 0.0)
        {
            const double period = crossing - lastCrossing;
            const double ratio = targetPeriod / period; // > 1: running sharp, lengthen the loop

            // Only trust stable, bowed, audible periods close to the target
            // (ignores attacks, bow changes, noise and octave jumps).
            if (servoEnabled && control.bowInContact && energy > 1.0e-6f && ratio > 0.944 && ratio < 1.059)
            {
                const double tau = std::max (0.01, static_cast<double> (control.servoTimeConstant));
                const double alpha = 1.0 - std::exp (-period / (tau * sampleRate));
                constexpr double maxCorrection = 1.0352; // 60 cents
                intonation = clampValue (intonation * (1.0 + alpha * (ratio - 1.0)),
                                         1.0 / maxCorrection, maxCorrection);
            }
        }
        lastCrossing = crossing;
    }
    lastFiltered = y;
}

float BowedString::frictionCoefficient (float deltaV, float slope) noexcept
{
    // Hyperbolic friction curve: ~1 near zero relative velocity (stick),
    // falling off steeply as the string slips under the hair.
    const float x = std::abs (deltaV * slope) + 0.75f;
    const float x2 = x * x;
    return clampValue (1.0f / (x2 * x2), 0.01f, 0.98f);
}

float BowedString::process() noexcept
{
    const float scale = static_cast<float> (intonation);
    const float neckLength = neckSmoother.next() * scale;
    bridgeDelay.setDelay (bridgeSmoother.next() * scale);
    const float bridgeOut = bridgeDelay.read();

    // Neck side: either a plain round trip to the nut, or (harmonics) a path
    // through a lightly touching finger, modelled as a dashpot junction that
    // damps the string's motion at that point. Damping at a node of a
    // partial leaves that partial free, so the partials with a node at the
    // finger survive: touching at 1/2 sounds the octave harmonic.
    float neckOut = 0.0f;
    float touchFromBow = 0.0f, touchFromNut = 0.0f;
    if (touchActive)
    {
        const float nutLoop = neckLength * touchNutShare;
        const float leg = 0.5f * (neckLength - nutLoop);
        touchToFinger.setDelay (leg);
        touchToBow.setDelay (leg);
        touchNutLoop.setDelay (nutLoop);
        touchFromBow = touchToFinger.read();
        touchFromNut = -touchNutLoop.read(); // nut reflection
        neckOut = -touchToBow.read();         // pre-invert: nutReflection below re-inverts
    }
    else
    {
        neckDelay.setDelay (neckLength);
        neckOut = neckDelay.read();
    }

    // Bridge reflection: loss low-pass, broadband gain, dispersion, inversion.
    lossState = (1.0f - lossPole) * bridgeOut + lossPole * lossState;
    const float damped = loopGain * lossState;
    const float dispersed = allpassCoeff * damped + allpassX1 - allpassCoeff * allpassY1;
    allpassX1 = damped;
    allpassY1 = dispersed;
    const float bridgeReflection = -dispersed;

    // Nut (or finger) reflection: ideal rigid termination.
    const float nutReflection = -neckOut;

    const float stringVelocity = bridgeReflection + nutReflection;
    const float bowVelocity = bowVelocitySmoother.next();
    const float pressure = bowPressureSmoother.next();

    float injected = 0.0f;
    if (control.bowInContact || std::abs (bowVelocity) > 1.0e-5f)
    {
        // Rosin/hair irregularity rides on the bow velocity and grows with
        // pressure. Kept small on purpose: larger in-loop jitter randomises
        // the slip timing and audibly detunes long (low) strings. The audible
        // bow-noise layer belongs to the spectral residual engine (Phase 3).
        noiseState = (1.0f - noisePole) * random.nextBipolar() + noisePole * noiseState;
        const float noiseAmount = kInLoopNoise * control.bowNoise * (0.3f + 0.7f * pressure);
        const float effectiveBow = bowVelocity * (1.0f + noiseAmount * noiseState);

        // Pressure and rosin grip flatten the curve -> wider stick region.
        //
        // Schelleng normalisation: the string's velocity swing scales with
        // bow speed, so the friction curve is scaled by vRef/|v_bow| to keep
        // the stick/slip balance independent of bow speed (a faster bow needs
        // proportionally more force). Likewise a contact point closer to the
        // bridge needs more force, so the curve also scales with beta/betaRef.
        // Result: speed mostly sets energy and level, pressure relative to
        // speed and position sets the regime and timbre, as with a real bow.
        constexpr float vRef = 0.1f, betaRef = 0.11f;
        const float speedNorm = vRef / std::max (std::abs (bowVelocity), 0.01f);
        const float positionNorm = clampValue (control.bowPosition, 0.02f, 0.5f) / betaRef;
        const float slope = (5.0f - 4.0f * pressure) * (1.2f - 0.4f * control.friction)
                          * speedNorm * positionNorm;
        const float deltaV = effectiveBow - stringVelocity;
        injected = deltaV * frictionCoefficient (deltaV, std::max (1.0f, slope));
    }

    // Pluck / strike excitation (raised-cosine velocity pulses).
    for (auto& p : pulses)
    {
        if (p.position < p.length)
        {
            if (p.position >= 0.0f)
            {
                const float phase = p.position / p.length;
                injected += p.amplitude * 0.5f * (1.0f - std::cos (static_cast<float> (kTwoPi) * phase));
            }
            p.position += 1.0f;
        }
    }

    if (touchActive)
    {
        // Dashpot coefficient: 0 = transparent, 1 = rigid stop (reflected
        // wave = -incoming wave). A light harmonic touch sits in between.
        const float k = clampValue (control.touchStrength, 0.0f, 1.0f);
        const float pointVelocity = touchFromBow + touchFromNut;
        touchToFinger.write (bridgeReflection + injected);
        touchNutLoop.write (touchFromBow - k * pointVelocity);
        touchToBow.write (touchFromNut - k * pointVelocity);
    }
    else
    {
        neckDelay.write (bridgeReflection + injected);
    }
    bridgeDelay.write (nutReflection + injected);

    // Numerical safety: a non-finite value would poison the delay lines forever.
    if (! std::isfinite (bridgeOut))
    {
        blownUp = true;
        neckDelay.clear();
        bridgeDelay.clear();
        touchToFinger.clear();
        touchNutLoop.clear();
        touchToBow.clear();
        lossState = allpassX1 = allpassY1 = 0.0f;
        return 0.0f;
    }

    energy += (bridgeOut * bridgeOut - energy) * energyCoeff;
    updateIntonationServo (bridgeOut);
    return bridgeOut;
}
} // namespace resona::dsp
