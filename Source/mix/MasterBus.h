#pragma once

#include "MixTypes.h"
#include "DelayLine.h"
#include "dsp/Biquad.h"
#include "dsp/DspMath.h"

namespace resona::mix
{
/** Global effects on the main output, in order: delay (tempo-synced,
    ping-pong), spectral shaper (four bands plus dynamic presence control),
    master compressor, look-ahead limiter. Each stage costs nothing while
    off or neutral. */
class MasterBus
{
public:
    void prepare (double sampleRate);
    void reset() noexcept;
    void setSettings (const MasterSettings& s, double bpm) noexcept;
    void process (float* left, float* right, int numSamples) noexcept;
    float getGainReductionDb() const noexcept { return reductionDb; }
    int getLatencySamples() const noexcept { return limiterDelay; }

private:
    void updateShaper (float dynamicPresenceDb) noexcept;

    MasterSettings settings;
    double sr = 48000.0, bpm = 120.0;

    // Delay
    DelayLine delay[2];
    dsp::OnePoleSmoother delayTime;
    float fbState[2] {};
    dsp::Biquad fbHighpass[2];

    // Spectral shaper
    std::array<dsp::Biquad, 2> low, body, presence, air;
    dsp::Biquad detector;
    float presenceEnv = 0.0f, appliedPresence = 999.0f;
    bool shaperActive = false;

    // Compressor
    float rmsState = 0.0f, compGainDb = 0.0f;

    // Limiter (look-ahead)
    DelayLine limitDelay[2];
    int limiterDelay = 0;
    float limitGain = 1.0f;
    float holdPeak = 0.0f;
    int holdCount = 0;
    float reductionDb = 0.0f;
};
} // namespace resona::mix
