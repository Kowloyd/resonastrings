#pragma once

// Signal-analysis helpers for the tests.

#include <cmath>
#include <complex>
#include <vector>

namespace resona::test
{
constexpr double kTestPi = 3.14159265358979323846;

/** Hann-windowed complex demodulation of x at hz, starting at `start`. */
inline std::complex<double> demodulate (const std::vector<float>& x, size_t start, size_t length, double hz, double sampleRate)
{
    std::complex<double> acc = 0.0;
    for (size_t i = 0; i < length; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * kTestPi * static_cast<double> (i) / static_cast<double> (length - 1));
        const double phase = -2.0 * kTestPi * hz * static_cast<double> (start + i) / sampleRate;
        acc += w * static_cast<double> (x[start + i]) * std::complex<double> (std::cos (phase), std::sin (phase));
    }
    return acc;
}

/** Frequency of the fundamental near nominalHz, measured in the second half
    of the signal from the phase advance of the fundamental between two
    windows (coarse, then finer spacing). Unlike autocorrelation peak
    interpolation it is unbiased for short periods, so it can verify tuning
    to a fraction of a cent. */
inline double measureFundamental (const std::vector<float>& x, double nominalHz, double sampleRate)
{
    const size_t length = static_cast<size_t> (std::max (0.02 * sampleRate, 8.0 * sampleRate / nominalHz));
    const size_t start = x.size() / 2;
    double f = nominalHz;
    for (double spacingSeconds : { 0.004, 0.03, 0.15 })
    {
        const auto d = static_cast<size_t> (spacingSeconds * sampleRate);
        if (start + d + length >= x.size())
            break;
        const auto a = demodulate (x, start, length, f, sampleRate);
        const auto b = demodulate (x, start + d, length, f, sampleRate);
        f += std::arg (b / a) / (2.0 * kTestPi * static_cast<double> (d) / sampleRate);
    }
    return f;
}

/** Amplitude of harmonic k of f0 over the second half of x. */
inline double harmonicAmplitude (const std::vector<float>& x, double f0, int k, double sampleRate)
{
    const size_t start = x.size() / 2;
    double re = 0.0, im = 0.0;
    for (size_t i = start; i < x.size(); ++i)
    {
        const double ph = 2.0 * kTestPi * f0 * k * static_cast<double> (i) / sampleRate;
        re += x[i] * std::cos (ph);
        im += x[i] * std::sin (ph);
    }
    return 2.0 * std::sqrt (re * re + im * im) / static_cast<double> (x.size() - start);
}

/** True for a clean Helmholtz-like tone: the fundamental is present and not
    weaker than any of harmonics 2..5 (no octave/whistle flip, no choke). */
inline bool isHelmholtz (const std::vector<float>& x, double f0, double sampleRate)
{
    const double h1 = harmonicAmplitude (x, f0, 1, sampleRate);
    double upper = 0.0;
    for (int k = 2; k <= 5; ++k)
        upper = std::max (upper, harmonicAmplitude (x, f0, k, sampleRate));
    return h1 > 0.01 && h1 > 0.8 * upper;
}

inline double centsBetween (double measured, double expected) { return 1200.0 * std::log2 (measured / expected); }

/** Instantaneous pitch (cents relative to nominalHz) every `hop` samples,
    from the phase advance of the component near nominalHz between two
    adjacent half-windows. Good for vibrato and glides within a few
    semitones of the nominal pitch. */
inline std::vector<double> pitchTrack (const std::vector<float>& x, double nominalHz, double sampleRate,
                                       size_t window = 1200, size_t hop = 240)
{
    std::vector<double> track;
    const size_t half = window / 2;
    for (size_t s = 0; s + window < x.size(); s += hop)
    {
        const auto a = demodulate (x, s, half, nominalHz, sampleRate);
        const auto b = demodulate (x, s + half, half, nominalHz, sampleRate);
        const double f = nominalHz + std::arg (b / a) / (2.0 * kTestPi * static_cast<double> (half) / sampleRate);
        track.push_back (centsBetween (std::max (1.0, f), nominalHz));
    }
    return track;
}
} // namespace resona::test
