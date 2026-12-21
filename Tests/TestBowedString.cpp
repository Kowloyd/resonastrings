#include "TestHarness.h"
#include "TestSignals.h"
#include "dsp/BowedString.h"

#include <algorithm>
#include <vector>

using namespace resona::dsp;
using resona::test::measureFundamental;
using resona::test::centsBetween;

namespace
{
constexpr double kSampleRate = 48000.0;

std::vector<float> renderBowed (const BowedStringControl& control, double seconds)
{
    BowedString s;
    s.prepare (kSampleRate, 20.0);
    s.setControl (control);
    std::vector<float> out (static_cast<size_t> (seconds * kSampleRate));
    for (auto& x : out)
        x = s.process();
    return out;
}

double rms (const std::vector<float>& x, size_t from)
{
    double e = 0.0;
    for (size_t i = from; i < x.size(); ++i)
        e += x[i] * x[i];
    return std::sqrt (e / static_cast<double> (x.size() - from));
}

/** Brightness proxy: RMS of the first difference over RMS of the signal.
    Rises with high-frequency content. */
double brightness (const std::vector<float>& x, size_t from)
{
    double d = 0.0, e = 0.0;
    for (size_t i = from + 1; i < x.size(); ++i)
    {
        const double diff = x[i] - x[i - 1];
        d += diff * diff;
        e += x[i] * x[i];
    }
    return std::sqrt (d / (e + 1.0e-30));
}

}

TEST ("BowedString: sustained bowing produces a stable tone in tune (A4)")
{
    BowedStringControl c;
    c.frequencyHz = 440.0;
    c.bowVelocity = 0.12f;
    c.bowPressure = 0.45f;
    c.bowNoise = 0.0f;
    c.stiffness = 0.0f;

    const auto out = renderBowed (c, 1.5);
    CHECK (rms (out, out.size() / 2) > 1.0e-3);
    // The intonation servo keeps sustained bowed notes on pitch.
    CHECK_NEAR (centsBetween (measureFundamental (out, 440.0, kSampleRate), 440.0), 0.0, 1.0);
}

TEST ("BowedString: tuning holds across each section's register")
{
    for (double hz : { 41.2, 55.0, 110.0, 196.0, 293.66, 659.25, 1318.5, 2093.0, 2637.0 })
    {
        BowedStringControl c;
        c.frequencyHz = hz;
        c.bowVelocity = 0.12f;
        c.bowPressure = 0.45f;
        c.bowNoise = 0.0f;
        c.stiffness = 0.0f;
        // Same register-dependent decay the voice uses: low strings lose
        // less energy per period.
        c.decaySeconds = 1.5f * static_cast<float> (std::clamp (std::pow (220.0 / hz, 0.75), 0.5, 3.0));
        const auto out = renderBowed (c, 2.0);
        const double error = centsBetween (measureFundamental (out, hz, kSampleRate), hz);
        // 3 cents is below the ~5 cent threshold of audible mistuning; only
        // the lowest open string needs more than 2 s to converge that far.
        if (std::abs (error) > 3.0)
            std::printf ("    pitch error at %.2f Hz: %.2f cents\n", hz, error);
        CHECK (std::abs (error) <= 3.0);
    }
}

TEST ("BowedString: harder, faster bowing is brighter and louder (dynamics change timbre)")
{
    BowedStringControl soft;
    soft.frequencyHz = 220.0;
    soft.bowVelocity = 0.04f;
    soft.bowPressure = 0.25f;
    soft.bowNoise = 0.0f;

    BowedStringControl loud = soft;
    loud.bowVelocity = 0.22f;
    loud.bowPressure = 0.75f;
    loud.bowPosition = 0.08f;

    const auto a = renderBowed (soft, 1.5);
    const auto b = renderBowed (loud, 1.5);
    const size_t from = a.size() / 2;
    CHECK (rms (b, from) > rms (a, from) * 1.5);
    CHECK (brightness (b, from) > brightness (a, from));
}

TEST ("BowedString: output stays finite and bounded at parameter extremes")
{
    for (float pressure : { 0.0f, 1.0f })
        for (float velocity : { -0.4f, 0.0f, 0.4f })
            for (float position : { 0.02f, 0.5f })
                for (double hz : { 25.0, 3000.0 })
                {
                    BowedStringControl c;
                    c.frequencyHz = hz;
                    c.bowPressure = pressure;
                    c.bowVelocity = velocity;
                    c.bowPosition = position;
                    c.friction = 1.0f;
                    c.bowNoise = 1.0f;
                    c.stiffness = 1.0f;
                    c.decaySeconds = 30.0f;
                    const auto out = renderBowed (c, 0.3);
                    bool ok = true;
                    for (float x : out)
                        ok = ok && std::isfinite (x) && std::abs (x) < 50.0f;
                    CHECK (ok);
                }
}

TEST ("BowedString: intonation servo can be disabled and stays within its limit")
{
    BowedString s;
    s.prepare (kSampleRate, 20.0);
    BowedStringControl c;
    c.frequencyHz = 880.0;
    c.bowVelocity = 0.12f;
    c.bowPressure = 0.6f;
    s.setControl (c);
    for (int i = 0; i < 48000; ++i)
        s.process();
    CHECK (std::abs (s.getIntonationCorrectionCents()) <= 60.0);

    BowedString raw;
    raw.prepare (kSampleRate, 20.0);
    raw.setIntonationServoEnabled (false);
    raw.setControl (c);
    for (int i = 0; i < 48000; ++i)
        raw.process();
    CHECK (raw.getIntonationCorrectionCents() == 0.0);
}

TEST ("BowedString: lifting the bow lets the string decay to silence")
{
    BowedString s;
    s.prepare (kSampleRate, 20.0);
    BowedStringControl c;
    c.frequencyHz = 330.0;
    c.bowVelocity = 0.15f;
    c.decaySeconds = 0.5f;
    s.setControl (c);
    for (int i = 0; i < 24000; ++i)
        s.process();
    CHECK (s.getEnergy() > 1.0e-6f);

    c.bowInContact = false;
    s.setControl (c);
    for (int i = 0; i < 96000; ++i) // 2 s, four times the T60
        s.process();
    CHECK (s.getEnergy() < 1.0e-8f);
}
