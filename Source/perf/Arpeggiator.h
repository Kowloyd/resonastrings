#pragma once

#include "PerformanceTypes.h"
#include "dsp/DspMath.h"

namespace resona::perf
{
/** Polyphonic arpeggiator: the held-note set (with latch and hold) and the
    choice of notes for each step. Timing is done by the PerformanceRouter;
    this class only answers "which notes play on the next step". No
    allocation; at most kMaxNotes notes are tracked. */
class Arpeggiator
{
public:
    static constexpr int kMaxNotes = 32;

    struct StepNote
    {
        int   note = 60;
        float velocity = 0.8f;
        int   channel = 1;
        float lengthSteps = 0.8f;  ///< sounding length in steps (gate x note length, ties)
    };

    void keyDown (int note, float velocity, int channel, const ArpSettings& s) noexcept;
    void keyUp (int note, int channel, const ArpSettings& s) noexcept;
    /** Applies changes of Latch / Hold: turning both off drops notes whose
        keys are no longer down. */
    void updateLatchHold (const ArpSettings& s) noexcept;
    /** Drops latched / held notes (transport stop): keeps keys still down. */
    void releaseLatched() noexcept;
    void clear() noexcept;
    void restart() noexcept { index = 0; lastRandom = -1; }

    bool hasNotes() const noexcept { return numActive > 0; }
    int  getNumActive() const noexcept { return numActive; }
    int  getNumKeysDown() const noexcept { return numKeys; }

    /** Notes for the next step (0 = rest). `onBeat`: the step starts on a
        quarter note (accent). Advances the arpeggio by one step. */
    int nextStep (const ArpSettings& s, const ArpCustomPattern& custom, bool onBeat, dsp::Random& rng,
                  StepNote* out, int maxOut) noexcept;

private:
    struct Held
    {
        int note = 0;
        float velocity = 0.0f;
        int channel = 1;
        std::uint32_t order = 0;
    };

    static int find (const Held* list, int count, int note, int channel) noexcept;
    static void remove (Held* list, int& count, int index) noexcept;
    void removeFromHistory (int note, int channel) noexcept;
    void syncActiveToKeys() noexcept;

    Held keys[kMaxNotes] {};      // physically held
    Held active[kMaxNotes] {};    // notes in the arpeggio
    Held history[kMaxNotes] {};   // key presses in order, with repeats (As Played)
    int numKeys = 0, numActive = 0, numHistory = 0;
    std::uint32_t orderCounter = 0;
    int index = 0;
    int lastRandom = -1;
    bool lastLatch = false, lastHold = false;
};
} // namespace resona::perf
