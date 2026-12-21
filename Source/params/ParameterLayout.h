#pragma once

#include "ParameterIds.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include "engine/EngineTypes.h"
#include "engine/Articulation.h"

namespace resona::params
{
/** Saved-state schema version, bumped whenever a migration step is needed. */
inline constexpr int kStateVersion = 1;

juce::String sectionParamId (int sectionIndex, const char* suffix);

/** Keyswitch note parameter for articulation `index` ("ks_0" .. "ks_18"). */
juce::String keyswitchParamId (int articulationIndex);

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

/** Cached atomic pointers so the audio thread reads parameters lock-free. */
struct SectionParameterPointers
{
    std::atomic<float>* enabled = nullptr;
    std::atomic<float>* volume = nullptr;
    std::atomic<float>* pan = nullptr;
    std::atomic<float>* midiChannel = nullptr;
    std::atomic<float>* bowPressure = nullptr;
    std::atomic<float>* bowSpeed = nullptr;
    std::atomic<float>* bowPosition = nullptr;
    std::atomic<float>* bowNoise = nullptr;
    std::atomic<float>* bowFriction = nullptr;
    std::atomic<float>* damping = nullptr;
    std::atomic<float>* stiffness = nullptr;
    std::atomic<float>* body = nullptr;
    std::atomic<float>* tune = nullptr;
    std::atomic<float>* soundMode = nullptr;
    std::atomic<float>* residualMix = nullptr;
    std::atomic<float>* physicalBlend = nullptr;
    std::atomic<float>* spectralDensity = nullptr;
    std::atomic<float>* harmonicDetail = nullptr;
    std::atomic<float>* noiseLayer = nullptr;
    std::atomic<float>* bodyLayer = nullptr;
    std::atomic<float>* attackResidual = nullptr;
    std::atomic<float>* sustainResidual = nullptr;
    std::atomic<float>* releaseResidual = nullptr;
    std::atomic<float>* spectralMorph = nullptr;
    std::atomic<float>* dynamicResponse = nullptr;
    std::atomic<float>* players = nullptr;
    std::atomic<float>* ensembleMode = nullptr;
    std::atomic<float>* tightness = nullptr;
    std::atomic<float>* timingVariation = nullptr;
    std::atomic<float>* spread = nullptr;
    std::atomic<float>* articulation = nullptr;
    // Phase 6
    std::atomic<float>* env[12] {};
    std::atomic<float>* vib[8] {};
    std::atomic<float>* leg[6] {};

    void attach (juce::AudioProcessorValueTreeState& state, int sectionIndex);
    SectionParameters read() const noexcept;
};

/** Global articulation parameters (spiccato, legato, tremolo, trill,
    articulation CC, keyswitch map). */
struct ArticulationParameterPointers
{
    std::atomic<float>* spiccato[7] {};
    std::atomic<float>* autoLegato = nullptr;
    std::atomic<float>* legatoTime = nullptr;
    std::atomic<float>* shortNoteDetect = nullptr;
    std::atomic<float>* shortNoteTime = nullptr;
    std::atomic<float>* tremoloRate = nullptr;
    std::atomic<float>* measuredDivision = nullptr;
    std::atomic<float>* trillInterval = nullptr;
    std::atomic<float>* trillRate = nullptr;
    std::atomic<float>* articulationCC = nullptr;
    std::array<std::atomic<float>*, kNumArticulations> keyswitches {};

    void attach (juce::AudioProcessorValueTreeState& state);
    /** Fills everything except tempo (taken from the host). */
    void read (ArticulationSettings& s) const noexcept;
};

struct GlobalParameterPointers
{
    std::atomic<float>* masterVolume = nullptr;
    std::atomic<float>* dynamicsSource = nullptr;
    std::atomic<float>* bendRange = nullptr;
    std::atomic<float>* quality = nullptr;
    std::atomic<float>* violinsDivided = nullptr;
    std::atomic<float>* violins2Channel = nullptr;
    std::atomic<float>* pressureTarget = nullptr;
    std::atomic<float>* timbreAmount = nullptr;
    std::atomic<float>* mpeEnabled = nullptr;
    std::atomic<float>* mpeBendRange = nullptr;

    void attach (juce::AudioProcessorValueTreeState& state);
    GlobalParameters read() const noexcept;
};
} // namespace resona::params
