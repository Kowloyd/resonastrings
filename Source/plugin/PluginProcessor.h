#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "engine/ResonaEngine.h"
#include "params/ParameterLayout.h"
#include "params/MidiLearn.h"
#include "params/PerformanceParameters.h"
#include "params/ConductorParameters.h"
#include "params/MixParameters.h"
#include "PresetManager.h"

/** Host-facing wrapper. Owns the parameter tree and translates host MIDI and
    parameters into calls on the JUCE-free resona::ResonaEngine. */
class ResonaStringsProcessor final : public juce::AudioProcessor, public resona::MidiLearnHost, private juce::Timer
{
public:
    ResonaStringsProcessor();
    ~ResonaStringsProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getValueTreeState() noexcept { return state; }

    // MidiLearnHost
    void armMidiLearn (const juce::String& parameterId) override;
    void cancelMidiLearn() override { learnParameter.store (-1); }
    void clearMidiMapping (const juce::String& parameterId) override;
    int getMappedController (const juce::String& parameterId) const override;
    bool isLearning (const juce::String& parameterId) const override;

    /** For the GUI activity indicators (read from the message thread). */
    int getActiveVoiceCount (int sectionIndex) const noexcept
    {
        return activeVoices[static_cast<size_t> (sectionIndex)].load (std::memory_order_relaxed);
    }

    /** Articulation currently playing in a section (keyswitches included). */
    int getActiveArticulation (int sectionIndex) const noexcept
    {
        return activeArticulations[static_cast<size_t> (sectionIndex)].load (std::memory_order_relaxed);
    }

    /** GUI request to select an articulation (applied on the audio thread,
        lock-free). Needed in addition to the parameter, because the
        parameter may already hold this value while a keyswitch changed the
        playing articulation. */
    void requestArticulation (int sectionIndex, int articulationIndex) noexcept
    {
        requestedArticulations[static_cast<size_t> (sectionIndex)].store (articulationIndex, std::memory_order_relaxed);
    }

    // Phase 7: pattern editing (GUI writes the lock-free pattern data directly).
    resona::perf::PatternBank& getPatternBank() noexcept { return engine.getPatternBank(); }
    resona::perf::ArpCustomPattern& getArpCustomPattern (int block) noexcept { return engine.getRouter().getCustomPattern (block); }
    /** Step the sequencer is playing in a section (-1 = idle), for the playhead. */
    int getSequencerStep (int sectionIndex) const noexcept
    {
        return sequencerSteps[static_cast<size_t> (sectionIndex)].load (std::memory_order_relaxed);
    }
    bool isSectionArpeggiated (int sectionIndex) const noexcept
    {
        return arpeggiated[static_cast<size_t> (sectionIndex)].load (std::memory_order_relaxed);
    }

    /** Conductor gesture from the GUI: +1 crescendo, -1 diminuendo, 0 neutral. */
    void requestHairpin (int direction) noexcept { hairpinRequest.store (direction + 2, std::memory_order_relaxed); }
    float getConductorHairpin() const noexcept { return conductorHairpin.load (std::memory_order_relaxed); }
    /** Mixer meters (peak of the last block, linear) and master gain reduction (dB). */
    float getSectionPeak (int section) const noexcept { return sectionPeaks[static_cast<size_t> (section)].load (std::memory_order_relaxed); }
    float getMasterReduction() const noexcept { return masterReduction.load (std::memory_order_relaxed); }

    // Phase 11: presets
    PresetManager& getPresetManager() noexcept { return presets; }
    void resetPatternsToFactory();
    juce::ValueTree patternsToTree();
    void patternsFromTree (const juce::ValueTree& tree);

    /** Convolution reverb impulse response (message thread). Returns an
        error message, or an empty string on success. */
    juce::String loadImpulseResponse (const juce::File& file);
    void clearImpulseResponse();
    juce::String getImpulseResponseName() const { return impulseFile.getFileNameWithoutExtension(); }

private:
    void handleMidiMessage (const juce::MidiMessage& m) noexcept;
    void pushParametersToEngine() noexcept;

    juce::AudioProcessorValueTreeState state;
    resona::ResonaEngine engine;
    resona::params::GlobalParameterPointers globalParams;
    resona::params::ArticulationParameterPointers articulationParams;
    resona::ArticulationSettings articulationSettings;
    std::array<int, resona::kNumSections> lastArticulationParam {};
    std::array<std::atomic<int>, resona::kNumSections> requestedArticulations {};
    std::array<std::atomic<int>, resona::kNumSections> activeArticulations {};
    double hostTempo = 120.0;
    resona::params::PerformanceParameterPointers perfParams;
    resona::perf::PerformanceSettings perfSettings;
    resona::params::ConductorParameterPointers conductorParams;
    resona::ConductorSettings conductorSettings;
    std::atomic<int> hairpinRequest { 0 };       // 0 = none, 1..3 = direction + 2
    std::atomic<float> conductorHairpin { 0.0f };
    resona::params::MixParameterPointers mixParams;
    resona::mix::MasterSettings masterSettings;
    resona::mix::ReverbSettings reverbSettings;
    std::array<std::atomic<float>, resona::kNumSections> sectionPeaks {};
    std::atomic<float> masterReduction { 0.0f };
    juce::File impulseFile;
    std::atomic<bool> impulseReloadNeeded { false };
    double preparedRate = 0.0;
    void timerCallback() override;
    PresetManager presets { *this };
    std::array<std::atomic<int>, resona::kNumSections> sequencerSteps {};
    std::array<std::atomic<bool>, resona::kNumSections> arpeggiated {};
    std::array<resona::perf::ArpCustomPattern*, resona::params::kNumArpBlocks> customPatternPointers() noexcept;

    // MIDI Learn: CC number -> index into learnableParameters (-1 = none).
    int parameterIndex (const juce::String& parameterId) const;
    void handleControllerForLearn (int controller, int value) noexcept;
    juce::Array<juce::RangedAudioParameter*> learnableParameters;
    std::array<std::atomic<int>, 128> controllerToParameter {};
    std::atomic<int> learnParameter { -1 };
    std::array<resona::params::SectionParameterPointers, resona::kNumSections> sectionParams;
    std::array<std::atomic<int>, resona::kNumSections> activeVoices {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ResonaStringsProcessor)
};
