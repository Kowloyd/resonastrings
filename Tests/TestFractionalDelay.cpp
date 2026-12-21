#include "TestHarness.h"
#include "dsp/FractionalDelay.h"

using resona::dsp::FractionalDelay;

TEST ("FractionalDelay: integer delay returns the impulse exactly")
{
    FractionalDelay d;
    d.prepare (64);
    d.setDelay (10.0f);

    int peakIndex = -1;
    for (int n = 0; n < 40; ++n)
    {
        const float out = d.read();
        if (std::abs (out - 1.0f) < 1.0e-6f)
            peakIndex = n;
        d.write (n == 0 ? 1.0f : 0.0f);
    }
    CHECK (peakIndex == 10);
}

TEST ("FractionalDelay: cubic Lagrange is exact on a linear ramp")
{
    FractionalDelay d;
    d.prepare (64);
    d.setDelay (7.3f);

    for (int n = 0; n < 50; ++n)
    {
        const float out = d.read();
        if (n > 12)
            CHECK_NEAR (out, static_cast<double> (n) - 7.3, 1.0e-3);
        d.write (static_cast<float> (n));
    }
}

TEST ("FractionalDelay: delay is clamped to the valid range")
{
    FractionalDelay d;
    d.prepare (32);
    d.setDelay (0.1f);
    CHECK (d.getDelay() >= 2.0f);
    d.setDelay (1.0e6f);
    CHECK (d.getDelay() <= d.getMaximumDelay());
}
