#pragma once

#include "EngineTypes.h"

namespace resona
{
/** All articulations (spec section 6). The order is part of saved state and
    of the default keyswitch layout: only append, never reorder. */
enum class Articulation : int
{
    Legato = 0, Sustain, Detache, Tenuto, Portato, Tremolo,
    Staccato, Spiccato, Marcato, Pizzicato, BartokPizzicato, ColLegno,
    SulPonticello, SulTasto, Harmonics, Trill, FlutterBow, MeasuredTremolo, UnmeasuredTremolo,
};
inline constexpr int kNumArticulations = 19;

enum class ArticulationFamily { Sustained, Short, Plucked, Special };

namespace articulation
{
    const char* name (Articulation a) noexcept;
    ArticulationFamily family (Articulation a) noexcept;

    /** Physically appropriate per section. Double basses do not offer trills
        or flutter bow (rarely idiomatic and poorly defined on the long, heavy
        strings); everything else is available everywhere. */
    bool isAvailable (SectionId section, Articulation a) noexcept;

    /** Bowed articulations whose character can change on held notes
        (tone colour or bowing motion) without restarting the note. */
    bool isLiveSwitchable (Articulation a) noexcept;

    /** Bowed, sustained articulations that take part in automatic legato
        and short-note detection. */
    bool isSustainedBowing (Articulation a) noexcept;

    bool usesBow (Articulation a) noexcept;
}

/** Spiccato controls (spec 6.1). */
struct SpiccatoSettings
{
    float intensity = 0.6f;   ///< bow force of the bounce
    float length = 0.4f;      ///< contact time: 20 ms (0) .. 150 ms (1)
    float bounce = 0.4f;      ///< strength of the rebound after the main contact
    float attack = 0.5f;      ///< sharpness of the bow landing
    float release = 0.4f;     ///< ring-out after the bow leaves: short (0) .. long (1)
    float humanize = 0.4f;    ///< random per-note variation
    float variation = 0.3f;   ///< slow drift of intensity and length over repeated notes
};

enum class TremoloDivision : int { Eighth = 0, EighthTriplet, Sixteenth, SixteenthTriplet, ThirtySecond };

/** Global articulation behaviour. */
struct ArticulationSettings
{
    SpiccatoSettings spiccato;
    bool  autoLegato = false;         ///< sustained bowings connect overlapping notes (monophonic lines); off keeps chords intact
    float legatoTimeMs = 60.0f;       ///< finger transition time
    bool  shortNoteDetection = true;
    float shortNoteMs = 150.0f;       ///< notes / repetitions faster than this get short-note handling
    float tremoloRateHz = 13.0f;      ///< "Tremolo" (free rate)
    TremoloDivision measuredDivision = TremoloDivision::Sixteenth;
    int   trillInterval = 2;          ///< semitones (1 = half step, 2 = whole step)
    float trillRateHz = 8.0f;
    double tempoBpm = 120.0;          ///< from the host, for measured tremolo
    int   articulationCC = 32;        ///< 0 = off
    std::array<int, kNumArticulations> keyswitchNotes {}; ///< MIDI note per articulation, -1 = none
};

namespace articulation
{
    /** Keyswitch layouts: consecutive notes from a base note in articulation
        order. 0 = C-1 (below every section's range), 12 = C0, 24 = C1. */
    std::array<int, kNumArticulations> keyswitchLayout (int baseNote) noexcept;

    /** Strokes per second of a measured tremolo at a tempo. */
    double measuredTremoloRate (TremoloDivision d, double bpm) noexcept;
}
} // namespace resona
