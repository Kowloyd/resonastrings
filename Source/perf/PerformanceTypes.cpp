#include "PerformanceTypes.h"
#include "engine/Articulation.h"
#include "dsp/DspMath.h"

namespace resona::perf
{
double divisionInQuarters (Division d) noexcept
{
    switch (d)
    {
        case Division::Half:                return 2.0;
        case Division::Quarter:             return 1.0;
        case Division::Eighth:              return 0.5;
        case Division::Sixteenth:           return 0.25;
        case Division::ThirtySecond:        return 0.125;
        case Division::QuarterTriplet:      return 2.0 / 3.0;
        case Division::EighthTriplet:       return 1.0 / 3.0;
        case Division::SixteenthTriplet:    return 1.0 / 6.0;
        case Division::ThirtySecondTriplet: return 1.0 / 12.0;
        case Division::QuarterDotted:       return 1.5;
        case Division::EighthDotted:        return 0.75;
        case Division::SixteenthDotted:     return 0.375;
    }
    return 0.25;
}

const char* divisionName (Division d) noexcept
{
    static const char* names[kNumDivisions] = { "1/2", "1/4", "1/8", "1/16", "1/32", "1/4 T", "1/8 T", "1/16 T", "1/32 T",
                                                "1/4 D", "1/8 D", "1/16 D" };
    const int i = static_cast<int> (d);
    return i >= 0 && i < kNumDivisions ? names[i] : "1/16";
}

void ArpCustomPattern::setDefault() noexcept
{
    for (int i = 0; i < 16; ++i)
    {
        auto& s = steps[static_cast<size_t> (i)];
        s.on = true;
        s.degree = i % 4;
        s.octave = 0;
        s.accent = i % 4 == 0;
        s.tie = false;
    }
}

namespace
{
    void setStep (SeqStep& s, bool on, float velocity = 1.0f, float gate = 0.75f)
    {
        s.on = on;
        s.skip = false;
        s.velocity = velocity;
        s.gate = gate;
        s.pressure = 0.0f;
        s.speed = 0.0f;
        s.expression = 0.0f;
        s.vibrato = 0.0f;
        s.articulation = -1;
        s.pitch = 0.0f;
        s.probability = 1.0f;
        s.spread = 0.0f;
        s.ratchet = 1;
    }
}

void SeqPattern::setInit() noexcept
{
    mode = static_cast<int> (SeqMode::Trigger);
    length = kNumSeqSteps;
    for (auto& s : steps)
        setStep (s, true);
}

bool SeqPattern::isInit() const noexcept
{
    if (mode.load() != static_cast<int> (SeqMode::Trigger) || length.load() != kNumSeqSteps)
        return false;
    for (const auto& s : steps)
        if (! s.on.load() || s.skip.load() || s.velocity.load() != 1.0f || s.gate.load() != 0.75f || s.pressure.load() != 0.0f
            || s.speed.load() != 0.0f || s.expression.load() != 0.0f || s.vibrato.load() != 0.0f || s.articulation.load() != -1
            || s.pitch.load() != 0.0f || s.probability.load() != 1.0f || s.spread.load() != 0.0f || s.ratchet.load() != 1)
            return false;
    return true;
}

void SeqPattern::copyFrom (const SeqPattern& o) noexcept
{
    mode = o.mode.load();
    length = o.length.load();
    for (size_t i = 0; i < steps.size(); ++i)
    {
        auto& d = steps[i];
        const auto& s = o.steps[i];
        d.on = s.on.load();
        d.skip = s.skip.load();
        d.velocity = s.velocity.load();
        d.gate = s.gate.load();
        d.pressure = s.pressure.load();
        d.speed = s.speed.load();
        d.expression = s.expression.load();
        d.vibrato = s.vibrato.load();
        d.articulation = s.articulation.load();
        d.pitch = s.pitch.load();
        d.probability = s.probability.load();
        d.spread = s.spread.load();
        d.ratchet = s.ratchet.load();
    }
}

const char* PatternBank::factoryName (int index) noexcept
{
    switch (index)
    {
        case 0: return "Rhythmic Bow";
        case 1: return "Articulation Sequence";
        case 2: return "Expression Modulation";
        case 3: return "Hybrid Performance";
        default: return "Init";
    }
}

void PatternBank::makeFactoryPattern (int index, SeqPattern& p) noexcept
{
    p.setInit();
    auto& s = p.steps;
    switch (index)
    {
        case 0: // A: Rhythmic Bow - repeated bow strokes with accents on the beats
        {
            p.mode = static_cast<int> (SeqMode::Trigger);
            const bool rhythm[16] = { 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 0 };
            for (int i = 0; i < 16; ++i)
            {
                const bool beat = i % 4 == 0;
                setStep (s[static_cast<size_t> (i)], rhythm[i], beat ? 1.15f : 0.82f, beat ? 0.7f : 0.5f);
                s[static_cast<size_t> (i)].pressure = beat ? 0.25f : 0.0f;
            }
            s[14].ratchet = 2;
            break;
        }
        case 1: // B: Articulation Sequence - the note keeps sounding, the bowing colour changes
        {
            p.mode = static_cast<int> (SeqMode::Modulation);
            const Articulation arts[4] = { Articulation::Sustain, Articulation::SulTasto, Articulation::SulPonticello,
                                           Articulation::Tremolo };
            for (int i = 0; i < 16; ++i)
            {
                setStep (s[static_cast<size_t> (i)], true);
                s[static_cast<size_t> (i)].articulation = static_cast<int> (arts[i / 4]);
                s[static_cast<size_t> (i)].expression = i / 4 == 1 ? -0.25f : 0.0f;
            }
            break;
        }
        case 2: // C: Expression Modulation - a breathing swell of level, pressure and vibrato
        {
            p.mode = static_cast<int> (SeqMode::Modulation);
            for (int i = 0; i < 16; ++i)
            {
                const float x = static_cast<float> (std::sin (dsp::kTwoPi * (static_cast<double> (i) / 16.0 - 0.25)));
                setStep (s[static_cast<size_t> (i)], true);
                s[static_cast<size_t> (i)].expression = 0.35f * x - 0.05f;
                s[static_cast<size_t> (i)].pressure = 0.3f * x;
                s[static_cast<size_t> (i)].vibrato = 0.4f * x;
            }
            break;
        }
        case 3: // D: Hybrid Performance - syncopated strokes plus colour and width changes
        {
            p.mode = static_cast<int> (SeqMode::Hybrid);
            const bool rhythm[16] = { 1, 0, 0, 1, 0, 0, 1, 0, 1, 0, 0, 1, 0, 0, 1, 0 };
            for (int i = 0; i < 16; ++i)
            {
                setStep (s[static_cast<size_t> (i)], rhythm[i], i % 8 == 0 ? 1.2f : 0.9f, 0.85f);
                s[static_cast<size_t> (i)].pressure = rhythm[i] ? 0.2f : -0.2f;
                s[static_cast<size_t> (i)].spread = i < 8 ? -0.3f : 0.4f;
                s[static_cast<size_t> (i)].vibrato = i < 8 ? -0.5f : 0.3f;
            }
            s[8].articulation = static_cast<int> (Articulation::SulPonticello);
            s[11].articulation = static_cast<int> (Articulation::SulPonticello);
            s[15].ratchet = 3;
            s[15].on = true;
            s[15].velocity = 0.7f;
            s[15].gate = 0.5f;
            break;
        }
        default:
            break;
    }
}

void PatternBank::setFactory() noexcept
{
    for (int i = 0; i < kNumPatterns; ++i)
        makeFactoryPattern (i, patterns[static_cast<size_t> (i)]);
}

void PatternBank::randomize (SeqPattern& p, std::uint32_t seed, float amount) noexcept
{
    dsp::Random r (seed == 0 ? 0x9e3779b9u : seed);
    const float a = dsp::clampValue (amount, 0.0f, 1.0f);
    for (int i = 0; i < kNumSeqSteps; ++i)
    {
        auto& s = p.steps[static_cast<size_t> (i)];
        const bool beat = i % 4 == 0;
        s.on = beat || r.nextUnipolar() > 0.45f * a;
        s.skip = false;
        s.velocity = dsp::clampValue ((beat ? 1.1f : 0.9f) + 0.25f * a * r.nextBipolar(), 0.3f, 1.5f);
        s.gate = dsp::clampValue (0.6f + 0.35f * a * r.nextBipolar(), 0.1f, 1.0f);
        s.pressure = 0.5f * a * r.nextBipolar();
        s.speed = 0.4f * a * r.nextBipolar();
        s.expression = 0.4f * a * r.nextBipolar();
        s.vibrato = 0.6f * a * r.nextBipolar();
        s.articulation = -1;
        s.pitch = 0.0f;
        s.probability = beat ? 1.0f : dsp::clampValue (1.0f - 0.4f * a * r.nextUnipolar(), 0.0f, 1.0f);
        s.spread = 0.5f * a * r.nextBipolar();
        s.ratchet = r.nextUnipolar() < 0.12f * a ? 2 : 1;
    }
}
} // namespace resona::perf
