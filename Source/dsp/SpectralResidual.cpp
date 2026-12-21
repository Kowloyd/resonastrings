#include "SpectralResidual.h"

namespace resona::dsp
{
namespace
{
    constexpr double kAttackTau = 0.035;  // seconds
    constexpr double kReleaseTau = 0.06;
}

void SpectralResidual::prepare (double newSampleRate, std::uint32_t seed)
{
    sampleRate = newSampleRate;
    random.setSeed (seed * 2654435761u + 17u);
    attackDecay = static_cast<float> (std::exp (-1.0 / (kAttackTau * sampleRate)));
    releaseDecay = static_cast<float> (std::exp (-1.0 / (kReleaseTau * sampleRate)));
    burstFilter.setBandpass (sampleRate, 3500.0, 0.5);
    reset();
}

void SpectralResidual::reset() noexcept
{
    for (int k = 0; k < kMaxPartials; ++k)
    {
        // Random start phases: no phase relationship to the waveguide exists
        // anyway, and spread phases avoid a peaky combined waveform.
        const double phase = kTwoPi * (0.5 + 0.5 * random.nextBipolar());
        re[static_cast<size_t> (k)] = static_cast<float> (std::cos (phase));
        im[static_cast<size_t> (k)] = static_cast<float> (std::sin (phase));
        amplitude[static_cast<size_t> (k)] = amplitudeStep[static_cast<size_t> (k)] = 0.0f;
        shimmer[static_cast<size_t> (k)] = 0.0f;
    }
    for (auto& b : bands)
        b.reset();
    bandGain.fill (0.0f);
    bandGainStep.fill (0.0f);
    hissFilter.reset();
    burstFilter.reset();
    hissGain = hissGainStep = 0.0f;
    attackEnv = releaseEnv = 0.0f;
    eventEnv = 0.0f;
    eventDelay = 0;
    eventFilter.reset();
    lastRms = 0.0f;
    wasInContact = false;
    currentFrequency = -1.0;
    activePartials = 0;
    envelopeValid = false;
    phaseLocked = false;
    pendingFlip = 0.0f;
    lastQ = -1.0f;
    noiseFrequency = -1.0;
}

void SpectralResidual::noteOn (float velocity) noexcept
{
    attackEnv = 1.0f;
    attackLevel = 0.3f + 0.7f * clampValue (velocity, 0.0f, 1.0f);
}

void SpectralResidual::setPhaseReference (double samplesSinceCrossing, bool downBow) noexcept
{
    if (currentFrequency <= 0.0)
        return;

    const double w = kTwoPi * currentFrequency / sampleRate;
    const double target = w * samplesSinceCrossing; // desired phase of partial 1

    if (! phaseLocked)
    {
        // First lock (during the attack, while still quiet): set every
        // partial to the Helmholtz pattern. Measured on the waveguide: partial
        // k sits at k * theta + (k - 1) * pi for a down-bow and k * theta for
        // an up-bow (sine phase, theta = phase of the fundamental).
        for (int k = 0; k < kMaxPartials; ++k)
        {
            const double phase = (k + 1) * target + (downBow ? k * kPi : 0.0);
            re[static_cast<size_t> (k)] = static_cast<float> (std::cos (phase));
            im[static_cast<size_t> (k)] = static_cast<float> (std::sin (phase));
        }
        phaseLocked = true;
        lockedDownBow = downBow;
        pendingFlip = 0.0f;
        return;
    }

    // Bow change: the pattern of the even partials flips by pi. Rotate them
    // gradually (~10 ms) instead of jumping.
    if (downBow != lockedDownBow)
    {
        lockedDownBow = downBow;
        pendingFlip += static_cast<float> (kPi);
    }
    if (pendingFlip > 0.0f)
    {
        const float step = std::min (pendingFlip, 0.1f);
        pendingFlip -= step;
        const float c = std::cos (step), s = std::sin (step);
        for (int k = 1; k < kMaxPartials; k += 2) // partials 2, 4, 6, ...
        {
            const auto i = static_cast<size_t> (k);
            const float r = re[i] * c - im[i] * s;
            im[i] = re[i] * s + im[i] * c;
            re[i] = r;
        }
    }

    // Gentle phase-locked loop on the fundamental; partial k is rotated by k
    // times the correction, which keeps the pattern intact.
    const double current = std::atan2 (static_cast<double> (im[0]), static_cast<double> (re[0]));
    const double error = std::remainder (target - current, kTwoPi);
    const double delta = 0.05 * error;
    const float c1 = static_cast<float> (std::cos (delta)), s1 = static_cast<float> (std::sin (delta));
    float ck = c1, sk = s1;
    for (int k = 0; k < kMaxPartials; ++k)
    {
        const auto i = static_cast<size_t> (k);
        const float r = re[i] * ck - im[i] * sk;
        im[i] = re[i] * sk + im[i] * ck;
        re[i] = r;
        const float cn = ck * c1 - sk * s1;
        sk = sk * c1 + ck * s1;
        ck = cn;
    }
}

void SpectralResidual::triggerBurst (float centreHz, float q, float tauSeconds, float level, float delaySeconds) noexcept
{
    eventFilter.setBandpass (sampleRate, centreHz, q);
    eventFilter.reset();
    eventDecay = static_cast<float> (std::exp (-1.0 / (std::max (0.0005, static_cast<double> (tauSeconds)) * sampleRate)));
    eventLevel = level;
    eventEnv = 1.0f;
    eventDelay = static_cast<int> (std::max (0.0f, delaySeconds) * static_cast<float> (sampleRate));
}

void SpectralResidual::noteOff() noexcept
{
    // The release burst fires at the actual bow lift (see setControl).
}

float SpectralResidual::partialEnvelope (int k, float dynamics, float bowPosition, const ResidualSettings& s) noexcept
{
    const float kf = static_cast<float> (k);

    // Spectral tilt: steeper (darker) at pp, flatter (brighter) at ff. The
    // range widens with Dynamic Response.
    const float tilt = 1.25f + (0.5f - dynamics) * (0.4f + 0.8f * s.dynamicResponse);
    float a = std::pow (kf, -tilt);

    // Bow-position dips: harmonics near multiples of 1/beta are weakened,
    // because the bow sits close to one of their nodes.
    const float node = std::abs (std::sin (static_cast<float> (kPi) * kf * bowPosition));
    const float dip = 1.0f - node;
    a *= 1.0f - 0.7f * dip * dip * dip * dip;

    // Morph: warm (sul tasto: upper partials roll off) <-> bright
    // (sul ponticello: weaker fundamental, emphasis around partials 6-20).
    if (s.spectralMorph < 0.5f)
    {
        const float w = (0.5f - s.spectralMorph) * 2.0f;
        const float warm = 1.0f / std::sqrt (1.0f + (kf / 4.0f) * (kf / 4.0f));
        a *= lerp (1.0f, warm, w);
    }
    else
    {
        const float b = (s.spectralMorph - 0.5f) * 2.0f;
        const float octave = std::log2 (kf) - std::log2 (10.0f);
        const float bright = (k == 1 ? 0.55f : 1.0f) * (1.0f + 1.5f * std::exp (-octave * octave / 0.8f));
        a *= lerp (1.0f, bright, b);
    }
    return a;
}

void SpectralResidual::setControl (const ResidualControl& c, const ResidualSettings& s, int samplesUntilNextUpdate) noexcept
{
    const float steps = static_cast<float> (std::max (1, samplesUntilNextUpdate));
    const double f0 = clampValue (c.frequencyHz, 10.0, 0.45 * sampleRate);
    const float dyn = clampValue (c.dynamics, 0.0f, 1.0f);

    // --- Harmonic layer ------------------------------------------------------
    const int detailPartials = 8 + static_cast<int> (s.harmonicDetail * 24.0f);
    const int nyquistPartials = static_cast<int> (0.45 * sampleRate / f0);
    const int n = clampValue (std::min (detailPartials, nyquistPartials), 1, kMaxPartials);

    // Recompute oscillator steps only for an audible change (> 0.02 cents):
    // performer intonation drift moves the pitch a tiny amount every block.
    if (std::abs (f0 - currentFrequency) > 1.2e-5 * f0)
    {
        currentFrequency = f0;
        // Angle-addition recursion (double precision) instead of 64 trig calls.
        const double w = kTwoPi * f0 / sampleRate;
        const double c1 = std::cos (w), s1 = std::sin (w);
        double ck = c1, sk = s1;
        for (int k = 0; k < kMaxPartials; ++k)
        {
            stepCos[static_cast<size_t> (k)] = static_cast<float> (ck);
            stepSin[static_cast<size_t> (k)] = static_cast<float> (sk);
            const double cn = ck * c1 - sk * s1;
            sk = sk * c1 + ck * s1;
            ck = cn;
        }
    }

    // Spectral envelope (transcendental-heavy): only when its inputs move.
    const auto& cs = cachedSettings;
    const bool settingsChanged = s.spectralMorph != cs.spectralMorph || s.dynamicResponse != cs.dynamicResponse;
    if (! envelopeValid || settingsChanged || std::abs (dyn - cachedDynamics) > 0.004f
        || std::abs (c.bowPosition - cachedPosition) > 0.0005f)
    {
        for (int k = 0; k < kMaxPartials; ++k)
            envelope[static_cast<size_t> (k)] = partialEnvelope (k + 1, dyn, c.bowPosition, s);
        cachedDynamics = dyn;
        cachedPosition = c.bowPosition;
        cachedSettings = s;
        envelopeValid = true;
    }

    // Renormalise the rotating phasors (float rounding would slowly change
    // their magnitude) and update slow per-partial shimmer.
    const float shimmerDepth = 0.3f * s.harmonicDetail;
    const float shimmerCoeff = static_cast<float> (1.0 - std::exp (-kTwoPi * 3.0 * steps / sampleRate));
    float envelopeEnergy = 0.0f;
    std::array<float, kMaxPartials> target {};
    for (int k = 0; k < kMaxPartials; ++k)
    {
        const auto i = static_cast<size_t> (k);
        const float mag2 = re[i] * re[i] + im[i] * im[i];
        const float g = 1.5f - 0.5f * mag2;
        re[i] *= g;
        im[i] *= g;

        shimmer[i] += (random.nextBipolar() - shimmer[i]) * shimmerCoeff;
        if (k < n)
        {
            target[i] = envelope[i] * (1.0f + shimmerDepth * shimmer[i]);
            envelopeEnergy += target[i] * target[i];
        }
    }

    // Level: match the RMS of the physical string so the two engines can be
    // balanced continuously and the spectral layer inherits the physical
    // attack and decay.
    const float envelopeRms = std::sqrt (0.5f * envelopeEnergy);
    const float scale = envelopeRms > 1.0e-9f ? c.physicalRms / envelopeRms : 0.0f;
    for (int k = 0; k < kMaxPartials; ++k)
    {
        const auto i = static_cast<size_t> (k);
        amplitudeStep[i] = (target[i] * scale - amplitude[i]) / steps;
    }
    activePartials = std::max (activePartials, n); // fading partials keep running until silent
    if (n < activePartials)
    {
        bool anyAbove = false;
        for (int k = n; k < activePartials; ++k)
            anyAbove = anyAbove || amplitude[static_cast<size_t> (k)] > 1.0e-7f;
        if (! anyAbove)
            activePartials = n;
    }

    // --- Noise layer -----------------------------------------------------------
    // Density: narrow tonal bands (Q 40) .. diffuse breathy noise (Q 3).
    const float q = lerp (40.0f, 3.0f, s.spectralDensity);
    // Noise bands are wide (Q <= 40, >= 2.5 % bandwidth): a 0.5 % pitch
    // change is inaudible in them, so retune only beyond that.
    if (std::abs (q - lastQ) > 0.01f || std::abs (f0 - noiseFrequency) > 0.005 * f0)
    {
        noiseFrequency = f0;
        for (int b = 0; b < kNoiseBands; ++b)
            bands[static_cast<size_t> (b)].setBandpass (sampleRate, std::min (f0 * (b + 1), 0.45 * sampleRate), q);
        hissFilter.setBandpass (sampleRate, clampValue (6.0 * f0, 1500.0, 6000.0), 0.7);
        lastQ = q;
    }

    // Noise follows bow speed and pressure; relatively stronger at pp
    // (a softly bowed note is breathier), more so with high Dynamic Response.
    const float rms = c.physicalRms;
    const float bowMotion = c.bowInContact ? c.bowLevel * (0.4f + 0.6f * c.bowPressure) : 0.0f;
    const float breathiness = 1.0f + (1.0f - dyn) * s.dynamicResponse;
    const float layer = 2.0f * s.bowNoiseLayer;
    const float sustainLevel = 0.35f * rms * s.sustainResidual * layer * bowMotion * breathiness;
    // A band's output RMS grows with bandwidth; compensate so density changes
    // colour, not level.
    const float qCompensation = std::sqrt (q / 10.0f);
    for (int b = 0; b < kNoiseBands; ++b)
    {
        const auto i = static_cast<size_t> (b);
        const float t = (f0 * (b + 1) < 0.45 * sampleRate)
                            ? sustainLevel * qCompensation * envelope[i]
                            : 0.0f;
        bandGainStep[i] = (t - bandGain[i]) / steps;
    }
    hissGainStep = (0.5f * sustainLevel - hissGain) / steps;

    // Release burst at the moment the bow leaves the string.
    if (wasInContact && ! c.bowInContact)
    {
        releaseEnv = 1.0f;
        releaseLevel = 1.5f * lastRms * s.releaseResidual * layer;
    }
    wasInContact = c.bowInContact;
    if (c.bowInContact)
        lastRms = rms;

    // Attack burst amplitude is absolute (it happens before the string has
    // built up), scaled with dynamics.
    attackScale = 0.05f * s.attackResidual * layer * (0.4f + 0.6f * dyn);
}

void SpectralResidual::process (float& harmonic, float& noise, bool computeHarmonic, bool computeNoise) noexcept
{
    float h = 0.0f;
    const int partials = computeHarmonic ? activePartials : 0;
    for (int k = 0; k < partials; ++k)
    {
        const auto i = static_cast<size_t> (k);
        const float nr = re[i] * stepCos[i] - im[i] * stepSin[i];
        const float ni = re[i] * stepSin[i] + im[i] * stepCos[i];
        re[i] = nr;
        im[i] = ni;
        amplitude[i] += amplitudeStep[i];
        h += amplitude[i] * ni;
    }
    harmonic = h;

    const float white = random.nextBipolar();

    // Articulation events are part of the noise layer but always computed
    // (they are short and carry the identity of plucks and strikes).
    float event = 0.0f;
    if (eventEnv > 1.0e-5f)
    {
        if (eventDelay > 0)
            --eventDelay;
        else
        {
            event = eventFilter.process (white) * eventEnv * eventLevel;
            eventEnv *= eventDecay;
        }
    }

    if (! computeNoise)
    {
        noise = event;
        return;
    }

    float n = 0.0f;
    for (int b = 0; b < kNoiseBands; ++b)
    {
        const auto i = static_cast<size_t> (b);
        bandGain[i] += bandGainStep[i];
        n += bandGain[i] * bands[i].process (white);
    }
    hissGain += hissGainStep;
    n += hissGain * hissFilter.process (white);

    if (attackEnv > 1.0e-5f || releaseEnv > 1.0e-5f)
    {
        const float burst = burstFilter.process (white);
        n += burst * (attackEnv * attackLevel * attackScale + releaseEnv * releaseLevel);
        attackEnv *= attackDecay;
        releaseEnv *= releaseDecay;
    }
    noise = n + event;
}
} // namespace resona::dsp
