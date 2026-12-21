#pragma once

#include "DelayLine.h"
#include "dsp/Biquad.h"
#include "dsp/DspMath.h"
#include <array>

namespace resona::mix
{
enum class ReverbMode : int { Room = 0, Chamber, LushHall };

struct ReverbSettings
{
    ReverbMode mode = ReverbMode::Chamber;
    float size = 0.5f;          ///< 0..1: scales every delay of the space
    float decay = 2.2f;         ///< seconds (T60 of the late tail)
    float predelayMs = 15.0f;   ///< 0..250 ms
    float diffusion = 0.7f;     ///< 0..1
    float damping = 0.5f;       ///< 0..1: high-frequency loss in the tail
    float width = 1.0f;         ///< 0..1.5
    float earlyLate = 0.0f;     ///< -1 early only .. +1 late only
    float modulation = 0.5f;    ///< 0..1
    float lowCutHz = 80.0f;     ///< 20..1000 Hz (wet)
    float highCutHz = 12000.0f; ///< 1..20 kHz (wet)
    float mix = 0.0f;           ///< 0 dry .. 0.5 both full .. 1 wet only (main bus); engine default: off
    float grit = 0.0f;          ///< 0..1 character / intensity (see Reverb.cpp)
    float gritTone = 0.5f;      ///< 0..1: frequency region where GRIT acts most (200 Hz .. 8 kHz)
};

/** Global reverb with three structurally different algorithms:
    - Room: 8-line feedback delay network with short lines, dense close early
      reflections, little diffusion and almost no modulation (definition).
    - Chamber: 8 longer lines, a rich, diffused early-reflection cluster,
      four input diffusers and a warm (dark, low-mid weighted) tail.
    - Lush Hall: 16 long lines, six modulated input diffusers, sparse late
      early reflections, slow multi-rate plus random modulation, wide
      decorrelated output.
    GRIT (0..1) changes the character, not the level: band-focused
    saturation inside the tail's feedback, extra early-reflection density,
    tail distortion, spectral roughness (audio-rate amplitude modulation),
    irregular modulation and a grainier diffusion. All of it is bounded and
    level compensated so it never clips by itself. */
class Reverb
{
public:
    static constexpr int kMaxLines = 16;

    void prepare (double sampleRate);
    void reset() noexcept;
    void setSettings (const ReverbSettings& s) noexcept;
    /** Adds the wet signal of (inL, inR) to (outL, outR). */
    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples) noexcept;
    const ReverbSettings& getSettings() const noexcept { return settings; }

private:
    struct ModeShape
    {
        int lines;
        float lineMs[kMaxLines];
        int diffusers;
        float diffuserMs[6];
        int earlyTaps;
        float earlyMinMs, earlyMaxMs, earlyLevel;
        float modDepthMs;
        float warmthDb;
        float outputDecorrelation;
    };
    static const ModeShape& shape (ReverbMode m) noexcept;
    void configure() noexcept;

    ReverbSettings settings, configured;
    bool configuredOnce = false;
    double sr = 48000.0;

    DelayLine predelayLine[2];
    std::array<dsp::Biquad, 2> inLowCut, inHighCut, outLowCut, outHighCut, warmth, gritBand;

    // Input diffusers (Schroeder all-passes)
    DelayLine diffuser[2][6];
    float diffuserLen[6] {};
    float diffCoeff = 0.6f;

    // Early reflections
    static constexpr int kMaxTaps = 48;
    struct Tap { float delay, gainL, gainR; };
    Tap taps[kMaxTaps] {};
    int numTaps = 0, gritTaps = 0;
    DelayLine earlyLine;

    // Late tail (feedback delay network, Householder mixing)
    DelayLine line[kMaxLines];
    float lineLen[kMaxLines] {}, lineGain[kMaxLines] {}, lpState[kMaxLines] {};
    float bandLo[kMaxLines] {}, bandHi[kMaxLines] {};
    double lfoPhase[kMaxLines] {};
    float lfoRate[kMaxLines] {}, randomWalk[kMaxLines] {};
    float modNow[kMaxLines] {}, modStep[kMaxLines] {};   // control-rate modulation, linearly interpolated
    int controlCounter = 0;
    static constexpr int kControlInterval = 32;
    int numLines = 8;
    float dampCoeff = 0.5f, modDepth = 0.0f;
    float gritLo = 0.1f, gritHi = 0.2f;

    // GRIT roughness and outputs
    float roughState = 0.0f, roughTarget = 0.0f;
    int roughCounter = 0;
    float decorState[2] {};
    dsp::Random random { 0x7ea5u };
    dsp::OnePoleSmoother earlyGainS, lateGainS;
};
} // namespace resona::mix
