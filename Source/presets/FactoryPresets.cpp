#include "FactoryPresets.h"
#include "engine/Articulation.h"
#include "engine/SectionDefinitions.h"
#include "mix/MixTypes.h"
#include "params/ParameterIds.h"

#include <functional>
#include <map>

namespace resona::presets
{
namespace
{
using namespace params;
using A = Articulation;
constexpr int VLN = 0, VLA = 1, VLC = 2, CB = 3;

std::string sec (int s, const char* suffix) { return std::string (getSectionDefinition (s).paramPrefix) + "_" + suffix; }

/** Accumulates a preset's values; later calls override earlier ones. */
struct Recipe
{
    std::map<std::string, float> v;
    void set (const std::string& id, float x) { v[id] = x; }
    void each (const char* suffix, float x) { for (int s = 0; s < kNumSections; ++s) set (sec (s, suffix), x); }
    void at (int s, const char* suffix, float x) { set (sec (s, suffix), x); }
    void art (A a) { each (id::articulation, static_cast<float> (a)); }
    void art (int s, A a) { at (s, id::articulation, static_cast<float> (a)); }
    void sizes (int vln, int vla, int vlc, int cb)
    {
        const int n[4] = { vln, vla, vlc, cb };
        for (int s = 0; s < kNumSections; ++s)
        {
            at (s, id::enabled, n[s] > 0 ? 1.0f : 0.0f);
            if (n[s] > 0)
                at (s, id::players, static_cast<float> (n[s]));
        }
    }
    void stage (mix::StageLayout l)
    {
        for (int s = 0; s < kNumSections; ++s)
        {
            const auto p = mix::stagePlacement (l, s);
            at (s, id::pan, p.pan);
            at (s, mixid::stageWidth, p.width);
            at (s, mixid::depth, p.depth);
            at (s, mixid::distance, p.distance);
            at (s, mixid::early, p.early);
            at (s, mixid::reverbSend, p.reverbSend);
            at (s, id::spread, p.spread);
        }
    }
    void reverb (int mode, float decay, float mix, float size, float predelay)
    {
        set (mixid::reverbMode, static_cast<float> (mode));
        set (mixid::reverbDecay, decay);
        set (mixid::reverbMix, mix);
        set (mixid::reverbSize, size);
        set (mixid::reverbPredelay, predelay);
    }
    void vibrato (float rate, float depth, float delay = 200.0f, float attack = 400.0f)
    {
        each (id::vibRate, rate);
        each (id::vibDepth, depth);
        each (id::vibDelay, delay);
        each (id::vibAttack, attack);
    }
    void envelope (float attack, float decay, float sustain, float release, float amount)
    {
        each (id::envAttack, attack);
        each (id::envDecay, decay);
        each (id::envSustain, sustain);
        each (id::envRelease, release);
        each (id::envAmount, amount);
    }
    void ensemble (int mode, float tightness, float timing)
    {
        each (id::ensembleMode, static_cast<float> (mode));
        each (id::tightness, tightness);
        each (id::timingVariation, timing);
    }
    void arp (int mode, int rate, int octaves, float gate)
    {
        set (perfid::arpEnabled, 1.0f);
        set (perfid::arpMode, static_cast<float> (mode));
        set (perfid::arpRate, static_cast<float> (rate));
        set (perfid::arpOctaves, static_cast<float> (octaves));
        set (perfid::arpGate, gate);
    }
    void seq (int slot, int rate)
    {
        set (perfid::seqEnabled, 1.0f);
        set (perfid::seqSlot, static_cast<float> (slot));
        set (perfid::seqRate, static_cast<float> (rate));
    }
    void sound (int mode, float residual) { each (id::soundMode, static_cast<float> (mode)); each (id::residualMix, residual); }
};

// Division indices (perf::Division)
constexpr int kQuarter = 1, kEighth = 2, kSixteenth = 3, kEighthTriplet = 6, kSixteenthTriplet = 7, kEighthDotted = 10;
// Arp modes
constexpr int kUp = 0, kDown = 1, kUpDown = 2, kOrder = 4, kRandom = 5, kChord = 6, kCustom = 8;
// Reverb modes
constexpr int kRoom = 0, kChamber = 1, kHall = 2;

struct Part
{
    const char* name;
    const char* description;
    std::function<void (Recipe&)> apply;
};

struct CategoryRecipe
{
    const char* name;
    std::vector<Part> styles, programs;
};

std::vector<CategoryRecipe> recipes()
{
    std::vector<CategoryRecipe> c;

    // ---------------------------------------------------------------- Classical Orchestra (6 x 5)
    c.push_back ({ "Classical Orchestra",
        {
            { "Viennese Hall", "Full symphonic strings, traditional seating, a long golden hall.",
              [] (Recipe& r) { r.sizes (16, 12, 10, 8); r.stage (mix::StageLayout::Traditional); r.reverb (kHall, 2.6f, 0.34f, 0.65f, 22.0f); r.vibrato (5.6f, 16.0f); } },
            { "Concertgebouw", "Warm, round strings in a resonant shoebox hall.",
              [] (Recipe& r) { r.sizes (14, 12, 10, 6); r.stage (mix::StageLayout::Traditional); r.reverb (kHall, 2.2f, 0.32f, 0.55f, 18.0f);
                               r.each (mixid::eqLow, 1.5f); r.each (mixid::eqHigh, -1.5f); r.each (id::body, 0.7f); } },
            { "Opera Pit", "A medium pit orchestra: close, clear, modern seating.",
              [] (Recipe& r) { r.sizes (10, 8, 6, 4); r.stage (mix::StageLayout::Modern); r.reverb (kChamber, 1.2f, 0.22f, 0.4f, 8.0f);
                               r.each (mixid::distance, 0.1f); } },
            { "Baroque Strings", "A period-style band: small, light vibrato, gut-like damping.",
              [] (Recipe& r) { r.sizes (8, 4, 4, 2); r.stage (mix::StageLayout::Chamber); r.reverb (kChamber, 1.6f, 0.28f, 0.45f, 12.0f);
                               r.vibrato (5.0f, 6.0f, 400.0f, 600.0f); r.each (id::damping, 0.55f); r.each (id::bowNoise, 0.3f); } },
            { "Romantic Grand", "Big, singing romantic strings with generous vibrato.",
              [] (Recipe& r) { r.sizes (18, 12, 12, 8); r.stage (mix::StageLayout::Traditional); r.reverb (kHall, 3.2f, 0.36f, 0.75f, 25.0f);
                               r.vibrato (6.0f, 22.0f, 120.0f, 350.0f); r.each (id::vibSpread, 0.7f); } },
            { "Scoring Stage", "A neutral studio stage for mixing: drier, defined, slightly wide.",
              [] (Recipe& r) { r.sizes (14, 10, 8, 6); r.stage (mix::StageLayout::Modern); r.reverb (kRoom, 1.1f, 0.2f, 0.5f, 6.0f);
                               r.each (mixid::early, 0.5f); r.each (mixid::stageWidth, 1.15f); } },
        },
        {
            { "Sustained", "Natural sustained bowing.", [] (Recipe& r) { r.art (A::Sustain); } },
            { "Legato", "Connected lines: Legato articulation, natural transitions.",
              [] (Recipe& r) { r.art (A::Legato); r.each (id::legatoType, 0.0f); r.envelope (140.0f, 300.0f, 1.0f, 900.0f, 0.4f); } },
            { "Detache", "Separate bow strokes for moving lines.",
              [] (Recipe& r) { r.art (A::Detache); r.envelope (40.0f, 200.0f, 0.9f, 350.0f, 0.5f); } },
            { "Pizzicato", "The whole orchestra plucked.",
              [] (Recipe& r) { r.art (A::Pizzicato); r.each (mixid::reverbSend, 0.35f); } },
            { "Tremolo", "Unmeasured bowed tremolo across the sections.",
              [] (Recipe& r) { r.art (A::UnmeasuredTremolo); r.set (id::tremoloRate, 14.0f); } },
        } });

    // ---------------------------------------------------------------- Chamber Ensemble (5 x 5)
    c.push_back ({ "Chamber Ensemble",
        {
            { "String Quartet", "Two violins, viola and cello; a close, intimate room.",
              [] (Recipe& r) { r.sizes (2, 1, 1, 0); r.set (id::violinsDivided, 1.0f); r.stage (mix::StageLayout::Chamber);
                               r.reverb (kRoom, 0.9f, 0.22f, 0.35f, 4.0f); r.ensemble (2, 0.4f, 0.6f); } },
            { "String Sextet", "Two of each upper part, warm salon acoustics.",
              [] (Recipe& r) { r.sizes (2, 2, 2, 0); r.stage (mix::StageLayout::Chamber); r.reverb (kChamber, 1.3f, 0.26f, 0.4f, 8.0f); } },
            { "Chapel Octet", "A small ensemble in a stone chapel.",
              [] (Recipe& r) { r.sizes (4, 2, 1, 1); r.stage (mix::StageLayout::Chamber); r.reverb (kHall, 3.0f, 0.3f, 0.5f, 18.0f);
                               r.each (mixid::distance, 0.3f); } },
            { "Sinfonietta", "A chamber orchestra with a little more weight.",
              [] (Recipe& r) { r.sizes (6, 4, 3, 2); r.stage (mix::StageLayout::Modern); r.reverb (kChamber, 1.6f, 0.28f, 0.5f, 10.0f); } },
            { "Dry Chamber", "Close-miked chamber strings for productions.",
              [] (Recipe& r) { r.sizes (3, 2, 2, 1); r.stage (mix::StageLayout::Chamber); r.reverb (kRoom, 0.6f, 0.12f, 0.25f, 2.0f);
                               r.each (mixid::early, 0.25f); r.each (id::bowNoise, 0.35f); } },
        },
        {
            { "Sustain", "Sustained bowing.", [] (Recipe& r) { r.art (A::Sustain); } },
            { "Legato", "Expressive legato lines.",
              [] (Recipe& r) { r.art (A::Legato); r.each (id::legatoType, 1.0f); r.vibrato (5.8f, 18.0f, 150.0f, 400.0f); } },
            { "Spiccato", "Light bouncing strokes.",
              [] (Recipe& r) { r.art (A::Spiccato); r.set (id::spiccatoLength, 0.35f); r.set (id::spiccatoBounce, 0.5f); } },
            { "Harmonics", "Glassy natural harmonics.",
              [] (Recipe& r) { r.art (A::Harmonics); r.art (CB, A::SulTasto); r.each (mixid::reverbSend, 0.4f); } },
            { "Sul Tasto", "Soft, flautando-like bowing over the fingerboard.",
              [] (Recipe& r) { r.art (A::SulTasto); r.vibrato (5.0f, 10.0f); } },
        } });

    // ---------------------------------------------------------------- Cinematic Strings (6 x 5)
    c.push_back ({ "Cinematic Strings",
        {
            { "Epic Wide", "Huge, wide sections and a cinematic hall.",
              [] (Recipe& r) { r.sizes (20, 12, 12, 8); r.stage (mix::StageLayout::WideCinematic); r.reverb (kHall, 3.8f, 0.4f, 0.85f, 30.0f);
                               r.set (mixid::reverbWidth, 1.3f); r.each (mixid::ensembleFx, 0.25f); } },
            { "Dark Thriller", "Low, close and dark: cellos and basses forward.",
              [] (Recipe& r) { r.sizes (12, 10, 12, 8); r.stage (mix::StageLayout::Modern); r.reverb (kChamber, 2.0f, 0.32f, 0.6f, 12.0f);
                               r.each (mixid::eqHigh, -4.0f); r.at (VLC, condid::balance, 2.0f); r.at (CB, condid::balance, 3.0f);
                               r.at (VLN, condid::balance, -3.0f); } },
            { "Heroic Adventure", "Bright, bold strings with a strong attack.",
              [] (Recipe& r) { r.sizes (18, 12, 10, 8); r.stage (mix::StageLayout::Traditional); r.reverb (kHall, 2.8f, 0.34f, 0.7f, 20.0f);
                               r.each (mixid::eqHigh, 2.0f); r.each (id::bowPressure, 0.6f); r.set (mixid::compOn, 1.0f); } },
            { "Intimate Drama", "A smaller section, close and emotional.",
              [] (Recipe& r) { r.sizes (8, 6, 5, 3); r.stage (mix::StageLayout::Chamber); r.reverb (kChamber, 1.8f, 0.3f, 0.5f, 10.0f);
                               r.vibrato (5.4f, 20.0f, 250.0f, 600.0f); } },
            { "Hybrid Score", "Spectral-hybrid strings with a touch of GRIT for modern scores.",
              [] (Recipe& r) { r.sizes (14, 10, 8, 6); r.stage (mix::StageLayout::WideCinematic); r.sound (2, 0.45f);
                               r.reverb (kHall, 3.0f, 0.36f, 0.7f, 15.0f); r.set (mixid::grit, 0.25f); r.set (mixid::gritTone, 0.65f); } },
            { "Fantasy Lush", "Shimmering, lush strings with a long tail.",
              [] (Recipe& r) { r.sizes (18, 12, 10, 6); r.stage (mix::StageLayout::WideCinematic); r.reverb (kHall, 5.0f, 0.45f, 0.9f, 35.0f);
                               r.set (mixid::reverbModulation, 0.8f); r.vibrato (5.8f, 18.0f); r.each (mixid::eqHigh, 1.5f); } },
        },
        {
            { "Swell", "Slow bowed swells (envelope-shaped attack).",
              [] (Recipe& r) { r.art (A::Sustain); r.envelope (1600.0f, 600.0f, 1.0f, 1800.0f, 0.9f); } },
            { "Ostinato", "Driving 1/8 strokes from the performance sequencer.",
              [] (Recipe& r) { r.art (A::Detache); r.seq (0, kSixteenth); r.at (CB, perfid::seqRouting, 0.0f); } },
            { "Tremolo Tension", "Tense tremolo, upper strings sul ponticello.",
              [] (Recipe& r) { r.art (A::UnmeasuredTremolo); r.art (VLN, A::SulPonticello); r.set (id::tremoloRate, 16.0f); } },
            { "Soaring Legato", "Big legato lines with portamento and late vibrato.",
              [] (Recipe& r) { r.art (A::Legato); r.each (id::legatoType, 2.0f); r.each (id::portamentoTime, 180.0f);
                               r.vibrato (5.6f, 20.0f, 350.0f, 700.0f); r.set (condid::phrasing, 0.6f); } },
            { "Marcato Hits", "Accented marcato strokes with a common attack.",
              [] (Recipe& r) { r.art (A::Marcato); r.set (condid::commonAttack, 0.8f); r.envelope (15.0f, 250.0f, 0.7f, 450.0f, 0.6f); } },
        } });

    // ---------------------------------------------------------------- Expressive Legato (5 x 5)
    c.push_back ({ "Expressive Legato",
        {
            { "Solo Line", "Few players, close: for exposed melodies.",
              [] (Recipe& r) { r.sizes (3, 2, 2, 1); r.art (A::Legato); r.stage (mix::StageLayout::Chamber); r.reverb (kChamber, 1.6f, 0.26f, 0.45f, 8.0f); } },
            { "Warm Section", "A full, warm legato section.",
              [] (Recipe& r) { r.sizes (14, 10, 8, 6); r.art (A::Legato); r.stage (mix::StageLayout::Traditional); r.reverb (kHall, 2.4f, 0.32f, 0.6f, 18.0f);
                               r.each (mixid::eqLow, 1.0f); } },
            { "Portamento Romance", "Romantic slides between notes.",
              [] (Recipe& r) { r.sizes (12, 8, 8, 4); r.art (A::Legato); r.each (id::legatoType, 2.0f); r.each (id::portamentoTime, 320.0f);
                               r.stage (mix::StageLayout::Traditional); r.reverb (kHall, 2.8f, 0.34f, 0.65f, 20.0f); } },
            { "Glissando Noir", "Slow, even glissandi in a dark room.",
              [] (Recipe& r) { r.sizes (10, 8, 6, 4); r.art (A::Legato); r.each (id::legatoType, 3.0f); r.each (id::glissandoTime, 900.0f);
                               r.stage (mix::StageLayout::Modern); r.reverb (kChamber, 2.0f, 0.3f, 0.55f, 12.0f); r.each (mixid::eqHigh, -2.5f); } },
            { "Expressive Hall", "Expressive transitions (dip and swell) in a large hall.",
              [] (Recipe& r) { r.sizes (16, 12, 10, 6); r.art (A::Legato); r.each (id::legatoType, 1.0f); r.stage (mix::StageLayout::WideCinematic);
                               r.reverb (kHall, 3.4f, 0.38f, 0.8f, 26.0f); } },
        },
        {
            { "Molto Vibrato", "Wide, immediate vibrato.", [] (Recipe& r) { r.vibrato (6.2f, 28.0f, 80.0f, 250.0f); r.each (id::vibTimbre, 0.5f); } },
            { "Senza Vibrato", "Straight tone, pure intonation.", [] (Recipe& r) { r.vibrato (5.5f, 0.0f); r.each (id::vibDrift, 0.15f); } },
            { "Late Vibrato", "Vibrato blooms late in long notes.", [] (Recipe& r) { r.vibrato (5.4f, 20.0f, 700.0f, 1200.0f); } },
            { "Phrased", "Conductor phrasing and tapering phrase ends.",
              [] (Recipe& r) { r.set (condid::phrasing, 0.8f); r.set (condid::phraseEnding, 0.7f); r.vibrato (5.6f, 16.0f); } },
            { "Pressure Vibrato", "Aftertouch deepens the vibrato; CC74 brightens.",
              [] (Recipe& r) { r.set (id::pressureTarget, 1.0f); r.vibrato (5.6f, 10.0f, 150.0f, 300.0f); r.set (id::timbreAmount, 1.0f); } },
        } });

    // ---------------------------------------------------------------- Rhythmic Strings (4 x 5)
    c.push_back ({ "Rhythmic Strings",
        {
            { "Tight Studio", "Tight ensemble, dry stage.",
              [] (Recipe& r) { r.sizes (10, 8, 6, 4); r.ensemble (0, 0.8f, 0.2f); r.stage (mix::StageLayout::Modern); r.reverb (kRoom, 0.9f, 0.18f, 0.4f, 4.0f); } },
            { "Driving Hall", "Full sections driving in a hall.",
              [] (Recipe& r) { r.sizes (16, 12, 10, 8); r.stage (mix::StageLayout::Traditional); r.reverb (kHall, 2.0f, 0.28f, 0.6f, 14.0f);
                               r.set (condid::commonAttack, 0.6f); } },
            { "Minimal Pulse", "A light, minimalist pulse.",
              [] (Recipe& r) { r.sizes (6, 4, 3, 2); r.stage (mix::StageLayout::Chamber); r.reverb (kChamber, 1.4f, 0.26f, 0.45f, 8.0f);
                               r.set (perfid::internalTempo, 112.0f); } },
            { "Folk Room", "A loose, lively folk-style band in a wooden room.",
              [] (Recipe& r) { r.sizes (4, 2, 2, 1); r.ensemble (2, 0.3f, 0.7f); r.stage (mix::StageLayout::Chamber); r.reverb (kRoom, 1.0f, 0.24f, 0.45f, 5.0f);
                               r.each (id::bowNoise, 0.4f); } },
        },
        {
            { "Arp Up-Down 16ths", "Up/Down sixteenths over two octaves.",
              [] (Recipe& r) { r.art (A::Spiccato); r.arp (kUpDown, kSixteenth, 2, 0.6f); } },
            { "Arp Chord Eighths", "Chord strokes in swung eighths.",
              [] (Recipe& r) { r.art (A::Detache); r.arp (kChord, kEighth, 1, 0.55f); r.set (perfid::arpSwing, 0.35f); } },
            { "Rhythmic Bow", "Sequencer slot A: accented repeated strokes.",
              [] (Recipe& r) { r.art (A::Sustain); r.seq (0, kSixteenth); } },
            { "Hybrid Groove", "Sequencer slot D: syncopated strokes with colour changes.",
              [] (Recipe& r) { r.art (A::Tenuto); r.seq (3, kSixteenth); r.set (perfid::seqGroove, 1.0f); r.set (perfid::seqSwing, 0.2f);
                               r.envelope (30.0f, 250.0f, 0.85f, 400.0f, 0.5f); } },
            { "Spiccato Ostinato", "Independent arpeggios: violins up in 16ths, cellos down in 8ths.",
              [] (Recipe& r) { r.art (A::Spiccato); r.set (perfid::arpEnabled, 1.0f); r.set (perfid::arpRouting, 1.0f);
                               r.at (VLN, perfid::arpEnabled, 1.0f); r.at (VLN, perfid::arpMode, static_cast<float> (kUp));
                               r.at (VLN, perfid::arpRate, static_cast<float> (kSixteenth)); r.at (VLN, perfid::arpOctaves, 2.0f);
                               r.at (VLC, perfid::arpEnabled, 1.0f); r.at (VLC, perfid::arpMode, static_cast<float> (kDown));
                               r.at (VLC, perfid::arpRate, static_cast<float> (kEighth)); r.art (VLA, A::Sustain); r.art (CB, A::Sustain); } },
        } });

    // ---------------------------------------------------------------- Contemporary (4 x 5)
    c.push_back ({ "Contemporary",
        {
            { "Pop Strings", "Bright, compressed strings that sit in a mix.",
              [] (Recipe& r) { r.sizes (10, 6, 6, 3); r.stage (mix::StageLayout::Modern); r.reverb (kChamber, 1.5f, 0.25f, 0.5f, 10.0f);
                               r.each (mixid::eqHigh, 3.0f); r.each (mixid::eqLowCut, 90.0f); r.set (mixid::compOn, 1.0f); r.set (mixid::compRatio, 3.0f); } },
            { "Neo-Classical", "Soft, close strings for piano-led music.",
              [] (Recipe& r) { r.sizes (6, 4, 4, 2); r.stage (mix::StageLayout::Chamber); r.reverb (kHall, 2.6f, 0.32f, 0.55f, 15.0f);
                               r.each (id::bowNoise, 0.35f); r.vibrato (5.2f, 8.0f); } },
            { "Lo-Fi Strings", "Saturated, band-limited, a little worn.",
              [] (Recipe& r) { r.sizes (8, 4, 4, 2); r.stage (mix::StageLayout::Modern); r.reverb (kRoom, 1.2f, 0.22f, 0.4f, 6.0f);
                               r.each (mixid::saturation, 0.45f); r.each (mixid::saturationTone, 0.3f); r.each (mixid::eqLowCut, 140.0f);
                               r.each (mixid::eqHigh, -6.0f); r.each (id::vibDrift, 0.6f); } },
            { "Indie Chamber", "A small band with a wide, airy image.",
              [] (Recipe& r) { r.sizes (4, 3, 3, 1); r.stage (mix::StageLayout::WideCinematic); r.reverb (kChamber, 1.8f, 0.3f, 0.5f, 12.0f);
                               r.each (mixid::widener, 0.4f); } },
        },
        {
            { "Sustain Pad", "Smooth sustained pad.", [] (Recipe& r) { r.art (A::Sustain); r.envelope (300.0f, 500.0f, 0.9f, 1400.0f, 0.7f); } },
            { "Pizz Groove", "Plucked arpeggio in eighths.",
              [] (Recipe& r) { r.art (A::Pizzicato); r.arp (kOrder, kEighth, 1, 0.5f); } },
            { "Staccato Chops", "Short, tight chops.",
              [] (Recipe& r) { r.art (A::Staccato); r.set (condid::commonAttack, 0.7f); r.ensemble (0, 0.8f, 0.2f); } },
            { "Octave Legato", "Legato lines doubled by the basses an octave below (auto divisi).",
              [] (Recipe& r) { r.art (A::Legato); r.set (condid::divisiMode, 2.0f); r.set (condid::divisiBassOctave, 1.0f); } },
            { "Spiccato Riff", "Sequencer-driven spiccato riff with dotted delay.",
              [] (Recipe& r) { r.art (A::Spiccato); r.seq (0, kSixteenth); r.set (mixid::delayOn, 1.0f);
                               r.set (mixid::delayDivision, static_cast<float> (kEighthDotted)); r.set (mixid::delayMix, 0.18f); } },
        } });

    // ---------------------------------------------------------------- Ambient & Textures (5 x 5)
    c.push_back ({ "Ambient & Textures",
        {
            { "Cloud Hall", "Distant strings in an endless hall.",
              [] (Recipe& r) { r.sizes (14, 10, 8, 4); r.stage (mix::StageLayout::WideCinematic); r.each (mixid::distance, 0.6f);
                               r.reverb (kHall, 8.0f, 0.55f, 1.0f, 60.0f); r.set (mixid::reverbModulation, 0.9f); } },
            { "Frozen Air", "Cold, high, glassy; very little low end.",
              [] (Recipe& r) { r.sizes (12, 8, 4, 0); r.stage (mix::StageLayout::WideCinematic); r.reverb (kHall, 6.0f, 0.5f, 0.9f, 40.0f);
                               r.each (mixid::eqLowCut, 200.0f); r.set (mixid::reverbDamping, 0.2f); } },
            { "Spectral Mist", "The spectral engine as a soft, breathing texture.",
              [] (Recipe& r) { r.sizes (10, 8, 6, 4); r.sound (2, 0.6f); r.each (id::physicalBlend, 0.15f); r.each (id::spectralMorph, 0.7f);
                               r.stage (mix::StageLayout::WideCinematic); r.reverb (kHall, 5.0f, 0.5f, 0.85f, 30.0f); } },
            { "Far Choir", "Far behind the stage, soft and blended like voices.",
              [] (Recipe& r) { r.sizes (16, 12, 10, 6); r.stage (mix::StageLayout::Surround); r.each (mixid::distance, 0.8f);
                               r.reverb (kChamber, 3.5f, 0.5f, 0.8f, 25.0f); r.each (mixid::eqHigh, -3.0f); } },
            { "Shimmer Delay", "Bright strings into a ping-pong delay and a lush tail.",
              [] (Recipe& r) { r.sizes (10, 8, 6, 2); r.stage (mix::StageLayout::WideCinematic); r.reverb (kHall, 4.5f, 0.45f, 0.85f, 20.0f);
                               r.set (mixid::delayOn, 1.0f); r.set (mixid::delayDivision, static_cast<float> (kQuarter)); r.set (mixid::delayFeedback, 0.5f);
                               r.set (mixid::delayMix, 0.3f); r.set (mixid::shaperAir, 3.0f); } },
        },
        {
            { "Slow Swell", "Very slow attacks and long releases.",
              [] (Recipe& r) { r.art (A::Sustain); r.envelope (2600.0f, 800.0f, 1.0f, 4500.0f, 1.0f); } },
            { "Evolving", "Sequencer slot C: slow expression and vibrato waves.",
              [] (Recipe& r) { r.art (A::Sustain); r.seq (2, kQuarter); r.envelope (900.0f, 600.0f, 1.0f, 3000.0f, 0.8f); } },
            { "Flautando Drift", "Sul tasto with drifting intonation.",
              [] (Recipe& r) { r.art (A::SulTasto); r.each (id::vibDrift, 0.7f); r.ensemble (2, 0.3f, 0.7f); r.vibrato (4.6f, 8.0f); } },
            { "Tremolo Haze", "Soft tremolo, far away.",
              [] (Recipe& r) { r.art (A::UnmeasuredTremolo); r.set (id::tremoloRate, 10.0f); r.envelope (1200.0f, 500.0f, 0.9f, 3000.0f, 0.8f); } },
            { "Harmonic Glass", "Harmonics with a long release.",
              [] (Recipe& r) { r.art (A::Harmonics); r.art (CB, A::SulTasto); r.envelope (700.0f, 500.0f, 1.0f, 3500.0f, 0.8f); } },
        } });

    // ---------------------------------------------------------------- Experimental (5 x 5)
    c.push_back ({ "Experimental",
        {
            { "GRIT Chamber", "The chamber reverb driven hard with GRIT.",
              [] (Recipe& r) { r.sizes (10, 8, 6, 4); r.stage (mix::StageLayout::Modern); r.reverb (kChamber, 2.5f, 0.45f, 0.6f, 10.0f);
                               r.set (mixid::grit, 0.7f); r.set (mixid::gritTone, 0.4f); r.each (mixid::reverbSend, 0.5f); } },
            { "Ponticello Noise", "Glassy, noisy bridge sounds and saturated sections.",
              [] (Recipe& r) { r.sizes (8, 6, 4, 2); r.art (A::SulPonticello); r.each (id::bowNoise, 0.7f); r.each (mixid::saturation, 0.3f);
                               r.stage (mix::StageLayout::Experimental); r.reverb (kRoom, 1.4f, 0.3f, 0.5f, 5.0f); } },
            { "Col Legno Machine", "Struck wood, tight and mechanical, through a dry room.",
              [] (Recipe& r) { r.sizes (8, 6, 6, 4); r.art (A::ColLegno); r.ensemble (0, 1.0f, 0.0f); r.stage (mix::StageLayout::Modern);
                               r.reverb (kRoom, 0.7f, 0.2f, 0.3f, 2.0f); } },
            { "Detuned Mass", "A huge, detuned, loose mass of strings.",
              [] (Recipe& r) { r.sizes (24, 12, 12, 8); r.ensemble (2, 0.0f, 1.0f); r.each (id::vibDrift, 1.0f); r.each (id::vibSpread, 1.0f);
                               r.at (VLA, id::tune, -12.0f); r.at (VLC, id::tune, 9.0f); r.stage (mix::StageLayout::WideCinematic);
                               r.reverb (kHall, 6.0f, 0.5f, 0.95f, 20.0f); } },
            { "Inverted Stage", "Basses in front, violins far away; strange perspective.",
              [] (Recipe& r) { r.sizes (12, 8, 6, 6); r.stage (mix::StageLayout::Experimental); r.reverb (kHall, 3.0f, 0.4f, 0.7f, 30.0f);
                               r.set (mixid::reverbEarlyLate, 0.5f); } },
        },
        {
            { "Glitch Sequencer", "Random-order sequencer steps with low probability and ratchets.",
              [] (Recipe& r) { r.art (A::Detache); r.seq (3, kSixteenthTriplet); r.set (perfid::seqDirection, 3.0f); r.set (perfid::seqProbability, 0.7f); } },
            { "GRIT Swell", "Slow swells feeding a gritty tail.",
              [] (Recipe& r) { r.art (A::Sustain); r.envelope (1800.0f, 600.0f, 1.0f, 2500.0f, 0.9f); r.set (mixid::grit, 0.9f); r.set (mixid::gritTone, 0.7f); } },
            { "Bartok Percussion", "Snapping Bartok pizzicato in a random arpeggio.",
              [] (Recipe& r) { r.art (A::BartokPizzicato); r.arp (kRandom, kEighthTriplet, 2, 0.4f); } },
            { "Cluster Drift", "Loose clusters that drift apart (shared swell, strong stagger).",
              [] (Recipe& r) { r.art (A::Sustain); r.set (condid::interTiming, 1.0f); r.each (condid::timingOffset, 20.0f);
                               r.at (VLN, condid::timingOffset, 0.0f); r.vibrato (4.0f, 35.0f, 0.0f, 1500.0f); } },
            { "Ratchet Bursts", "Custom arpeggio with flutter-bow bursts.",
              [] (Recipe& r) { r.art (A::FlutterBow); r.art (CB, A::UnmeasuredTremolo); r.arp (kCustom, kSixteenth, 2, 0.7f);
                               r.set (perfid::arpProbability, 0.85f); } },
        } });

    return c;
}

std::vector<FactoryPreset> build()
{
    std::vector<FactoryPreset> bank;
    for (const auto& cat : recipes())
        for (const auto& style : cat.styles)
            for (const auto& program : cat.programs)
            {
                Recipe r;
                style.apply (r);
                program.apply (r);
                FactoryPreset p;
                p.name = std::string (style.name) + " - " + program.name;
                p.category = cat.name;
                p.description = std::string (style.description) + " " + program.description;
                for (const auto& [k, v] : r.v)
                    p.values.push_back ({ k, v });
                bank.push_back (std::move (p));
            }
    return bank;
}
} // namespace

const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> bank = build();
    return bank;
}

const std::vector<Category>& factoryCategories()
{
    static const std::vector<Category> cats = { { "Classical Orchestra", 30 }, { "Chamber Ensemble", 25 }, { "Cinematic Strings", 30 },
                                                { "Expressive Legato", 25 }, { "Rhythmic Strings", 20 }, { "Contemporary", 20 },
                                                { "Ambient & Textures", 25 }, { "Experimental", 25 } };
    return cats;
}

bool parameterRange (const std::string& fullId, float& lo, float& hi)
{
    // Section parameters: strip the "<prefix>_" part.
    std::string id = fullId;
    for (int s = 0; s < kNumSections; ++s)
    {
        const std::string prefix = std::string (getSectionDefinition (s).paramPrefix) + "_";
        if (id.rfind (prefix, 0) == 0)
        {
            id = id.substr (prefix.size());
            if (id == params::id::players)
            {
                lo = 1.0f;
                hi = static_cast<float> (getSectionDefinition (s).maxPlayers);
                return true;
            }
            break;
        }
    }
    struct Range { float lo, hi; }; // aggregate: no int->float pair conversion warnings (MSVC C4244)
    static const std::map<std::string, Range> ranges = {
        { params::id::enabled, { 0, 1 } }, { params::id::pan, { -1, 1 } }, { params::id::spread, { 0, 1 } },
        { params::id::articulation, { 0.0f, static_cast<float> (kNumArticulations - 1) } }, { params::id::bowNoise, { 0, 1 } }, { params::id::bowPressure, { 0, 1 } },
        { params::id::damping, { 0, 1 } }, { params::id::body, { 0, 1 } }, { params::id::tune, { -50, 50 } },
        { params::id::soundMode, { 0, 2 } }, { params::id::residualMix, { 0, 1 } }, { params::id::physicalBlend, { 0, 1 } },
        { params::id::spectralMorph, { 0, 1 } }, { params::id::ensembleMode, { 0, 2 } }, { params::id::tightness, { 0, 1 } },
        { params::id::timingVariation, { 0, 1 } },
        { params::id::envAttack, { 1, 3000 } }, { params::id::envDecay, { 5, 5000 } }, { params::id::envSustain, { 0, 1 } },
        { params::id::envRelease, { 10, 8000 } }, { params::id::envAmount, { 0, 1 } },
        { params::id::vibRate, { 3, 9 } }, { params::id::vibDepth, { 0, 60 } }, { params::id::vibDelay, { 0, 1500 } },
        { params::id::vibAttack, { 0, 2500 } }, { params::id::vibDrift, { 0, 1 } }, { params::id::vibTimbre, { 0, 1 } },
        { params::id::vibSpread, { 0, 1 } }, { params::id::legatoType, { 0, 3 } }, { params::id::portamentoTime, { 30, 1500 } },
        { params::id::glissandoTime, { 100, 4000 } },
        { params::id::violinsDivided, { 0, 1 } }, { params::id::tremoloRate, { 4, 25 } }, { params::id::spiccatoLength, { 0, 1 } },
        { params::id::spiccatoBounce, { 0, 1 } }, { params::id::pressureTarget, { 0, 3 } }, { params::id::timbreAmount, { 0, 1 } },
        { params::perfid::arpEnabled, { 0, 1 } }, { params::perfid::arpMode, { 0, 8 } }, { params::perfid::arpRate, { 0, 11 } },
        { params::perfid::arpOctaves, { 1, 4 } }, { params::perfid::arpGate, { 0.05f, 1 } }, { params::perfid::arpSwing, { 0, 1 } },
        { params::perfid::arpProbability, { 0, 1 } }, { params::perfid::arpRouting, { 0, 2 } }, { params::perfid::internalTempo, { 20, 300 } },
        { params::perfid::seqEnabled, { 0, 1 } }, { params::perfid::seqSlot, { 0, 3 } }, { params::perfid::seqRate, { 0, 11 } },
        { params::perfid::seqGroove, { 0, 4 } }, { params::perfid::seqSwing, { 0, 1 } }, { params::perfid::seqDirection, { 0, 3 } }, { params::perfid::seqProbability, { 0, 1 } },
        { params::perfid::seqRouting, { 0, 2 } },
        { params::condid::balance, { -12, 6 } }, { params::condid::timingOffset, { 0, 40 } }, { params::condid::phrasing, { 0, 1 } },
        { params::condid::phraseEnding, { 0, 1 } }, { params::condid::commonAttack, { 0, 1 } }, { params::condid::interTiming, { 0, 1 } },
        { params::condid::divisiMode, { 0, 2 } }, { params::condid::divisiBassOctave, { 0, 1 } },
        { params::mixid::stageWidth, { 0, 1.5f } }, { params::mixid::depth, { 0, 1 } }, { params::mixid::distance, { 0, 1 } },
        { params::mixid::early, { 0, 1 } }, { params::mixid::reverbSend, { 0, 1 } }, { params::mixid::eqLow, { -12, 12 } },
        { params::mixid::eqHigh, { -12, 12 } }, { params::mixid::eqLowCut, { 20, 400 } }, { params::mixid::saturation, { 0, 1 } },
        { params::mixid::saturationTone, { 0, 1 } }, { params::mixid::ensembleFx, { 0, 1 } }, { params::mixid::widener, { 0, 1 } },
        { params::mixid::compOn, { 0, 1 } }, { params::mixid::compRatio, { 1, 10 } }, { params::mixid::delayOn, { 0, 1 } },
        { params::mixid::delayDivision, { 0, 11 } }, { params::mixid::delayFeedback, { 0, 0.92f } }, { params::mixid::delayMix, { 0, 1 } },
        { params::mixid::shaperAir, { -6, 6 } },
        { params::mixid::reverbMode, { 0, 2 } }, { params::mixid::reverbDecay, { 0.2f, 20 } }, { params::mixid::reverbMix, { 0, 1 } },
        { params::mixid::reverbSize, { 0, 1 } }, { params::mixid::reverbPredelay, { 0, 250 } }, { params::mixid::reverbWidth, { 0, 1.5f } },
        { params::mixid::reverbModulation, { 0, 1 } }, { params::mixid::reverbDamping, { 0, 1 } }, { params::mixid::reverbEarlyLate, { -1, 1 } },
        { params::mixid::grit, { 0, 1 } }, { params::mixid::gritTone, { 0, 1 } },
    };
    const auto it = ranges.find (id);
    if (it == ranges.end())
        return false;
    lo = it->second.lo;
    hi = it->second.hi;
    return true;
}
} // namespace resona::presets
