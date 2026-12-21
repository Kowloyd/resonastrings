#include "Arpeggiator.h"
#include <algorithm>

namespace resona::perf
{
using dsp::clampValue;

int Arpeggiator::find (const Held* list, int count, int note, int channel) noexcept
{
    for (int i = 0; i < count; ++i)
        if (list[i].note == note && list[i].channel == channel)
            return i;
    return -1;
}

void Arpeggiator::remove (Held* list, int& count, int index) noexcept
{
    for (int i = index; i < count - 1; ++i)
        list[i] = list[i + 1];
    --count;
}

void Arpeggiator::removeFromHistory (int note, int channel) noexcept
{
    int w = 0;
    for (int r = 0; r < numHistory; ++r)
        if (! (history[r].note == note && history[r].channel == channel))
            history[w++] = history[r];
    numHistory = w;
}

void Arpeggiator::keyDown (int note, float velocity, int channel, const ArpSettings& s) noexcept
{
    lastLatch = s.latch;
    lastHold = s.hold;
    const bool wasEmpty = numActive == 0;

    // Latch: the first key of a new chord (all keys were up) replaces the
    // latched chord. Hold keeps adding instead.
    if (s.latch && ! s.hold && numKeys == 0 && numActive > 0)
    {
        numActive = 0;
        numHistory = 0;
    }

    const Held h { note, clampValue (velocity, 0.0f, 1.0f), channel, ++orderCounter };
    if (find (keys, numKeys, note, channel) < 0 && numKeys < kMaxNotes)
        keys[numKeys++] = h;

    const int a = find (active, numActive, note, channel);
    if (a >= 0)
        active[a].velocity = h.velocity; // re-pressed (latched / held): keep its place, take the new velocity
    else if (numActive < kMaxNotes)
        active[numActive++] = h;

    if (numHistory == kMaxNotes)
        remove (history, numHistory, 0);
    history[numHistory++] = h;

    if (s.retrigger || wasEmpty || numActive == 0)
        restart();
}

void Arpeggiator::keyUp (int note, int channel, const ArpSettings& s) noexcept
{
    lastLatch = s.latch;
    lastHold = s.hold;
    const int k = find (keys, numKeys, note, channel);
    if (k >= 0)
        remove (keys, numKeys, k);
    if (s.latch || s.hold)
        return;
    const int a = find (active, numActive, note, channel);
    if (a >= 0)
        remove (active, numActive, a);
    removeFromHistory (note, channel);
}

void Arpeggiator::syncActiveToKeys() noexcept
{
    int w = 0;
    for (int i = 0; i < numActive; ++i)
        if (find (keys, numKeys, active[i].note, active[i].channel) >= 0)
            active[w++] = active[i];
    numActive = w;
    int h = 0;
    for (int i = 0; i < numHistory; ++i)
        if (find (keys, numKeys, history[i].note, history[i].channel) >= 0)
            history[h++] = history[i];
    numHistory = h;
}

void Arpeggiator::updateLatchHold (const ArpSettings& s) noexcept
{
    const bool was = lastLatch || lastHold;
    lastLatch = s.latch;
    lastHold = s.hold;
    if (was && ! (s.latch || s.hold))
        syncActiveToKeys();
}

void Arpeggiator::releaseLatched() noexcept
{
    syncActiveToKeys();
}

void Arpeggiator::clear() noexcept
{
    numKeys = numActive = numHistory = 0;
    restart();
}

int Arpeggiator::nextStep (const ArpSettings& s, const ArpCustomPattern& custom, bool onBeat, dsp::Random& rng,
                           StepNote* out, int maxOut) noexcept
{
    if (numActive == 0 || maxOut <= 0)
        return 0;

    const int step = index++;
    const int octaves = clampValue (s.octaves, 1, 4);
    const int patternLength = clampValue (s.patternLength, 1, 16);
    const bool reverse = s.direction == ArpDirection::Reverse;

    // Probability: the step still advances the arpeggio, it just rests.
    if (s.probability < 1.0f && rng.nextUnipolar() >= s.probability)
        return 0;

    Held sorted[kMaxNotes];
    std::copy (active, active + numActive, sorted);
    std::sort (sorted, sorted + numActive, [] (const Held& a, const Held& b)
               { return a.note != b.note ? a.note < b.note : a.channel < b.channel; });

    auto velocityFor = [&] (float played, bool accented)
    {
        float v = s.velocity > 0 ? static_cast<float> (s.velocity) / 127.0f : played;
        if (accented)
            v += 0.35f * s.accent;
        v += 0.12f * s.humanize * rng.nextBipolar();
        return clampValue (v, 0.05f, 1.0f);
    };
    const float baseLength = clampValue (s.gate, 0.05f, 1.0f) * static_cast<float> (clampValue (s.noteLength, 1, 4));

    // --- Custom pattern: each step names a degree of the held chord --------
    if (s.mode == ArpMode::Custom)
    {
        const int pos = step % patternLength;
        const auto& cs = custom.steps[static_cast<size_t> (reverse ? patternLength - 1 - pos : pos)];
        if (! cs.on.load (std::memory_order_relaxed))
            return 0;
        const int degree = clampValue (cs.degree.load (std::memory_order_relaxed), 0, 7);
        const int cycleOctave = (step / patternLength) % octaves;
        const auto& h = sorted[degree % numActive];
        const int note = h.note + 12 * (degree / numActive + cs.octave.load (std::memory_order_relaxed) + cycleOctave);
        if (note < 0 || note > 127)
            return 0;
        out[0] = { note, velocityFor (h.velocity, onBeat || cs.accent.load (std::memory_order_relaxed)), h.channel,
                   cs.tie.load (std::memory_order_relaxed) ? baseLength + 1.0f : baseLength };
        return 1;
    }

    // --- Chord: all held notes together, moving through the octaves --------
    if (s.mode == ArpMode::Chord)
    {
        const int octave = (patternLength < 16 ? step % patternLength : step) % octaves;
        int n = 0;
        for (int i = 0; i < numActive && n < maxOut; ++i)
        {
            const int note = sorted[i].note + 12 * (reverse ? octaves - 1 - octave : octave);
            if (note <= 127)
                out[n++] = { note, velocityFor (sorted[i].velocity, onBeat), sorted[i].channel, baseLength };
        }
        return n;
    }

    // --- Single-note modes: build the sequence for one cycle ---------------
    Held base[kMaxNotes];
    int numBase = 0;
    switch (s.mode)
    {
        case ArpMode::OrderPlayed:
            std::copy (active, active + numActive, base);
            numBase = numActive;
            std::sort (base, base + numBase, [] (const Held& a, const Held& b) { return a.order < b.order; });
            break;
        case ArpMode::AsPlayed:
            std::copy (history, history + numHistory, base);
            numBase = numHistory;
            if (numBase == 0)
            {
                std::copy (active, active + numActive, base);
                numBase = numActive;
            }
            break;
        default:
            std::copy (sorted, sorted + numActive, base);
            numBase = numActive;
            break;
    }

    // Expand over the octaves (lowest octave first).
    constexpr int kMaxSeq = kMaxNotes * 4 * 2;
    Held seq[kMaxSeq];
    int numSeq = 0;
    for (int o = 0; o < octaves; ++o)
        for (int i = 0; i < numBase && numSeq < kMaxSeq / 2; ++i)
        {
            Held h = base[i];
            h.note += 12 * o;
            if (h.note <= 127)
                seq[numSeq++] = h;
        }
    if (numSeq == 0)
        return 0;

    const bool down = s.mode == ArpMode::Down || s.mode == ArpMode::DownUp;
    if (down)
        std::reverse (seq, seq + numSeq);
    if ((s.mode == ArpMode::UpDown || s.mode == ArpMode::DownUp) && numSeq > 1)
    {
        // There and back without repeating the turning notes.
        const int n = numSeq;
        for (int i = n - 2; i >= 1; --i)
            seq[numSeq++] = seq[i];
    }
    if (reverse)
        std::reverse (seq, seq + numSeq);

    int pos;
    if (s.mode == ArpMode::Random)
    {
        pos = static_cast<int> (rng.nextUnipolar() * static_cast<float> (numSeq)) % numSeq;
        if (numSeq > 1 && pos == lastRandom)
            pos = (pos + 1 + static_cast<int> (rng.nextUnipolar() * static_cast<float> (numSeq - 1))) % numSeq;
        lastRandom = pos;
    }
    else
    {
        const int cycleStep = patternLength < 16 ? step % patternLength : step;
        pos = cycleStep % numSeq;
    }
    const auto& h = seq[pos];
    out[0] = { h.note, velocityFor (h.velocity, onBeat), h.channel, baseLength };
    return 1;
}
} // namespace resona::perf
