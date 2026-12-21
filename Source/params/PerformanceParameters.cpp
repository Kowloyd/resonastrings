#include "PerformanceParameters.h"
#include "ParameterLayout.h"
#include "engine/SectionDefinitions.h"

namespace resona::params
{
namespace
{
    using Range = juce::NormalisableRange<float>;
    juce::ParameterID pid (const juce::String& s) { return { s, 1 }; }

    juce::AudioParameterFloatAttributes pct()
    {
        return juce::AudioParameterFloatAttributes()
            .withLabel ("%")
            .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)); })
            .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue() / 100.0f; });
    }

    const char* kArpSuffixes[16] = { perfid::arpEnabled, perfid::arpMode, perfid::arpRate, perfid::arpOctaves, perfid::arpGate,
                                     perfid::arpSwing, perfid::arpVelocity, perfid::arpAccent, perfid::arpLength, perfid::arpLatch,
                                     perfid::arpHold, perfid::arpRetrigger, perfid::arpDirection, perfid::arpPatternLength,
                                     perfid::arpHumanize, perfid::arpProbability };
    const char* kSeqIds[14] = { perfid::seqEnabled, perfid::seqSlot, perfid::seqPatternA, perfid::seqPatternB, perfid::seqPatternC,
                                perfid::seqPatternD, perfid::seqMorphSlot, perfid::seqMorph, perfid::seqRate, perfid::seqSwing,
                                perfid::seqGroove, perfid::seqHumanize, perfid::seqDirection, perfid::seqProbability };
    const char* kSeqSectionIds[4] = { perfid::seqRouting, perfid::seqPattern, perfid::seqDepth, perfid::seqRotate };

    juce::String blockName (int block)
    {
        return block == 0 ? juce::String ("Arp") : juce::String (getSectionDefinition (block - 1).name) + " Arp";
    }

    juce::AudioParameterIntAttributes patternAttrs()
    {
        return juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int)
        {
            const char* factory = perf::PatternBank::factoryName (v - 1);
            return juce::String (v) + (v <= 4 ? juce::String (" ") + factory : juce::String());
        });
    }
}

juce::String arpParamId (int block, const char* suffix)
{
    return block == 0 ? juce::String (suffix) : sectionParamId (block - 1, suffix);
}

juce::StringArray divisionNames()
{
    juce::StringArray s;
    for (int i = 0; i < perf::kNumDivisions; ++i)
        s.add (perf::divisionName (static_cast<perf::Division> (i)));
    return s;
}

juce::StringArray arpModeNames()
{
    return { "Up", "Down", "Up/Down", "Down/Up", "Order Played", "Random", "Chord", "As Played", "Custom" };
}

void addPerformanceParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout)
{
    auto perfGroup = std::make_unique<juce::AudioProcessorParameterGroup> ("performance", "Performance", " | ");
    perfGroup->addChild (std::make_unique<juce::AudioParameterChoice> (pid (perfid::clockSource), "Clock Source",
                             juce::StringArray { "Internal", "Host", "MIDI Clock" }, 1));
    perfGroup->addChild (std::make_unique<juce::AudioParameterFloat> (pid (perfid::internalTempo), "Internal Tempo",
                             Range (20.0f, 300.0f, 0.1f), 120.0f,
                             juce::AudioParameterFloatAttributes().withLabel ("BPM").withStringFromValueFunction (
                                 [] (float v, int) { return juce::String (v, 1); })));
    perfGroup->addChild (std::make_unique<juce::AudioParameterChoice> (pid (perfid::arpRouting), "Arp Routing",
                             juce::StringArray { "Global", "Independent", "Selective" }, 0));
    layout.add (std::move (perfGroup));

    for (int block = 0; block < kNumArpBlocks; ++block)
    {
        const auto name = blockName (block);
        auto g = std::make_unique<juce::AudioProcessorParameterGroup> (block == 0 ? juce::String ("arp")
                                                                                   : arpParamId (block, "arp"), name, " | ");
        auto id = [block] (const char* s) { return pid (arpParamId (block, s)); };
        g->addChild (std::make_unique<juce::AudioParameterBool> (id (perfid::arpEnabled), name + (block == 0 ? " On" : " Section On"), false));
        g->addChild (std::make_unique<juce::AudioParameterChoice> (id (perfid::arpMode), name + " Mode", arpModeNames(), 0));
        g->addChild (std::make_unique<juce::AudioParameterChoice> (id (perfid::arpRate), name + " Rate", divisionNames(), 3));
        g->addChild (std::make_unique<juce::AudioParameterInt> (id (perfid::arpOctaves), name + " Octaves", 1, 4, 1));
        g->addChild (std::make_unique<juce::AudioParameterFloat> (id (perfid::arpGate), name + " Gate", Range (0.05f, 1.0f, 0.01f), 0.8f, pct()));
        g->addChild (std::make_unique<juce::AudioParameterFloat> (id (perfid::arpSwing), name + " Swing", Range (0.0f, 1.0f, 0.01f), 0.0f, pct()));
        g->addChild (std::make_unique<juce::AudioParameterInt> (id (perfid::arpVelocity), name + " Velocity", 0, 127, 0,
                         juce::AudioParameterIntAttributes().withStringFromValueFunction (
                             [] (int v, int) { return v == 0 ? juce::String ("As Played") : juce::String (v); })));
        g->addChild (std::make_unique<juce::AudioParameterFloat> (id (perfid::arpAccent), name + " Accent", Range (0.0f, 1.0f, 0.01f), 0.3f, pct()));
        g->addChild (std::make_unique<juce::AudioParameterInt> (id (perfid::arpLength), name + " Note Length", 1, 4, 1,
                         juce::AudioParameterIntAttributes().withLabel ("steps")));
        g->addChild (std::make_unique<juce::AudioParameterBool> (id (perfid::arpLatch), name + " Latch", false));
        g->addChild (std::make_unique<juce::AudioParameterBool> (id (perfid::arpHold), name + " Hold", false));
        g->addChild (std::make_unique<juce::AudioParameterBool> (id (perfid::arpRetrigger), name + " Retrigger", true));
        g->addChild (std::make_unique<juce::AudioParameterChoice> (id (perfid::arpDirection), name + " Direction",
                         juce::StringArray { "Forward", "Reverse" }, 0));
        g->addChild (std::make_unique<juce::AudioParameterInt> (id (perfid::arpPatternLength), name + " Pattern Length", 1, 16, 16,
                         juce::AudioParameterIntAttributes().withStringFromValueFunction (
                             [] (int v, int) { return v == 16 ? juce::String ("16 (Full)") : juce::String (v); })));
        g->addChild (std::make_unique<juce::AudioParameterFloat> (id (perfid::arpHumanize), name + " Humanize", Range (0.0f, 1.0f, 0.01f), 0.0f, pct()));
        g->addChild (std::make_unique<juce::AudioParameterFloat> (id (perfid::arpProbability), name + " Probability", Range (0.0f, 1.0f, 0.01f), 1.0f, pct()));
        layout.add (std::move (g));
    }

    auto seq = std::make_unique<juce::AudioProcessorParameterGroup> ("seq", "Sequencer", " | ");
    const juce::StringArray slots { "A", "B", "C", "D" };
    seq->addChild (std::make_unique<juce::AudioParameterBool> (pid (perfid::seqEnabled), "Sequencer On", false));
    seq->addChild (std::make_unique<juce::AudioParameterChoice> (pid (perfid::seqSlot), "Sequencer Slot", slots, 0));
    const char* slotIds[4] = { perfid::seqPatternA, perfid::seqPatternB, perfid::seqPatternC, perfid::seqPatternD };
    for (int i = 0; i < 4; ++i)
        seq->addChild (std::make_unique<juce::AudioParameterInt> (pid (slotIds[i]), juce::String ("Slot ") + slots[i] + " Pattern",
                           1, perf::kNumPatterns, i + 1, patternAttrs()));
    seq->addChild (std::make_unique<juce::AudioParameterChoice> (pid (perfid::seqMorphSlot), "Morph Target", slots, 1));
    seq->addChild (std::make_unique<juce::AudioParameterFloat> (pid (perfid::seqMorph), "Pattern Morph", Range (0.0f, 1.0f, 0.001f), 0.0f, pct()));
    seq->addChild (std::make_unique<juce::AudioParameterChoice> (pid (perfid::seqRate), "Sequencer Rate", divisionNames(), 3));
    seq->addChild (std::make_unique<juce::AudioParameterFloat> (pid (perfid::seqSwing), "Sequencer Swing", Range (0.0f, 1.0f, 0.01f), 0.0f, pct()));
    seq->addChild (std::make_unique<juce::AudioParameterChoice> (pid (perfid::seqGroove), "Groove",
                       juce::StringArray { "Straight", "Shuffle", "Laid Back", "Pulse", "Drive" }, 0));
    seq->addChild (std::make_unique<juce::AudioParameterFloat> (pid (perfid::seqHumanize), "Sequencer Humanize", Range (0.0f, 1.0f, 0.01f), 0.0f, pct()));
    seq->addChild (std::make_unique<juce::AudioParameterChoice> (pid (perfid::seqDirection), "Sequencer Direction",
                       juce::StringArray { "Forward", "Reverse", "Ping-Pong", "Random" }, 0));
    seq->addChild (std::make_unique<juce::AudioParameterFloat> (pid (perfid::seqProbability), "Sequencer Probability", Range (0.0f, 1.0f, 0.01f), 1.0f, pct()));

    for (int s = 0; s < kNumSections; ++s)
    {
        const juce::String name (getSectionDefinition (s).name);
        auto id = [s] (const char* x) { return pid (sectionParamId (s, x)); };
        seq->addChild (std::make_unique<juce::AudioParameterChoice> (id (perfid::seqRouting), name + " Sequencer",
                           juce::StringArray { "Off", "Shared", "Own Pattern" }, 1));
        seq->addChild (std::make_unique<juce::AudioParameterInt> (id (perfid::seqPattern), name + " Own Pattern", 1, perf::kNumPatterns, 5,
                           patternAttrs()));
        seq->addChild (std::make_unique<juce::AudioParameterFloat> (id (perfid::seqDepth), name + " Sequencer Depth",
                           Range (0.0f, 2.0f, 0.01f), 1.0f, pct()));
        seq->addChild (std::make_unique<juce::AudioParameterInt> (id (perfid::seqRotate), name + " Sequencer Offset", 0, 15, 0,
                           juce::AudioParameterIntAttributes().withLabel ("steps")));
    }
    layout.add (std::move (seq));
}

void PerformanceParameterPointers::attach (juce::AudioProcessorValueTreeState& state)
{
    auto get = [&] (const juce::String& s)
    {
        auto* p = state.getRawParameterValue (s);
        jassert (p != nullptr);
        return p;
    };
    clockSource = get (perfid::clockSource);
    internalTempo = get (perfid::internalTempo);
    arpRouting = get (perfid::arpRouting);
    for (int b = 0; b < kNumArpBlocks; ++b)
        for (int i = 0; i < 16; ++i)
            arp[static_cast<size_t> (b)][static_cast<size_t> (i)] = get (arpParamId (b, kArpSuffixes[i]));
    for (int i = 0; i < 14; ++i)
        seq[static_cast<size_t> (i)] = get (kSeqIds[i]);
    for (int s = 0; s < kNumSections; ++s)
        for (int i = 0; i < 4; ++i)
            seqSection[static_cast<size_t> (s)][static_cast<size_t> (i)] = get (sectionParamId (s, kSeqSectionIds[i]));
}

void PerformanceParameterPointers::read (perf::PerformanceSettings& s) const noexcept
{
    using namespace perf;
    auto i = [] (std::atomic<float>* p) { return juce::roundToInt (p->load()); };
    s.clock = static_cast<ClockSource> (juce::jlimit (0, 2, i (clockSource)));
    s.internalTempo = internalTempo->load();
    s.arpRouting = static_cast<ArpRouting> (juce::jlimit (0, 2, i (arpRouting)));
    for (int b = 0; b < kNumArpBlocks; ++b)
    {
        const auto& p = arp[static_cast<size_t> (b)];
        auto& a = b == 0 ? s.arpGlobal : s.arpSection[static_cast<size_t> (b - 1)];
        a.enabled = p[0]->load() >= 0.5f;
        a.mode = static_cast<ArpMode> (juce::jlimit (0, kNumArpModes - 1, i (p[1])));
        a.division = static_cast<Division> (juce::jlimit (0, kNumDivisions - 1, i (p[2])));
        a.octaves = juce::jlimit (1, 4, i (p[3]));
        a.gate = p[4]->load();
        a.swing = p[5]->load();
        a.velocity = juce::jlimit (0, 127, i (p[6]));
        a.accent = p[7]->load();
        a.noteLength = juce::jlimit (1, 4, i (p[8]));
        a.latch = p[9]->load() >= 0.5f;
        a.hold = p[10]->load() >= 0.5f;
        a.retrigger = p[11]->load() >= 0.5f;
        a.direction = static_cast<ArpDirection> (juce::jlimit (0, 1, i (p[12])));
        a.patternLength = juce::jlimit (1, 16, i (p[13]));
        a.humanize = p[14]->load();
        a.probability = p[15]->load();
    }
    auto& q = s.seq;
    q.enabled = seq[0]->load() >= 0.5f;
    q.activeSlot = juce::jlimit (0, 3, i (seq[1]));
    for (int k = 0; k < 4; ++k)
        q.slotPattern[static_cast<size_t> (k)] = juce::jlimit (0, kNumPatterns - 1, i (seq[static_cast<size_t> (2 + k)]) - 1);
    q.morphSlot = juce::jlimit (0, 3, i (seq[6]));
    q.morph = seq[7]->load();
    q.division = static_cast<Division> (juce::jlimit (0, kNumDivisions - 1, i (seq[8])));
    q.swing = seq[9]->load();
    q.groove = static_cast<Groove> (juce::jlimit (0, kNumGrooves - 1, i (seq[10])));
    q.humanize = seq[11]->load();
    q.direction = static_cast<SeqDirection> (juce::jlimit (0, 3, i (seq[12])));
    q.probability = seq[13]->load();
    for (int sec = 0; sec < kNumSections; ++sec)
    {
        const auto& p = seqSection[static_cast<size_t> (sec)];
        auto& d = s.seqSection[static_cast<size_t> (sec)];
        d.routing = static_cast<SeqSectionRouting> (juce::jlimit (0, 2, i (p[0])));
        d.pattern = juce::jlimit (0, kNumPatterns - 1, i (p[1]) - 1);
        d.depth = p[2]->load();
        d.rotate = juce::jlimit (0, 15, i (p[3]));
    }
}

// --- Pattern state ------------------------------------------------------------------

namespace
{
    const juce::Identifier kPatterns ("Patterns"), kPattern ("Pattern"), kStep ("Step"), kArp ("ArpPattern");

    bool equalSteps (const perf::SeqStep& a, const perf::SeqStep& b)
    {
        return a.on.load() == b.on.load() && a.skip.load() == b.skip.load() && a.velocity.load() == b.velocity.load()
               && a.gate.load() == b.gate.load() && a.pressure.load() == b.pressure.load() && a.speed.load() == b.speed.load()
               && a.expression.load() == b.expression.load() && a.vibrato.load() == b.vibrato.load()
               && a.articulation.load() == b.articulation.load() && a.pitch.load() == b.pitch.load()
               && a.probability.load() == b.probability.load() && a.spread.load() == b.spread.load()
               && a.ratchet.load() == b.ratchet.load();
    }
}

juce::ValueTree patternsToTree (perf::PatternBank& bank, const std::array<perf::ArpCustomPattern*, kNumArpBlocks>& custom)
{
    juce::ValueTree tree (kPatterns);
    perf::SeqPattern factory;
    for (int i = 0; i < perf::kNumPatterns; ++i)
    {
        const auto& p = bank[i];
        perf::PatternBank::makeFactoryPattern (i, factory);
        bool same = p.mode.load() == factory.mode.load() && p.length.load() == factory.length.load();
        for (int k = 0; same && k < perf::kNumSeqSteps; ++k)
            same = equalSteps (p.steps[static_cast<size_t> (k)], factory.steps[static_cast<size_t> (k)]);
        if (same)
            continue;
        juce::ValueTree pt (kPattern);
        pt.setProperty ("index", i, nullptr);
        pt.setProperty ("mode", p.mode.load(), nullptr);
        pt.setProperty ("length", p.length.load(), nullptr);
        for (const auto& s : p.steps)
        {
            juce::ValueTree st (kStep);
            st.setProperty ("on", s.on.load(), nullptr);
            st.setProperty ("skip", s.skip.load(), nullptr);
            st.setProperty ("vel", s.velocity.load(), nullptr);
            st.setProperty ("gate", s.gate.load(), nullptr);
            st.setProperty ("pres", s.pressure.load(), nullptr);
            st.setProperty ("speed", s.speed.load(), nullptr);
            st.setProperty ("expr", s.expression.load(), nullptr);
            st.setProperty ("vib", s.vibrato.load(), nullptr);
            st.setProperty ("art", s.articulation.load(), nullptr);
            st.setProperty ("pitch", s.pitch.load(), nullptr);
            st.setProperty ("prob", s.probability.load(), nullptr);
            st.setProperty ("spread", s.spread.load(), nullptr);
            st.setProperty ("ratchet", s.ratchet.load(), nullptr);
            pt.appendChild (st, nullptr);
        }
        tree.appendChild (pt, nullptr);
    }
    for (int b = 0; b < kNumArpBlocks; ++b)
    {
        juce::ValueTree a (kArp);
        a.setProperty ("block", b, nullptr);
        juce::StringArray steps;
        for (const auto& s : custom[static_cast<size_t> (b)]->steps)
            steps.add (juce::String (s.on.load() ? 1 : 0) + "," + juce::String (s.degree.load()) + "," + juce::String (s.octave.load())
                       + "," + juce::String (s.accent.load() ? 1 : 0) + "," + juce::String (s.tie.load() ? 1 : 0));
        a.setProperty ("steps", steps.joinIntoString (";"), nullptr);
        tree.appendChild (a, nullptr);
    }
    return tree;
}

void patternsFromTree (const juce::ValueTree& tree, perf::PatternBank& bank,
                       const std::array<perf::ArpCustomPattern*, kNumArpBlocks>& custom)
{
    bank.setFactory();
    for (auto* c : custom)
        c->setDefault();
    if (! tree.isValid())
        return;
    for (const auto& pt : tree)
    {
        if (pt.hasType (kPattern))
        {
            auto& p = bank[static_cast<int> (pt.getProperty ("index", 0))];
            p.mode = juce::jlimit (0, 2, static_cast<int> (pt.getProperty ("mode", 0)));
            p.length = juce::jlimit (1, perf::kNumSeqSteps, static_cast<int> (pt.getProperty ("length", 16)));
            for (int k = 0; k < perf::kNumSeqSteps && k < pt.getNumChildren(); ++k)
            {
                const auto st = pt.getChild (k);
                auto& s = p.steps[static_cast<size_t> (k)];
                s.on = static_cast<bool> (st.getProperty ("on", true));
                s.skip = static_cast<bool> (st.getProperty ("skip", false));
                s.velocity = juce::jlimit (0.0f, 1.5f, static_cast<float> (st.getProperty ("vel", 1.0f)));
                s.gate = juce::jlimit (0.05f, 1.0f, static_cast<float> (st.getProperty ("gate", 0.75f)));
                s.pressure = juce::jlimit (-1.0f, 1.0f, static_cast<float> (st.getProperty ("pres", 0.0f)));
                s.speed = juce::jlimit (-1.0f, 1.0f, static_cast<float> (st.getProperty ("speed", 0.0f)));
                s.expression = juce::jlimit (-1.0f, 1.0f, static_cast<float> (st.getProperty ("expr", 0.0f)));
                s.vibrato = juce::jlimit (-1.0f, 1.0f, static_cast<float> (st.getProperty ("vib", 0.0f)));
                s.articulation = juce::jlimit (-1, kNumArticulations - 1, static_cast<int> (st.getProperty ("art", -1)));
                s.pitch = juce::jlimit (-12.0f, 12.0f, static_cast<float> (st.getProperty ("pitch", 0.0f)));
                s.probability = juce::jlimit (0.0f, 1.0f, static_cast<float> (st.getProperty ("prob", 1.0f)));
                s.spread = juce::jlimit (-1.0f, 1.0f, static_cast<float> (st.getProperty ("spread", 0.0f)));
                s.ratchet = juce::jlimit (1, 4, static_cast<int> (st.getProperty ("ratchet", 1)));
            }
        }
        else if (pt.hasType (kArp))
        {
            const int b = juce::jlimit (0, kNumArpBlocks - 1, static_cast<int> (pt.getProperty ("block", 0)));
            const auto steps = juce::StringArray::fromTokens (pt.getProperty ("steps").toString(), ";", "");
            for (int k = 0; k < 16 && k < steps.size(); ++k)
            {
                const auto f = juce::StringArray::fromTokens (steps[k], ",", "");
                if (f.size() < 5)
                    continue;
                auto& s = custom[static_cast<size_t> (b)]->steps[static_cast<size_t> (k)];
                s.on = f[0].getIntValue() != 0;
                s.degree = juce::jlimit (0, 7, f[1].getIntValue());
                s.octave = juce::jlimit (-1, 2, f[2].getIntValue());
                s.accent = f[3].getIntValue() != 0;
                s.tie = f[4].getIntValue() != 0;
            }
        }
    }
}
} // namespace resona::params
