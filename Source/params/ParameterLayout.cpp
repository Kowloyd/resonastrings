#include "ParameterLayout.h"
#include "engine/SectionDefinitions.h"
#include "PerformanceParameters.h"
#include "ConductorParameters.h"
#include "MixParameters.h"

namespace resona::params
{
namespace
{
    using Layout = juce::AudioProcessorValueTreeState::ParameterLayout;
    using Range = juce::NormalisableRange<float>;

    juce::ParameterID pid (const juce::String& s) { return { s, 1 }; }

    juce::AudioParameterFloatAttributes withLabel (const juce::String& label, int decimals)
    {
        return juce::AudioParameterFloatAttributes()
            .withLabel (label)
            .withStringFromValueFunction ([decimals] (float v, int) { return juce::String (v, decimals); });
    }

    juce::AudioParameterFloatAttributes percent()
    {
        return juce::AudioParameterFloatAttributes()
            .withLabel ("%")
            .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)); })
            .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue() / 100.0f; });
    }

    juce::AudioParameterFloatAttributes panAttributes()
    {
        return juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float v, int)
            {
                const int p = juce::roundToInt (std::abs (v) * 100.0f);
                if (p == 0) return juce::String ("C");
                return juce::String (p) + (v < 0.0f ? " L" : " R");
            });
    }

    Range decibelRange()
    {
        Range r (-60.0f, 6.0f, 0.1f);
        r.setSkewForCentre (-12.0f);
        return r;
    }

    void addSection (Layout& layout, int index)
    {
        const auto& def = getSectionDefinition (index);
        const juce::String name (def.name);
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> (def.paramPrefix, name, " | ");

        auto idFor = [index] (const char* s) { return pid (sectionParamId (index, s)); };

        group->addChild (std::make_unique<juce::AudioParameterBool> (idFor (id::enabled), name + " On", true));
        group->addChild (std::make_unique<juce::AudioParameterFloat> (idFor (id::volume), name + " Volume",
                             decibelRange(), -6.0f, withLabel ("dB", 1)));
        group->addChild (std::make_unique<juce::AudioParameterFloat> (idFor (id::pan), name + " Pan",
                             Range (-1.0f, 1.0f, 0.01f), def.defaultPan, panAttributes()));
        group->addChild (std::make_unique<juce::AudioParameterInt> (idFor (id::midiChannel), name + " MIDI Channel",
                             0, 16, 0, juce::AudioParameterIntAttributes().withStringFromValueFunction (
                                 [] (int v, int) { return v == 0 ? juce::String ("Omni") : juce::String (v); })));
        group->addChild (std::make_unique<juce::AudioParameterFloat> (idFor (id::bowPressure), name + " Bow Pressure",
                             Range (0.0f, 1.0f, 0.001f), 0.5f, percent()));
        group->addChild (std::make_unique<juce::AudioParameterFloat> (idFor (id::bowSpeed), name + " Bow Speed",
                             Range (0.0f, 1.0f, 0.001f), 0.5f, percent()));
        group->addChild (std::make_unique<juce::AudioParameterFloat> (idFor (id::bowPosition), name + " Bow Position",
                             Range (0.09f, 0.12f, 0.001f), def.defaultBowPosition,
                             juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                                 [] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "% from bridge"; })));
        group->addChild (std::make_unique<juce::AudioParameterFloat> (idFor (id::bowNoise), name + " Bow Noise",
                             Range (0.0f, 1.0f, 0.001f), 0.2f, percent()));
        group->addChild (std::make_unique<juce::AudioParameterFloat> (idFor (id::bowFriction), name + " Rosin Grip",
                             Range (0.0f, 1.0f, 0.001f), 0.5f, percent()));
        group->addChild (std::make_unique<juce::AudioParameterFloat> (idFor (id::damping), name + " String Damping",
                             Range (0.0f, 1.0f, 0.001f), 0.4f, percent()));
        group->addChild (std::make_unique<juce::AudioParameterFloat> (idFor (id::stiffness), name + " Stiffness",
                             Range (0.0f, 1.0f, 0.001f), def.defaultStiffness, percent()));
        group->addChild (std::make_unique<juce::AudioParameterFloat> (idFor (id::body), name + " Body Resonance",
                             Range (0.0f, 1.0f, 0.001f), 0.6f, percent()));
        group->addChild (std::make_unique<juce::AudioParameterFloat> (idFor (id::tune), name + " Tune",
                             Range (-50.0f, 50.0f, 0.1f), 0.0f, withLabel ("ct", 1)));

        // Phase 3: spectral residual
        group->addChild (std::make_unique<juce::AudioParameterChoice> (idFor (id::soundMode), name + " Sound Mode",
                             juce::StringArray { "Physical", "Hybrid", "Spectral" }, 1));
        auto addPercent = [&] (const char* suffix, const juce::String& label, float defaultValue)
        {
            group->addChild (std::make_unique<juce::AudioParameterFloat> (idFor (suffix), name + " " + label,
                                 Range (0.0f, 1.0f, 0.001f), defaultValue, percent()));
        };
        addPercent (id::residualMix, "Residual Mix", 0.35f);
        addPercent (id::physicalBlend, "Physical Blend", 0.3f);
        addPercent (id::spectralDensity, "Spectral Density", 0.5f);
        addPercent (id::harmonicDetail, "Harmonic Detail", 0.5f);
        addPercent (id::noiseLayer, "Bow Noise Layer", 0.4f);
        addPercent (id::bodyLayer, "Body Resonance Layer", 0.5f);
        addPercent (id::attackResidual, "Attack Residual", 0.5f);
        addPercent (id::sustainResidual, "Sustain Residual", 0.4f);
        addPercent (id::releaseResidual, "Release Residual", 0.4f);
        addPercent (id::spectralMorph, "Spectral Morph", 0.5f);
        addPercent (id::dynamicResponse, "Dynamic Response", 0.5f);

        // Phase 5: articulation
        {
            juce::StringArray names;
            for (int a = 0; a < kNumArticulations; ++a)
                names.add (articulation::name (static_cast<Articulation> (a)));
            group->addChild (std::make_unique<juce::AudioParameterChoice> (idFor (id::articulation), name + " Articulation",
                                 names, static_cast<int> (Articulation::Sustain)));
        }

        // Phase 6: ADSR (shapes the bow gesture), vibrato, legato & glide
        auto timeRange = [] (float lo, float hi, float centre) { Range r (lo, hi, 1.0f); r.setSkewForCentre (centre); return r; };
        auto addFloat = [&] (const char* suffix, const juce::String& label, Range r, float defaultValue, juce::AudioParameterFloatAttributes a)
        {
            group->addChild (std::make_unique<juce::AudioParameterFloat> (idFor (suffix), name + " " + label, r, defaultValue, a));
        };
        auto curveAttrs = juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
        {
            if (std::abs (v) < 0.01f) return juce::String ("Linear");
            return juce::String (juce::roundToInt (std::abs (v) * 100.0f)) + (v > 0.0f ? "% fast" : "% slow");
        });
        addFloat (id::envAttack, "Attack", timeRange (1.0f, 3000.0f, 150.0f), 100.0f, withLabel ("ms", 0));
        addFloat (id::envDecay, "Decay", timeRange (5.0f, 5000.0f, 400.0f), 300.0f, withLabel ("ms", 0));
        addPercent (id::envSustain, "Sustain", 1.0f);
        addFloat (id::envRelease, "Release", timeRange (10.0f, 8000.0f, 800.0f), 800.0f, withLabel ("ms", 0));
        addFloat (id::envAttackCurve, "Attack Curve", Range (-1.0f, 1.0f, 0.01f), 0.0f, curveAttrs);
        addFloat (id::envDecayCurve, "Decay Curve", Range (-1.0f, 1.0f, 0.01f), 0.0f, curveAttrs);
        addFloat (id::envReleaseCurve, "Release Curve", Range (-1.0f, 1.0f, 0.01f), 0.0f, curveAttrs);
        addPercent (id::envVelocity, "Envelope Velocity Sensitivity", 0.6f);
        addPercent (id::envAmount, "Envelope Amount", 0.5f);
        group->addChild (std::make_unique<juce::AudioParameterChoice> (idFor (id::envLegato), name + " Legato Envelope",
                             juce::StringArray { "Continue", "Retrigger" }, 0));
        group->addChild (std::make_unique<juce::AudioParameterChoice> (idFor (id::envRetrigger), name + " Retrigger Mode",
                             juce::StringArray { "From Current", "From Zero" }, 0));
        group->addChild (std::make_unique<juce::AudioParameterBool> (idFor (id::envBypass), name + " Envelope Bypass", false));

        addFloat (id::vibRate, "Vibrato Rate", Range (3.0f, 9.0f, 0.01f), 5.5f, withLabel ("Hz", 2));
        addFloat (id::vibDepth, "Vibrato Depth", Range (0.0f, 60.0f, 0.1f), 15.0f, withLabel ("ct", 1));
        addFloat (id::vibDelay, "Vibrato Delay", timeRange (0.0f, 1500.0f, 300.0f), 200.0f, withLabel ("ms", 0));
        addFloat (id::vibAttack, "Vibrato Attack", timeRange (0.0f, 2500.0f, 400.0f), 400.0f, withLabel ("ms", 0));
        addPercent (id::vibIrregularity, "Vibrato Irregularity", 0.3f);
        addPercent (id::vibDrift, "Pitch Drift", 0.3f);
        addPercent (id::vibTimbre, "Timbre Vibrato", 0.3f);
        addPercent (id::vibSpread, "Vibrato Ensemble Spread", 0.5f);

        group->addChild (std::make_unique<juce::AudioParameterChoice> (idFor (id::legatoType), name + " Legato Type",
                             juce::StringArray { "Natural", "Expressive", "Portamento", "Glissando" }, 0));
        addFloat (id::portamentoTime, "Portamento Time", timeRange (30.0f, 1500.0f, 250.0f), 250.0f, withLabel ("ms", 0));
        addFloat (id::glissandoTime, "Glissando Time", timeRange (100.0f, 4000.0f, 600.0f), 600.0f, withLabel ("ms", 0));
        addPercent (id::legatoBowChange, "Legato Bow Change", 0.0f);
        addPercent (id::glideSpread, "Ensemble Glissando Spread", 0.4f);
        addPercent (id::glideTimbre, "Glide Timbre", 0.4f);

        // Phase 4: ensemble
        group->addChild (std::make_unique<juce::AudioParameterInt> (idFor (id::players), name + " Players",
                             1, def.maxPlayers, def.defaultPlayers));
        group->addChild (std::make_unique<juce::AudioParameterChoice> (idFor (id::ensembleMode), name + " Ensemble Mode",
                             juce::StringArray { "Tight", "Natural", "Loose" }, 1));
        addPercent (id::tightness, "Ensemble Tightness", 0.5f);
        addPercent (id::timingVariation, "Timing Variation", 0.5f);
        addPercent (id::spread, "Section Spread", 0.6f);

        layout.add (std::move (group));
    }
}

juce::String keyswitchParamId (int articulationIndex)
{
    return "ks_" + juce::String (articulationIndex);
}

juce::String sectionParamId (int sectionIndex, const char* suffix)
{
    return juce::String (getSectionDefinition (sectionIndex).paramPrefix) + "_" + suffix;
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    Layout layout;

    auto global = std::make_unique<juce::AudioProcessorParameterGroup> ("global", "Global", " | ");
    global->addChild (std::make_unique<juce::AudioParameterFloat> (pid (id::masterVolume), "Master Volume",
                          decibelRange(), -3.0f, withLabel ("dB", 1)));
    global->addChild (std::make_unique<juce::AudioParameterChoice> (pid (id::dynamicsSource), "Dynamics Source",
                          juce::StringArray { "Velocity", "Mod Wheel (CC1)", "Breath (CC2)" }, 1));
    global->addChild (std::make_unique<juce::AudioParameterInt> (pid (id::bendRange), "Pitch Bend Range",
                          0, 12, 2, juce::AudioParameterIntAttributes().withLabel ("st")));
    global->addChild (std::make_unique<juce::AudioParameterChoice> (pid (id::pressureTarget), "Aftertouch Target",
                          juce::StringArray { "Off", "Vibrato Depth", "Dynamics", "Brightness" }, 1));
    global->addChild (std::make_unique<juce::AudioParameterFloat> (pid (id::timbreAmount), "CC74 Brightness Amount",
                          Range (0.0f, 1.0f, 0.001f), 1.0f, percent()));
    global->addChild (std::make_unique<juce::AudioParameterBool> (pid (id::mpeEnabled), "MPE", false));
    global->addChild (std::make_unique<juce::AudioParameterInt> (pid (id::mpeBendRange), "MPE Pitch Bend Range", 1, 96, 48,
                          juce::AudioParameterIntAttributes().withLabel ("st")));
    global->addChild (std::make_unique<juce::AudioParameterChoice> (pid (id::quality), "Quality",
                          juce::StringArray { "ECO", "NORMAL", "HIGH", "ULTRA" }, 1));
    global->addChild (std::make_unique<juce::AudioParameterBool> (pid (id::violinsDivided), "Violins I/II Divided", false));
    global->addChild (std::make_unique<juce::AudioParameterInt> (pid (id::violins2Channel), "Violins II MIDI Channel", 1, 16, 2));
    layout.add (std::move (global));

    // Phase 5: articulation behaviour (global)
    auto art = std::make_unique<juce::AudioProcessorParameterGroup> ("articulation", "Articulation", " | ");
    auto addPct = [&] (const char* pidName, const juce::String& n, float def)
    {
        art->addChild (std::make_unique<juce::AudioParameterFloat> (pid (pidName), n, Range (0.0f, 1.0f, 0.001f), def, percent()));
    };
    addPct (id::spiccatoIntensity, "Spiccato Intensity", 0.6f);
    addPct (id::spiccatoLength, "Spiccato Note Length", 0.4f);
    addPct (id::spiccatoBounce, "Spiccato Bow Bounce", 0.4f);
    addPct (id::spiccatoAttack, "Spiccato Attack Sharpness", 0.5f);
    addPct (id::spiccatoRelease, "Spiccato Release", 0.4f);
    addPct (id::spiccatoHumanize, "Spiccato Humanize", 0.4f);
    addPct (id::spiccatoVariation, "Spiccato Performance Variation", 0.3f);
    art->addChild (std::make_unique<juce::AudioParameterBool> (pid (id::autoLegato), "Auto Legato", false));
    art->addChild (std::make_unique<juce::AudioParameterFloat> (pid (id::legatoTime), "Legato Transition Time",
                       Range (10.0f, 300.0f, 1.0f), 60.0f, withLabel ("ms", 0)));
    art->addChild (std::make_unique<juce::AudioParameterBool> (pid (id::shortNoteDetect), "Short-Note Detection", true));
    art->addChild (std::make_unique<juce::AudioParameterFloat> (pid (id::shortNoteTime), "Short-Note Threshold",
                       Range (50.0f, 400.0f, 1.0f), 150.0f, withLabel ("ms", 0)));
    art->addChild (std::make_unique<juce::AudioParameterFloat> (pid (id::tremoloRate), "Tremolo Rate",
                       Range (4.0f, 25.0f, 0.1f), 13.0f, withLabel ("Hz", 1)));
    art->addChild (std::make_unique<juce::AudioParameterChoice> (pid (id::measuredDivision), "Measured Tremolo Division",
                       juce::StringArray { "1/8", "1/8 T", "1/16", "1/16 T", "1/32" }, 2));
    art->addChild (std::make_unique<juce::AudioParameterChoice> (pid (id::trillInterval), "Trill Interval",
                       juce::StringArray { "Half Step", "Whole Step" }, 1));
    art->addChild (std::make_unique<juce::AudioParameterFloat> (pid (id::trillRate), "Trill Rate",
                       Range (3.0f, 16.0f, 0.1f), 8.0f, withLabel ("Hz", 1)));
    art->addChild (std::make_unique<juce::AudioParameterInt> (pid (id::articulationCC), "Articulation CC", 0, 119, 32,
                       juce::AudioParameterIntAttributes().withStringFromValueFunction (
                           [] (int v, int) { return v == 0 ? juce::String ("Off") : "CC " + juce::String (v); })));

    // Keyswitch map: one note per articulation (-1 = none). Stored in
    // presets and sessions; not meant for automation.
    const auto layoutNotes = articulation::keyswitchLayout (0);
    for (int a = 0; a < kNumArticulations; ++a)
        art->addChild (std::make_unique<juce::AudioParameterInt> (
            pid (keyswitchParamId (a)), juce::String ("Keyswitch ") + articulation::name (static_cast<Articulation> (a)),
            -1, 127, layoutNotes[static_cast<size_t> (a)],
            juce::AudioParameterIntAttributes().withAutomatable (false).withStringFromValueFunction (
                [] (int v, int) { return v < 0 ? juce::String ("None") : juce::MidiMessage::getMidiNoteName (v, true, true, 3); })));
    layout.add (std::move (art));

    for (int i = 0; i < kNumSections; ++i)
        addSection (layout, i);

    addPerformanceParameters (layout); // Phase 7
    addConductorParameters (layout);   // Phase 8
    addMixParameters (layout);         // Phases 9-10
    return layout;
}

void SectionParameterPointers::attach (juce::AudioProcessorValueTreeState& state, int sectionIndex)
{
    auto get = [&] (const char* s)
    {
        auto* p = state.getRawParameterValue (sectionParamId (sectionIndex, s));
        jassert (p != nullptr);
        return p;
    };
    enabled = get (id::enabled);
    volume = get (id::volume);
    pan = get (id::pan);
    midiChannel = get (id::midiChannel);
    bowPressure = get (id::bowPressure);
    bowSpeed = get (id::bowSpeed);
    bowPosition = get (id::bowPosition);
    bowNoise = get (id::bowNoise);
    bowFriction = get (id::bowFriction);
    damping = get (id::damping);
    stiffness = get (id::stiffness);
    body = get (id::body);
    tune = get (id::tune);
    soundMode = get (id::soundMode);
    residualMix = get (id::residualMix);
    physicalBlend = get (id::physicalBlend);
    spectralDensity = get (id::spectralDensity);
    harmonicDetail = get (id::harmonicDetail);
    noiseLayer = get (id::noiseLayer);
    bodyLayer = get (id::bodyLayer);
    attackResidual = get (id::attackResidual);
    sustainResidual = get (id::sustainResidual);
    releaseResidual = get (id::releaseResidual);
    spectralMorph = get (id::spectralMorph);
    dynamicResponse = get (id::dynamicResponse);
    players = get (id::players);
    ensembleMode = get (id::ensembleMode);
    tightness = get (id::tightness);
    timingVariation = get (id::timingVariation);
    spread = get (id::spread);
    articulation = get (id::articulation);
    const char* envIds[12] = { id::envAttack, id::envDecay, id::envSustain, id::envRelease, id::envAttackCurve, id::envDecayCurve,
                               id::envReleaseCurve, id::envVelocity, id::envAmount, id::envLegato, id::envRetrigger, id::envBypass };
    const char* vibIds[8] = { id::vibRate, id::vibDepth, id::vibDelay, id::vibAttack, id::vibIrregularity, id::vibDrift, id::vibTimbre, id::vibSpread };
    const char* legIds[6] = { id::legatoType, id::portamentoTime, id::glissandoTime, id::legatoBowChange, id::glideSpread, id::glideTimbre };
    for (int i = 0; i < 12; ++i) env[i] = get (envIds[i]);
    for (int i = 0; i < 8; ++i) vib[i] = get (vibIds[i]);
    for (int i = 0; i < 6; ++i) leg[i] = get (legIds[i]);
}

SectionParameters SectionParameterPointers::read() const noexcept
{
    SectionParameters p;
    p.enabled = enabled->load() >= 0.5f;
    p.volumeDb = volume->load();
    p.pan = pan->load();
    p.midiChannel = juce::roundToInt (midiChannel->load());
    p.bowPressure = bowPressure->load();
    p.bowSpeed = bowSpeed->load();
    p.bowPosition = bowPosition->load();
    p.bowNoise = bowNoise->load();
    p.bowFriction = bowFriction->load();
    p.damping = damping->load();
    p.stiffness = stiffness->load();
    p.bodyAmount = body->load();
    p.tuneCents = tune->load();
    p.soundMode = static_cast<SoundMode> (juce::jlimit (0, 2, juce::roundToInt (soundMode->load())));
    p.residualMix = residualMix->load();
    p.physicalBlend = physicalBlend->load();
    p.bodyLayer = bodyLayer->load();
    p.residual.spectralDensity = spectralDensity->load();
    p.residual.harmonicDetail = harmonicDetail->load();
    p.residual.bowNoiseLayer = noiseLayer->load();
    p.residual.attackResidual = attackResidual->load();
    p.residual.sustainResidual = sustainResidual->load();
    p.residual.releaseResidual = releaseResidual->load();
    p.residual.spectralMorph = spectralMorph->load();
    p.residual.dynamicResponse = dynamicResponse->load();
    p.players = juce::roundToInt (players->load());
    p.ensembleMode = static_cast<EnsembleMode> (juce::jlimit (0, 2, juce::roundToInt (ensembleMode->load())));
    p.tightness = tightness->load();
    p.timingVariation = timingVariation->load();
    p.spread = spread->load();

    auto& e = p.envelope;
    e.attackMs = env[0]->load();
    e.decayMs = env[1]->load();
    e.sustain = env[2]->load();
    e.releaseMs = env[3]->load();
    e.attackCurve = env[4]->load();
    e.decayCurve = env[5]->load();
    e.releaseCurve = env[6]->load();
    e.velocitySensitivity = env[7]->load();
    e.amount = env[8]->load();
    e.legatoBehaviour = static_cast<LegatoEnvelope> (juce::jlimit (0, 1, juce::roundToInt (env[9]->load())));
    e.retrigger = static_cast<EnvelopeRetrigger> (juce::jlimit (0, 1, juce::roundToInt (env[10]->load())));
    e.bypass = env[11]->load() >= 0.5f;

    auto& v = p.vibrato;
    v.rateHz = vib[0]->load();
    v.depthCents = vib[1]->load();
    v.delayMs = vib[2]->load();
    v.attackMs = vib[3]->load();
    v.irregularity = vib[4]->load();
    v.pitchDrift = vib[5]->load();
    v.timbreVibrato = vib[6]->load();
    v.ensembleSpread = vib[7]->load();

    auto& l = p.legato;
    l.type = static_cast<LegatoType> (juce::jlimit (0, 3, juce::roundToInt (leg[0]->load())));
    l.portamentoMs = leg[1]->load();
    l.glissandoMs = leg[2]->load();
    l.bowChange = leg[3]->load();
    l.glideSpread = leg[4]->load();
    l.glideTimbre = leg[5]->load();
    return p;
}

void ArticulationParameterPointers::attach (juce::AudioProcessorValueTreeState& state)
{
    const char* sp[7] = { id::spiccatoIntensity, id::spiccatoLength, id::spiccatoBounce, id::spiccatoAttack,
                          id::spiccatoRelease, id::spiccatoHumanize, id::spiccatoVariation };
    for (int i = 0; i < 7; ++i)
        spiccato[i] = state.getRawParameterValue (sp[i]);
    autoLegato = state.getRawParameterValue (id::autoLegato);
    legatoTime = state.getRawParameterValue (id::legatoTime);
    shortNoteDetect = state.getRawParameterValue (id::shortNoteDetect);
    shortNoteTime = state.getRawParameterValue (id::shortNoteTime);
    tremoloRate = state.getRawParameterValue (id::tremoloRate);
    measuredDivision = state.getRawParameterValue (id::measuredDivision);
    trillInterval = state.getRawParameterValue (id::trillInterval);
    trillRate = state.getRawParameterValue (id::trillRate);
    articulationCC = state.getRawParameterValue (id::articulationCC);
    for (int a = 0; a < kNumArticulations; ++a)
        keyswitches[static_cast<size_t> (a)] = state.getRawParameterValue (keyswitchParamId (a));
}

void ArticulationParameterPointers::read (ArticulationSettings& s) const noexcept
{
    s.spiccato.intensity = spiccato[0]->load();
    s.spiccato.length = spiccato[1]->load();
    s.spiccato.bounce = spiccato[2]->load();
    s.spiccato.attack = spiccato[3]->load();
    s.spiccato.release = spiccato[4]->load();
    s.spiccato.humanize = spiccato[5]->load();
    s.spiccato.variation = spiccato[6]->load();
    s.autoLegato = autoLegato->load() >= 0.5f;
    s.legatoTimeMs = legatoTime->load();
    s.shortNoteDetection = shortNoteDetect->load() >= 0.5f;
    s.shortNoteMs = shortNoteTime->load();
    s.tremoloRateHz = tremoloRate->load();
    s.measuredDivision = static_cast<TremoloDivision> (juce::jlimit (0, 4, juce::roundToInt (measuredDivision->load())));
    s.trillInterval = juce::roundToInt (trillInterval->load()) == 0 ? 1 : 2;
    s.trillRateHz = trillRate->load();
    s.articulationCC = juce::roundToInt (articulationCC->load());
    for (int a = 0; a < kNumArticulations; ++a)
        s.keyswitchNotes[static_cast<size_t> (a)] = juce::roundToInt (keyswitches[static_cast<size_t> (a)]->load());
}

void GlobalParameterPointers::attach (juce::AudioProcessorValueTreeState& state)
{
    masterVolume = state.getRawParameterValue (id::masterVolume);
    dynamicsSource = state.getRawParameterValue (id::dynamicsSource);
    bendRange = state.getRawParameterValue (id::bendRange);
    quality = state.getRawParameterValue (id::quality);
    violinsDivided = state.getRawParameterValue (id::violinsDivided);
    violins2Channel = state.getRawParameterValue (id::violins2Channel);
    pressureTarget = state.getRawParameterValue (id::pressureTarget);
    timbreAmount = state.getRawParameterValue (id::timbreAmount);
    mpeEnabled = state.getRawParameterValue (id::mpeEnabled);
    mpeBendRange = state.getRawParameterValue (id::mpeBendRange);
    jassert (masterVolume != nullptr && dynamicsSource != nullptr && bendRange != nullptr
             && quality != nullptr && violinsDivided != nullptr && violins2Channel != nullptr);
}

GlobalParameters GlobalParameterPointers::read() const noexcept
{
    GlobalParameters g;
    g.masterVolumeDb = masterVolume->load();
    g.dynamicsSource = static_cast<DynamicsSource> (juce::jlimit (0, 2, juce::roundToInt (dynamicsSource->load())));
    g.pitchBendRange = juce::roundToInt (bendRange->load());
    g.quality = static_cast<Quality> (juce::jlimit (0, 3, juce::roundToInt (quality->load())));
    g.violinsDivided = violinsDivided->load() >= 0.5f;
    g.violins2Channel = juce::roundToInt (violins2Channel->load());
    g.pressureTarget = static_cast<PressureTarget> (juce::jlimit (0, 3, juce::roundToInt (pressureTarget->load())));
    g.timbreAmount = timbreAmount->load();
    g.mpeEnabled = mpeEnabled->load() >= 0.5f;
    g.mpeBendRange = juce::roundToInt (mpeBendRange->load());
    return g;
}
} // namespace resona::params
