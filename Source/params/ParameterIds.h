#pragma once

// All parameter IDs, JUCE-free (used by the plugin layer and by the factory
// preset generator). IDs are part of saved sessions and presets: never
// rename an ID, only add new ones.

namespace resona::params
{
/** Parameter IDs are part of saved sessions and presets: never rename an ID,
    only add new ones. Section parameters are "<prefix>_<suffix>",
    e.g. "vln_bowPressure". */
namespace id
{
    inline constexpr const char* masterVolume   = "masterVolume";
    inline constexpr const char* dynamicsSource = "dynamicsSource";
    inline constexpr const char* bendRange      = "bendRange";
    inline constexpr const char* quality         = "quality";
    inline constexpr const char* violinsDivided  = "violinsDivided";
    inline constexpr const char* violins2Channel = "violins2Channel";

    // Phase 5: articulation (global)
    inline constexpr const char* spiccatoIntensity = "spiccatoIntensity";
    inline constexpr const char* spiccatoLength    = "spiccatoLength";
    inline constexpr const char* spiccatoBounce    = "spiccatoBounce";
    inline constexpr const char* spiccatoAttack    = "spiccatoAttack";
    inline constexpr const char* spiccatoRelease   = "spiccatoRelease";
    inline constexpr const char* spiccatoHumanize  = "spiccatoHumanize";
    inline constexpr const char* spiccatoVariation = "spiccatoVariation";
    inline constexpr const char* autoLegato        = "autoLegato";
    inline constexpr const char* legatoTime        = "legatoTime";
    inline constexpr const char* shortNoteDetect   = "shortNoteDetect";
    inline constexpr const char* shortNoteTime     = "shortNoteTime";
    inline constexpr const char* tremoloRate       = "tremoloRate";
    inline constexpr const char* measuredDivision  = "measuredDivision";
    inline constexpr const char* trillInterval     = "trillInterval";
    inline constexpr const char* trillRate         = "trillRate";
    inline constexpr const char* articulationCC    = "articulationCC";

    // Phase 6: expression (global)
    inline constexpr const char* pressureTarget = "pressureTarget";
    inline constexpr const char* timbreAmount   = "timbreAmount";
    inline constexpr const char* mpeEnabled     = "mpeEnabled";
    inline constexpr const char* mpeBendRange   = "mpeBendRange";

    inline constexpr const char* enabled     = "enabled";
    inline constexpr const char* volume      = "volume";
    inline constexpr const char* pan         = "pan";
    inline constexpr const char* midiChannel = "midiChannel";
    inline constexpr const char* bowPressure = "bowPressure";
    inline constexpr const char* bowSpeed    = "bowSpeed";
    inline constexpr const char* bowPosition = "bowPosition";
    inline constexpr const char* bowNoise    = "bowNoise";
    inline constexpr const char* bowFriction = "bowFriction";
    inline constexpr const char* damping     = "damping";
    inline constexpr const char* stiffness   = "stiffness";
    inline constexpr const char* body        = "body";
    inline constexpr const char* tune        = "tune";

    // Phase 3: spectral residual
    inline constexpr const char* soundMode       = "soundMode";
    inline constexpr const char* residualMix     = "residualMix";
    inline constexpr const char* physicalBlend   = "physicalBlend";
    inline constexpr const char* spectralDensity = "spectralDensity";
    inline constexpr const char* harmonicDetail  = "harmonicDetail";
    inline constexpr const char* noiseLayer      = "noiseLayer";
    inline constexpr const char* bodyLayer       = "bodyLayer";
    inline constexpr const char* attackResidual  = "attackResidual";
    inline constexpr const char* sustainResidual = "sustainResidual";
    inline constexpr const char* releaseResidual = "releaseResidual";
    inline constexpr const char* spectralMorph   = "spectralMorph";
    inline constexpr const char* dynamicResponse = "dynamicResponse";

    // Phase 5: per-section articulation
    inline constexpr const char* articulation    = "articulation";

    // Phase 6: per-section ADSR, vibrato, legato
    inline constexpr const char* envAttack       = "envAttack";
    inline constexpr const char* envDecay        = "envDecay";
    inline constexpr const char* envSustain      = "envSustain";
    inline constexpr const char* envRelease      = "envRelease";
    inline constexpr const char* envAttackCurve  = "envAttackCurve";
    inline constexpr const char* envDecayCurve   = "envDecayCurve";
    inline constexpr const char* envReleaseCurve = "envReleaseCurve";
    inline constexpr const char* envVelocity     = "envVelocity";
    inline constexpr const char* envAmount       = "envAmount";
    inline constexpr const char* envLegato       = "envLegato";
    inline constexpr const char* envRetrigger    = "envRetrigger";
    inline constexpr const char* envBypass       = "envBypass";
    inline constexpr const char* vibRate         = "vibRate";
    inline constexpr const char* vibDepth        = "vibDepth";
    inline constexpr const char* vibDelay        = "vibDelay";
    inline constexpr const char* vibAttack       = "vibAttack";
    inline constexpr const char* vibIrregularity = "vibIrregularity";
    inline constexpr const char* vibDrift        = "vibDrift";
    inline constexpr const char* vibTimbre       = "vibTimbre";
    inline constexpr const char* vibSpread       = "vibSpread";
    inline constexpr const char* legatoType      = "legatoType";
    inline constexpr const char* portamentoTime  = "portamentoTime";
    inline constexpr const char* glissandoTime   = "glissandoTime";
    inline constexpr const char* legatoBowChange = "legatoBowChange";
    inline constexpr const char* glideSpread     = "glideSpread";
    inline constexpr const char* glideTimbre     = "glideTimbre";

    // Phase 4: ensemble
    inline constexpr const char* players         = "players";
    inline constexpr const char* ensembleMode    = "ensembleMode";
    inline constexpr const char* tightness       = "tightness";
    inline constexpr const char* timingVariation = "timingVariation";
    inline constexpr const char* spread          = "spread";
}

/** Phase 7 parameter IDs. Arpeggiator settings exist as a global block
    ("arpMode", ...) and one block per section ("vln_arpMode", ...), used
    with Independent routing. Never rename an ID. */
namespace perfid
{
    inline constexpr const char* clockSource   = "clockSource";
    inline constexpr const char* internalTempo = "internalTempo";
    inline constexpr const char* arpRouting    = "arpRouting";

    // Arpeggiator block (prefix "" for global, "<section>_" per section)
    inline constexpr const char* arpEnabled       = "arpEnabled";
    inline constexpr const char* arpMode          = "arpMode";
    inline constexpr const char* arpRate          = "arpRate";
    inline constexpr const char* arpOctaves       = "arpOctaves";
    inline constexpr const char* arpGate          = "arpGate";
    inline constexpr const char* arpSwing         = "arpSwing";
    inline constexpr const char* arpVelocity      = "arpVelocity";
    inline constexpr const char* arpAccent        = "arpAccent";
    inline constexpr const char* arpLength        = "arpLength";
    inline constexpr const char* arpLatch         = "arpLatch";
    inline constexpr const char* arpHold          = "arpHold";
    inline constexpr const char* arpRetrigger     = "arpRetrigger";
    inline constexpr const char* arpDirection     = "arpDirection";
    inline constexpr const char* arpPatternLength = "arpPatternLength";
    inline constexpr const char* arpHumanize      = "arpHumanize";
    inline constexpr const char* arpProbability   = "arpProbability";

    // Sequencer (global)
    inline constexpr const char* seqEnabled     = "seqEnabled";
    inline constexpr const char* seqSlot        = "seqSlot";
    inline constexpr const char* seqPatternA    = "seqPatternA";
    inline constexpr const char* seqPatternB    = "seqPatternB";
    inline constexpr const char* seqPatternC    = "seqPatternC";
    inline constexpr const char* seqPatternD    = "seqPatternD";
    inline constexpr const char* seqMorphSlot   = "seqMorphSlot";
    inline constexpr const char* seqMorph       = "seqMorph";
    inline constexpr const char* seqRate        = "seqRate";
    inline constexpr const char* seqSwing       = "seqSwing";
    inline constexpr const char* seqGroove      = "seqGroove";
    inline constexpr const char* seqHumanize    = "seqHumanize";
    inline constexpr const char* seqDirection   = "seqDirection";
    inline constexpr const char* seqProbability = "seqProbability";

    // Sequencer (per section)
    inline constexpr const char* seqRouting = "seqRouting";
    inline constexpr const char* seqPattern = "seqPattern";
    inline constexpr const char* seqDepth   = "seqDepth";
    inline constexpr const char* seqRotate  = "seqRotate";
}

/** Phase 8 parameter IDs (never rename). */
namespace condid
{
    inline constexpr const char* sharedDynamics   = "condSharedDynamics";
    inline constexpr const char* sharedExpression = "condSharedExpression";
    inline constexpr const char* phrasing         = "condPhrasing";
    inline constexpr const char* commonAttack     = "condCommonAttack";
    inline constexpr const char* phraseEnding     = "condPhraseEnding";
    inline constexpr const char* interTiming      = "condInterTiming";
    inline constexpr const char* swell            = "condSwell";
    inline constexpr const char* hairpinBeats     = "condHairpinBeats";
    inline constexpr const char* articulationLink = "condArticulationLink";
    inline constexpr const char* divisiMode       = "divisiMode";
    inline constexpr const char* divisiBassOctave = "divisiBassOctave";
    // per section ("vln_balance", ...)
    inline constexpr const char* balance          = "balance";
    inline constexpr const char* timingOffset     = "timingOffset";
}

/** Phase 9-10 parameter IDs (never rename). Section IDs take the section
    prefix ("vln_depth"). Pan and Volume are the sections' own parameters. */
namespace mixid
{
    // per section: effects
    inline constexpr const char* eqLowCut       = "eqLowCut";
    inline constexpr const char* eqLow          = "eqLow";
    inline constexpr const char* eqMidFreq      = "eqMidFreq";
    inline constexpr const char* eqMid          = "eqMid";
    inline constexpr const char* eqHigh         = "eqHigh";
    inline constexpr const char* resonance      = "resonance";
    inline constexpr const char* resonanceFocus = "resonanceFocus";
    inline constexpr const char* saturation     = "saturation";
    inline constexpr const char* saturationTone = "saturationTone";
    inline constexpr const char* ensembleFx     = "ensembleFx";
    inline constexpr const char* widener        = "widener";
    inline constexpr const char* fxBypass       = "fxBypass";
    // per section: channel and stage
    inline constexpr const char* mute       = "mute";
    inline constexpr const char* solo       = "solo";
    inline constexpr const char* output     = "output";
    inline constexpr const char* stageWidth = "stageWidth";
    inline constexpr const char* depth      = "depth";
    inline constexpr const char* distance   = "distance";
    inline constexpr const char* early      = "early";
    inline constexpr const char* direct     = "direct";
    inline constexpr const char* reverbSend = "reverbSend";
    // master effects
    inline constexpr const char* delayOn = "delayOn", *delaySync = "delaySync", *delayDivision = "delayDivision",
                                 *delayTime = "delayTime", *delayFeedback = "delayFeedback", *delayTone = "delayTone",
                                 *delayMix = "delayMix", *delayPingPong = "delayPingPong";
    inline constexpr const char* shaperLow = "shaperLow", *shaperBody = "shaperBody", *shaperPresence = "shaperPresence",
                                 *shaperAir = "shaperAir", *shaperTame = "shaperTame";
    inline constexpr const char* compOn = "compOn", *compThreshold = "compThreshold", *compRatio = "compRatio",
                                 *compAttack = "compAttack", *compRelease = "compRelease", *compMakeup = "compMakeup";
    inline constexpr const char* limiterOn = "limiterOn", *limiterCeiling = "limiterCeiling", *limiterRelease = "limiterRelease";
    // reverb
    inline constexpr const char* reverbMode = "reverbMode", *reverbSize = "reverbSize", *reverbDecay = "reverbDecay",
                                 *reverbPredelay = "reverbPredelay", *reverbDiffusion = "reverbDiffusion",
                                 *reverbDamping = "reverbDamping", *reverbWidth = "reverbWidth", *reverbEarlyLate = "reverbEarlyLate",
                                 *reverbModulation = "reverbModulation", *reverbLowCut = "reverbLowCut",
                                 *reverbHighCut = "reverbHighCut", *reverbMix = "reverbMix", *grit = "grit", *gritTone = "gritTone";
    inline constexpr const char* convLevel = "convLevel"; ///< convolution reverb return (needs a loaded impulse response)
}
} // namespace resona::params
