#include "PerformanceRouter.h"
#include <cmath>
#include <algorithm>
#include <limits>

namespace resona::perf
{
using dsp::clampValue;

namespace
{
    constexpr double kNever = -1.0e18;
    constexpr double kEps = 1.0e-9;

    /** Groove: extra delay (fraction of a step) and velocity factor per step. */
    void grooveFor (Groove g, std::int64_t k, float& delay, float& velocity) noexcept
    {
        const bool odd = (k & 1) != 0;
        const bool beat = (k & 3) == 0;
        delay = 0.0f;
        velocity = 1.0f;
        switch (g)
        {
            case Groove::Straight: break;
            case Groove::Shuffle:  if (odd) { delay = 0.33f; velocity = 0.85f; } break;
            case Groove::LaidBack: if (! beat) delay = 0.12f; else velocity = 1.05f; break;
            case Groove::Pulse:    velocity = beat ? 1.15f : 0.85f; break;
            case Groove::Drive:    if (odd) { delay = 0.05f; velocity = 0.9f; } else velocity = 1.1f; break;
        }
    }

    /** Deterministic per-step threshold for pattern morphing. */
    float morphThreshold (int step) noexcept
    {
        const double x = std::fmod ((step + 1) * 0.6180339887498949, 1.0);
        return static_cast<float> (x);
    }
}

// =============================================================================
// Clock
// =============================================================================

void PerformanceClock::setSource (ClockSource s, double tempo) noexcept
{
    source = s;
    internalTempo = clampValue (tempo, 20.0, 400.0);
}

double PerformanceClock::ppqAt (std::int64_t abs) const noexcept
{
    if (locked && source == ClockSource::Host)
        return hostPpq + samplesToQuarters (static_cast<double> (abs - hostAbs));
    if (locked && source == ClockSource::MidiClock)
    {
        const double base = static_cast<double> (midiTicks) / 24.0;
        if (skipNextTick || lastTickAbs < 0 || abs < lastTickAbs)
            return base;
        return base + std::min (1.0 / 24.0 - 1.0e-7, samplesToQuarters (static_cast<double> (abs - lastTickAbs)));
    }
    return freePpq + samplesToQuarters (static_cast<double> (abs - freeAbs));
}

void PerformanceClock::restartFree (std::int64_t abs) noexcept
{
    freePpq = 0.0;
    freeAbs = abs;
}

bool PerformanceClock::beginBlock (const TransportInfo& t, std::int64_t abs, int numSamples) noexcept
{
    bool changed = false;
    auto goFree = [&] (double newBpm)
    {
        if (locked)
        {
            changed = true;     // stopped: restart the free clock here
            locked = false;
            freePpq = 0.0;
            freeAbs = abs;
        }
        else
        {
            freePpq = ppqAt (abs); // rebase before a tempo change
            freeAbs = abs;
        }
        bpm = clampValue (newBpm, 20.0, 400.0);
    };

    switch (source)
    {
        case ClockSource::Host:
            if (t.hostValid && t.playing)
            {
                if (! locked || ! hostWasPlaying)
                    changed = true;
                else if (expectedNextPpq >= 0.0 && std::abs (t.ppq - expectedNextPpq) > 0.05)
                    changed = true; // relocation or loop
                locked = true;
                hostWasPlaying = true;
                bpm = clampValue (t.bpm, 20.0, 400.0);
                hostPpq = t.ppq;
                hostAbs = abs;
                expectedNextPpq = t.ppq + samplesToQuarters (numSamples);
            }
            else
            {
                hostWasPlaying = false;
                expectedNextPpq = -1.0;
                goFree (t.hostValid ? t.bpm : internalTempo);
            }
            break;

        case ClockSource::Internal:
            hostWasPlaying = false;
            goFree (internalTempo);
            break;

        case ClockSource::MidiClock:
            hostWasPlaying = false;
            if (midiRunning)
            {
                if (! locked)
                    changed = true;
                locked = true;
                if (tickInterval > 0.0)
                    bpm = clampValue (60.0 * sr / (24.0 * tickInterval), 20.0, 400.0);
            }
            else
            {
                goFree (tickInterval > 0.0 ? 60.0 * sr / (24.0 * tickInterval) : internalTempo);
            }
            break;
    }
    return changed;
}

void PerformanceClock::midiClockTick (std::int64_t abs) noexcept
{
    if (lastTickAbs >= 0)
    {
        const double interval = static_cast<double> (abs - lastTickAbs);
        if (interval > 0.0 && interval < sr) // at least 2.5 BPM
            tickInterval = tickInterval > 0.0 ? 0.85 * tickInterval + 0.15 * interval : interval;
    }
    if (midiRunning)
    {
        if (skipNextTick)
            skipNextTick = false; // the first tick after Start marks position 0
        else
            ++midiTicks;
        if (tickInterval > 0.0 && source == ClockSource::MidiClock)
            bpm = clampValue (60.0 * sr / (24.0 * tickInterval), 20.0, 400.0);
    }
    lastTickAbs = abs;
}

void PerformanceClock::midiStart (std::int64_t abs) noexcept
{
    midiRunning = true;
    midiTicks = 0;
    skipNextTick = true;
    lastTickAbs = abs;
    midiChanged = true;
    if (source == ClockSource::MidiClock)
        locked = true;
}

void PerformanceClock::midiContinue (std::int64_t abs) noexcept
{
    midiRunning = true;
    lastTickAbs = abs;
    midiChanged = true;
    if (source == ClockSource::MidiClock)
        locked = true;
}

void PerformanceClock::midiStop (std::int64_t abs) noexcept
{
    midiRunning = false;
    midiChanged = true;
    if (source == ClockSource::MidiClock && locked)
    {
        locked = false;
        freePpq = 0.0;
        freeAbs = abs;
    }
}

void PerformanceClock::midiSongPosition (int sixteenths) noexcept
{
    midiTicks = static_cast<std::int64_t> (std::max (0, sixteenths)) * 6;
    midiChanged = true;
}

// =============================================================================
// Router
// =============================================================================

PerformanceRouter::PerformanceRouter (NoteSink& s) : sink (s)
{
    for (int i = 0; i < kNumSections; ++i)
    {
        lanes[static_cast<size_t> (i)].rng.setSeed (0x2545f491u + static_cast<std::uint32_t> (i) * 0x9e3779b9u);
        lanes[static_cast<size_t> (i)].lastArpPpq = kNever;
        lanes[static_cast<size_t> (i)].lastSeqPpq = kNever;
    }
    for (auto& c : customPatterns)
        c.setDefault();
}

void PerformanceRouter::prepare (double sr) noexcept
{
    sampleRate = sr;
    clock.prepare (sr);
}

void PerformanceRouter::setSettings (const PerformanceSettings& s) noexcept
{
    settings = s;
}

const ArpSettings& PerformanceRouter::arpSettingsFor (int section) const noexcept
{
    return settings.arpRouting == ArpRouting::Independent ? settings.arpSection[static_cast<size_t> (section)] : settings.arpGlobal;
}

const SeqPattern* PerformanceRouter::patternFor (int section, const SeqPattern** morphTarget, float& morph) const noexcept
{
    const auto& ss = settings.seqSection[static_cast<size_t> (section)];
    *morphTarget = nullptr;
    morph = 0.0f;
    if (ss.routing == SeqSectionRouting::Own)
        return &bank[ss.pattern];
    const auto& seq = settings.seq;
    const int slot = clampValue (seq.activeSlot, 0, kNumPatternSlots - 1);
    const int target = clampValue (seq.morphSlot, 0, kNumPatternSlots - 1);
    if (target != slot && seq.morph > 0.0f)
    {
        *morphTarget = &bank[seq.slotPattern[static_cast<size_t> (target)]];
        morph = clampValue (seq.morph, 0.0f, 1.0f);
    }
    return &bank[seq.slotPattern[static_cast<size_t> (slot)]];
}

SeqMode PerformanceRouter::patternMode (int section) const noexcept
{
    const SeqPattern* q = nullptr;
    float morph = 0.0f;
    const auto* p = patternFor (section, &q, morph);
    const auto* chosen = (q != nullptr && morph >= 0.5f) ? q : p;
    return static_cast<SeqMode> (clampValue (chosen->mode.load (std::memory_order_relaxed), 0, 2));
}

PerformanceRouter::LaneMode PerformanceRouter::computeMode (int section) const noexcept
{
    const bool arpOn = settings.arpGlobal.enabled
                       && (settings.arpRouting == ArpRouting::Global || settings.arpSection[static_cast<size_t> (section)].enabled);
    if (arpOn)
        return settings.arpRouting == ArpRouting::Independent ? LaneMode::ArpOwn : LaneMode::ArpShared;
    if (isSequenced (section) && patternMode (section) != SeqMode::Modulation)
        return LaneMode::SeqTrigger;
    return LaneMode::Direct;
}

bool PerformanceRouter::computeSeqMod (int section) const noexcept
{
    if (! isSequenced (section))
        return false;
    const auto m = lanes[static_cast<size_t> (section)].mode;
    // With an arpeggiator the arpeggiator owns note timing; the sequencer
    // then only modulates (no conflicting note-ons).
    return patternMode (section) != SeqMode::Trigger || m == LaneMode::ArpOwn || m == LaneMode::ArpShared;
}

bool PerformanceRouter::isArpeggiated (int section) const noexcept
{
    const auto m = lanes[static_cast<size_t> (section)].mode;
    return m == LaneMode::ArpOwn || m == LaneMode::ArpShared;
}

bool PerformanceRouter::isSequenced (int section) const noexcept
{
    return settings.seq.enabled && settings.seqSection[static_cast<size_t> (section)].routing != SeqSectionRouting::Off;
}

int PerformanceRouter::getGeneratedNotes (int section) const noexcept
{
    int n = 0;
    for (auto c : lanes[static_cast<size_t> (section)].genCount)
        n += c;
    return n;
}

bool PerformanceRouter::laneActive (int section) const noexcept
{
    const auto& l = lanes[static_cast<size_t> (section)];
    if (l.numInputs > 0)
        return true;
    if (l.mode == LaneMode::ArpOwn && l.arp.hasNotes())
        return true;
    if (l.mode == LaneMode::ArpShared && sharedArp.hasNotes())
        return true;
    return getGeneratedNotes (section) > 0;
}

bool PerformanceRouter::anythingSounding() const noexcept
{
    if (sharedArp.hasNotes() || numPending > 0)
        return true;
    for (int s = 0; s < kNumSections; ++s)
        if (laneActive (s) || lanes[static_cast<size_t> (s)].arp.hasNotes())
            return true;
    return false;
}

void PerformanceRouter::releaseGenerated (int section) noexcept
{
    auto& l = lanes[static_cast<size_t> (section)];
    for (int n = 0; n < 128; ++n)
        if (l.genCount[static_cast<size_t> (n)] > 0)
        {
            l.genCount[static_cast<size_t> (n)] = 0;
            sink.sectionNoteOff (section, n, l.genChannel[static_cast<size_t> (n)]);
        }
    ++l.epoch; // queued events of this lane are now stale
}

void PerformanceRouter::neutraliseModulation (int section) noexcept
{
    auto& l = lanes[static_cast<size_t> (section)];
    sink.sectionModulation (section, PerformanceModulation {});
    sink.sectionArticulationOverride (section, -1);
    l.modulating = false;
    l.displayStep = -1;
}

void PerformanceRouter::resetPatterns() noexcept
{
    for (auto& l : lanes)
    {
        l.lastArpPpq = kNever;
        l.lastSeqPpq = kNever;
        l.arp.restart();
    }
    sharedArp.restart();
    lastSharedArpPpq = kNever;
}

void PerformanceRouter::changeMode (int section, LaneMode newMode) noexcept
{
    auto& l = lanes[static_cast<size_t> (section)];
    if (l.mode == LaneMode::Direct)
    {
        for (int ch = 0; ch <= kNumMidiChannels; ++ch)
            for (int n = 0; n < 128; ++n)
                if (l.direct[static_cast<size_t> (ch)].test (static_cast<size_t> (n)))
                    sink.sectionNoteOff (section, n, ch);
        for (auto& b : l.direct)
            b.reset();
    }
    else
    {
        releaseGenerated (section);
    }

    l.mode = newMode;
    l.lastArpPpq = kNever;
    l.lastSeqPpq = kNever;
    if (newMode == LaneMode::Direct)
    {
        // Held keys continue as ordinary sustained notes.
        for (int i = 0; i < l.numInputs; ++i)
        {
            const auto& in = l.inputs[i];
            if (sink.sectionAccepts (section, in.playNote, in.playChannel))
            {
                sink.sectionNoteOn (section, in.playNote, in.velocity, in.playChannel);
                l.direct[static_cast<size_t> (clampValue (in.playChannel, 0, kNumMidiChannels))].set (static_cast<size_t> (in.playNote));
            }
        }
    }
    else if (newMode == LaneMode::ArpOwn)
    {
        l.arp.restart();
    }
}

void PerformanceRouter::beginBlock (const TransportInfo& t, std::int64_t abs, int numSamples) noexcept
{
    now = abs;
    clock.setSource (settings.clock, settings.internalTempo);
    const bool clockChanged = clock.beginBlock (t, abs, numSamples);
    const bool midiChanged = clock.takeMidiTransportChange() && settings.clock == ClockSource::MidiClock;
    if (clockChanged || midiChanged)
    {
        // Transport started, stopped or jumped: every generated note ends now
        // and the patterns restart from the new position. A stop also drops
        // latched / held arpeggios (keys still down keep playing).
        const bool stopped = clock.isFreeRunning();
        for (int s = 0; s < kNumSections; ++s)
        {
            releaseGenerated (s);
            if (stopped)
                lanes[static_cast<size_t> (s)].arp.releaseLatched();
        }
        if (stopped)
            sharedArp.releaseLatched();
        resetPatterns();
    }

    sharedArp.updateLatchHold (settings.arpGlobal);
    for (int s = 0; s < kNumSections; ++s)
    {
        auto& l = lanes[static_cast<size_t> (s)];
        l.arp.updateLatchHold (settings.arpSection[static_cast<size_t> (s)]);
        const auto m = computeMode (s);
        if (m != l.mode)
            changeMode (s, m);
        const bool mod = computeSeqMod (s);
        if (l.seqMod && ! mod && l.modulating)
            neutraliseModulation (s);
        l.seqMod = mod;
    }
}

void PerformanceRouter::laneNoteOn (int s, int note, float velocity, int channel, int playNote, int playChannel) noexcept
{
    auto& l = lanes[static_cast<size_t> (s)];
    int found = -1;
    for (int i = 0; i < l.numInputs; ++i)
        if (l.inputs[i].note == note && l.inputs[i].channel == channel)
            found = i;
    if (found >= 0)
        l.inputs[found].velocity = velocity;
    else if (l.numInputs < Arpeggiator::kMaxNotes)
        l.inputs[l.numInputs++] = { note, velocity, channel, playNote, playChannel };

    l.arp.keyDown (playNote, velocity, playChannel, settings.arpSection[static_cast<size_t> (s)]);
    if (l.mode == LaneMode::Direct)
    {
        sink.sectionNoteOn (s, playNote, velocity, playChannel);
        l.direct[static_cast<size_t> (clampValue (playChannel, 0, kNumMidiChannels))].set (static_cast<size_t> (playNote));
    }
}

void PerformanceRouter::inputNoteOn (int note, float velocity, int channel, std::int64_t abs) noexcept
{
    if (note < 0 || note > 127)
        return;
    if (! anythingSounding() && numPending == 0)
    {
        // First note after silence: a free-running clock starts here, so the
        // first step plays with the note.
        clock.restartFree (abs);
        resetPatterns();
    }

    switch (settings.divisi)
    {
        case DivisiMode::Off:
        {
            bool accepted = false;
            for (int s = 0; s < kNumSections; ++s)
                if (sink.sectionAccepts (s, note, channel))
                {
                    accepted = true;
                    laneNoteOn (s, note, velocity, channel, note, channel);
                }
            if (accepted)
                sharedArp.keyDown (note, velocity, channel, settings.arpGlobal);
            break;
        }
        case DivisiMode::Channels:
        {
            // 1 Violins I, 2 Violins II, 3 Violas, 4 Cellos, 5 Basses.
            int s = -1, playChannel = channel;
            switch (channel)
            {
                case 1: s = 0; break;
                case 2: s = 0; playChannel = settings.violinsDivided ? settings.violins2Channel : 1; break;
                case 3: s = 1; break;
                case 4: s = 2; break;
                case 5: s = 3; break;
                default: break;
            }
            if (s >= 0 && sink.sectionAccepts (s, note, playChannel))
            {
                laneNoteOn (s, note, velocity, channel, note, playChannel);
                sharedArp.keyDown (note, velocity, channel, settings.arpGlobal);
            }
            break;
        }
        case DivisiMode::Auto:
        {
            // Gather the chord for a moment, then voice it (assignDivisi).
            if (numPending < kMaxPending)
                pending[numPending++] = { note, velocity, channel };
            if (pendingDeadline < 0)
                pendingDeadline = abs + static_cast<std::int64_t> (kDivisiWindowSeconds * sampleRate);
            break;
        }
    }
}

void PerformanceRouter::assignDivisi (std::int64_t abs) noexcept
{
    (void) abs;
    if (numPending == 0)
    {
        pendingDeadline = -1;
        return;
    }

    // Rank the new notes among everything held, highest first.
    int all[64];
    int n = 0;
    auto addUnique = [&] (int note)
    {
        for (int i = 0; i < n; ++i)
            if (all[i] == note)
                return;
        if (n < 64)
            all[n++] = note;
    };
    for (const auto& l : lanes)
        for (int i = 0; i < l.numInputs; ++i)
            addUnique (l.inputs[i].note);
    for (int i = 0; i < numPending; ++i)
        addUnique (pending[i].note);
    std::sort (all, all + n, [] (int a, int b) { return a > b; });

    constexpr int kVln = 0, kVla = 1, kVc = 2, kCb = 3, kVln2 = 4; // kVln2: violins II
    for (int p = 0; p < numPending; ++p)
    {
        const auto& pn = pending[p];
        int rank = 0;
        while (rank < n && all[rank] != pn.note)
            ++rank;

        int roles[5];
        int numRoles = 0;
        auto role = [&] (int r) { roles[numRoles++] = r; };
        if (n == 1)                    { role (kVln); role (kVln2); role (kVla); role (kVc); role (kCb); }
        else if (n == 2)               { if (rank == 0) { role (kVln); role (kVln2); } else { role (kVla); role (kVc); role (kCb); } }
        else if (n == 3)               { if (rank == 0) role (kVln); else if (rank == 1) { role (kVln2); role (kVla); } else { role (kVc); role (kCb); } }
        else if (n == 4)               { const int r4[4] = { kVln, kVln2, kVla, kVc }; role (r4[rank]); if (rank == 3) role (kCb); }
        else
        {
            if (rank == 0) role (kVln);
            else if (rank == 1) role (kVln2);
            else if (rank == n - 1) role (kCb);
            else if (rank == n - 2) role (kVc);
            else role (kVla);
        }

        bool played = false;
        bool used[kNumSections] = {};
        for (int r = 0; r < numRoles; ++r)
        {
            int s = roles[r] == kVln2 ? kVln : roles[r];
            int playChannel = pn.channel;
            if (roles[r] == kVln2 && settings.violinsDivided)
                playChannel = settings.violins2Channel; // undivided: the violins play both parts
            int playNote = pn.note;
            if (s == kCb && settings.divisiBassOctave && sink.sectionAccepts (kCb, pn.note - 12, playChannel))
                playNote = pn.note - 12;
            // Out of range: the nearest section that can play it.
            if (! sink.sectionAccepts (s, playNote, playChannel))
            {
                const int fallback[4][2] = { { kVla, -1 }, { kVln, kVc }, { kVla, kCb }, { kVc, -1 } };
                int alt = -1;
                for (int f : fallback[s])
                    if (f >= 0 && ! used[f] && sink.sectionAccepts (f, pn.note, pn.channel))
                    {
                        alt = f;
                        break;
                    }
                if (alt < 0)
                    continue;
                s = alt;
                playNote = pn.note;
                playChannel = pn.channel;
            }
            if (used[s] && playChannel == pn.channel)
                continue;
            used[s] = true;
            laneNoteOn (s, pn.note, pn.velocity, pn.channel, playNote, playChannel);
            played = true;
        }
        if (played)
            sharedArp.keyDown (pn.note, pn.velocity, pn.channel, settings.arpGlobal);
    }
    numPending = 0;
    pendingDeadline = -1;
}

void PerformanceRouter::inputNoteOff (int note, int channel) noexcept
{
    if (note < 0 || note > 127)
        return;
    // A note released while its chord is still being gathered is voiced
    // first, so even a very short note sounds.
    for (int i = 0; i < numPending; ++i)
        if (pending[i].note == note && pending[i].channel == channel)
        {
            assignDivisi (now);
            break;
        }

    for (int s = 0; s < kNumSections; ++s)
    {
        auto& l = lanes[static_cast<size_t> (s)];
        for (int i = 0; i < l.numInputs; ++i)
            if (l.inputs[i].note == note && l.inputs[i].channel == channel)
            {
                const auto in = l.inputs[i];
                for (int j = i; j < l.numInputs - 1; ++j)
                    l.inputs[j] = l.inputs[j + 1];
                --l.numInputs;
                l.arp.keyUp (in.playNote, in.playChannel, settings.arpSection[static_cast<size_t> (s)]);
                const auto ch = static_cast<size_t> (clampValue (in.playChannel, 0, kNumMidiChannels));
                if (l.direct[ch].test (static_cast<size_t> (in.playNote)))
                {
                    l.direct[ch].reset (static_cast<size_t> (in.playNote));
                    sink.sectionNoteOff (s, in.playNote, in.playChannel);
                }
                break;
            }
    }
    sharedArp.keyUp (note, channel, settings.arpGlobal);
}

void PerformanceRouter::allNotesOff() noexcept
{
    for (int s = 0; s < kNumSections; ++s)
    {
        auto& l = lanes[static_cast<size_t> (s)];
        for (int ch = 0; ch <= kNumMidiChannels; ++ch)
            for (int n = 0; n < 128; ++n)
                if (l.direct[static_cast<size_t> (ch)].test (static_cast<size_t> (n)))
                    sink.sectionNoteOff (s, n, ch);
        for (auto& b : l.direct)
            b.reset();
        releaseGenerated (s);
        if (l.modulating)
            neutraliseModulation (s);
        l.numInputs = 0;
        l.arp.clear();
    }
    sharedArp.clear();
    numEvents = 0;
    numPending = 0;
    pendingDeadline = -1;
    resetPatterns();
}

// --- Event queue --------------------------------------------------------------

void PerformanceRouter::push (const Event& e) noexcept
{
    if (numEvents == kMaxEvents)
    {
        // Full (pathological settings): apply the earliest event now rather
        // than ever dropping a note-off.
        const Event first = events[0];
        for (int i = 0; i < numEvents - 1; ++i)
            events[static_cast<size_t> (i)] = events[static_cast<size_t> (i + 1)];
        --numEvents;
        apply (first);
    }
    // Insert sorted by time, then type (note-offs first, note-ons last).
    int i = numEvents;
    while (i > 0)
    {
        const auto& prev = events[static_cast<size_t> (i - 1)];
        if (prev.time < e.time || (prev.time == e.time && prev.type <= e.type))
            break;
        events[static_cast<size_t> (i)] = prev;
        --i;
    }
    events[static_cast<size_t> (i)] = e;
    ++numEvents;
}

void PerformanceRouter::apply (const Event& e) noexcept
{
    auto& l = lanes[static_cast<size_t> (e.section)];
    if (e.epoch != l.epoch)
        return;
    switch (e.type)
    {
        case EventType::NoteOn:
            if (l.genCount[e.note] < 255)
            {
                ++l.genCount[e.note];
                l.genChannel[e.note] = e.channel;
                sink.sectionNoteOn (e.section, e.note, e.velocity, e.channel);
            }
            break;
        case EventType::NoteOff:
            if (l.genCount[e.note] > 0 && --l.genCount[e.note] == 0)
                sink.sectionNoteOff (e.section, e.note, l.genChannel[e.note]);
            break;
        case EventType::Modulation:
            sink.sectionModulation (e.section, e.mod);
            break;
        case EventType::Articulation:
            sink.sectionArticulationOverride (e.section, e.articulation);
            break;
    }
}

std::int64_t PerformanceRouter::nextEventTime() const noexcept
{
    const auto e = numEvents > 0 ? events[0].time : std::numeric_limits<std::int64_t>::max();
    return pendingDeadline >= 0 ? std::min (e, pendingDeadline) : e;
}

void PerformanceRouter::dispatchUntil (std::int64_t abs) noexcept
{
    if (pendingDeadline >= 0 && pendingDeadline <= abs)
    {
        now = pendingDeadline;
        assignDivisi (pendingDeadline);
    }
    int consumed = 0;
    while (consumed < numEvents && events[static_cast<size_t> (consumed)].time <= abs)
    {
        apply (events[static_cast<size_t> (consumed++)]);
    }
    if (consumed > 0)
    {
        for (int i = consumed; i < numEvents; ++i)
            events[static_cast<size_t> (i - consumed)] = events[static_cast<size_t> (i)];
        numEvents -= consumed;
    }
}

// --- Scheduling ------------------------------------------------------------------

void PerformanceRouter::queueNote (int section, int note, float velocity, int channel, std::int64_t on,
                                   std::int64_t lengthSamples) noexcept
{
    if (note < 0 || note > 127)
        return;
    const auto& l = lanes[static_cast<size_t> (section)];
    Event e;
    e.section = static_cast<std::int8_t> (section);
    e.note = static_cast<std::uint8_t> (note);
    e.channel = static_cast<std::uint8_t> (clampValue (channel, 0, kNumMidiChannels));
    e.epoch = l.epoch;
    e.velocity = clampValue (velocity, 0.05f, 1.0f);
    e.time = on;
    e.type = EventType::NoteOn;
    push (e);
    e.time = on + std::max<std::int64_t> (lengthSamples, static_cast<std::int64_t> (0.005 * sampleRate));
    e.type = EventType::NoteOff;
    push (e);
}

void PerformanceRouter::scheduleSteps (std::int64_t abs0, std::int64_t abs1) noexcept
{
    if (abs1 <= abs0)
        return;
    const double ppq0 = clock.ppqAt (abs0), ppq1 = clock.ppqAt (abs1);
    if (! (ppq1 > ppq0))
        return;

    bool sharedUsed = false;
    for (const auto& l : lanes)
        sharedUsed = sharedUsed || l.mode == LaneMode::ArpShared;
    if (sharedUsed && sharedArp.hasNotes())
        scheduleArp (-1, settings.arpGlobal, sharedArp, abs0, abs1, ppq0, ppq1, true);

    for (int s = 0; s < kNumSections; ++s)
    {
        auto& l = lanes[static_cast<size_t> (s)];
        if (l.mode == LaneMode::ArpOwn && l.arp.hasNotes())
            scheduleArp (s, settings.arpSection[static_cast<size_t> (s)], l.arp, abs0, abs1, ppq0, ppq1, false);

        if (l.mode == LaneMode::SeqTrigger || l.seqMod)
        {
            if (laneActive (s))
                scheduleSeq (s, abs0, abs1, ppq0, ppq1);
            else if (l.modulating)
                neutraliseModulation (s);
        }
    }
}

void PerformanceRouter::scheduleArp (int section, const ArpSettings& s, Arpeggiator& arp, std::int64_t abs0,
                                     std::int64_t abs1, double ppq0, double ppq1, bool shared) noexcept
{
    const double L = divisionInQuarters (s.division);
    const double samplesPerQuarter = 60.0 * sampleRate / clock.getBpm();
    double& lastPpq = shared ? lastSharedArpPpq : lanes[static_cast<size_t> (section)].lastArpPpq;
    dsp::Random& rng = shared ? sharedRng : lanes[static_cast<size_t> (section)].rng;
    const auto& custom = customPatterns[static_cast<size_t> (shared ? 0 : section + 1)];

    for (auto k = static_cast<std::int64_t> (std::ceil (ppq0 / L - kEps)); static_cast<double> (k) * L < ppq1; ++k)
    {
        const double bp = static_cast<double> (k) * L;
        if (bp <= lastPpq + kEps)
            continue;
        lastPpq = bp;
        const auto t = abs0 + static_cast<std::int64_t> (std::llround ((bp - ppq0) / (ppq1 - ppq0) * static_cast<double> (abs1 - abs0)));
        double delay = ((k & 1) != 0 ? 0.5 * clampValue (static_cast<double> (s.swing), 0.0, 1.0) * L : 0.0) * samplesPerQuarter;
        delay += static_cast<double> (rng.nextUnipolar() * s.humanize) * 0.02 * sampleRate;
        const bool onBeat = std::abs (bp - std::round (bp)) < 1.0e-6;

        Arpeggiator::StepNote notes[Arpeggiator::kMaxNotes];
        const int n = arp.nextStep (s, custom, onBeat, rng, notes, Arpeggiator::kMaxNotes);
        for (int i = 0; i < n; ++i)
        {
            const auto len = static_cast<std::int64_t> (notes[i].lengthSteps * L * samplesPerQuarter);
            const auto on = t + static_cast<std::int64_t> (delay);
            if (shared)
            {
                for (int lane = 0; lane < kNumSections; ++lane)
                    if (lanes[static_cast<size_t> (lane)].mode == LaneMode::ArpShared
                        && sink.sectionAccepts (lane, notes[i].note, notes[i].channel))
                        queueNote (lane, notes[i].note, notes[i].velocity, notes[i].channel, on, len);
            }
            else
            {
                queueNote (section, notes[i].note, notes[i].velocity, notes[i].channel, on, len);
            }
        }
    }
}

void PerformanceRouter::scheduleSeq (int section, std::int64_t abs0, std::int64_t abs1, double ppq0, double ppq1) noexcept
{
    auto& l = lanes[static_cast<size_t> (section)];
    const auto& seq = settings.seq;
    const auto& ss = settings.seqSection[static_cast<size_t> (section)];
    const double L = divisionInQuarters (seq.division);
    const double samplesPerQuarter = 60.0 * sampleRate / clock.getBpm();
    const double stepSamples = L * samplesPerQuarter;

    const SeqPattern* q = nullptr;
    float morph = 0.0f;
    const SeqPattern* p = patternFor (section, &q, morph);
    const SeqMode mode = patternMode (section);
    const auto& P = *p;
    auto useQ = [&] (int i) { return q != nullptr && morphThreshold (i) < morph; };
    auto stepOf = [&] (int i) -> const SeqStep& { return useQ (i) ? q->steps[static_cast<size_t> (i)] : P.steps[static_cast<size_t> (i)]; };
    auto lerpField = [&] (int i, const std::atomic<float> SeqStep::* field)
    {
        const float a = (P.steps[static_cast<size_t> (i)].*field).load (std::memory_order_relaxed);
        if (q == nullptr)
            return a;
        const float b = (q->steps[static_cast<size_t> (i)].*field).load (std::memory_order_relaxed);
        return a + (b - a) * morph;
    };

    const int length = clampValue (((q != nullptr && morph >= 0.5f) ? q : p)->length.load (std::memory_order_relaxed), 1, kNumSeqSteps);
    int playable[kNumSeqSteps];
    int M = 0;
    for (int i = 0; i < length; ++i)
        if (! stepOf (i).skip.load (std::memory_order_relaxed))
            playable[M++] = i;
    if (M == 0)
        return;

    const float depth = clampValue (ss.depth, 0.0f, 2.0f);

    for (auto k = static_cast<std::int64_t> (std::ceil (ppq0 / L - kEps)); static_cast<double> (k) * L < ppq1; ++k)
    {
        const double bp = static_cast<double> (k) * L;
        if (bp <= l.lastSeqPpq + kEps)
            continue;
        l.lastSeqPpq = bp;
        const auto t = abs0 + static_cast<std::int64_t> (std::llround ((bp - ppq0) / (ppq1 - ppq0) * static_cast<double> (abs1 - abs0)));

        // Position in the pattern (rotation is the section's deviation).
        const std::int64_t idx = k + clampValue (ss.rotate, 0, kNumSeqSteps - 1);
        int pos = 0;
        switch (seq.direction)
        {
            case SeqDirection::Forward:  pos = static_cast<int> (((idx % M) + M) % M); break;
            case SeqDirection::Reverse:  pos = M - 1 - static_cast<int> (((idx % M) + M) % M); break;
            case SeqDirection::PingPong:
            {
                const int period = std::max (1, 2 * M - 2);
                const int ph = static_cast<int> (((idx % period) + period) % period);
                pos = ph < M ? ph : period - ph;
                break;
            }
            case SeqDirection::Random:   pos = static_cast<int> (l.rng.nextUnipolar() * static_cast<float> (M)) % M; break;
        }
        const int i = playable[pos];
        const auto& st = stepOf (i);
        l.displayStep = i;

        float grooveDelay = 0.0f, grooveVelocity = 1.0f;
        grooveFor (seq.groove, k, grooveDelay, grooveVelocity);
        double delay = ((k & 1) != 0 ? 0.5 * clampValue (static_cast<double> (seq.swing), 0.0, 1.0) : 0.0) + grooveDelay;
        delay = delay * stepSamples + static_cast<double> (l.rng.nextUnipolar() * seq.humanize) * 0.02 * sampleRate;
        const auto te = t + static_cast<std::int64_t> (delay);

        const float probability = lerpField (i, &SeqStep::probability) * clampValue (seq.probability, 0.0f, 1.0f);
        if (probability < 1.0f && l.rng.nextUnipolar() >= probability)
            continue; // this step does not happen; the previous state carries on
        const bool on = st.on.load (std::memory_order_relaxed);
        const int art = on ? st.articulation.load (std::memory_order_relaxed) : -1;

        Event e;
        e.section = static_cast<std::int8_t> (section);
        e.epoch = l.epoch;
        e.time = te;
        e.type = EventType::Articulation;
        e.articulation = art;
        push (e);

        if (l.seqMod)
        {
            Event m = e;
            m.type = EventType::Modulation;
            if (on)
            {
                m.mod.pressure = depth * lerpField (i, &SeqStep::pressure);
                m.mod.speed = depth * lerpField (i, &SeqStep::speed);
                m.mod.expression = depth * lerpField (i, &SeqStep::expression);
                m.mod.vibrato = depth * lerpField (i, &SeqStep::vibrato);
                m.mod.spread = depth * lerpField (i, &SeqStep::spread);
                // In Modulation mode pitch bends the held notes; with
                // triggering it transposes the new strokes instead.
                m.mod.pitch = mode == SeqMode::Modulation && l.mode != LaneMode::SeqTrigger ? lerpField (i, &SeqStep::pitch) : 0.0f;
            }
            push (m);
            l.modulating = true;
        }

        if (l.mode == LaneMode::SeqTrigger && on)
        {
            const int ratchet = clampValue (st.ratchet.load (std::memory_order_relaxed), 1, 4);
            const int transpose = static_cast<int> (std::lround (lerpField (i, &SeqStep::pitch)));
            const float velocityScale = lerpField (i, &SeqStep::velocity) * grooveVelocity;
            const float gate = clampValue (lerpField (i, &SeqStep::gate), 0.05f, 1.0f);
            const double sub = stepSamples / ratchet;
            for (int in = 0; in < l.numInputs; ++in)
            {
                const auto& input = l.inputs[in];
                for (int r = 0; r < ratchet; ++r)
                    queueNote (section, input.playNote + transpose, input.velocity * velocityScale, input.playChannel,
                               te + static_cast<std::int64_t> (r * sub), static_cast<std::int64_t> (gate * sub));
            }
        }
    }
}
} // namespace resona::perf
