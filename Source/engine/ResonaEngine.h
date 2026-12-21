#pragma once

#include "SectionEngine.h"
#include "EnsembleModel.h"
#include "Conductor.h"
#include "mix/SectionStrip.h"
#include "mix/MasterBus.h"
#include "mix/Reverb.h"
#include "mix/Convolution.h"
#include "perf/PerformanceRouter.h"
#include <bitset>
#include <vector>
#include <memory>

namespace resona
{
/** Top-level, host-independent instrument engine.

    The plugin layer translates host MIDI into these calls and renders between
    events for sample-accurate timing. Nothing here allocates after prepare(). */
class ResonaEngine final : private perf::NoteSink
{
public:
    ResonaEngine();

    void prepare (double sampleRate, int maximumBlockSize);
    void reset() noexcept;

    void setGlobalParameters (const GlobalParameters& g) noexcept;
    void setSectionParameters (int sectionIndex, const SectionParameters& p) noexcept;

    /** Articulation behaviour, keyswitch map, articulation CC. */
    void setArticulationSettings (const ArticulationSettings& s) noexcept { articulationSettings = s; }
    const ArticulationSettings& getArticulationSettings() const noexcept { return articulationSettings; }
    /** Parameter / GUI selection of a section's articulation. */
    void setSectionArticulation (int sectionIndex, Articulation a) noexcept;
    Articulation getSectionArticulation (int sectionIndex) const noexcept;

    // Phase 7: arpeggiator, performance sequencer, clock
    void setPerformanceSettings (const perf::PerformanceSettings& s) noexcept;
    /** Call once per audio block, before its MIDI and render calls. */
    void beginBlock (const perf::TransportInfo& t, int numSamples) noexcept;
    perf::PerformanceRouter& getRouter() noexcept { return router; }
    perf::PatternBank& getPatternBank() noexcept { return router.getPatternBank(); }
    void midiClock() noexcept   { router.getClock().midiClockTick (renderedSamples); }
    void midiStart() noexcept   { router.getClock().midiStart (renderedSamples); }
    void midiContinue() noexcept { router.getClock().midiContinue (renderedSamples); }
    void midiStop() noexcept    { router.getClock().midiStop (renderedSamples); }
    void midiSongPosition (int sixteenths) noexcept { router.getClock().midiSongPosition (sixteenths); }

    // Phase 9-10: stage, mixer, effects, reverb
    void setStripSettings (int section, const mix::StripSettings& s) noexcept;
    void setMasterSettings (const mix::MasterSettings& s) noexcept { masterSettings = s; }
    void setReverbSettings (const mix::ReverbSettings& s) noexcept { reverb.setSettings (s); }
    /** Convolution reverb (global, on the send bus): level 0..1. Kernels are
        loaded on the message thread through getConvolution(). */
    void setConvolutionLevel (float level) noexcept { convolutionLevel = level; }
    mix::ConvolutionReverb& getConvolution() noexcept { return convolution; }
    /** Section outputs 2..5 (index 1..4) for the next render calls; nullptr
        routes a section set to that output to the main output. */
    void setAuxOutputs (const std::array<float*, 2 * (mix::kNumOutputs - 1)>& buffers) noexcept { aux = buffers; }
    float getSectionPeak (int section) const noexcept { return strips[static_cast<size_t> (section)].getPeak(); }
    float getMasterReductionDb() const noexcept { return master.getGainReductionDb(); }
    /** Constant (the limiter's look-ahead), whether or not the limiter is on. */
    int getLatencySamples() const noexcept { return master.getLatencySamples(); }

    // Phase 8: conductor (divisi settings travel with the performance settings)
    void setConductorSettings (const ConductorSettings& s) noexcept;
    /** Crescendo (+1), diminuendo (-1), back to neutral (0). */
    void startHairpin (int direction) noexcept { conductor.startHairpin (direction); }
    const Conductor& getConductor() const noexcept { return conductor; }

    // MIDI (channels are 1..16)
    void noteOn (int channel, int note, float velocity) noexcept;
    void noteOff (int channel, int note) noexcept;
    void controller (int channel, int number, int value) noexcept;
    void pitchBend (int channel, int value14bit) noexcept;
    void channelPressure (int channel, int value) noexcept;
    void polyPressure (int channel, int note, int value) noexcept;
    void allNotesOff() noexcept;
    void allSoundOff() noexcept;

    /** Clears nothing: adds into the buffers. Call with zeroed buffers. */
    void render (float* left, float* right, int startSample, int numSamples) noexcept;

    SectionEngine& getSection (int index) noexcept { return *sections[static_cast<size_t> (index)]; }
    int getTotalActiveVoices() const noexcept;
    /** Strings the current quality setting allows across all sections. */
    int getStringBudget() const noexcept;
    /** True while the sustain pedal (CC64) is down on `channel`. */
    bool pedalDown (int channel) const noexcept;

private:
    ChannelState& channelState (int channel) noexcept;
    void renderSections (int startSample, int numSamples) noexcept;
    void renderChunk (float* left, float* right, int startSample, int numSamples) noexcept;

    // perf::NoteSink
    bool sectionAccepts (int section, int note, int channel) const noexcept override;
    void sectionNoteOn (int section, int note, float velocity, int channel) noexcept override;
    void sectionNoteOff (int section, int note, int channel) noexcept override;
    void sectionModulation (int section, const perf::PerformanceModulation& m) noexcept override;
    void sectionArticulationOverride (int section, int articulation) noexcept override;

    std::array<std::unique_ptr<SectionEngine>, kNumSections> sections;
    std::array<ChannelState, kNumMidiChannels + 1> channels {}; // [0] = omni (latest from any channel)
    ArticulationSettings articulationSettings;
    std::array<std::array<bool, 128>, kNumMidiChannels + 1> pedalHeld {}; // notes held by CC64
    void releasePedal (int channel) noexcept;
    /** Applies an articulation to every section listening on `channel`. */
    void selectArticulationOnChannel (int channel, Articulation a) noexcept;
    GlobalParameters global;
    dsp::OnePoleSmoother masterGain;
    perf::PerformanceRouter router { *this };
    std::array<mix::SectionStrip, kNumSections> strips;
    std::array<mix::StripSettings, kNumSections> stripSettings {};
    mix::MasterBus master;
    mix::MasterSettings masterSettings;
    mix::Reverb reverb;
    mix::ConvolutionReverb convolution;
    float convolutionLevel = 0.0f;
    std::int64_t sendSilentSamples = 0;
    std::array<std::vector<float>, 2 * kNumSections> sectionBuffers;
    std::vector<float> sendL, sendR, wetL, wetR;
    std::array<float*, 2 * (mix::kNumOutputs - 1)> aux {};
    int maxBlock = 512;
    double sampleRateHz = 48000.0;
    Conductor conductor;
    std::array<std::bitset<128>, kNumMidiChannels + 1> keysDown {}; // phrase tracking (after the pedal)
    int numKeysDown = 0;
    void keyPressed (int channel, int note) noexcept;
    void keyReleased (int channel, int note) noexcept;
    std::int64_t renderedSamples = 0;   // absolute sample time (start of the next render)
};
} // namespace resona
