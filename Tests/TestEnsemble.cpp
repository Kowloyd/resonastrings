#include "TestHarness.h"
#include "engine/ResonaEngine.h"

#include <vector>

using namespace resona;

namespace
{
constexpr double kSampleRate = 48000.0;
constexpr int kBlock = 128;

struct Stereo
{
    std::vector<float> left, right;
};

Stereo render (ResonaEngine& engine, double seconds)
{
    Stereo s;
    const auto blocks = static_cast<int> (seconds * kSampleRate / kBlock);
    std::vector<float> l (kBlock), r (kBlock);
    for (int b = 0; b < blocks; ++b)
    {
        std::fill (l.begin(), l.end(), 0.0f);
        std::fill (r.begin(), r.end(), 0.0f);
        engine.render (l.data(), r.data(), 0, kBlock);
        s.left.insert (s.left.end(), l.begin(), l.end());
        s.right.insert (s.right.end(), r.begin(), r.end());
    }
    return s;
}

double energy (const std::vector<float>& x, size_t from)
{
    double e = 0.0;
    for (size_t i = from; i < x.size(); ++i)
        e += x[i] * x[i];
    return e;
}

/** Only the given section enabled, with defaults plus a tweak. */
template <typename Tweak>
void soloSection (ResonaEngine& engine, SectionId solo, Tweak tweak)
{
    for (int i = 0; i < kNumSections; ++i)
    {
        const auto& def = getSectionDefinition (i);
        SectionParameters p;
        p.pan = def.defaultPan;
        p.stiffness = def.defaultStiffness;
        p.bowPosition = def.defaultBowPosition;
        p.players = def.defaultPlayers;
        p.enabled = i == static_cast<int> (solo);
        if (p.enabled)
            tweak (p);
        engine.setSectionParameters (i, p);
    }
}

int countWaiting (SectionEngine& s);
}

TEST ("Ensemble: performer profiles are deterministic, distinct, and the principal is the reference")
{
    const auto p0 = ensemble::makeProfile (SectionId::Violins, 0);
    CHECK (p0.tuning == 0.0f && p0.timing == 0.0f);

    const auto a = ensemble::makeProfile (SectionId::Violins, 3);
    const auto b = ensemble::makeProfile (SectionId::Violins, 3);
    const auto c = ensemble::makeProfile (SectionId::Violins, 4);
    const auto d = ensemble::makeProfile (SectionId::Cellos, 3);
    CHECK (a.tuning == b.tuning && a.timing == b.timing);
    CHECK (a.tuning != c.tuning);
    CHECK (a.tuning != d.tuning);
}

TEST ("Ensemble: Tight < Natural < Loose, and tightness / timing controls scale them")
{
    const auto tight = ensemble::computeAmounts (EnsembleMode::Tight, 0.5f, 0.5f);
    const auto natural = ensemble::computeAmounts (EnsembleMode::Natural, 0.5f, 0.5f);
    const auto loose = ensemble::computeAmounts (EnsembleMode::Loose, 0.5f, 0.5f);
    CHECK (tight.tuningCents < natural.tuningCents && natural.tuningCents < loose.tuningCents);
    CHECK (tight.timingMs < natural.timingMs && natural.timingMs < loose.timingMs);

    CHECK (ensemble::computeAmounts (EnsembleMode::Natural, 1.0f, 0.5f).tuningCents < natural.tuningCents);
    CHECK (ensemble::computeAmounts (EnsembleMode::Natural, 0.5f, 0.0f).timingMs == 0.0f);
}

TEST ("Ensemble: quality sets modeled strings per note, capped by the players")
{
    for (auto q : { Quality::Eco, Quality::Normal, Quality::High, Quality::Ultra })
    {
        ResonaEngine engine;
        GlobalParameters g;
        g.quality = q;
        engine.setGlobalParameters (g);
        engine.prepare (kSampleRate, kBlock);
        soloSection (engine, SectionId::Violins, [] (SectionParameters& p) { p.players = 14; });
        auto& violins = engine.getSection (static_cast<int> (SectionId::Violins));
        CHECK (violins.getModeledPerformersPerNote() == std::min (14, ensemble::modeledPerformerCap (q)));

        engine.noteOn (1, 72, 0.8f);
        CHECK (violins.getNumActiveVoices() == violins.getModeledPerformersPerNote());
    }
}

TEST ("Ensemble: entries are spread in time, and Tight is tighter than Loose")
{
    auto lastEntryMs = [] (EnsembleMode mode)
    {
        ResonaEngine engine;
        GlobalParameters g;
        g.quality = Quality::High;
        engine.setGlobalParameters (g);
        engine.prepare (kSampleRate, kBlock);
        soloSection (engine, SectionId::Violas, [mode] (SectionParameters& p) { p.ensembleMode = mode; });
        auto& violas = engine.getSection (static_cast<int> (SectionId::Violas));
        engine.noteOn (1, 62, 0.8f);

        double elapsedMs = 0.0;
        std::vector<float> l (kBlock), r (kBlock);
        while (countWaiting (violas) > 0 && elapsedMs < 500.0)
        {
            std::fill (l.begin(), l.end(), 0.0f);
            std::fill (r.begin(), r.end(), 0.0f);
            engine.render (l.data(), r.data(), 0, kBlock);
            elapsedMs += 1000.0 * kBlock / kSampleRate;
        }
        return elapsedMs;
    };

    const double tight = lastEntryMs (EnsembleMode::Tight);
    const double loose = lastEntryMs (EnsembleMode::Loose);
    CHECK (loose > 10.0);   // performers really enter at different times
    CHECK (tight < loose);
    CHECK (loose < 120.0);  // but within a musically plausible window
}

TEST ("Ensemble: very short notes are played by every performer and nothing hangs")
{
    ResonaEngine engine;
    GlobalParameters g;
    g.quality = Quality::High;
    engine.setGlobalParameters (g);
    engine.prepare (kSampleRate, kBlock);
    soloSection (engine, SectionId::Cellos, [] (SectionParameters& p) { p.ensembleMode = EnsembleMode::Loose; p.timingVariation = 1.0f; });
    auto& cellos = engine.getSection (static_cast<int> (SectionId::Cellos));

    engine.noteOn (1, 48, 0.9f);
    render (engine, 0.005);          // note-off before most performers entered
    const int group = cellos.getNumActiveVoices();
    engine.noteOff (1, 48);
    const auto shortNote = render (engine, 0.3);
    CHECK (group == cellos.getModeledPerformersPerNote());
    CHECK (energy (shortNote.left, 0) > 1.0e-6);

    render (engine, 6.0);
    CHECK (cellos.getNumActiveVoices() == 0);
}

TEST ("Ensemble: Loose has wider intonation spread than Tight")
{
    auto spreadCents = [] (EnsembleMode mode)
    {
        ResonaEngine engine;
        GlobalParameters g;
        g.quality = Quality::Ultra;
        engine.setGlobalParameters (g);
        engine.prepare (kSampleRate, kBlock);
        soloSection (engine, SectionId::Violins, [mode] (SectionParameters& p) { p.ensembleMode = mode; p.players = 24; });
        engine.noteOn (1, 76, 0.8f);
        render (engine, 0.3);
        // Spread of the performers' pitch offsets, measured as range.
        auto& violins = engine.getSection (static_cast<int> (SectionId::Violins));
        return violins.getTuningRangeCents();
    };
    const double tight = spreadCents (EnsembleMode::Tight);
    const double loose = spreadCents (EnsembleMode::Loose);
    CHECK (tight > 0.0);
    CHECK (loose > 2.0 * tight);
}

TEST ("Ensemble: spread widens the stereo image")
{
    auto correlation = [] (float spread)
    {
        ResonaEngine engine;
        engine.prepare (kSampleRate, kBlock);
        soloSection (engine, SectionId::Violas, [spread] (SectionParameters& p) { p.spread = spread; p.pan = 0.0f; });
        engine.noteOn (1, 60, 0.8f);
        engine.noteOn (1, 67, 0.8f);
        const auto s = render (engine, 1.0);
        double lr = 0.0, ll = 0.0, rr = 0.0;
        for (size_t i = s.left.size() / 2; i < s.left.size(); ++i)
        {
            lr += s.left[i] * s.right[i];
            ll += s.left[i] * s.left[i];
            rr += s.right[i] * s.right[i];
        }
        return lr / std::sqrt (ll * rr + 1.0e-30);
    };
    const double narrow = correlation (0.0f);
    const double wide = correlation (1.0f);
    CHECK (narrow > 0.99);
    CHECK (wide < narrow - 0.05);
}

TEST ("Ensemble: the CPU budget thins new notes but never drops them")
{
    ResonaEngine engine;
    GlobalParameters g;
    g.quality = Quality::Eco; // budget 48 strings
    engine.setGlobalParameters (g);
    engine.prepare (kSampleRate, kBlock);
    for (int i = 0; i < kNumSections; ++i)
    {
        SectionParameters p;
        const auto& def = getSectionDefinition (i);
        p.stiffness = def.defaultStiffness;
        p.bowPosition = def.defaultBowPosition;
        p.players = def.defaultPlayers;
        engine.setSectionParameters (i, p);
    }
    for (int n = 55; n < 67; ++n) // 12 notes, every section can play them
        engine.noteOn (1, n, 0.7f);
    const int active = engine.getTotalActiveVoices();
    CHECK (active <= engine.getStringBudget() + 4 * 12); // at most 1 extra string per section per note
    // The last note still sounds in every section.
    for (int s = 0; s < kNumSections; ++s)
        CHECK (engine.getSection (s).getNumActiveVoices() > 0);
}

TEST ("Ensemble: Violins I and II split by MIDI channel and sit at different positions")
{
    auto rightToLeft = [] (int channel)
    {
        ResonaEngine engine;
        GlobalParameters g;
        g.violinsDivided = true;
        g.violins2Channel = 2;
        engine.setGlobalParameters (g);
        engine.prepare (kSampleRate, kBlock);
        soloSection (engine, SectionId::Violins, [] (SectionParameters& p) { p.midiChannel = 1; p.spread = 0.2f; });
        engine.noteOn (channel, 76, 0.8f);
        const auto s = render (engine, 0.8);
        return energy (s.right, s.right.size() / 2) / energy (s.left, s.left.size() / 2);
    };
    const double first = rightToLeft (1);
    const double second = rightToLeft (2);
    CHECK (second > first * 1.3);

    ResonaEngine engine;
    GlobalParameters g;
    g.violinsDivided = true;
    engine.setGlobalParameters (g);
    engine.prepare (kSampleRate, kBlock);
    soloSection (engine, SectionId::Violins, [] (SectionParameters& p) { p.midiChannel = 1; p.players = 14; });
    engine.noteOn (3, 76, 0.8f); // neither Violins I nor II channel
    CHECK (engine.getSection (static_cast<int> (SectionId::Violins)).getNumActiveVoices() == 0);
}

TEST ("Ensemble: a full section is fuller but only gently louder than a solo player")
{
    // Detuned performers beat slowly against each other, so the level is
    // averaged over several seconds (as the ear does), not a short window.
    auto level = [] (int players)
    {
        ResonaEngine engine;
        GlobalParameters g;
        g.quality = Quality::Ultra;
        engine.setGlobalParameters (g);
        engine.prepare (kSampleRate, kBlock);
        soloSection (engine, SectionId::Violins, [players] (SectionParameters& p) { p.players = players; });
        engine.noteOn (1, 76, 0.8f);
        const auto s = render (engine, 4.0);
        return energy (s.left, s.left.size() / 4) + energy (s.right, s.right.size() / 4);
    };
    const double db = 10.0 * std::log10 (level (14) / level (1));
    std::printf ("    14 players vs 1: %+.1f dB (design: +5.7 dB)\n", db);
    CHECK (db > 3.5 && db < 9.0);
}

namespace
{
int countWaiting (SectionEngine& s) { return s.getNumWaitingVoices(); }
}
