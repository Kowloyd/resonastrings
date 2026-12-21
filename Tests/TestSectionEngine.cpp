#include "TestHarness.h"
#include "engine/ResonaEngine.h"

#include <vector>

using namespace resona;

namespace
{
constexpr double kSampleRate = 48000.0;
constexpr int kBlock = 256;

struct Rendered
{
    double energy = 0.0;
    bool finite = true;
};

Rendered renderBlocks (ResonaEngine& engine, int blocks)
{
    std::vector<float> l (kBlock), r (kBlock);
    Rendered result;
    for (int b = 0; b < blocks; ++b)
    {
        std::fill (l.begin(), l.end(), 0.0f);
        std::fill (r.begin(), r.end(), 0.0f);
        engine.render (l.data(), r.data(), 0, kBlock);
        for (int i = 0; i < kBlock; ++i)
        {
            result.finite = result.finite && std::isfinite (l[static_cast<size_t> (i)]) && std::isfinite (r[static_cast<size_t> (i)]);
            result.energy += l[static_cast<size_t> (i)] * l[static_cast<size_t> (i)] + r[static_cast<size_t> (i)] * r[static_cast<size_t> (i)];
        }
    }
    return result;
}

int secondsToBlocks (double s) { return static_cast<int> (s * kSampleRate / kBlock) + 1; }
}

TEST ("Sections: a note is routed only to sections whose range covers it")
{
    ResonaEngine engine;
    engine.prepare (kSampleRate, kBlock);

    engine.noteOn (1, 30, 0.8f); // below cello C2, inside bass range
    CHECK (engine.getSection (static_cast<int> (SectionId::Basses)).getNumActiveVoices() > 0);
    CHECK (engine.getSection (static_cast<int> (SectionId::Cellos)).getNumActiveVoices() == 0);
    CHECK (engine.getSection (static_cast<int> (SectionId::Violins)).getNumActiveVoices() == 0);

    engine.noteOn (1, 96, 0.8f); // violin only
    CHECK (engine.getSection (static_cast<int> (SectionId::Violins)).getNumActiveVoices() > 0);
    CHECK (engine.getSection (static_cast<int> (SectionId::Violas)).getNumActiveVoices() == 0);
}

TEST ("Sections: note-on produces sound and note-off releases to silence")
{
    ResonaEngine engine;
    engine.prepare (kSampleRate, kBlock);

    engine.noteOn (1, 62, 0.9f); // D4: all four sections can play it
    const auto held = renderBlocks (engine, secondsToBlocks (0.5));
    CHECK (held.finite);
    CHECK (held.energy > 1.0e-3);
    int expected = 0;
    for (int s = 0; s < kNumSections; ++s)
        expected += engine.getSection (s).getModeledPerformersPerNote();
    CHECK (engine.getTotalActiveVoices() == expected);

    engine.noteOff (1, 62);
    renderBlocks (engine, secondsToBlocks (12.0)); // longest T60 at default damping is well below this
    CHECK (engine.getTotalActiveVoices() == 0);
}

TEST ("Sections: disabled sections ignore notes; disabling releases held notes")
{
    ResonaEngine engine;
    engine.prepare (kSampleRate, kBlock);

    SectionParameters off;
    off.enabled = false;
    engine.setSectionParameters (static_cast<int> (SectionId::Violas), off);
    engine.noteOn (1, 62, 0.9f);
    CHECK (engine.getSection (static_cast<int> (SectionId::Violas)).getNumActiveVoices() == 0);
    CHECK (engine.getSection (static_cast<int> (SectionId::Cellos)).getNumActiveVoices() > 0);

    SectionParameters cellosOff;
    cellosOff.enabled = false;
    engine.setSectionParameters (static_cast<int> (SectionId::Cellos), cellosOff);
    renderBlocks (engine, secondsToBlocks (12.0));
    CHECK (engine.getSection (static_cast<int> (SectionId::Cellos)).getNumActiveVoices() == 0);
}

TEST ("Sections: MIDI channel filter routes per section (divisi foundation)")
{
    ResonaEngine engine;
    engine.prepare (kSampleRate, kBlock);

    SectionParameters vln;
    vln.midiChannel = 2;
    engine.setSectionParameters (static_cast<int> (SectionId::Violins), vln);

    engine.noteOn (1, 72, 0.8f);
    CHECK (engine.getSection (static_cast<int> (SectionId::Violins)).getNumActiveVoices() == 0);
    engine.noteOn (2, 74, 0.8f);
    const int sounding = engine.getSection (static_cast<int> (SectionId::Violins)).getNumActiveVoices();
    CHECK (sounding > 0);
    // Note-off on the wrong channel must not release the voices.
    engine.noteOff (1, 74);
    renderBlocks (engine, 4);
    CHECK (engine.getSection (static_cast<int> (SectionId::Violins)).getNumActiveVoices() == sounding);
}

TEST ("Sections: voice stealing under overload stays bounded and clean")
{
    ResonaEngine engine;
    engine.prepare (kSampleRate, kBlock);
    auto& violins = engine.getSection (static_cast<int> (SectionId::Violins));

    for (int n = 0; n < 24; ++n)
    {
        engine.noteOn (1, 60 + n, 0.7f);
        renderBlocks (engine, 1);
    }
    CHECK (violins.getNumActiveVoices() <= violins.getVoicePoolSize());
    const auto r = renderBlocks (engine, secondsToBlocks (0.3));
    CHECK (r.finite);

    engine.allNotesOff();
    renderBlocks (engine, secondsToBlocks (12.0));
    CHECK (engine.getTotalActiveVoices() == 0);
}

TEST ("Sections: repeating a held pitch re-bows the same voice")
{
    ResonaEngine engine;
    engine.prepare (kSampleRate, kBlock);
    auto& violins = engine.getSection (static_cast<int> (SectionId::Violins));

    engine.noteOn (1, 88, 0.8f);
    renderBlocks (engine, 8);
    const int group = violins.getNumActiveVoices();
    engine.noteOn (1, 88, 0.8f);
    CHECK (group > 0);
    CHECK (violins.getNumActiveVoices() == group);
}

TEST ("Engine: pitch bend, CC1/CC11 and all-sound-off are handled safely")
{
    ResonaEngine engine;
    engine.prepare (kSampleRate, kBlock);
    engine.noteOn (1, 60, 0.8f);
    engine.pitchBend (1, 16383);
    engine.controller (1, 1, 127);
    engine.controller (1, 11, 0);
    const auto r = renderBlocks (engine, secondsToBlocks (0.5));
    CHECK (r.finite);

    engine.controller (1, 120, 0); // all sound off
    CHECK (engine.getTotalActiveVoices() == 0);
}
