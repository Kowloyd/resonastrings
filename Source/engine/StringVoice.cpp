#include "StringVoice.h"

namespace resona
{
using namespace dsp;

namespace
{
    constexpr float kSilenceEnergy = 1.0e-9f;      // about -90 dB
    constexpr double kSilenceHoldSeconds = 0.05;   // must stay silent this long
    constexpr double kStealFadeSeconds = 0.004;
    constexpr float kOutputScale = 0.35f;

    // Bow-position window measured to keep every section in stable Helmholtz
    // motion (docs/PROGRESS.md, "Playability"); performer offsets stay inside it.
    constexpr float kMinBowPosition = 0.09f;
    constexpr float kMaxBowPosition = 0.125f;

    const ArticulationSettings& defaultSettings()
    {
        static const ArticulationSettings s;
        return s;
    }
}

void StringVoice::prepare (double newSampleRate, std::uint32_t seed, double lowestFrequencyHz)
{
    sampleRate = newSampleRate;
    // One octave of extra headroom: harmonics play the string an octave
    // below the sounding note.
    string.prepare (sampleRate, 0.5 * lowestFrequencyHz);
    gesture.prepare (sampleRate);
    stealFade.prepare (sampleRate, kStealFadeSeconds);
    expressionSmoother.prepare (sampleRate, 0.01);
    leftGain.prepare (sampleRate, 0.02);
    rightGain.prepare (sampleRate, 0.02);
    residual.prepare (sampleRate, seed);
    random.setSeed (seed * 747796405u + 2891336453u);
    // 30 ms mode cross-fade: switching Physical/Hybrid/Spectral never clicks.
    physicalGain.prepare (sampleRate, 0.03);
    harmonicGain.prepare (sampleRate, 0.03);
    noiseGain.prepare (sampleRate, 0.03);
    rmsCoeff = static_cast<float> (1.0 - std::exp (-1.0 / (0.03 * sampleRate)));
    reset();
}

void StringVoice::reset() noexcept
{
    string.reset();
    state = State::Idle;
    startPending = false;
    startCountdown = 0;
    releaseCountdown = -1;
    releaseAfterStart = -1;
    samplesSinceRequest = 0;
    releaseRequested = false;
    legatoCountdown = -1;
    frame = {};
    silentSamples = 0;
    driftValue = 0.0f;
    stealFade.snapTo (1.0f);
    expressionSmoother.snapTo (1.0f);
    residual.reset();
    rmsState = 0.0f;
}

void StringVoice::applyEvents (const GestureEvents& ev) noexcept
{
    for (int i = 0; i < ev.numPulses; ++i)
    {
        const auto& p = ev.pulses[static_cast<size_t> (i)];
        string.startPulse (p.amplitude, p.widthSeconds * static_cast<float> (sampleRate),
                           p.delaySeconds * static_cast<float> (sampleRate));
    }
    if (ev.hasBurst)
        residual.triggerBurst (ev.burst.centreHz, ev.burst.q, ev.burst.tauSeconds, ev.burst.level, ev.burst.delaySeconds);
}

void StringVoice::beginNote (const PerformerNote& n) noexcept
{
    const bool sounding = state == State::Attack || state == State::Sustain || state == State::Release;
    const bool sameNoteRebow = sounding && n.note == current.note;
    current = n;
    current.velocity = clampValue (n.velocity, 0.0f, 1.0f);
    silentSamples = 0;
    samplesSinceStart = 0;
    releaseRequested = false;
    legatoCountdown = -1;

    // A re-bowed (or re-plucked) note keeps its vibrating string (a real bow
    // change does not stop the string) and changes bow direction; a fresh
    // note starts from a still string, with the performer's own first bow
    // direction.
    bowDown = sameNoteRebow ? ! bowDown : n.downBow;
    if (! sameNoteRebow)
    {
        string.reset();
        residual.reset();
        rmsState = 0.0f;
        driftPhase1 = kTwoPi * (0.5 + 0.5 * random.nextBipolar());
        driftPhase2 = kTwoPi * (0.5 + 0.5 * random.nextBipolar());
        // The seat gain jumps only while silent; while sounding it is smoothed.
        const float angle = (clampValue (n.seat, -1.0f, 1.0f) + 1.0f) * 0.25f * static_cast<float> (kPi);
        leftGain.snapTo (std::cos (angle) * n.level);
        rightGain.snapTo (std::sin (angle) * n.level);
        pitchCurrent = static_cast<float> (n.note);
        vibratoTime = 0.0;
        vibratoPhase = kTwoPi * (0.5 + 0.5 * random.nextBipolar());
        polyPressure = 0.0f;
    }
    pitchTarget = static_cast<float> (n.note);
    glideSpan = 0.0f;
    residual.noteOn (current.velocity);

    static const EnvelopeSettings defaultEnvelope;
    const auto& envelope = paramsPtr != nullptr ? paramsPtr->envelope : defaultEnvelope;

    GestureStart gs;
    gs.articulation = n.articulation;
    gs.velocity = current.velocity;
    gs.dynamics = lastDynamics;
    gs.attackScale = n.attackScale;
    gs.rateScale = n.rateScale;
    gs.seed = n.noteSeed;
    gs.spiccatoDrift = n.spiccatoDrift;
    gs.shortNoteSeconds = n.shortNoteSeconds;
    gs.envelope = envelope;
    // Retrigger "from current": a re-bow continues from the bow's level;
    // "from zero": every note is re-attacked.
    gs.startLevel = sameNoteRebow && envelope.retrigger == EnvelopeRetrigger::FromCurrent ? gesture.getLevel() : 0.0f;
    applyEvents (gesture.start (gs, settings != nullptr ? *settings : defaultSettings()));

    stealFade.snapTo (1.0f);
    state = State::Attack;

    releaseCountdown = releaseAfterStart >= 0 ? releaseAfterStart : -1;
    releaseAfterStart = -1;
}

void StringVoice::startNote (const PerformerNote& n) noexcept
{
    pending = n;
    samplesSinceRequest = 0;
    releaseAfterStart = -1;
    releaseCountdown = -1; // a new note-on supersedes a scheduled release

    if (n.startDelaySamples <= 0 && state != State::Stealing)
    {
        startPending = false;
        beginNote (n);
        return;
    }

    startPending = true;
    startCountdown = n.startDelaySamples;
    if (state == State::Idle)
        state = State::Waiting;
    // If already sounding (re-bow), the current note keeps playing until the
    // performer's entry time.
}

void StringVoice::legatoTo (int newNote, float newVelocity, std::uint64_t newAge, const LegatoStep& step, int delaySamples) noexcept
{
    // The voice belongs to the new note right away (note-off matching), the
    // finger moves after the performer's own small delay.
    current.note = newNote;
    current.age = newAge;
    current.velocity = clampValue (newVelocity, 0.0f, 1.0f);
    legatoNote = newNote;
    legatoStep = step;
    legatoStep.seconds = std::max (0.005f, step.seconds);
    legatoCountdown = std::max (0, delaySamples);
}

void StringVoice::stealFor (const PerformerNote& n) noexcept
{
    if (state == State::Idle || state == State::Waiting)
    {
        state = State::Idle;
        startPending = false;
        startNote (n);
        return;
    }

    pending = n;
    startPending = true;
    startCountdown = n.startDelaySamples;
    samplesSinceRequest = 0;
    releaseAfterStart = -1;
    releaseCountdown = -1;
    state = State::Stealing;
    stealFade.setTarget (0.0f);
}

void StringVoice::doRelease() noexcept
{
    releaseRequested = true;
    gesture.release (static_cast<float> (samplesSinceStart / sampleRate));
    if (state == State::Attack || state == State::Sustain)
        state = State::Release;
}

void StringVoice::releaseNote() noexcept
{
    if (startPending)
    {
        // Not entered yet: play the same length as the note was held.
        releaseAfterStart = std::max (1, samplesSinceRequest);
        return;
    }

    if (state == State::Attack || state == State::Sustain || state == State::Release)
    {
        if (current.releaseDelaySamples > 0)
            releaseCountdown = current.releaseDelaySamples;
        else
            doRelease();
    }
}

void StringVoice::kill() noexcept
{
    reset();
}

void StringVoice::advanceSchedule (int samples) noexcept
{
    if (startPending)
    {
        samplesSinceRequest += samples;
        if (state != State::Stealing)
        {
            startCountdown -= samples;
            if (startCountdown <= 0)
            {
                startPending = false;
                beginNote (pending);
            }
        }
    }

    if (releaseCountdown >= 0)
    {
        releaseCountdown -= samples;
        if (releaseCountdown <= 0)
        {
            releaseCountdown = -1;
            if (state == State::Attack || state == State::Sustain || state == State::Release)
                doRelease();
        }
    }

    if (legatoCountdown >= 0)
    {
        legatoCountdown -= samples;
        if (legatoCountdown <= 0)
        {
            legatoCountdown = -1;
            pitchTarget = static_cast<float> (legatoNote);
            glideSeconds = legatoStep.seconds;
            glideLinear = legatoStep.linear;
            glideSpan = std::abs (pitchTarget - pitchCurrent);
            glideRate = glideSpan / glideSeconds;
            glideTimbre = legatoStep.glideTimbre;
            if (legatoStep.bowChange)
                bowDown = ! bowDown;
            applyEvents (gesture.fingerChange (legatoStep.transition));
        }
    }
}

void StringVoice::updateExpressionAndVibrato (const VoiceContext& ctx, int samples) noexcept
{
    const auto& params = *ctx.params;
    const float dt = static_cast<float> (samples / sampleRate);

    // --- Expression: section channel, or the note's own channel in MPE.
    const ChannelState* cs = ctx.sectionChannel;
    const bool perNote = ctx.mpe && ctx.channels != nullptr && current.channel >= 2;
    if (perNote)
        cs = &(*ctx.channels)[static_cast<size_t> (clampValue (current.channel, 1, kNumMidiChannels))];
    pressureValue = std::max (cs != nullptr ? cs->pressure : 0.0f, polyPressure);
    timbreValue = cs != nullptr ? cs->timbre : 0.5f;
    bendSemis = (perNote ? ctx.masterBendSemis + cs->pitchBend * static_cast<float> (ctx.mpeBendRange) : ctx.pitchBendSemis)
                + ctx.perfPitch;
    perfPressure = ctx.perfPressure;
    perfSpeed = ctx.perfSpeed;
    perfSpread = ctx.perfSpread;
    timbreAmountCached = ctx.timbreAmount;
    pressureTargetCached = ctx.pressureTarget;

    float dyn = effectiveDynamics (ctx);
    if (ctx.pressureTarget == PressureTarget::Dynamics)
        dyn = lerp (dyn, 1.0f, 0.6f * pressureValue);
    expressionDynamics = dyn;
    lastDynamics = dyn;

    // --- Vibrato: per performer (rate and depth personality), with delay,
    // attack, cycle-to-cycle irregularity and timbre vibrato. Only on bowed
    // sustained notes (not trills, short strokes or plucks).
    const auto& vs = params.vibrato;
    const auto art = gesture.getArticulation();
    const bool vibratoArticulation = articulation::usesBow (art) && art != Articulation::Trill
                                     && art != Articulation::Staccato && art != Articulation::Spiccato && ! frame.finished;
    vibratoTime += dt;
    float envelope = 0.0f;
    if (vibratoArticulation)
    {
        const float t = static_cast<float> (vibratoTime) - vs.delayMs * 0.001f;
        if (t > 0.0f)
            envelope = std::min (1.0f, t / std::max (0.001f, vs.attackMs * 0.001f));
    }

    const float coeff = 1.0f - std::exp (-dt * static_cast<float> (kTwoPi) * 1.5f);
    irregularRate += (random.nextBipolar() - irregularRate) * coeff;
    irregularDepth += (random.nextBipolar() - irregularDepth) * coeff;

    const float rate = vs.rateHz * current.vibratoRateScale * (1.0f + 0.25f * vs.irregularity * irregularRate);
    const float pressureDepth = ctx.pressureTarget == PressureTarget::Vibrato ? 1.0f + 1.5f * pressureValue : 1.0f;
    const float depth = vs.depthCents * current.vibratoDepthScale * envelope
                        * (1.0f + 0.4f * vs.irregularity * irregularDepth) * pressureDepth
                        * (0.7f + 0.6f * dyn) * (art == Articulation::Harmonics ? 0.5f : 1.0f)
                        * std::max (0.0f, 1.0f + ctx.perfVibrato);

    vibratoPhase += kTwoPi * rate * dt;
    if (vibratoPhase > kTwoPi)
        vibratoPhase -= kTwoPi;
    const float wave = static_cast<float> (std::sin (vibratoPhase));
    vibratoCents = depth * wave;
    vibratoDepthNow = depth;
    timbreVibrato = vs.timbreVibrato * envelope * wave;
}

float StringVoice::effectiveDynamics (const VoiceContext& ctx) const noexcept
{
    return clampValue ((ctx.dynamicsFromVelocity ? current.velocity : ctx.dynamics) + ctx.dynamicsOffset, 0.0f, 1.0f);
}

void StringVoice::updateModeGains (const SectionParameters& p) noexcept
{
    float physical = 1.0f, harmonic = 0.0f, noiseLevel = 0.0f;
    switch (p.soundMode)
    {
        case SoundMode::Physical:
            break;
        case SoundMode::Hybrid:
            noiseLevel = p.residualMix;
            break;
        case SoundMode::Spectral:
        {
            // The harmonic layer is phase-locked to the string (coherent), so
            // a linear cross-fade keeps the level steady across the blend.
            const float b = clampValue (p.physicalBlend, 0.0f, 1.0f);
            physical = b;
            harmonic = 1.0f - b;
            noiseLevel = p.residualMix;
            break;
        }
    }
    physicalGain.setTarget (physical);
    harmonicGain.setTarget (harmonic);
    noiseGain.setTarget (noiseLevel);
}

BowedStringControl StringVoice::computeControl (const VoiceContext& ctx) const noexcept
{
    const auto& p = *ctx.params;
    const float dyn = expressionDynamics;
    (void) ctx;

    BowedStringControl c;
    // Harmonics: the string plays an octave below and the finger touch at
    // its middle lets the octave harmonic (the written note) sound.
    const float harmonicShift = frame.fingerTouch > 0.0f ? -12.0f : 0.0f;
    const double centreNote = pitchCurrent + frame.pitchOffset + harmonicShift + bendSemis
                              + (p.tuneCents + (current.tuningCents + driftValue) * std::max (0.0f, 1.0f + 0.8f * perfSpread)) * 0.01;
    c.frequencyHz = midiNoteToHz (centreNote + vibratoCents * 0.01);
    // The intonation servo aims at the vibrato centre (with a slower time
    // constant while vibrato is active), so only the mean pitch is corrected.
    // With a finger touch the string sounds its octave harmonic, so the servo
    // listens to (and tunes) the harmonic: the written note.
    c.servoReferenceHz = midiNoteToHz (centreNote) * (frame.fingerTouch > 0.0f ? 2.0 : 1.0);
    c.servoTimeConstant = std::abs (vibratoCents) > 0.0f && vibratoDepthActive() ? 0.5f : 0.05f;
    c.fingerTouch = frame.fingerTouch;
    c.touchStrength = frame.touchStrength;

    // --- Dynamics response (Phase 2) ---------------------------------------
    // Players get louder mostly by bowing faster; they also press somewhat
    // harder and drift slightly toward the bridge. Because the bow junction
    // normalises friction to bow speed (Schelleng), speed mainly sets energy
    // and level while pressure and contact point set the timbre. The ranges
    // were chosen by measurement so that every combination of dynamics and
    // single-knob extremes stays in stable Helmholtz motion (see
    // docs/PROGRESS.md, "Playability"). Each performer deviates a little in
    // speed, pressure and contact point (Phase 4); the articulation gesture
    // shapes all of them over time (Phase 5).
    const float speedScale = lerp (0.6f, 1.4f, p.bowSpeed) * current.speedScale * frame.speedMul * (1.0f + 0.35f * perfSpeed);
    // Timbre vibrato and slides shade the bow force slightly.
    const float glide = glideSpan > 0.0f ? std::abs (pitchTarget - pitchCurrent) / glideSpan : 0.0f;
    const float pressureScale = lerp (0.75f, 1.25f, p.bowPressure) * current.pressureScale * frame.pressureMul
                                * (1.0f + 0.04f * timbreVibrato) * (1.0f - 0.08f * glideTimbre * glide)
                                * (1.0f + 0.25f * perfPressure);
    const float speed = (0.03f + 0.20f * std::pow (dyn, 1.25f)) * speedScale * frame.bowLevel;
    c.bowVelocity = bowDown ? speed : -speed;
    const auto& response = ctx.bowResponse;
    c.bowPressure = clampValue ((response.pressureBase + response.pressureRange * dyn) * pressureScale, 0.0f, 1.0f);
    if (frame.positionOverride >= 0.0f)
    {
        c.bowPosition = frame.positionOverride; // pluck point, or ponticello / tasto contact point
    }
    else
    {
        const float basePosition = clampValue (p.bowPosition + current.positionOffset, kMinBowPosition, kMaxBowPosition);
        c.bowPosition = basePosition * (1.0f - response.positionShift * dyn);
    }
    c.friction = p.bowFriction;
    c.bowNoise = p.bowNoise;

    // Damping 0..1 -> free-string T60 from 4 s down to ~0.3 s, scaled by
    // instrument size and lengthened for low notes (low strings lose less
    // energy per period, which also makes them easier to bow), and the loss
    // corner from 9 kHz down to 1.5 kHz.
    const float registerScale = static_cast<float> (clampValue (std::pow (220.0 / c.frequencyHz, 0.75), 0.5, 3.0));
    c.decaySeconds = 4.0f * std::pow (0.08f, p.damping) * ctx.decayScale * registerScale;
    // Harmonics: the touching finger already damps the string; the loop's
    // own loss is reduced so the harmonic keeps enough energy to sound at
    // moderate bow speeds (a real flageolet rings long).
    if (frame.fingerTouch > 0.0f)
        c.decaySeconds *= 2.0f;

    // After the bow leaves a released note, the player's finger and the
    // resting bow damp the string (Phase 6: the section ADSR drives this).
    // Gestures can damp further (pizzicato finger lift, stopped staccato).
    if (state == State::Release && articulation::usesBow (gesture.getArticulation()))
        c.decaySeconds = std::min (c.decaySeconds, frame.releaseT60 * std::sqrt (ctx.decayScale));
    if (frame.decayOverride > 0.0f)
        c.decaySeconds = std::min (c.decaySeconds, frame.decayOverride * std::sqrt (ctx.decayScale));

    // Brightness: articulation colour, CC74 / per-note timbre (+-1 octave of
    // loss corner), timbre vibrato, and the tension/harmonic glide colour.
    const float timbreMul = std::pow (2.0f, 2.0f * (timbreValue - 0.5f) * timbreAmountCached);
    const float pressureBright = pressureTargetCached == PressureTarget::Brightness ? 1.0f + pressureValue : 1.0f;
    c.lossCutoffHz = 9000.0f * std::pow (1500.0f / 9000.0f, p.damping) * frame.lossMul * timbreMul * pressureBright
                     * (1.0f + 0.25f * timbreVibrato) * (1.0f - 0.35f * glideTimbre * glide);
    // With a finger touching a node (harmonics) the dispersion would detune
    // the surviving partial against the node and destabilise the harmonic;
    // the sounding harmonic of a real string is very nearly exact.
    c.stiffness = frame.fingerTouch > 0.0f ? 0.0f : p.stiffness;
    c.bowInContact = frame.contact;
    return c;
}

void StringVoice::render (float* dryLeft, float* dryRight, float* noiseLeft, float* noiseRight,
                          int numSamples, const VoiceContext& ctx) noexcept
{
    if (state == State::Idle || ctx.params == nullptr)
        return;

    const auto& params = *ctx.params;
    paramsPtr = ctx.params;
    settings = ctx.articulationSettings;
    const auto& artSettings = settings != nullptr ? *settings : defaultSettings();
    lastDynamics = effectiveDynamics (ctx);
    expressionSmoother.setTarget (clampValue (ctx.expression, 0.0f, 1.6f)); // > 1: sequencer expression accents
    updateModeGains (params);

    // Live articulation switching on held notes (tone colour, tremolo, trill).
    if (state != State::Waiting && ! releaseRequested)
        gesture.setLiveArticulation (ctx.liveArticulation);

    // Seat in the stereo image: around the section pan, scaled by spread.
    {
        const float pan = clampValue (ctx.sectionPan + current.panOffset + 0.5f * ctx.spread * current.seat, -1.0f, 1.0f);
        const float angle = (pan + 1.0f) * 0.25f * static_cast<float> (kPi);
        leftGain.setTarget (std::cos (angle) * current.level);
        rightGain.setTarget (std::sin (angle) * current.level);
    }

    // Output makeup: the Helmholtz amplitude grows roughly as 1/beta, so a
    // bow moved toward the bridge would otherwise jump in level.
    const float makeup = kOutputScale * clampValue (params.bowPosition / 0.11f, 0.3f, 3.0f);
    const int silenceHold = static_cast<int> (kSilenceHoldSeconds * sampleRate);
    // Control is refreshed in small sub-blocks so the gesture stays smooth
    // without recomputing the control struct every sample.
    constexpr int kSubBlock = 16;
    int done = 0;
    while (done < numSamples && state != State::Idle)
    {
        const int n = std::min (kSubBlock, numSamples - done);

        advanceSchedule (n);
        if (state == State::Waiting)
        {
            done += n;
            continue;
        }

        samplesSinceStart += n;
        GestureEvents events;
        frame = gesture.advance (n, artSettings, events, params.envelope);
        applyEvents (events);
        if (frame.flipDirection)
            bowDown = ! bowDown;
        if (state == State::Attack && frame.bowLevel >= 1.0f)
            state = State::Sustain;
        // A gesture that has finished by itself (pizzicato, spiccato,
        // staccato) rings out like a released note.
        if (frame.finished && (state == State::Attack || state == State::Sustain))
            state = State::Release;

        // Finger movement: legato glide toward the target pitch. Natural,
        // expressive and portamento slides ease in (exponential); glissando
        // slides evenly (linear in pitch).
        if (pitchCurrent != pitchTarget)
        {
            const float dts = static_cast<float> (n / sampleRate);
            if (glideLinear)
            {
                const float step = glideRate * dts;
                const float diff = pitchTarget - pitchCurrent;
                pitchCurrent = std::abs (diff) <= step ? pitchTarget : pitchCurrent + (diff > 0.0f ? step : -step);
            }
            else
            {
                const float g = 1.0f - std::exp (-dts / (glideSeconds / 3.0f));
                pitchCurrent += (pitchTarget - pitchCurrent) * g;
                if (std::abs (pitchTarget - pitchCurrent) < 0.002f)
                    pitchCurrent = pitchTarget;
            }
            if (pitchCurrent == pitchTarget)
                glideSpan = 0.0f;
        }

        // Slow intonation drift.
        const double driftStep = kTwoPi * current.driftRateHz * n / sampleRate;
        driftPhase1 += driftStep;
        driftPhase2 += driftStep * 1.618;
        if (driftPhase1 > kTwoPi) driftPhase1 -= kTwoPi;
        if (driftPhase2 > kTwoPi) driftPhase2 -= kTwoPi;
        driftValue = current.driftCents * (params.vibrato.pitchDrift / 0.3f)
                     * static_cast<float> (0.6 * std::sin (driftPhase1) + 0.4 * std::sin (driftPhase2));

        updateExpressionAndVibrato (ctx, n);
        const auto control = computeControl (ctx);
        string.setIntonationServoEnabled (frame.servo);
        string.setControl (control);

        // Per-performer timbre plus the articulation's colour.
        auto residualSettings = params.residual;
        const float glideAmount = glideSpan > 0.0f ? std::abs (pitchTarget - pitchCurrent) / glideSpan : 0.0f;
        residualSettings.spectralMorph = clampValue (residualSettings.spectralMorph + current.timbreOffset + frame.morphOffset
                                                     + 0.6f * (timbreValue - 0.5f) * timbreAmountCached
                                                     - 0.25f * glideTimbre * glideAmount, 0.0f, 1.0f);

        // The residual is skipped in Physical mode once its fade-out has
        // finished (no CPU cost when unused).
        const bool harmonicActive = harmonicGain.getTarget() > 0.0f || harmonicGain.getCurrent() > 1.0e-4f;
        const bool noiseActive = noiseGain.getTarget() > 0.0f || noiseGain.getCurrent() > 1.0e-4f;
        const bool residualActive = harmonicActive || noiseActive;
        if (residualActive)
        {
            ResidualControl rc;
            rc.frequencyHz = control.frequencyHz * (frame.fingerTouch > 0.0f ? 2.0 : 1.0);
            rc.dynamics = expressionDynamics;
            rc.bowLevel = frame.bowLevel;
            rc.bowPressure = control.bowPressure;
            rc.bowPosition = control.bowPosition;
            rc.bowInContact = control.bowInContact;
            rc.physicalRms = std::sqrt (rmsState);
            residual.setControl (rc, residualSettings, n);
            if (harmonicActive && string.hasPhaseReference() && frame.fingerTouch <= 0.0f)
                residual.setPhaseReference (string.getSamplesSinceCrossing(), bowDown);
        }
        const float noiseMul = frame.noiseMul;

        for (int i = 0; i < n; ++i)
        {
            const float physical = string.process() * makeup;
            rmsState += (physical * physical - rmsState) * rmsCoeff;

            float harmonic = 0.0f, residualNoise = 0.0f;
            if (residualActive)
                residual.process (harmonic, residualNoise, harmonicActive, noiseActive);

            float gain = expressionSmoother.next();
            if (state == State::Stealing)
                gain *= stealFade.next();

            const float d = (physical * physicalGain.next() + harmonic * harmonicGain.next()) * gain;
            const float z = residualNoise * noiseGain.next() * noiseMul * gain;
            const float gl = leftGain.next(), gr = rightGain.next();
            const auto idx = static_cast<size_t> (done + i);
            dryLeft[idx] += d * gl;
            dryRight[idx] += d * gr;
            noiseLeft[idx] += z * gl;
            noiseRight[idx] += z * gr;
        }
        done += n;

        if (state == State::Stealing && ! stealFade.isRamping())
        {
            // Fade finished: the old note is gone; enter the new one now or
            // after the remaining entry delay.
            const bool hasPending = startPending;
            const auto next = pending;
            const int releaseAfter = releaseAfterStart;
            const int remaining = startCountdown;
            reset();
            if (hasPending)
            {
                pending = next;
                startPending = true;
                startCountdown = remaining;
                releaseAfterStart = releaseAfter;
                if (remaining <= 0)
                {
                    startPending = false;
                    beginNote (next);
                }
                else
                {
                    state = State::Waiting;
                }
            }
        }
        else if (state == State::Release && frame.finished && ! startPending && legatoCountdown < 0)
        {
            if (string.getEnergy() < kSilenceEnergy)
            {
                silentSamples += n;
                if (silentSamples >= silenceHold)
                    reset();
            }
            else
            {
                silentSamples = 0;
            }
        }

        if (string.hasBlownUp())
            reset();
    }
}
} // namespace resona
