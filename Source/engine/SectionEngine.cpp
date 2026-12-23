#include "SectionEngine.h"

namespace resona
{
using namespace dsp;

SectionEngine::SectionEngine (SectionId sectionId)
    : id (sectionId), definition (getSectionDefinition (sectionId)),
      voices (static_cast<size_t> (getSectionDefinition (sectionId).voicePoolSize))
{
    params.pan = definition.defaultPan;
    params.stiffness = definition.defaultStiffness;
    params.bowPosition = definition.defaultBowPosition;
    params.players = definition.defaultPlayers;
    updateVoiceParams();

    profiles.reserve (static_cast<size_t> (definition.maxPlayers));
    for (int i = 0; i < definition.maxPlayers; ++i)
        profiles.push_back (ensemble::makeProfile (sectionId, i));

    noteRandom.setSeed (0xC0FFEEu + static_cast<std::uint32_t> (sectionId) * 131u);
}

void SectionEngine::prepare (double newSampleRate, int maximumBlockSize)
{
    sampleRate = newSampleRate;
    const auto blockSize = static_cast<size_t> (std::max (1, maximumBlockSize));
    for (auto* b : { &dryLeft, &dryRight, &noiseLeft, &noiseRight })
        b->assign (blockSize, 0.0f);

    // Delay lines only need to reach the section's lowest note minus a full
    // pitch-bend range and detune headroom, which keeps the violin pool small.
    const double lowestHz = 0.9 * midiNoteToHz (definition.lowestNote - 13);
    std::uint32_t seed = 0x1234567u + static_cast<std::uint32_t> (id) * 7919u;
    for (auto& v : voices)
    {
        v.prepare (sampleRate, seed++, lowestHz);
        v.bindParameters (&voiceParams);
    }

    for (auto* b : { &bodyLeft, &bodyRight })
    {
        b->prepare (sampleRate, definition.bodyModes, 1.0f);
        b->setMix (params.bodyAmount);
    }
    for (auto* b : { &residualBodyLeft, &residualBodyRight })
    {
        b->prepare (sampleRate, definition.bodyModes, 1.0f);
        b->setMix (params.bodyLayer);
    }
    dcLeft.prepare (sampleRate);
    dcRight.prepare (sampleRate);
    volume.prepare (sampleRate, 0.02);
    reset();
}

void SectionEngine::reset() noexcept
{
    for (auto& v : voices)
        v.reset();
    for (auto* b : { &bodyLeft, &bodyRight, &residualBodyLeft, &residualBodyRight })
        b->reset();
    dcLeft.reset();
    dcRight.reset();
    volume.snapTo (0.0f);
    perfTarget = {};
    perfCurrent = {};
    articulationOverride = -1;
}

void SectionEngine::updateVoiceParams() noexcept
{
    voiceParams = params;
    voiceParams.envelope.releaseMs = params.envelope.releaseMs * conductor.releaseStretch;
}

void SectionEngine::setConductorFrame (const ConductorFrame& f) noexcept
{
    const bool stretchChanged = f.releaseStretch != conductor.releaseStretch;
    conductor = f;
    if (stretchChanged)
        updateVoiceParams();
}

void SectionEngine::setParameters (const SectionParameters& p) noexcept
{
    params = p;
    params.players = clampValue (p.players, 1, definition.maxPlayers);
    updateVoiceParams();
    bodyLeft.setMix (p.bodyAmount);
    bodyRight.setMix (p.bodyAmount);
    residualBodyLeft.setMix (p.bodyLayer);
    residualBodyRight.setMix (p.bodyLayer);

    // Disabling a section releases its notes naturally instead of cutting
    // them, so switching sections during playback never clicks.
    if (wasEnabled && ! p.enabled)
        releaseAll();
    wasEnabled = p.enabled;
}

void SectionEngine::setArticulation (Articulation a) noexcept
{
    if (articulation::isAvailable (id, a))
        activeArticulation = a;
}

Articulation SectionEngine::getEffectiveArticulation() const noexcept
{
    if (articulationOverride >= 0 && articulationOverride < kNumArticulations)
    {
        const auto a = static_cast<Articulation> (articulationOverride);
        if (articulation::isAvailable (id, a))
            return a;
    }
    return activeArticulation;
}

bool SectionEngine::isViolinsIINote (int midiChannel) const noexcept
{
    return id == SectionId::Violins && global.violinsDivided && midiChannel == global.violins2Channel;
}

bool SectionEngine::accepts (int note, int midiChannel) const noexcept
{
    if (! params.enabled)
        return false;
    // In MPE mode every note arrives on its own member channel: accept all.
    const bool channelOk = global.mpeEnabled || params.midiChannel == 0 || params.midiChannel == midiChannel
                           || isViolinsIINote (midiChannel);
    if (! channelOk)
        return false;
    return note >= definition.lowestNote && note <= definition.highestNote;
}

int SectionEngine::getModeledPerformersPerNote (bool violinsII) const noexcept
{
    int players = params.players;
    if (id == SectionId::Violins && global.violinsDivided)
        players = violinsII ? players / 2 : players - players / 2;
    return clampValue (std::min (std::max (1, players), ensemble::modeledPerformerCap (global.quality)), 1, getVoicePoolSize());
}

StringVoice* SectionEngine::findFreeOrStealableVoice() noexcept
{
    StringVoice* oldestReleasing = nullptr;
    StringVoice* oldest = nullptr;
    for (auto& v : voices)
    {
        if (! v.isActive())
            return &v;
        if (v.isStealing())
            continue;
        if (v.isReleasing() && (oldestReleasing == nullptr || v.getAge() < oldestReleasing->getAge()))
            oldestReleasing = &v;
        if (oldest == nullptr || v.getAge() < oldest->getAge())
            oldest = &v;
    }
    return oldestReleasing != nullptr ? oldestReleasing : oldest;
}

int SectionEngine::noteOn (int note, float velocity, int midiChannel, int maxNewStrings) noexcept
{
    if (! accepts (note, midiChannel))
        return 0;

    static const ArticulationSettings fallback;
    const auto& art = articulationSettings != nullptr ? *articulationSettings : fallback;

    const auto age = ++noteCounter;
    auto amounts = ensemble::computeAmounts (params.ensembleMode, params.tightness, params.timingVariation);
    // Conductor: Common Attack tightens entries and attack differences;
    // inter-section timing delays the whole section.
    amounts.timingMs *= 1.0f - 0.85f * conductor.commonAttack;
    amounts.attack *= 1.0f - conductor.commonAttack;
    const int sectionDelay = std::max (0, conductor.delaySamples);
    const float samplesPerMs = static_cast<float> (sampleRate / 1000.0);
    const double sinceLastNote = (clockSeconds - lastNoteOnSeconds) * 1000.0;
    lastNoteOnSeconds = clockSeconds;

    const auto effective = getEffectiveArticulation();
    Articulation articulationForNote = articulation::isAvailable (id, effective) ? effective : Articulation::Sustain;

    // --- Legato: connect to the most recent held note with a finger change.
    // Applies to the Legato articulation, and (auto legato) to sustained
    // bowings when notes overlap. Notes arriving within a short window of
    // the previous note-on are a chord, not a melodic step.
    constexpr double kChordWindowMs = 40.0;
    const bool legatoArticulation = articulationForNote == Articulation::Legato
                                    || (art.autoLegato && articulation::isSustainedBowing (articulationForNote));
    if (legatoArticulation && sinceLastNote > kChordWindowMs)
    {
        std::uint64_t newestAge = 0;
        int heldNote = -1;
        for (const auto& v : voices)
            if (v.isHeld() && v.getState() != StringVoice::State::Waiting && v.getNote() != note
                && articulation::usesBow (v.getArticulation()) && v.getAge() > newestAge)
            {
                newestAge = v.getAge();
                heldNote = v.getNote();
            }

        if (heldNote >= 0)
        {
            // How the step is played: legato type, string crossing for
            // larger intervals (no slide, a deeper bow ease), bow change
            // probability, envelope behaviour.
            const auto& lg = params.legato;
            const int interval = std::abs (note - heldNote);
            const bool slide = lg.type == LegatoType::Portamento || lg.type == LegatoType::Glissando;
            const bool crossString = ! slide && interval > 5;

            LegatoStep base;
            base.glideTimbre = lg.glideTimbre;
            base.transition.retriggerEnvelope = params.envelope.legatoBehaviour == LegatoEnvelope::Retrigger;
            switch (lg.type)
            {
                case LegatoType::Natural:    base.seconds = art.legatoTimeMs * 0.001f; base.transition.dip = 0.15f; break;
                case LegatoType::Expressive: base.seconds = art.legatoTimeMs * 0.0016f; base.transition.dip = 0.1f; base.transition.swell = 0.12f; break;
                case LegatoType::Portamento: base.seconds = lg.portamentoMs * 0.001f; base.transition.dip = 0.05f; break;
                case LegatoType::Glissando:  base.seconds = lg.glissandoMs * 0.001f; base.transition.dip = 0.03f; base.linear = true; break;
            }
            if (crossString)
            {
                base.seconds = 0.012f;      // the finger lands on another string: no slide
                base.transition.dip = 0.3f; // the bow eases while crossing
                base.glideTimbre = 0.0f;
            }

            for (auto& v : voices)
                if (v.isHeld() && v.getNote() == heldNote)
                {
                    // Each performer changes finger with their own small delay
                    // and (ensemble glissando) their own slide speed.
                    auto step = base;
                    step.seconds *= 1.0f + 0.5f * lg.glideSpread * noteRandom.nextBipolar();
                    step.bowChange = 0.5f + 0.5f * noteRandom.nextBipolar() < lg.bowChange;
                    const int delay = static_cast<int> (0.3f * amounts.timingMs * samplesPerMs * (1.0f + lg.glideSpread)
                                                        * (0.5f + 0.5f * noteRandom.nextBipolar()));
                    v.legatoTo (note, velocity, age, step, delay + sectionDelay);
                }
            return 0;
        }
    }

    // --- Short-note detection: fast repetitions in a sustained articulation
    //     are played as separate detache strokes.
    if (art.shortNoteDetection && sinceLastNote < art.shortNoteMs
        && articulation::isSustainedBowing (articulationForNote) && articulationForNote != Articulation::Legato)
        articulationForNote = Articulation::Detache;

    // Slow performance variation for repeated spiccato.
    if (articulationForNote == Articulation::Spiccato)
    {
        const float v = art.spiccato.variation;
        spiccatoDrift = clampValue (spiccatoDrift * 0.9f + 0.12f * v * noteRandom.nextBipolar(), -0.25f * v, 0.25f * v);
    }
    bowToggle = ! bowToggle;

    // 1) Same pitch already sounding: every performer on it re-bows (bow
    //    change, string keeps vibrating), keeping their own deviations, each
    //    with a small timing offset of their own.
    bool rebowed = false;
    for (auto& v : voices)
    {
        if (v.isActive() && ! v.isStealing() && v.getNote() == note && v.getState() != StringVoice::State::Waiting
            && (! global.mpeEnabled || v.getChannel() == midiChannel))
        {
            PerformerNote n = v.getCurrentNote();
            n.velocity = velocity;
            n.age = age;
            n.articulation = articulationForNote;
            n.noteSeed = noteRandom.nextUInt();
            n.spiccatoDrift = spiccatoDrift;
            n.startDelaySamples = sectionDelay + static_cast<int> (0.3f * amounts.timingMs * samplesPerMs
                                                                   * (0.5f + 0.5f * noteRandom.nextBipolar()));
            v.startNote (n);
            rebowed = true;
        }
    }
    if (rebowed)
        return 0;

    // 2) A new note: a group of performers.
    const bool violinsII = isViolinsIINote (midiChannel);
    const int modeled = std::max (1, std::min (getModeledPerformersPerNote (violinsII), maxNewStrings));

    int playersInGroup = params.players;
    int firstPlayer = 0;
    float groupPanOffset = 0.0f;
    if (id == SectionId::Violins && global.violinsDivided)
    {
        const int half = params.players / 2;
        playersInGroup = violinsII ? half : params.players - half;
        firstPlayer = violinsII ? params.players - half : 0;
        // Traditional seating: Violins II just to the right of Violins I.
        groupPanOffset = violinsII ? 0.18f : -0.12f;
    }
    playersInGroup = std::max (1, playersInGroup);

    // Level: uncorrelated performers add in power, so normalise by
    // 1/sqrt(modeled); a larger section is fuller but only gently louder
    // (+1.5 dB per doubling of players), relative to the default size.
    const float sizeGain = std::pow (static_cast<float> (playersInGroup) / static_cast<float> (definition.defaultPlayers), 0.25f);
    const float level = sizeGain / std::sqrt (static_cast<float> (modeled));

    // When fewer strings than players are modeled, each string stands for a
    // desk: spread the modeled ones over the whole group of players.
    for (int k = 0; k < modeled; ++k)
    {
        const int playerIndex = firstPlayer + (modeled == 1 ? 0 : (k * (playersInGroup - 1)) / (modeled - 1));
        const auto& prof = profiles[static_cast<size_t> (std::min (playerIndex, static_cast<int> (profiles.size()) - 1))];

        PerformerNote n;
        n.note = note;
        n.velocity = clampValue (velocity * (1.0f + 0.5f * amounts.attack * prof.attack), 0.0f, 1.0f);
        n.channel = midiChannel;
        n.age = age;
        n.tuningCents = amounts.tuningCents * prof.tuning;
        n.driftCents = amounts.driftCents * prof.drift;
        n.driftRateHz = 0.08f + 0.25f * prof.driftRate;
        n.pressureScale = 1.0f + amounts.pressure * prof.pressure;
        n.speedScale = 1.0f + amounts.speed * prof.speed;
        n.positionOffset = amounts.position * prof.position;
        n.attackScale = 1.0f + amounts.attack * prof.attack;
        n.releaseScale = 1.0f + amounts.release * prof.release;
        n.timbreOffset = amounts.timbre * prof.timbre;
        // Entry: the performer's tendency plus a little fresh randomness.
        const float jitter = 0.25f * (0.5f + 0.5f * noteRandom.nextBipolar());
        n.startDelaySamples = k == 0 ? 0 : static_cast<int> (amounts.timingMs * samplesPerMs * clampValue (prof.timing * 0.8f + jitter, 0.0f, 1.0f));
        n.startDelaySamples += sectionDelay;
        n.releaseDelaySamples = sectionDelay + static_cast<int> (amounts.releaseTimingMs * samplesPerMs * prof.releaseTiming);
        n.seat = modeled == 1 ? 0.0f : -1.0f + 2.0f * static_cast<float> (k) / static_cast<float> (modeled - 1);
        n.panOffset = groupPanOffset;
        n.level = level;
        n.downBow = prof.startsDownBow != bowToggle;
        n.articulation = articulationForNote;
        n.rateScale = 1.0f + 0.06f * prof.speed;
        n.noteSeed = noteRandom.nextUInt();
        n.spiccatoDrift = spiccatoDrift;
        n.shortNoteSeconds = art.shortNoteDetection ? art.shortNoteMs * 0.001f : 0.0f;
        // Vibrato personality, widened or narrowed by Vibrato Ensemble Spread.
        const float vs = 2.0f * params.vibrato.ensembleSpread;
        n.vibratoRateScale = std::max (0.5f, 1.0f + 0.15f * vs * prof.vibratoRate);
        n.vibratoDepthScale = std::max (0.2f, 1.0f + 0.3f * vs * prof.vibratoDepth);
        if (articulationForNote == Articulation::Spiccato)
            n.startDelaySamples += static_cast<int> (art.spiccato.humanize * 8.0f * samplesPerMs
                                                     * (0.5f + 0.5f * noteRandom.nextBipolar()));

        if (auto* v = findFreeOrStealableVoice())
        {
            if (v->isActive())
                v->stealFor (n);
            else
                v->startNote (n);
        }
    }
    return modeled;
}

void SectionEngine::polyPressure (int note, int midiChannel, float value) noexcept
{
    const bool omni = params.midiChannel == 0 && ! global.mpeEnabled;
    for (auto& v : voices)
        if (v.isActive() && v.getNote() == note && (omni || v.getChannel() == midiChannel))
            v.setPolyPressure (value);
}

void SectionEngine::noteOff (int note, int midiChannel) noexcept
{
    // In MPE the same note number can sound on several member channels.
    const bool omni = params.midiChannel == 0 && ! global.mpeEnabled;
    for (auto& v : voices)
        if (v.isActive() && ! v.hasReleaseRequest() && v.getNote() == note && (omni || v.getChannel() == midiChannel))
            v.releaseNote();
}

void SectionEngine::releaseAll() noexcept
{
    for (auto& v : voices)
        if (v.isActive() && ! v.hasReleaseRequest())
            v.releaseNote();
}

void SectionEngine::killAll() noexcept
{
    for (auto& v : voices)
        v.kill();
}

int SectionEngine::getNumActiveVoices() const noexcept
{
    int n = 0;
    for (const auto& v : voices)
        n += v.isActive() ? 1 : 0;
    return n;
}

int SectionEngine::getNumWaitingVoices() const noexcept
{
    int n = 0;
    for (const auto& v : voices)
        n += v.getState() == StringVoice::State::Waiting ? 1 : 0;
    return n;
}

int SectionEngine::countVoicesWithArticulation (Articulation a) const noexcept
{
    int n = 0;
    for (const auto& v : voices)
        n += v.isActive() && v.getState() != StringVoice::State::Waiting && v.getArticulation() == a ? 1 : 0;
    return n;
}

double SectionEngine::getTuningRangeCents() const noexcept
{
    float lo = 1.0e9f, hi = -1.0e9f;
    for (const auto& v : voices)
        if (v.isActive() && v.getState() != StringVoice::State::Waiting)
        {
            lo = std::min (lo, v.getCurrentTuningCents());
            hi = std::max (hi, v.getCurrentTuningCents());
        }
    return hi >= lo ? static_cast<double> (hi - lo) : 0.0;
}

void SectionEngine::getVibratoCents (std::vector<float>& out) const
{
    out.resize (voices.size());
    for (size_t i = 0; i < voices.size(); ++i)
        out[i] = voices[i].isActive() && voices[i].getState() != StringVoice::State::Waiting ? voices[i].getVibratoCents() : 0.0f;
}

void SectionEngine::render (float* left, float* right, int startSample, int numSamples,
                            const std::array<ChannelState, kNumMidiChannels + 1>& channels) noexcept
{
    if (numSamples <= 0)
        return;

    volume.setTarget (decibelsToGain (params.volumeDb) * conductor.gain);

    const auto& ch = channels[static_cast<size_t> (clampValue (params.midiChannel, 0, kNumMidiChannels))];

    VoiceContext ctx;
    ctx.params = &voiceParams;
    // Conductor: shared dynamics / expression blend the section's channel
    // toward the master (omni) controllers.
    const auto& master = channels[0];
    ctx.expression = ch.expression + (master.expression - ch.expression) * conductor.sharedExpression;
    ctx.dynamicsOffset = conductor.dynamicsOffset;
    ctx.pitchBendSemis = ch.pitchBend * static_cast<float> (global.pitchBendRange);
    ctx.dynamicsFromVelocity = global.dynamicsSource == DynamicsSource::Velocity;
    {
        const float own = global.dynamicsSource == DynamicsSource::Breath ? ch.breath : ch.modWheel;
        const float shared = global.dynamicsSource == DynamicsSource::Breath ? master.breath : master.modWheel;
        ctx.dynamics = own + (shared - own) * conductor.sharedDynamics;
    }
    ctx.decayScale = definition.decayScale;
    ctx.bowResponse = definition.bowResponse;
    ctx.sectionPan = params.pan;
    ctx.spread = params.spread;
    ctx.articulationSettings = articulationSettings;
    ctx.liveArticulation = getEffectiveArticulation();
    ctx.channels = &channels;
    ctx.sectionChannel = &ch;
    ctx.mpe = global.mpeEnabled;
    ctx.mpeBendRange = global.mpeBendRange;
    ctx.masterBendSemis = channels[1].pitchBend * static_cast<float> (global.pitchBendRange);
    ctx.pressureTarget = global.pressureTarget;
    ctx.timbreAmount = global.timbreAmount;

    // Performance-sequencer modulation, smoothed (~15 ms) so steps do not click.
    {
        const float a = 1.0f - static_cast<float> (std::exp (-numSamples / (0.015 * sampleRate)));
        auto glide = [a] (float& c, float t) { c += (t - c) * a; };
        glide (perfCurrent.pressure, perfTarget.pressure);
        glide (perfCurrent.speed, perfTarget.speed);
        glide (perfCurrent.expression, perfTarget.expression);
        glide (perfCurrent.vibrato, perfTarget.vibrato);
        glide (perfCurrent.pitch, perfTarget.pitch);
        glide (perfCurrent.spread, perfTarget.spread);
        ctx.expression = clampValue (ctx.expression * (1.0f + 0.6f * perfCurrent.expression), 0.0f, 1.6f);
        ctx.spread = clampValue (params.spread * (1.0f + perfCurrent.spread), 0.0f, 1.0f);
        ctx.perfPressure = clampValue (perfCurrent.pressure, -1.0f, 1.0f);
        ctx.perfSpeed = clampValue (perfCurrent.speed, -1.0f, 1.0f);
        ctx.perfVibrato = clampValue (perfCurrent.vibrato, -1.0f, 1.0f);
        ctx.perfPitch = clampValue (perfCurrent.pitch, -12.0f, 12.0f);
        ctx.perfSpread = clampValue (perfCurrent.spread, -1.0f, 1.0f);
    }
    clockSeconds += numSamples / sampleRate;

    int offset = 0;
    while (offset < numSamples)
    {
        const int n = std::min (numSamples - offset, static_cast<int> (dryLeft.size()));
        for (auto* b : { &dryLeft, &dryRight, &noiseLeft, &noiseRight })
            std::fill (b->begin(), b->begin() + n, 0.0f);

        for (auto& v : voices)
            if (v.isActive())
                v.render (dryLeft.data(), dryRight.data(), noiseLeft.data(), noiseRight.data(), n, ctx);

        float* l = left + startSample + offset;
        float* r = right + startSample + offset;
        for (int i = 0; i < n; ++i)
        {
            const auto idx = static_cast<size_t> (i);
            const float g = volume.next();
            l[i] += g * dcLeft.process (bodyLeft.process (dryLeft[idx]) + residualBodyLeft.process (noiseLeft[idx]));
            r[i] += g * dcRight.process (bodyRight.process (dryRight[idx]) + residualBodyRight.process (noiseRight[idx]));
        }
        offset += n;
    }
}
} // namespace resona
