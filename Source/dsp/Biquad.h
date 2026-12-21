#pragma once

#include "DspMath.h"
#include <utility>

namespace resona::dsp
{
/** Transposed direct form II biquad. Coefficients are computed off the audio
    hot path (prepare / control-rate updates). */
class Biquad
{
public:
    /** RBJ band-pass with constant 0 dB peak gain. */
    void setBandpass (double sampleRate, double frequency, double q) noexcept
    {
        const double f = clampValue (frequency, 10.0, 0.45 * sampleRate);
        const double w = kTwoPi * f / sampleRate;
        const double alpha = std::sin (w) / (2.0 * std::max (0.1, q));
        const double a0 = 1.0 + alpha;
        b0 = static_cast<float> (alpha / a0);
        b1 = 0.0f;
        b2 = static_cast<float> (-alpha / a0);
        a1 = static_cast<float> (-2.0 * std::cos (w) / a0);
        a2 = static_cast<float> ((1.0 - alpha) / a0);
    }

    // RBJ cookbook filters (Phase 9 mixer, stage and reverb).
    void setIdentity() noexcept { b0 = 1.0f; b1 = b2 = a1 = a2 = 0.0f; }

    void setLowpass (double sampleRate, double frequency, double q = 0.7071) noexcept
    {
        const auto [w, alpha] = prewarp (sampleRate, frequency, q);
        const double c = std::cos (w), a0 = 1.0 + alpha;
        set ((1.0 - c) * 0.5 / a0, (1.0 - c) / a0, (1.0 - c) * 0.5 / a0, -2.0 * c / a0, (1.0 - alpha) / a0);
    }

    void setHighpass (double sampleRate, double frequency, double q = 0.7071) noexcept
    {
        const auto [w, alpha] = prewarp (sampleRate, frequency, q);
        const double c = std::cos (w), a0 = 1.0 + alpha;
        set ((1.0 + c) * 0.5 / a0, -(1.0 + c) / a0, (1.0 + c) * 0.5 / a0, -2.0 * c / a0, (1.0 - alpha) / a0);
    }

    void setPeak (double sampleRate, double frequency, double q, double gainDb) noexcept
    {
        const auto [w, alpha] = prewarp (sampleRate, frequency, q);
        const double A = std::pow (10.0, gainDb / 40.0), c = std::cos (w), a0 = 1.0 + alpha / A;
        set ((1.0 + alpha * A) / a0, -2.0 * c / a0, (1.0 - alpha * A) / a0, -2.0 * c / a0, (1.0 - alpha / A) / a0);
    }

    void setLowShelf (double sampleRate, double frequency, double gainDb) noexcept
    {
        const auto [w, alpha] = prewarp (sampleRate, frequency, 0.7071);
        const double A = std::pow (10.0, gainDb / 40.0), c = std::cos (w), sq = 2.0 * std::sqrt (A) * alpha;
        const double a0 = (A + 1.0) + (A - 1.0) * c + sq;
        set (A * ((A + 1.0) - (A - 1.0) * c + sq) / a0, 2.0 * A * ((A - 1.0) - (A + 1.0) * c) / a0,
             A * ((A + 1.0) - (A - 1.0) * c - sq) / a0, -2.0 * ((A - 1.0) + (A + 1.0) * c) / a0,
             ((A + 1.0) + (A - 1.0) * c - sq) / a0);
    }

    void setHighShelf (double sampleRate, double frequency, double gainDb) noexcept
    {
        const auto [w, alpha] = prewarp (sampleRate, frequency, 0.7071);
        const double A = std::pow (10.0, gainDb / 40.0), c = std::cos (w), sq = 2.0 * std::sqrt (A) * alpha;
        const double a0 = (A + 1.0) - (A - 1.0) * c + sq;
        set (A * ((A + 1.0) + (A - 1.0) * c + sq) / a0, -2.0 * A * ((A - 1.0) + (A + 1.0) * c) / a0,
             A * ((A + 1.0) + (A - 1.0) * c - sq) / a0, 2.0 * ((A - 1.0) - (A + 1.0) * c) / a0,
             ((A + 1.0) - (A - 1.0) * c - sq) / a0);
    }

    void reset() noexcept { z1 = z2 = 0.0f; }

    float process (float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

private:
    static std::pair<double, double> prewarp (double sampleRate, double frequency, double q) noexcept
    {
        const double f = clampValue (frequency, 10.0, 0.45 * sampleRate);
        const double w = kTwoPi * f / sampleRate;
        return { w, std::sin (w) / (2.0 * std::max (0.05, q)) };
    }
    void set (double nb0, double nb1, double nb2, double na1, double na2) noexcept
    {
        b0 = static_cast<float> (nb0); b1 = static_cast<float> (nb1); b2 = static_cast<float> (nb2);
        a1 = static_cast<float> (na1); a2 = static_cast<float> (na2);
    }

    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
    float z1 = 0.0f, z2 = 0.0f;
};
} // namespace resona::dsp
