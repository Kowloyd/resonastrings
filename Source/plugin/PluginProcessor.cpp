#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>

ResonaStringsProcessor::ResonaStringsProcessor()
    : AudioProcessor (BusesProperties()
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Out 2", juce::AudioChannelSet::stereo(), false)
                          .withOutput ("Out 3", juce::AudioChannelSet::stereo(), false)
                          .withOutput ("Out 4", juce::AudioChannelSet::stereo(), false)
                          .withOutput ("Out 5", juce::AudioChannelSet::stereo(), false)),
      state (*this, nullptr, "ResonaStrings", resona::params::createParameterLayout())
{
    globalParams.attach (state);
    articulationParams.attach (state);
    perfParams.attach (state);
    conductorParams.attach (state);
    mixParams.attach (state);
    for (auto& r : requestedArticulations)
        r.store (-1);
    for (auto* p : getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            learnableParameters.add (ranged);
    for (auto& c : controllerToParameter)
        c.store (-1);
    lastArticulationParam.fill (-1);
    for (int i = 0; i < resona::kNumSections; ++i)
        sectionParams[static_cast<size_t> (i)].attach (state, i);
    startTimerHz (4); // message-thread housekeeping (impulse responses)
}

juce::String ResonaStringsProcessor::loadImpulseResponse (const juce::File& file)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
        return "Cannot read " + file.getFileName();
    const double rate = preparedRate > 0.0 ? preparedRate : 48000.0;
    const auto maxIn = static_cast<int> (juce::jmin<juce::int64> (reader->lengthInSamples,
                                          static_cast<juce::int64> (resona::mix::ConvolutionReverb::kMaxSeconds * reader->sampleRate)));
    juce::AudioBuffer<float> in (2, maxIn);
    reader->read (&in, 0, maxIn, 0, true, reader->numChannels > 1);
    if (reader->numChannels == 1)
        in.copyFrom (1, 0, in, 0, 0, maxIn);

    // Resample to the engine rate.
    const double ratio = reader->sampleRate / rate;
    const int outLen = static_cast<int> (maxIn / ratio);
    std::vector<float> l (static_cast<size_t> (outLen)), r (static_cast<size_t> (outLen));
    juce::LagrangeInterpolator il, ir;
    il.process (ratio, in.getReadPointer (0), l.data(), outLen);
    ir.process (ratio, in.getReadPointer (1), r.data(), outLen);

    auto kernel = resona::mix::ConvolutionKernel::build (l, r, rate, resona::mix::ConvolutionReverb::kMaxSeconds);
    if (! engine.getConvolution().setKernel (std::move (kernel)))
        return "Impulse response too long";
    impulseFile = file;
    return {};
}

void ResonaStringsProcessor::resetPatternsToFactory()
{
    engine.getPatternBank().setFactory();
    for (auto* c : customPatternPointers())
        c->setDefault();
}

juce::ValueTree ResonaStringsProcessor::patternsToTree()
{
    return resona::params::patternsToTree (engine.getPatternBank(), customPatternPointers());
}

void ResonaStringsProcessor::patternsFromTree (const juce::ValueTree& tree)
{
    resona::params::patternsFromTree (tree, engine.getPatternBank(), customPatternPointers());
}

void ResonaStringsProcessor::clearImpulseResponse()
{
    engine.getConvolution().setKernel (nullptr);
    impulseFile = juce::File();
}

void ResonaStringsProcessor::timerCallback()
{
    // Kernels the audio thread has swapped out are deleted here.
    engine.getConvolution().takeRetired();
    if (impulseReloadNeeded.exchange (false) && impulseFile.existsAsFile())
        loadImpulseResponse (impulseFile);
}

std::array<resona::perf::ArpCustomPattern*, resona::params::kNumArpBlocks> ResonaStringsProcessor::customPatternPointers() noexcept
{
    std::array<resona::perf::ArpCustomPattern*, resona::params::kNumArpBlocks> p {};
    for (int b = 0; b < resona::params::kNumArpBlocks; ++b)
        p[static_cast<size_t> (b)] = &engine.getRouter().getCustomPattern (b);
    return p;
}

void ResonaStringsProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // All engine memory is allocated here, never in processBlock.
    lastArticulationParam.fill (-1); // re-apply the articulation parameters
    pushParametersToEngine();
    engine.prepare (sampleRate, std::max (32, samplesPerBlock));
    setLatencySamples (engine.getLatencySamples()); // limiter look-ahead (constant)
    if (sampleRate != preparedRate)
    {
        preparedRate = sampleRate;
        impulseReloadNeeded = impulseFile.existsAsFile(); // rebuilt at the new rate on the message thread
    }
}

void ResonaStringsProcessor::releaseResources()
{
    engine.reset();
}

bool ResonaStringsProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    // Section outputs 2..5: off or stereo.
    for (int i = 1; i < layouts.outputBuses.size(); ++i)
        if (! layouts.outputBuses[i].isDisabled() && layouts.outputBuses[i] != juce::AudioChannelSet::stereo())
            return false;
    return true;
}

void ResonaStringsProcessor::pushParametersToEngine() noexcept
{
    engine.setGlobalParameters (globalParams.read());

    articulationParams.read (articulationSettings);
    articulationSettings.tempoBpm = hostTempo;
    engine.setArticulationSettings (articulationSettings);

    perfParams.read (perfSettings);
    conductorParams.read (conductorSettings, perfSettings);
    engine.setConductorSettings (conductorSettings);
    engine.setPerformanceSettings (perfSettings);
    if (const int h = hairpinRequest.exchange (0, std::memory_order_relaxed); h != 0)
        engine.startHairpin (h - 2);

    for (int i = 0; i < resona::kNumSections; ++i)
    {
        resona::mix::StripSettings strip;
        mixParams.readStrip (i, strip);
        engine.setStripSettings (i, strip);
    }
    mixParams.readMaster (masterSettings);
    engine.setMasterSettings (masterSettings);
    mixParams.readReverb (reverbSettings);
    engine.setReverbSettings (reverbSettings);
    engine.setConvolutionLevel (mixParams.convLevel->load());

    for (int i = 0; i < resona::kNumSections; ++i)
    {
        const auto& ptrs = sectionParams[static_cast<size_t> (i)];
        engine.setSectionParameters (i, ptrs.read());

        // Articulation: a parameter change (host automation, GUI) or a GUI
        // request selects it; keyswitches and the CC act inside the engine.
        const int paramValue = juce::roundToInt (ptrs.articulation->load());
        if (paramValue != lastArticulationParam[static_cast<size_t> (i)])
        {
            lastArticulationParam[static_cast<size_t> (i)] = paramValue;
            engine.setSectionArticulation (i, static_cast<resona::Articulation> (paramValue));
        }
        const int requested = requestedArticulations[static_cast<size_t> (i)].exchange (-1, std::memory_order_relaxed);
        if (requested >= 0)
            engine.setSectionArticulation (i, static_cast<resona::Articulation> (requested));
    }
}

int ResonaStringsProcessor::parameterIndex (const juce::String& parameterId) const
{
    for (int i = 0; i < learnableParameters.size(); ++i)
        if (learnableParameters[i]->getParameterID() == parameterId)
            return i;
    return -1;
}

void ResonaStringsProcessor::armMidiLearn (const juce::String& parameterId)
{
    learnParameter.store (parameterIndex (parameterId));
}

void ResonaStringsProcessor::clearMidiMapping (const juce::String& parameterId)
{
    const int index = parameterIndex (parameterId);
    for (auto& c : controllerToParameter)
    {
        int expected = index;
        c.compare_exchange_strong (expected, -1);
    }
}

int ResonaStringsProcessor::getMappedController (const juce::String& parameterId) const
{
    const int index = parameterIndex (parameterId);
    if (index < 0)
        return -1;
    for (int cc = 0; cc < 128; ++cc)
        if (controllerToParameter[static_cast<size_t> (cc)].load() == index)
            return cc;
    return -1;
}

bool ResonaStringsProcessor::isLearning (const juce::String& parameterId) const
{
    const int index = learnParameter.load();
    return index >= 0 && index == parameterIndex (parameterId);
}

void ResonaStringsProcessor::handleControllerForLearn (int controller, int value) noexcept
{
    if (controller < 0 || controller > 127)
        return;
    // Never learned: bank select (0, 32), sustain (64), timbre (74) and the
    // channel-mode messages (120-127), which keep their fixed meanings.
    if (controller == 0 || controller == 32 || controller == 64 || controller == 74 || controller >= 120)
        return;
    // Learn: the first CC after arming takes the parameter (one CC per
    // parameter: an older assignment of the same parameter is removed).
    const int learn = learnParameter.exchange (-1);
    if (learn >= 0)
    {
        for (auto& c : controllerToParameter)
        {
            int expected = learn;
            c.compare_exchange_strong (expected, -1);
        }
        controllerToParameter[static_cast<size_t> (controller)].store (learn);
    }

    const int index = controllerToParameter[static_cast<size_t> (controller)].load (std::memory_order_relaxed);
    if (index >= 0 && index < learnableParameters.size())
        learnableParameters[index]->setValueNotifyingHost (static_cast<float> (value) / 127.0f);
}

void ResonaStringsProcessor::handleMidiMessage (const juce::MidiMessage& m) noexcept
{
    const int channel = m.getChannel();
    if (m.isNoteOn())
        engine.noteOn (channel, m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())
        engine.noteOff (channel, m.getNoteNumber());
    else if (m.isController())
    {
        handleControllerForLearn (m.getControllerNumber(), m.getControllerValue());
        engine.controller (channel, m.getControllerNumber(), m.getControllerValue());
    }
    else if (m.isChannelPressure())
        engine.channelPressure (channel, m.getChannelPressureValue());
    else if (m.isAftertouch())
        engine.polyPressure (channel, m.getNoteNumber(), m.getAfterTouchValue());
    else if (m.isPitchWheel())
        engine.pitchBend (channel, m.getPitchWheelValue());
    else if (m.isAllNotesOff())
        engine.allNotesOff();
    else if (m.isAllSoundOff())
        engine.allSoundOff();
    else if (m.isMidiClock())
        engine.midiClock();
    else if (m.isMidiStart())
        engine.midiStart();
    else if (m.isMidiContinue())
        engine.midiContinue();
    else if (m.isMidiStop())
        engine.midiStop();
    else if (m.isSongPositionPointer())
        engine.midiSongPosition (m.getSongPositionPointerMidiBeat());
}

void ResonaStringsProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    if (buffer.getNumChannels() < 2 || numSamples == 0)
        return;

    // Host tempo and transport (measured tremolo, arpeggiator, sequencer).
    resona::perf::TransportInfo transport;
    if (auto* hostPlayHead = getPlayHead())
        if (const auto position = hostPlayHead->getPosition())
        {
            if (const auto bpm = position->getBpm())
                hostTempo = juce::jlimit (20.0, 400.0, *bpm);
            const auto ppq = position->getPpqPosition();
            transport.hostValid = position->getBpm().hasValue() && ppq.hasValue();
            transport.playing = position->getIsPlaying();
            transport.bpm = hostTempo;
            transport.ppq = ppq.hasValue() ? *ppq : 0.0;
        }

    // One lock-free parameter snapshot per block; the engine smooths internally.
    pushParametersToEngine();
    engine.beginBlock (transport, numSamples);

    float* left = buffer.getWritePointer (0);
    float* right = buffer.getWritePointer (1);

    // Section outputs 2..5 (when the host enabled them).
    std::array<float*, 2 * (resona::mix::kNumOutputs - 1)> aux {};
    for (int bus = 1; bus < resona::mix::kNumOutputs && bus < getBusCount (false); ++bus)
        if (auto* b = getBus (false, bus); b != nullptr && b->isEnabled() && b->getNumberOfChannels() == 2)
        {
            auto busBuffer = getBusBuffer (buffer, false, bus);
            aux[static_cast<size_t> (2 * (bus - 1))] = busBuffer.getWritePointer (0);
            aux[static_cast<size_t> (2 * (bus - 1) + 1)] = busBuffer.getWritePointer (1);
        }
    engine.setAuxOutputs (aux);

    // Sample-accurate MIDI: render up to each event, then apply it.
    int position = 0;
    for (const auto metadata : midi)
    {
        const int eventPos = juce::jlimit (0, numSamples, metadata.samplePosition);
        if (eventPos > position)
        {
            engine.render (left, right, position, eventPos - position);
            position = eventPos;
        }
        handleMidiMessage (metadata.getMessage());
    }
    if (position < numSamples)
        engine.render (left, right, position, numSamples - position);

    for (int i = 0; i < resona::kNumSections; ++i)
    {
        activeVoices[static_cast<size_t> (i)].store (engine.getSection (i).getNumActiveVoices(), std::memory_order_relaxed);
        activeArticulations[static_cast<size_t> (i)].store (static_cast<int> (engine.getSectionArticulation (i)), std::memory_order_relaxed);
        sequencerSteps[static_cast<size_t> (i)].store (engine.getRouter().getSequencerStep (i), std::memory_order_relaxed);
        arpeggiated[static_cast<size_t> (i)].store (engine.getRouter().isArpeggiated (i), std::memory_order_relaxed);
    }
    conductorHairpin.store (engine.getConductor().getHairpin(), std::memory_order_relaxed);
    for (int i = 0; i < resona::kNumSections; ++i)
        sectionPeaks[static_cast<size_t> (i)].store (engine.getSectionPeak (i), std::memory_order_relaxed);
    masterReduction.store (engine.getMasterReductionDb(), std::memory_order_relaxed);
}

void ResonaStringsProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto tree = state.copyState();
    tree.setProperty ("stateVersion", resona::params::kStateVersion, nullptr);

    // MIDI Learn assignments, stored by parameter ID (robust across versions).
    tree.removeChild (tree.getChildWithName ("MidiMap"), nullptr);
    juce::ValueTree map ("MidiMap");
    for (int cc = 0; cc < 128; ++cc)
    {
        const int index = controllerToParameter[static_cast<size_t> (cc)].load();
        if (index >= 0 && index < learnableParameters.size())
            map.setProperty ("cc" + juce::String (cc), learnableParameters[index]->getParameterID(), nullptr);
    }
    tree.appendChild (map, nullptr);

    // Sequencer patterns and arpeggiator custom patterns (Phase 7).
    tree.setProperty ("impulseResponse", impulseFile.getFullPathName(), nullptr);
    tree.setProperty ("presetName", presets.getCurrentName(), nullptr);
    tree.removeChild (tree.getChildWithName ("Patterns"), nullptr);
    tree.appendChild (resona::params::patternsToTree (engine.getPatternBank(), customPatternPointers()), nullptr);
    tree.setProperty ("pluginVersion", JucePlugin_VersionString, nullptr);
    if (auto xml = tree.createXml())
        copyXmlToBinary (*xml, destData);
}

void ResonaStringsProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (state.state.getType()))
        return; // unknown or corrupt data: keep current state rather than half-loading

    auto tree = juce::ValueTree::fromXml (*xml);
    // Version-safe loading: parameters missing from older states keep their
    // defaults; unknown IDs from newer states are ignored by the APVTS.
    // Migration steps for future schema versions go here, keyed on stateVersion.
    const int version = tree.getProperty ("stateVersion", 1);
    juce::ignoreUnused (version);

    for (auto& c : controllerToParameter)
        c.store (-1);
    const auto map = tree.getChildWithName ("MidiMap");
    for (int cc = 0; cc < 128; ++cc)
    {
        const auto id = map.getProperty ("cc" + juce::String (cc)).toString();
        if (id.isNotEmpty())
            controllerToParameter[static_cast<size_t> (cc)].store (parameterIndex (id));
    }
    resona::params::patternsFromTree (tree.getChildWithName ("Patterns"), engine.getPatternBank(), customPatternPointers());
    presets.setCurrentName (tree.getProperty ("presetName", "Init").toString());
    const juce::File ir (tree.getProperty ("impulseResponse").toString());
    if (ir.existsAsFile())
    {
        impulseFile = ir;
        impulseReloadNeeded = true; // loaded on the message thread by the timer
    }
    state.replaceState (tree);
}

juce::AudioProcessorEditor* ResonaStringsProcessor::createEditor()
{
    return new ResonaStringsEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ResonaStringsProcessor();
}
