#include "Articulation.h"

namespace resona::articulation
{
const char* name (Articulation a) noexcept
{
    switch (a)
    {
        case Articulation::Legato:            return "Legato";
        case Articulation::Sustain:           return "Sustain";
        case Articulation::Detache:           return "Detache";
        case Articulation::Tenuto:            return "Tenuto";
        case Articulation::Portato:           return "Portato";
        case Articulation::Tremolo:           return "Tremolo";
        case Articulation::Staccato:          return "Staccato";
        case Articulation::Spiccato:          return "Spiccato";
        case Articulation::Marcato:           return "Marcato";
        case Articulation::Pizzicato:         return "Pizzicato";
        case Articulation::BartokPizzicato:   return "Bartok Pizz";
        case Articulation::ColLegno:          return "Col Legno";
        case Articulation::SulPonticello:     return "Sul Ponticello";
        case Articulation::SulTasto:          return "Sul Tasto";
        case Articulation::Harmonics:         return "Harmonics";
        case Articulation::Trill:             return "Trill";
        case Articulation::FlutterBow:        return "Flutter Bow";
        case Articulation::MeasuredTremolo:   return "Measured Trem";
        case Articulation::UnmeasuredTremolo: return "Unmeasured Trem";
    }
    return "Sustain";
}

ArticulationFamily family (Articulation a) noexcept
{
    switch (a)
    {
        case Articulation::Legato: case Articulation::Sustain: case Articulation::Detache:
        case Articulation::Tenuto: case Articulation::Portato: case Articulation::Tremolo:
            return ArticulationFamily::Sustained;
        case Articulation::Staccato: case Articulation::Spiccato: case Articulation::Marcato:
            return ArticulationFamily::Short;
        case Articulation::Pizzicato: case Articulation::BartokPizzicato: case Articulation::ColLegno:
            return ArticulationFamily::Plucked;
        default:
            return ArticulationFamily::Special;
    }
}

bool isAvailable (SectionId section, Articulation a) noexcept
{
    if (section == SectionId::Basses && (a == Articulation::Trill || a == Articulation::FlutterBow))
        return false;
    return true;
}

bool isLiveSwitchable (Articulation a) noexcept
{
    switch (a)
    {
        case Articulation::Sustain: case Articulation::Legato: case Articulation::Tenuto:
        case Articulation::Tremolo: case Articulation::SulPonticello: case Articulation::SulTasto:
        case Articulation::Trill: case Articulation::FlutterBow:
        case Articulation::MeasuredTremolo: case Articulation::UnmeasuredTremolo:
            return true;
        default:
            return false;
    }
}

bool isSustainedBowing (Articulation a) noexcept
{
    switch (a)
    {
        case Articulation::Legato: case Articulation::Sustain: case Articulation::Detache:
        case Articulation::Tenuto: case Articulation::Portato:
        case Articulation::SulPonticello: case Articulation::SulTasto:
            return true;
        default:
            return false;
    }
}

bool usesBow (Articulation a) noexcept
{
    return family (a) != ArticulationFamily::Plucked;
}

std::array<int, kNumArticulations> keyswitchLayout (int baseNote) noexcept
{
    std::array<int, kNumArticulations> notes {};
    for (int i = 0; i < kNumArticulations; ++i)
        notes[static_cast<size_t> (i)] = baseNote + i <= 127 ? baseNote + i : -1;
    return notes;
}

double measuredTremoloRate (TremoloDivision d, double bpm) noexcept
{
    const double beatsPerSecond = (bpm > 1.0 ? bpm : 120.0) / 60.0;
    switch (d)
    {
        case TremoloDivision::Eighth:           return beatsPerSecond * 2.0;
        case TremoloDivision::EighthTriplet:    return beatsPerSecond * 3.0;
        case TremoloDivision::Sixteenth:        return beatsPerSecond * 4.0;
        case TremoloDivision::SixteenthTriplet: return beatsPerSecond * 6.0;
        case TremoloDivision::ThirtySecond:     return beatsPerSecond * 8.0;
    }
    return beatsPerSecond * 4.0;
}
} // namespace resona::articulation
