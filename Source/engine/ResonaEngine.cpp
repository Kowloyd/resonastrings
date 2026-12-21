#include "ResonaEngine.h"

namespace resona
{
using namespace dsp;

ResonaEngine::ResonaEngine()
{
    for (int i = 0; i < kNumSections; ++i)
    {
        sections[static_cast<size_t> (i)] = std::make_unique<SectionEngine> (static_cast<SectionId> (i));
        sections[static_cast<size_t> (i)]->setArticulationSettings (&articulationSettings);
    }
    articulationSettings.keyswitchNotes = articulation::keyswitchLayout (0);
}

void ResonaEngine::prepare (double sampleRate, int maximumBlockSize)
{
    for (auto& s : sections)
        s->prepare (sampleRate, maximumBlockSize);
    router.prepare (sampleRate);
    conductor.prepare (sampleRate);
    maxBlock = std::max (32, maximumBlockSize);
    sampleRateHz = sampleRate;
    for (auto& b : sectionBuffers)
        b.assign (static_cast<size_t> (maxBlock), 0.0f);
    for (auto* b : { &sendL, &sendR, &wetL, &wetR })
        b->assign (static_cast<size_t> (maxBlock), 0.0f);
    for (int i = 0; i < kNumSections; ++i)
        strips[static_cast<size_t> (i)].prepare (sampleRate, i);
    master.prepare (sampleRate);
    reverb.prepare (sampleRate);
    convolution.prepare (sampleRate);
    masterGain.prepare (sampleRate, 0.02);
    reset();
    masterGain.snapTo (decibelsToGain (global.masterVolumeDb));
}

void ResonaEngine::reset() noexcept
{
    router.allNotesOff();
    for (auto& s : sections)
        s->reset();
    channels = {};
    conductor.reset();
    for (auto& st : strips)
        st.reset();
    master.reset();
    reverb.reset();
    for (auto& k : keysDown)
        k.reset();
    numKeysDown = 0;
    for (auto& ch : pedalHeld)
        ch.fill (false);
}

void ResonaEngine::setGlobalParameters (const GlobalParameters& g) noexcept
{
    global = g;
    for (auto& s : sections)
        s->setGlobalParameters (g);
}

int ResonaEngine::getStringBudget() const noexcept
{
    return ensemble::stringBudget (global.quality);
}

void ResonaEngine::setSectionArticulation (int sectionIndex, Articulation a) noexcept
{
    if (sectionIndex < 0 || sectionIndex >= kNumSections)
        return;
    if (conductor.getSettings().articulationLink)
    {
        // Articulation coordination: one change, every section that has it.
        for (auto& s : sections)
            s->setArticulation (a);
        return;
    }
    sections[static_cast<size_t> (sectionIndex)]->setArticulation (a);
}

void ResonaEngine::setPerformanceSettings (const perf::PerformanceSettings& s) noexcept
{
    auto copy = s;
    copy.violinsDivided = global.violinsDivided;
    copy.violins2Channel = global.violins2Channel;
    router.setSettings (copy);
}

void ResonaEngine::setConductorSettings (const ConductorSettings& s) noexcept
{
    conductor.setSettings (s);
    for (int i = 0; i < kNumSections; ++i)
        sections[static_cast<size_t> (i)]->setConductorFrame (conductor.frameFor (i));
}

void ResonaEngine::keyPressed (int channel, int note) noexcept
{
    auto& k = keysDown[static_cast<size_t> (clampValue (channel, 0, kNumMidiChannels))];
    if (k.test (static_cast<size_t> (note)))
        return;
    if (numKeysDown == 0)
        conductor.phraseStart();
    k.set (static_cast<size_t> (note));
    ++numKeysDown;
}

void ResonaEngine::keyReleased (int channel, int note) noexcept
{
    auto& k = keysDown[static_cast<size_t> (clampValue (channel, 0, kNumMidiChannels))];
    if (! k.test (static_cast<size_t> (note)))
        return;
    k.reset (static_cast<size_t> (note));
    if (--numKeysDown == 0)
    {
        conductor.phraseEnd();
        // The release stretch must be in place before the voices release.
        for (int i = 0; i < kNumSections; ++i)
            sections[static_cast<size_t> (i)]->setConductorFrame (conductor.frameFor (i));
    }
}

Articulation ResonaEngine::getSectionArticulation (int sectionIndex) const noexcept
{
    return sections[static_cast<size_t> (clampValue (sectionIndex, 0, kNumSections - 1))]->getArticulation();
}

void ResonaEngine::selectArticulationOnChannel (int channel, Articulation a) noexcept
{
    const bool link = conductor.getSettings().articulationLink;
    for (auto& s : sections)
    {
        const int sc = s->getParameters().midiChannel;
        if (link || sc == 0 || sc == channel)
            s->setArticulation (a);
    }
}

void ResonaEngine::setSectionParameters (int sectionIndex, const SectionParameters& p) noexcept
{
    if (sectionIndex >= 0 && sectionIndex < kNumSections)
        sections[static_cast<size_t> (sectionIndex)]->setParameters (p);
}

ChannelState& ResonaEngine::channelState (int channel) noexcept
{
    return channels[static_cast<size_t> (clampValue (channel, 1, kNumMidiChannels))];
}

void ResonaEngine::noteOn (int channel, int note, float velocity) noexcept
{
    if (velocity <= 0.0f)
    {
        noteOff (channel, note); // MIDI running-status convention
        return;
    }

    // Keyswitches select an articulation and do not sound.
    for (int i = 0; i < kNumArticulations; ++i)
        if (articulationSettings.keyswitchNotes[static_cast<size_t> (i)] == note)
        {
            selectArticulationOnChannel (channel, static_cast<Articulation> (i));
            return;
        }
    keyPressed (channel, note);
    router.inputNoteOn (note, velocity, channel, renderedSamples);
}

bool ResonaEngine::sectionAccepts (int section, int note, int channel) const noexcept
{
    return section >= 0 && section < kNumSections && sections[static_cast<size_t> (section)]->accepts (note, channel);
}

void ResonaEngine::sectionNoteOn (int section, int note, float velocity, int channel) noexcept
{
    // Adaptive CPU management: a section gets an even share of what is left
    // of the string budget among the enabled sections, and always at least
    // one string, so no note is ever dropped; under load a section only gets
    // fewer modeled performers (thinner, never silent).
    int enabled = 0;
    for (auto& s : sections)
        enabled += s->getParameters().enabled ? 1 : 0;
    const int remaining = std::max (0, getStringBudget() - getTotalActiveVoices());
    const int share = std::max (1, remaining / std::max (1, enabled));
    sections[static_cast<size_t> (section)]->noteOn (note, velocity, channel, share);
}

void ResonaEngine::sectionNoteOff (int section, int note, int channel) noexcept
{
    sections[static_cast<size_t> (section)]->noteOff (note, channel);
}

void ResonaEngine::sectionModulation (int section, const perf::PerformanceModulation& m) noexcept
{
    sections[static_cast<size_t> (section)]->setPerformanceModulation (m);
}

void ResonaEngine::sectionArticulationOverride (int section, int articulation) noexcept
{
    sections[static_cast<size_t> (section)]->setArticulationOverride (articulation);
}

void ResonaEngine::beginBlock (const perf::TransportInfo& t, int numSamples) noexcept
{
    router.beginBlock (t, renderedSamples, numSamples);
}

bool ResonaEngine::pedalDown (int channel) const noexcept
{
    const auto c = static_cast<size_t> (clampValue (channel, 1, kNumMidiChannels));
    // In MPE the master channel's pedal applies to every member channel.
    return channels[c].sustain || (global.mpeEnabled && channels[1].sustain);
}

void ResonaEngine::releasePedal (int channel) noexcept
{
    auto releaseChannel = [this] (int ch)
    {
        auto& held = pedalHeld[static_cast<size_t> (ch)];
        for (int n = 0; n < 128; ++n)
            if (held[static_cast<size_t> (n)])
            {
                held[static_cast<size_t> (n)] = false;
                keyReleased (ch, n);
                router.inputNoteOff (n, ch);
            }
    };
    if (global.mpeEnabled && channel == 1)
        for (int ch = 1; ch <= kNumMidiChannels; ++ch)
        {
            if (! channels[static_cast<size_t> (ch)].sustain || ch == 1)
                releaseChannel (ch);
        }
    else
        releaseChannel (clampValue (channel, 1, kNumMidiChannels));
}

void ResonaEngine::channelPressure (int channel, int value) noexcept
{
    const float v = clampValue (static_cast<float> (value) / 127.0f, 0.0f, 1.0f);
    channelState (channel).pressure = v;
    channels[0].pressure = v;
}

void ResonaEngine::polyPressure (int channel, int note, int value) noexcept
{
    const float v = clampValue (static_cast<float> (value) / 127.0f, 0.0f, 1.0f);
    for (auto& s : sections)
        s->polyPressure (note, channel, v);
}

void ResonaEngine::noteOff (int channel, int note) noexcept
{
    if (pedalDown (channel) && note >= 0 && note < 128)
    {
        pedalHeld[static_cast<size_t> (clampValue (channel, 1, kNumMidiChannels))][static_cast<size_t> (note)] = true;
        return;
    }
    keyReleased (channel, note);
    router.inputNoteOff (note, channel);
}

void ResonaEngine::controller (int channel, int number, int value) noexcept
{
    const float v = clampValue (static_cast<float> (value) / 127.0f, 0.0f, 1.0f);
    auto apply = [&] (ChannelState& cs)
    {
        switch (number)
        {
            case 1:  cs.modWheel = v; break;
            case 2:  cs.breath = v; break;
            case 11: cs.expression = v; break;
            case 74: cs.timbre = v; break;
            default: break;
        }
    };
    apply (channelState (channel));
    apply (channels[0]);

    // Articulation CC: the value range is divided evenly over the
    // articulations in their list order.
    if (articulationSettings.articulationCC > 0 && number == articulationSettings.articulationCC)
    {
        const int index = clampValue (value * kNumArticulations / 128, 0, kNumArticulations - 1);
        selectArticulationOnChannel (channel, static_cast<Articulation> (index));
    }

    if (number == 64)
    {
        const bool down = value >= 64;
        auto& cs = channelState (channel);
        const bool wasDown = cs.sustain;
        cs.sustain = down;
        if (wasDown && ! down)
            releasePedal (channel);
    }

    if (number == 120)
        allSoundOff();
    else if (number == 123)
        allNotesOff();
}

void ResonaEngine::pitchBend (int channel, int value14bit) noexcept
{
    const float v = clampValue ((static_cast<float> (value14bit) - 8192.0f) / 8192.0f, -1.0f, 1.0f);
    channelState (channel).pitchBend = v;
    channels[0].pitchBend = v;
}

void ResonaEngine::allNotesOff() noexcept
{
    for (auto& ch : pedalHeld)
        ch.fill (false);
    router.allNotesOff();
    for (auto& k : keysDown)
        k.reset();
    if (numKeysDown > 0)
        conductor.phraseEnd();
    numKeysDown = 0;
    for (auto& s : sections)
        s->releaseAll();
}

void ResonaEngine::allSoundOff() noexcept
{
    for (auto& ch : pedalHeld)
        ch.fill (false);
    router.allNotesOff();
    for (auto& s : sections)
        s->killAll();
}

void ResonaEngine::setStripSettings (int section, const mix::StripSettings& s) noexcept
{
    if (section < 0 || section >= kNumSections)
        return;
    stripSettings[static_cast<size_t> (section)] = s;
    bool anySolo = false;
    for (const auto& st : stripSettings)
        anySolo = anySolo || st.solo;
    for (int i = 0; i < kNumSections; ++i)
        strips[static_cast<size_t> (i)].setSettings (stripSettings[static_cast<size_t> (i)],
                                                    anySolo && ! stripSettings[static_cast<size_t> (i)].solo);
}

void ResonaEngine::renderSections (int startSample, int numSamples) noexcept
{
    if (numSamples <= 0)
        return;
    for (int i = 0; i < kNumSections; ++i)
        sections[static_cast<size_t> (i)]->render (sectionBuffers[static_cast<size_t> (2 * i)].data(),
                                                   sectionBuffers[static_cast<size_t> (2 * i + 1)].data(), startSample, numSamples, channels);
}

void ResonaEngine::render (float* left, float* right, int startSample, int numSamples) noexcept
{
    // Chunks never exceed the prepared block size (the mixer's buffers).
    while (numSamples > 0)
    {
        const int n = std::min (numSamples, maxBlock);
        renderChunk (left, right, startSample, n);
        startSample += n;
        numSamples -= n;
    }
}

void ResonaEngine::renderChunk (float* left, float* right, int startSample, int numSamples) noexcept
{
    for (auto& b : sectionBuffers)
        std::fill (b.begin(), b.begin() + numSamples, 0.0f);
    std::fill (sendL.begin(), sendL.begin() + numSamples, 0.0f);
    std::fill (sendR.begin(), sendR.begin() + numSamples, 0.0f);

    // Arpeggiator and sequencer steps inside this span become events; the
    // span is rendered piecewise so every event lands on its exact sample.
    const std::int64_t abs0 = renderedSamples, abs1 = renderedSamples + numSamples;
    conductor.advance (numSamples, router.getClock().getBpm());
    for (int i = 0; i < kNumSections; ++i)
        sections[static_cast<size_t> (i)]->setConductorFrame (conductor.frameFor (i));
    router.scheduleSteps (abs0, abs1);
    std::int64_t pos = abs0;
    for (;;)
    {
        const std::int64_t next = std::max (pos, router.nextEventTime());
        if (next >= abs1)
            break;
        renderSections (static_cast<int> (pos - abs0), static_cast<int> (next - pos));
        pos = next;
        router.dispatchUntil (next);
    }
    renderSections (static_cast<int> (pos - abs0), static_cast<int> (abs1 - pos));
    renderedSamples = abs1;

    // Mixer: each section's channel (effects, stage, sends), then routing.
    float* mainL = left + startSample;
    float* mainR = right + startSample;
    for (int i = 0; i < kNumSections; ++i)
    {
        float* l = sectionBuffers[static_cast<size_t> (2 * i)].data();
        float* r = sectionBuffers[static_cast<size_t> (2 * i + 1)].data();
        strips[static_cast<size_t> (i)].process (l, r, sendL.data(), sendR.data(), numSamples);
        const int out = clampValue (stripSettings[static_cast<size_t> (i)].output, 0, mix::kNumOutputs - 1);
        float* dl = mainL;
        float* dr = mainR;
        if (out > 0 && aux[static_cast<size_t> (2 * (out - 1))] != nullptr && aux[static_cast<size_t> (2 * (out - 1) + 1)] != nullptr)
        {
            dl = aux[static_cast<size_t> (2 * (out - 1))] + startSample;
            dr = aux[static_cast<size_t> (2 * (out - 1) + 1)] + startSample;
        }
        for (int k = 0; k < numSamples; ++k)
        {
            dl[k] += l[k];
            dr[k] += r[k];
        }
    }

    // Shared reverb on the send bus, wet/dry on the main output.
    const float mixAmount = clampValue (reverb.getSettings().mix, 0.0f, 1.0f);
    if (mixAmount > 0.0f)
    {
        std::fill (wetL.begin(), wetL.begin() + numSamples, 0.0f);
        std::fill (wetR.begin(), wetR.begin() + numSamples, 0.0f);
        // CPU: no input for longer than the tail (2 x decay + pre-delay, plus
        // the convolution length) -> the reverbs are silent, skip them.
        bool sendSilent = true;
        for (int k = 0; k < numSamples && sendSilent; ++k)
            sendSilent = std::abs (sendL[static_cast<size_t> (k)]) < 1.0e-9f && std::abs (sendR[static_cast<size_t> (k)]) < 1.0e-9f;
        sendSilentSamples = sendSilent ? sendSilentSamples + numSamples : 0;
        const auto& rs = reverb.getSettings();
        const double tailSeconds = 2.0 * rs.decay + rs.predelayMs * 0.001 + mix::ConvolutionReverb::kMaxSeconds + 0.5;
        if (static_cast<double> (sendSilentSamples) < tailSeconds * sampleRateHz)
        {
            reverb.process (sendL.data(), sendR.data(), wetL.data(), wetR.data(), numSamples);
            convolution.process (sendL.data(), sendR.data(), wetL.data(), wetR.data(), numSamples, convolutionLevel);
        }
        const float dry = std::min (1.0f, 2.0f * (1.0f - mixAmount)), wet = std::min (1.0f, 2.0f * mixAmount);
        for (int k = 0; k < numSamples; ++k)
        {
            mainL[k] = mainL[k] * dry + wetL[k] * wet;
            mainR[k] = mainR[k] * dry + wetR[k] * wet;
        }
    }

    master.setSettings (masterSettings, router.getClock().getBpm());
    master.process (mainL, mainR, numSamples);

    masterGain.setTarget (decibelsToGain (global.masterVolumeDb));
    for (int k = 0; k < numSamples; ++k)
    {
        const float g = masterGain.next();
        mainL[k] = safetySoftClip (mainL[k] * g);
        mainR[k] = safetySoftClip (mainR[k] * g);
        for (size_t a = 0; a < aux.size(); ++a)
            if (aux[a] != nullptr)
                aux[a][startSample + k] = safetySoftClip (aux[a][startSample + k] * g);
    }
}

int ResonaEngine::getTotalActiveVoices() const noexcept
{
    int n = 0;
    for (const auto& s : sections)
        n += s->getNumActiveVoices();
    return n;
}
} // namespace resona
