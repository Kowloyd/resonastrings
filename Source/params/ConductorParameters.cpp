#include "ConductorParameters.h"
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
    juce::AudioParameterFloatAttributes unit (const char* label, int decimals)
    {
        return juce::AudioParameterFloatAttributes().withLabel (label).withStringFromValueFunction (
            [decimals] (float v, int) { return juce::String (v, decimals); });
    }
    const char* kGlobalIds[11] = { condid::sharedDynamics, condid::sharedExpression, condid::phrasing, condid::commonAttack,
                                   condid::phraseEnding, condid::interTiming, condid::swell, condid::hairpinBeats,
                                   condid::articulationLink, condid::divisiMode, condid::divisiBassOctave };
}

void addConductorParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout)
{
    auto g = std::make_unique<juce::AudioProcessorParameterGroup> ("conductor", "Conductor", " | ");
    auto amount = [&] (const char* id, const char* name)
    {
        g->addChild (std::make_unique<juce::AudioParameterFloat> (pid (id), name, Range (0.0f, 1.0f, 0.01f), 0.0f, pct()));
    };
    amount (condid::sharedDynamics, "Shared Dynamics");
    amount (condid::sharedExpression, "Shared Expression");
    amount (condid::phrasing, "Coordinated Phrasing");
    amount (condid::commonAttack, "Common Attack");
    amount (condid::phraseEnding, "Phrase Endings");
    amount (condid::interTiming, "Inter-section Timing");
    g->addChild (std::make_unique<juce::AudioParameterFloat> (pid (condid::swell), "Ensemble Swell", Range (-1.0f, 1.0f, 0.01f), 0.0f,
                     juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                         [] (float v, int) { return (v > 0.0f ? "+" : "") + juce::String (juce::roundToInt (v * 100.0f)); })));
    g->addChild (std::make_unique<juce::AudioParameterFloat> (pid (condid::hairpinBeats), "Hairpin Length",
                     Range (0.5f, 32.0f, 0.5f), 4.0f, unit ("beats", 1)));
    g->addChild (std::make_unique<juce::AudioParameterBool> (pid (condid::articulationLink), "Articulation Link", false));
    g->addChild (std::make_unique<juce::AudioParameterChoice> (pid (condid::divisiMode), "Divisi",
                     juce::StringArray { "Off", "By Channel", "Auto Voicing" }, 0));
    g->addChild (std::make_unique<juce::AudioParameterBool> (pid (condid::divisiBassOctave), "Divisi Bass Octave", false));
    for (int s = 0; s < kNumSections; ++s)
    {
        const juce::String name (getSectionDefinition (s).name);
        g->addChild (std::make_unique<juce::AudioParameterFloat> (pid (sectionParamId (s, condid::balance)), name + " Balance",
                         Range (-12.0f, 6.0f, 0.1f), 0.0f, unit ("dB", 1)));
        g->addChild (std::make_unique<juce::AudioParameterFloat> (pid (sectionParamId (s, condid::timingOffset)), name + " Timing Offset",
                         Range (0.0f, 40.0f, 0.1f), 0.0f, unit ("ms", 1)));
    }
    layout.add (std::move (g));
}

void ConductorParameterPointers::attach (juce::AudioProcessorValueTreeState& state)
{
    for (int i = 0; i < 11; ++i)
        global[static_cast<size_t> (i)] = state.getRawParameterValue (kGlobalIds[i]);
    for (int s = 0; s < kNumSections; ++s)
    {
        balance[static_cast<size_t> (s)] = state.getRawParameterValue (sectionParamId (s, condid::balance));
        timing[static_cast<size_t> (s)] = state.getRawParameterValue (sectionParamId (s, condid::timingOffset));
    }
    for (auto* p : global)
    {
        jassert (p != nullptr);
        juce::ignoreUnused (p);
    }
}

void ConductorParameterPointers::read (ConductorSettings& c, perf::PerformanceSettings& p) const noexcept
{
    c.sharedDynamics = global[0]->load();
    c.sharedExpression = global[1]->load();
    c.phrasing = global[2]->load();
    c.commonAttack = global[3]->load();
    c.phraseEnding = global[4]->load();
    c.interSectionTiming = global[5]->load();
    c.swell = global[6]->load();
    c.hairpinBeats = global[7]->load();
    c.articulationLink = global[8]->load() >= 0.5f;
    p.divisi = static_cast<perf::DivisiMode> (juce::jlimit (0, 2, juce::roundToInt (global[9]->load())));
    p.divisiBassOctave = global[10]->load() >= 0.5f;
    for (int s = 0; s < kNumSections; ++s)
    {
        c.balanceDb[static_cast<size_t> (s)] = balance[static_cast<size_t> (s)]->load();
        c.timingOffsetMs[static_cast<size_t> (s)] = timing[static_cast<size_t> (s)]->load();
    }
}
} // namespace resona::params
