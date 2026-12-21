#pragma once

#include "MixTypes.h"
#include "DelayLine.h"
#include "dsp/Biquad.h"
#include "dsp/DspMath.h"

namespace resona::mix
{
/** A section's mixer channel: EQ, resonance shaper, saturation, ensemble,
    widener (bypassable), then the stage: image width, distance and depth
    (delay, air absorption, level), early reflections from the section's
    position, direct level, room send; mute / solo. Processes in place and
    adds its room send to the send bus. */
class SectionStrip
{
public:
    void prepare (double sampleRate, int sectionIndex);
    void reset() noexcept;
    void setSettings (const StripSettings& s, bool soloedOut) noexcept;

    void process (float* left, float* right, float* sendLeft, float* sendRight, int numSamples) noexcept;
    float getPeak() const noexcept { return peak; }
    const StripSettings& getSettings() const noexcept { return settings; }

private:
    void updateFilters() noexcept;
    void updateReflections() noexcept;
    float saturate (float x, float& previous) noexcept;

    StripSettings settings, applied;
    bool coefficientsValid = false;
    double sr = 48000.0;
    int section = 0;

    // EQ and resonance shaper
    std::array<dsp::Biquad, 2> lowCut, lowShelf, mid, highShelf, res1, res2, satPre, satPost;
    bool eqActive = false, resActive = false;
    float resonanceHz[2] { 300.0f, 500.0f };

    // Saturation (first-order antiderivative anti-aliasing)
    float satPrev[2] {};
    dsp::DcBlocker satDc[2];

    // Ensemble and widener
    DelayLine ensembleDelay[2];
    double ensemblePhase = 0.0;
    std::array<std::array<float, 2>, 4> apState {};   // decorrelating all-passes (2 per side)
    dsp::Biquad widenerHp;

    // Stage
    DelayLine stageDelay[2];
    struct Tap { float delay; float gainL; float gainR; };
    std::array<Tap, 8> taps {};
    float airState[2] {};
    float erState[2] {};
    dsp::OnePoleSmoother gain, directGain, sendGain, widthSmoother, earlyGain, predelay;
    float airCoeff = 1.0f;
    float peak = 0.0f;
    int idleSamples = 0;   // silent input for this long: the strip's own tails have died away
};
} // namespace resona::mix
