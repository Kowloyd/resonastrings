#pragma once

#include "EnsembleModel.h"
#include "Articulation.h"
#include "SectionDefinitions.h"
#include "StringVoice.h"
#include "perf/PerformanceTypes.h"
#include "Conductor.h"
#include <vector>

namespace resona
{
/** One orchestral section: virtual performers, body resonance and mixer
    channel.

    Each note is played by a group of performers. How many of the section's
    players are modeled as individual strings depends on the quality setting
    and the CPU budget (see ensemble::modeledPerformerCap); when fewer strings
    than players are modeled, each modeled string stands for several players
    (level and spread are scaled accordingly). */
class SectionEngine
{
public:
    explicit SectionEngine (SectionId sectionId);

    void prepare (double sampleRate, int maximumBlockSize);
    void reset() noexcept;

    void setParameters (const SectionParameters& p) noexcept;
    void setGlobalParameters (const GlobalParameters& g) noexcept { global = g; }
    void setArticulationSettings (const ArticulationSettings* s) noexcept { articulationSettings = s; }

    /** Sets the section's articulation (keyswitch, CC, parameter or GUI).
        Ignored if the articulation is not available for this section. */
    void setArticulation (Articulation a) noexcept;
    Articulation getArticulation() const noexcept { return activeArticulation; }
    /** Sequencer articulation step: -1 = none (the section's own articulation). */
    void setArticulationOverride (int articulationIndex) noexcept { articulationOverride = articulationIndex; }
    /** The articulation new notes get (override if valid, else the section's). */
    Articulation getEffectiveArticulation() const noexcept;
    /** Rhythmic modulation from the performance sequencer (smoothed here). */
    void setPerformanceModulation (const perf::PerformanceModulation& m) noexcept { perfTarget = m; }
    const perf::PerformanceModulation& getPerformanceModulation() const noexcept { return perfCurrent; }
    /** Phase 8: what the conductor asks of this section for the next block. */
    void setConductorFrame (const ConductorFrame& f) noexcept;
    const ConductorFrame& getConductorFrame() const noexcept { return conductor; }
    const SectionParameters& getParameters() const noexcept { return params; }

    /** True if this section would play the note on this MIDI channel. */
    bool accepts (int note, int midiChannel) const noexcept;

    /** Plays a note with up to `maxNewStrings` modeled performers (the
        engine's CPU budget). Returns the number of strings started. */
    int noteOn (int note, float velocity, int midiChannel, int maxNewStrings = 1 << 30) noexcept;
    void noteOff (int note, int midiChannel) noexcept;
    /** Polyphonic aftertouch (0..1) for a note. */
    void polyPressure (int note, int midiChannel, float value) noexcept;
    void releaseAll() noexcept;
    void killAll() noexcept;

    /** Adds this section's stereo output for [startSample, startSample+num). */
    void render (float* left, float* right, int startSample, int numSamples,
                 const std::array<ChannelState, kNumMidiChannels + 1>& channels) noexcept;

    int getNumActiveVoices() const noexcept;
    /** Performers that received a note but have not entered yet. */
    int getNumWaitingVoices() const noexcept;
    /** Sounding performers playing a given articulation (tests, meters). */
    int countVoicesWithArticulation (Articulation a) const noexcept;
    /** Range (max - min) of the sounding performers' pitch offsets in cents. */
    double getTuningRangeCents() const noexcept;
    /** Current vibrato offset (cents) of every voice slot, 0 for silent ones;
        slots keep their order, so a caller can follow each performer. */
    void getVibratoCents (std::vector<float>& out) const;
    int getVoicePoolSize() const noexcept { return static_cast<int> (voices.size()); }
    /** Modeled strings a new note would get, before the CPU budget. */
    int getModeledPerformersPerNote (bool violinsII = false) const noexcept;
    SectionId getId() const noexcept { return id; }

private:
    StringVoice* findFreeOrStealableVoice() noexcept;
    bool isViolinsIINote (int midiChannel) const noexcept;

    SectionId id;
    const SectionDefinition& definition;
    SectionParameters params;
    GlobalParameters global;
    double sampleRate = 44100.0;

    std::vector<StringVoice> voices;           // pool, sized in the constructor
    std::vector<PerformerProfile> profiles;    // one per possible player
    std::vector<float> dryLeft, dryRight, noiseLeft, noiseRight; // sized in prepare()
    dsp::BodyResonator bodyLeft, bodyRight;
    dsp::BodyResonator residualBodyLeft, residualBodyRight; // "Body Resonance Layer"
    dsp::DcBlocker dcLeft, dcRight;
    dsp::OnePoleSmoother volume;
    dsp::Random noteRandom;                    // fresh per-note randomness (timing jitter)
    std::uint64_t noteCounter = 0;
    bool wasEnabled = true;

    // Phase 5: articulation state
    const ArticulationSettings* articulationSettings = nullptr;
    Articulation activeArticulation = Articulation::Sustain;
    int articulationOverride = -1;
    ConductorFrame conductor;
    SectionParameters voiceParams;   // params as the voices see them (conductor release stretch)
    void updateVoiceParams() noexcept;
    perf::PerformanceModulation perfTarget, perfCurrent;
    double clockSeconds = 0.0;          ///< section time, advanced by render()
    double lastNoteOnSeconds = -1.0e9;
    bool bowToggle = false;             ///< alternates down/up-bow from note to note
    float spiccatoDrift = 0.0f;
};
} // namespace resona
