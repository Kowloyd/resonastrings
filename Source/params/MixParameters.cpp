#include "MixParameters.h"
#include "ParameterLayout.h"
#include "PerformanceParameters.h"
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
    Range freqRange (float lo, float hi, float centre)
    {
        Range r (lo, hi, 1.0f);
        r.setSkewForCentre (centre);
        return r;
    }

    const char* kStripIds[21] = { mixid::eqLowCut, mixid::eqLow, mixid::eqMidFreq, mixid::eqMid, mixid::eqHigh, mixid::resonance,
                                  mixid::resonanceFocus, mixid::saturation, mixid::saturationTone, mixid::ensembleFx, mixid::widener,
                                  mixid::fxBypass, mixid::mute, mixid::solo, mixid::output, mixid::stageWidth, mixid::depth,
                                  mixid::distance, mixid::early, mixid::direct, mixid::reverbSend };
    const char* kMasterIds[22] = { mixid::delayOn, mixid::delaySync, mixid::delayDivision, mixid::delayTime, mixid::delayFeedback,
                                   mixid::delayTone, mixid::delayMix, mixid::delayPingPong, mixid::shaperLow, mixid::shaperBody,
                                   mixid::shaperPresence, mixid::shaperAir, mixid::shaperTame, mixid::compOn, mixid::compThreshold,
                                   mixid::compRatio, mixid::compAttack, mixid::compRelease, mixid::compMakeup, mixid::limiterOn,
                                   mixid::limiterCeiling, mixid::limiterRelease };
    const char* kReverbIds[14] = { mixid::reverbMode, mixid::reverbSize, mixid::reverbDecay, mixid::reverbPredelay, mixid::reverbDiffusion,
                                   mixid::reverbDamping, mixid::reverbWidth, mixid::reverbEarlyLate, mixid::reverbModulation,
                                   mixid::reverbLowCut, mixid::reverbHighCut, mixid::reverbMix, mixid::grit, mixid::gritTone };
}

void addMixParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout)
{
    // --- Section channels (effects, channel, stage) ---------------------------------
    for (int s = 0; s < kNumSections; ++s)
    {
        const auto& def = getSectionDefinition (s);
        const juce::String name (def.name);
        const auto place = mix::stagePlacement (mix::StageLayout::Traditional, s);
        auto g = std::make_unique<juce::AudioProcessorParameterGroup> (sectionParamId (s, "mix"), name + " Mixer", " | ");
        auto id = [s] (const char* x) { return pid (sectionParamId (s, x)); };
        auto dbParam = [&] (const char* x, const char* n, float lo, float hi)
        {
            g->addChild (std::make_unique<juce::AudioParameterFloat> (id (x), name + " " + n, Range (lo, hi, 0.1f), 0.0f, unit ("dB", 1)));
        };
        auto pctParam = [&] (const char* x, const char* n, float def0, float hi = 1.0f)
        {
            g->addChild (std::make_unique<juce::AudioParameterFloat> (id (x), name + " " + n, Range (0.0f, hi, 0.01f), def0, pct()));
        };
        g->addChild (std::make_unique<juce::AudioParameterFloat> (id (mixid::eqLowCut), name + " Low Cut", freqRange (20.0f, 400.0f, 80.0f), 20.0f, unit ("Hz", 0)));
        dbParam (mixid::eqLow, "EQ Low", -12.0f, 12.0f);
        g->addChild (std::make_unique<juce::AudioParameterFloat> (id (mixid::eqMidFreq), name + " EQ Mid Freq", freqRange (200.0f, 8000.0f, 1200.0f), 1000.0f, unit ("Hz", 0)));
        dbParam (mixid::eqMid, "EQ Mid", -12.0f, 12.0f);
        dbParam (mixid::eqHigh, "EQ High", -12.0f, 12.0f);
        g->addChild (std::make_unique<juce::AudioParameterFloat> (id (mixid::resonance), name + " Resonance", Range (-1.0f, 1.0f, 0.01f), 0.0f, pct()));
        g->addChild (std::make_unique<juce::AudioParameterFloat> (id (mixid::resonanceFocus), name + " Resonance Focus", Range (0.7f, 1.4f, 0.01f), 1.0f, unit ("x", 2)));
        pctParam (mixid::saturation, "Saturation", 0.0f);
        pctParam (mixid::saturationTone, "Saturation Tone", 0.5f);
        pctParam (mixid::ensembleFx, "Ensemble FX", 0.0f);
        pctParam (mixid::widener, "Widener", 0.0f);
        g->addChild (std::make_unique<juce::AudioParameterBool> (id (mixid::fxBypass), name + " FX Bypass", false));
        g->addChild (std::make_unique<juce::AudioParameterBool> (id (mixid::mute), name + " Mute", false));
        g->addChild (std::make_unique<juce::AudioParameterBool> (id (mixid::solo), name + " Solo", false));
        g->addChild (std::make_unique<juce::AudioParameterChoice> (id (mixid::output), name + " Output",
                         juce::StringArray { "Main", "Out 2", "Out 3", "Out 4", "Out 5" }, 0));
        pctParam (mixid::stageWidth, "Stage Width", place.width, 1.5f);
        pctParam (mixid::depth, "Depth", place.depth);
        pctParam (mixid::distance, "Distance", place.distance);
        pctParam (mixid::early, "Early Reflections", place.early);
        pctParam (mixid::direct, "Direct Sound", 1.0f);
        pctParam (mixid::reverbSend, "Reverb Send", place.reverbSend);
        layout.add (std::move (g));
    }

    // --- Master effects -----------------------------------------------------------------
    auto m = std::make_unique<juce::AudioProcessorParameterGroup> ("master", "Master Effects", " | ");
    auto onOff = [&] (const char* x, const char* n, bool def0) { m->addChild (std::make_unique<juce::AudioParameterBool> (pid (x), n, def0)); };
    auto mf = [&] (const char* x, const char* n, Range r, float def0, juce::AudioParameterFloatAttributes a)
    {
        m->addChild (std::make_unique<juce::AudioParameterFloat> (pid (x), n, r, def0, a));
    };
    onOff (mixid::delayOn, "Delay On", false);
    onOff (mixid::delaySync, "Delay Sync", true);
    m->addChild (std::make_unique<juce::AudioParameterChoice> (pid (mixid::delayDivision), "Delay Division", divisionNames(), 2));
    mf (mixid::delayTime, "Delay Time", freqRange (10.0f, 2500.0f, 400.0f), 350.0f, unit ("ms", 0));
    mf (mixid::delayFeedback, "Delay Feedback", Range (0.0f, 0.92f, 0.01f), 0.3f, pct());
    mf (mixid::delayTone, "Delay Damping", Range (0.0f, 1.0f, 0.01f), 0.5f, pct());
    mf (mixid::delayMix, "Delay Mix", Range (0.0f, 1.0f, 0.01f), 0.2f, pct());
    onOff (mixid::delayPingPong, "Delay Ping-Pong", true);
    for (auto [x, n] : { std::pair { mixid::shaperLow, "Shaper Low" }, std::pair { mixid::shaperBody, "Shaper Body" },
                         std::pair { mixid::shaperPresence, "Shaper Presence" }, std::pair { mixid::shaperAir, "Shaper Air" } })
        mf (x, n, Range (-6.0f, 6.0f, 0.1f), 0.0f, unit ("dB", 1));
    mf (mixid::shaperTame, "Shaper Tame", Range (0.0f, 1.0f, 0.01f), 0.0f, pct());
    onOff (mixid::compOn, "Compressor On", false);
    mf (mixid::compThreshold, "Compressor Threshold", Range (-40.0f, 0.0f, 0.1f), -18.0f, unit ("dB", 1));
    mf (mixid::compRatio, "Compressor Ratio", freqRange (1.0f, 10.0f, 3.0f), 2.0f, unit (":1", 1));
    mf (mixid::compAttack, "Compressor Attack", freqRange (0.5f, 100.0f, 15.0f), 20.0f, unit ("ms", 1));
    mf (mixid::compRelease, "Compressor Release", freqRange (20.0f, 1000.0f, 200.0f), 200.0f, unit ("ms", 0));
    mf (mixid::compMakeup, "Compressor Makeup", Range (0.0f, 12.0f, 0.1f), 0.0f, unit ("dB", 1));
    onOff (mixid::limiterOn, "Limiter On", true);
    mf (mixid::limiterCeiling, "Limiter Ceiling", Range (-12.0f, 0.0f, 0.1f), -0.3f, unit ("dB", 1));
    mf (mixid::limiterRelease, "Limiter Release", freqRange (5.0f, 500.0f, 80.0f), 80.0f, unit ("ms", 0));
    layout.add (std::move (m));

    // --- Reverb ---------------------------------------------------------------------------
    auto r = std::make_unique<juce::AudioProcessorParameterGroup> ("reverb", "Reverb", " | ");
    auto rf = [&] (const char* x, const char* n, Range rr, float def0, juce::AudioParameterFloatAttributes a)
    {
        r->addChild (std::make_unique<juce::AudioParameterFloat> (pid (x), n, rr, def0, a));
    };
    r->addChild (std::make_unique<juce::AudioParameterChoice> (pid (mixid::reverbMode), "Reverb Mode",
                     juce::StringArray { "Room", "Chamber", "Lush Hall" }, 1));
    rf (mixid::reverbSize, "Reverb Size", Range (0.0f, 1.0f, 0.01f), 0.5f, pct());
    rf (mixid::reverbDecay, "Reverb Decay", freqRange (0.2f, 20.0f, 2.5f), 2.2f, unit ("s", 2));
    rf (mixid::reverbPredelay, "Reverb Pre-Delay", freqRange (0.0f, 250.0f, 40.0f), 15.0f, unit ("ms", 0));
    rf (mixid::reverbDiffusion, "Reverb Diffusion", Range (0.0f, 1.0f, 0.01f), 0.7f, pct());
    rf (mixid::reverbDamping, "Reverb Damping", Range (0.0f, 1.0f, 0.01f), 0.5f, pct());
    rf (mixid::reverbWidth, "Reverb Width", Range (0.0f, 1.5f, 0.01f), 1.0f, pct());
    rf (mixid::reverbEarlyLate, "Reverb Early/Late", Range (-1.0f, 1.0f, 0.01f), 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
        {
            const int p = juce::roundToInt (std::abs (v) * 100.0f);
            return p == 0 ? juce::String ("Balanced") : juce::String (p) + (v < 0.0f ? " Early" : " Late");
        }));
    rf (mixid::reverbModulation, "Reverb Modulation", Range (0.0f, 1.0f, 0.01f), 0.5f, pct());
    rf (mixid::reverbLowCut, "Reverb Low Cut", freqRange (20.0f, 1000.0f, 150.0f), 80.0f, unit ("Hz", 0));
    rf (mixid::reverbHighCut, "Reverb High Cut", freqRange (1000.0f, 20000.0f, 6000.0f), 12000.0f, unit ("Hz", 0));
    rf (mixid::reverbMix, "Reverb Mix", Range (0.0f, 1.0f, 0.01f), 0.3f, pct());
    rf (mixid::grit, "GRIT", Range (0.0f, 1.0f, 0.01f), 0.0f, pct());
    rf (mixid::gritTone, "GRIT Tone", Range (0.0f, 1.0f, 0.01f), 0.5f,
        juce::AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction (
            [] (float v, int) { return juce::String (juce::roundToInt (200.0 * std::pow (40.0, v))); }));
    rf (mixid::convLevel, "Convolution Level", Range (0.0f, 1.0f, 0.01f), 0.0f, pct());
    layout.add (std::move (r));
}

void MixParameterPointers::attach (juce::AudioProcessorValueTreeState& state)
{
    for (int s = 0; s < kNumSections; ++s)
    {
        for (int i = 0; i < 21; ++i)
            strip[static_cast<size_t> (s)][static_cast<size_t> (i)] = state.getRawParameterValue (sectionParamId (s, kStripIds[i]));
        pan[static_cast<size_t> (s)] = state.getRawParameterValue (sectionParamId (s, id::pan));
    }
    for (int i = 0; i < 22; ++i)
        master[static_cast<size_t> (i)] = state.getRawParameterValue (kMasterIds[i]);
    for (int i = 0; i < 14; ++i)
        reverb[static_cast<size_t> (i)] = state.getRawParameterValue (kReverbIds[i]);
    convLevel = state.getRawParameterValue (mixid::convLevel);
}

void MixParameterPointers::readStrip (int section, mix::StripSettings& st) const noexcept
{
    const auto& p = strip[static_cast<size_t> (section)];
    auto f = [&] (int i) { return p[static_cast<size_t> (i)]->load(); };
    st.lowCutHz = f (0); st.lowDb = f (1); st.midHz = f (2); st.midDb = f (3); st.highDb = f (4);
    st.resonance = f (5); st.resonanceFocus = f (6); st.saturation = f (7); st.saturationTone = f (8);
    st.ensemble = f (9); st.widener = f (10); st.fxBypass = f (11) >= 0.5f; st.mute = f (12) >= 0.5f; st.solo = f (13) >= 0.5f;
    st.output = juce::jlimit (0, mix::kNumOutputs - 1, juce::roundToInt (f (14)));
    st.stageWidth = f (15); st.depth = f (16); st.distance = f (17); st.early = f (18); st.direct = f (19); st.reverbSend = f (20);
    st.pan = pan[static_cast<size_t> (section)]->load();
}

void MixParameterPointers::readMaster (mix::MasterSettings& m) const noexcept
{
    auto f = [&] (int i) { return master[static_cast<size_t> (i)]->load(); };
    m.delayOn = f (0) >= 0.5f; m.delaySync = f (1) >= 0.5f; m.delayDivision = juce::roundToInt (f (2)); m.delayMs = f (3);
    m.delayFeedback = f (4); m.delayTone = f (5); m.delayMix = f (6); m.delayPingPong = f (7) >= 0.5f;
    m.shaperLow = f (8); m.shaperBody = f (9); m.shaperPresence = f (10); m.shaperAir = f (11); m.shaperTame = f (12);
    m.compOn = f (13) >= 0.5f; m.compThresholdDb = f (14); m.compRatio = f (15); m.compAttackMs = f (16); m.compReleaseMs = f (17);
    m.compMakeupDb = f (18); m.limiterOn = f (19) >= 0.5f; m.limiterCeilingDb = f (20); m.limiterReleaseMs = f (21);
}

void MixParameterPointers::readReverb (mix::ReverbSettings& r) const noexcept
{
    auto f = [&] (int i) { return reverb[static_cast<size_t> (i)]->load(); };
    r.mode = static_cast<mix::ReverbMode> (juce::jlimit (0, 2, juce::roundToInt (f (0))));
    r.size = f (1); r.decay = f (2); r.predelayMs = f (3); r.diffusion = f (4); r.damping = f (5); r.width = f (6);
    r.earlyLate = f (7); r.modulation = f (8); r.lowCutHz = f (9); r.highCutHz = f (10); r.mix = f (11); r.grit = f (12); r.gritTone = f (13);
}
} // namespace resona::params
