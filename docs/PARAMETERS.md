# Parameters (Phases 1–12)

IDs are stable and stored in sessions. Section IDs are `<prefix>_<suffix>`
with prefixes `vln` (Violins), `vla` (Violas), `vlc` (Cellos), `cb` (Double Basses).

## Global

| ID | Name | Range | Default | Effect |
|----|------|-------|---------|--------|
| `masterVolume` | Master Volume | −60…+6 dB | −3 dB | Output level before the safety stage |
| `dynamicsSource` | Dynamics Source | Velocity / Mod Wheel / Breath | Mod Wheel | Controller that sets the continuous dynamic (pp–ff) |
| `bendRange` | Pitch Bend Range | 0…12 st | 2 | Pitch-bend depth |
| `quality` | Quality | ECO / NORMAL / HIGH / ULTRA | NORMAL | Modeled strings per note (2 / 6 / 12 / all players) and total string budget (48 / 128 / 256 / 512) |
| `violinsDivided` | Violins I/II Divided | off/on | off | Splits the violins into two halves; Violins II play on their own channel |
| `violins2Channel` | Violins II MIDI Channel | 1–16 | 2 | Channel for Violins II when divided |
| `pressureTarget` | Aftertouch Target | Off / Vibrato Depth / Dynamics / Brightness | Vibrato Depth | What channel and polyphonic aftertouch control (Phase 6) |
| `timbreAmount` | CC74 Brightness Amount | 0…100 % | 100 % | Depth of CC74 (and MPE timbre): up to ±1 octave of the string's loss corner plus the residual's spectral colour |
| `mpeEnabled` | MPE | off/on | off | MPE lower zone: master channel 1, member channels 2–16 |
| `mpeBendRange` | MPE Pitch Bend Range | 1…96 st | 48 | Per-note bend range on member channels |

## Per section

| Suffix | Name | Range | Default | Effect on the model |
|--------|------|-------|---------|---------------------|
| `enabled` | On | on/off | on | Off: ignores new notes, held notes release naturally |
| `volume` | Volume | −60…+6 dB | −6 dB | Section level (smoothed) |
| `pan` | Pan | L100…R100 | Vn −50, Va +15, Vc +40, Cb +60 | Equal-power pan |
| `midiChannel` | MIDI Channel | Omni, 1–16 | Omni | Section listens only to this channel |
| `bowPressure` | Bow Pressure | 0–100 % | 50 % | Scales pressure derived from dynamics; widens stick region → brighter, grittier |
| `bowSpeed` | Bow Speed | 0–100 % | 50 % | Scales bow velocity → energy and level |
| `bowPosition` | Bow Position | 9–12 % from bridge | 12 % | Closer to the bridge: brighter. Range limited to the measured stable window; sul ponticello / sul tasto become articulations in Phase 5 |
| `bowFriction` | Rosin Grip | 0–100 % | 50 % | Shape of the friction curve |
| `bowNoise` | Bow Noise ("Hair Noise" in the GUI) | 0–100 % | 20 % | Small rosin/hair irregularity inside the friction model; the audible noise layer is `noiseLayer` |
| `damping` | String Damping | 0–100 % | 40 % | Free-string decay (4 s → 0.3 s, scaled by instrument size) and high-frequency loss |
| `stiffness` | Stiffness | 0–100 % | 15–35 % | Dispersion → stretched, inharmonic partials |
| `body` | Body Resonance | 0–100 % | 60 % | Amount of the modal body filter |
| `tune` | Tune | ±50 cents | 0 | Section fine tuning |

### Spectral residual (Phase 3, per section)

| Suffix | Name | Range | Default | Effect |
|--------|------|-------|---------|--------|
| `soundMode` | Sound Mode | Physical / Hybrid / Spectral | Hybrid | Physical: waveguide only. Hybrid: waveguide + residual noise. Spectral: additive harmonic layer + residual noise, with adjustable physical contribution |
| `residualMix` | Residual Mix | 0–100 % | 35 % | Level of the residual noise layers (Hybrid, Spectral) |
| `physicalBlend` | Physical Blend | 0–100 % | 30 % | Spectral mode: equal-power balance between harmonic layer (0 %) and physical model (100 %) |
| `spectralDensity` | Spectral Density | 0–100 % | 50 % | Noise bands from narrow and tonal (Q 40) to diffuse and breathy (Q 3) |
| `harmonicDetail` | Harmonic Detail | 0–100 % | 50 % | Partial count (8–32) and per-partial shimmer |
| `noiseLayer` | Bow Noise Layer | 0–100 % | 40 % | Overall level of the bow/rosin noise |
| `bodyLayer` | Body Resonance Layer | 0–100 % | 50 % | How much residual noise excites the body resonator |
| `attackResidual` | Attack Residual | 0–100 % | 50 % | Bow-contact scrape at note start (35 ms) |
| `sustainResidual` | Sustain Residual | 0–100 % | 40 % | Noise level while the bow moves |
| `releaseResidual` | Release Residual | 0–100 % | 40 % | Noise burst when the bow leaves the string (60 ms) |
| `spectralMorph` | Spectral Morph | 0–100 % | 50 % | Warm (sul tasto colour) ↔ neutral ↔ bright (sul ponticello colour) |
| `dynamicResponse` | Dynamic Response | 0–100 % | 50 % | How strongly spectral tilt and breathiness follow dynamics |

### Articulation (Phase 5)

Per section: `articulation` (choice of the 19 articulations, default Sustain;
unavailable choices for a section are ignored).

Global:

| ID | Name | Range | Default |
|----|------|-------|---------|
| `spiccatoIntensity` | Spiccato Intensity | 0–100 % | 60 % |
| `spiccatoLength` | Spiccato Note Length | 0–100 % (20–150 ms contact) | 40 % |
| `spiccatoBounce` | Spiccato Bow Bounce | 0–100 % | 40 % |
| `spiccatoAttack` | Spiccato Attack Sharpness | 0–100 % | 50 % |
| `spiccatoRelease` | Spiccato Release | 0–100 % (80–580 ms ring) | 40 % |
| `spiccatoHumanize` | Spiccato Humanize | 0–100 % | 40 % |
| `spiccatoVariation` | Spiccato Performance Variation | 0–100 % | 30 % |
| `autoLegato` | Auto Legato | off/on | off |
| `legatoTime` | Legato Transition Time | 10–300 ms | 60 ms |
| `shortNoteDetect` | Short-Note Detection | off/on | on |
| `shortNoteTime` | Short-Note Threshold | 50–400 ms | 150 ms |
| `tremoloRate` | Tremolo Rate | 4–25 Hz | 13 Hz |
| `measuredDivision` | Measured Tremolo Division | 1/8, 1/8 T, 1/16, 1/16 T, 1/32 | 1/16 |
| `trillInterval` | Trill Interval | Half / Whole Step | Whole |
| `trillRate` | Trill Rate | 3–16 Hz | 8 Hz |
| `articulationCC` | Articulation CC | Off, CC 1–119 | CC 32 |
| `ks_0` … `ks_18` | Keyswitch (per articulation, in list order) | None, C-1 … G9 | C-1 … F#0 (not automatable) |

### Envelope / ADSR (Phase 6, per section)

The ADSR shapes the **bow gesture** (bow speed and pressure over time), not
the output amplitude; the string keeps responding physically.

| Suffix | Name | Range | Default | Effect |
|--------|------|-------|---------|--------|
| `envAttack` | Attack | 1…3000 ms | 100 ms | Bow acceleration time (blended with the natural, velocity-driven attack by Amount) |
| `envDecay` | Decay | 5…5000 ms | 300 ms | Time from full bow to the sustain level |
| `envSustain` | Sustain | 0…100 % | 100 % | Held bow level |
| `envRelease` | Release | 10…8000 ms | 800 ms | Bow deceleration (up to 2 s) and the ring-out after the note-off |
| `envAttackCurve`, `envDecayCurve`, `envReleaseCurve` | Curves | −1…+1 | 0 | −1 slow start, 0 linear, +1 fast start |
| `envVelocity` | Envelope Velocity Sensitivity | 0…100 % | 60 % | Harder notes: faster attack and a higher held level |
| `envAmount` | Envelope Amount | 0…100 % | 50 % | 0 = natural gesture only, 100 % = fully shaped by the ADSR |
| `envLegato` | Legato Envelope | Continue / Retrigger | Continue | What a legato step does to the envelope |
| `envRetrigger` | Retrigger Mode | From Current / From Zero | From Current | A re-bow of the same pitch continues from the current level or restarts |
| `envBypass` | Envelope Bypass | off/on | off | Same as Amount 0 |

### Vibrato (Phase 6, per section)

| Suffix | Name | Range | Default | Effect |
|--------|------|-------|---------|--------|
| `vibRate` | Vibrato Rate | 3…9 Hz | 5.5 Hz | Mean rate (each player varies around it) |
| `vibDepth` | Vibrato Depth | 0…60 ct | 15 ct | Peak deviation (peak-to-peak = 2 × depth) |
| `vibDelay` | Vibrato Delay | 0…1500 ms | 200 ms | Straight tone before the vibrato starts |
| `vibAttack` | Vibrato Attack | 0…2500 ms | 400 ms | Fade-in of the vibrato depth |
| `vibIrregularity` | Vibrato Irregularity | 0…100 % | 30 % | Cycle-to-cycle variation of rate and depth |
| `vibDrift` | Pitch Drift | 0…100 % | 30 % | Scales the players' slow intonation drift (30 % = reference) |
| `vibTimbre` | Timbre Vibrato | 0…100 % | 30 % | Bow pressure and brightness follow the vibrato |
| `vibSpread` | Vibrato Ensemble Spread | 0…100 % | 50 % | How different the players' rates and depths are |

### Legato and glide (Phase 6, per section)

| Suffix | Name | Range | Default | Effect |
|--------|------|-------|---------|--------|
| `legatoType` | Legato Type | Natural / Expressive / Portamento / Glissando | Natural | Natural: quick finger change. Expressive: slower, with a dip and swell of the bow. Portamento: audible exponential slide. Glissando: linear slide over the set time. Steps above 5 semitones cross strings |
| `portamentoTime` | Portamento Time | 30…1500 ms | 250 ms | Portamento slide time |
| `glissandoTime` | Glissando Time | 100…4000 ms | 600 ms | Glissando slide time |
| `legatoBowChange` | Legato Bow Change | 0…100 % | 0 % | Probability of a bow change on a legato step |
| `glideSpread` | Ensemble Glissando Spread | 0…100 % | 40 % | Each player starts and slides a little differently |
| `glideTimbre` | Glide Timbre | 0…100 % | 40 % | Tension / pressure and brightness change during a slide |

### Ensemble (Phase 4, per section)

| Suffix | Name | Range | Default | Effect |
|--------|------|-------|---------|--------|
| `players` | Players | 1–24 / 1–12 / 1–12 / 1–8 | 14 / 10 / 8 / 6 | Virtual players in the section |
| `ensembleMode` | Ensemble Mode | Tight / Natural / Loose | Natural | Character of the deviations between players |
| `tightness` | Ensemble Tightness | 0–100 % | 50 % | Scales intonation, bow and timbre deviations within the mode (100 % = tightest) |
| `timingVariation` | Timing Variation | 0–100 % | 50 % | Scales entry and release spread (0 % = everyone exactly together) |
| `spread` | Section Spread | 0–100 % | 60 % | Stereo width of the players around the section pan |

Natural at 50 % / 50 % means roughly ±4 cents intonation spread, ±3 cents slow
drift, ±8 % bow pressure, ±10 % bow speed, ±25 % attack and release time,
entries within ~25 ms of the principal. Tight is ×0.4 (timing ×0.35),
Loose ×1.8 (timing ×2).

## Dynamics mapping (inside `StringVoice`)

With dynamic *d* ∈ [0, 1] and the section's bow response
(`pressureBase`, `pressureRange`, `positionShift` in `SectionDefinitions.cpp`):

- bow velocity = (0.03 + 0.20 · d^1.25) × (0.6 … 1.4 from Bow Speed)
- bow pressure = (pressureBase + pressureRange · d) × (0.75 … 1.25 from Bow Pressure)
- bow position = position × (1 − positionShift · d)
- velocity → attack time 180 ms (soft) … 25 ms (hard)

Per-section bow response (found by automated search, see PROGRESS.md):

| Section | pressureBase | pressureRange | positionShift | default position |
|---------|-------------|---------------|---------------|------------------|
| Violins | 0.45 | 0.45 | 0.08 | 12 % |
| Violas | 0.45 | 0.35 | 0.08 | 12 % |
| Cellos | 0.45 | 0.25 | 0.16 | 12 % |
| Double Basses | 0.55 | 0.45 | 0.00 | 12 % |

## MIDI Learn (Phase 6)

Right-click any knob: **MIDI Learn** arms it, the next controller moved
(any channel, except CC 0/32 bank select, 64, 74, 120–127) is mapped to it;
**Clear MIDI mapping** removes it. One controller drives one parameter; the
map is saved with the session (state child `MidiMap`).

## Arpeggiator, sequencer and clock (Phase 7)

### Global

| ID | Name | Range | Default | Effect |
|----|------|-------|---------|--------|
| `clockSource` | Clock Source | Internal / Host / MIDI Clock | Host | Where musical time comes from (Host and MIDI Clock run free at their last tempo while stopped) |
| `internalTempo` | Internal Tempo | 20…300 BPM | 120 | Tempo with Internal clock |
| `arpRouting` | Arp Routing | Global / Independent / Selective | Global | One arpeggio for all sections / own settings per section / chosen sections |

### Arpeggiator blocks

The global block uses the IDs as listed; each section has the same block
with its prefix (`vln_arpMode`, …), used with Independent routing. The
global `arpEnabled` is the master switch; a section's `arpEnabled` chooses
it in Selective and Independent routing.

| ID | Range | Default | Effect |
|----|-------|---------|--------|
| `arpEnabled` | off/on | off | see above |
| `arpMode` | Up, Down, Up/Down, Down/Up, Order Played, Random, Chord, As Played, Custom | Up | Note order |
| `arpRate` | 1/2, 1/4, 1/8, 1/16, 1/32, 1/4 T, 1/8 T, 1/16 T, 1/32 T, 1/4 D, 1/8 D, 1/16 D | 1/16 | Step length |
| `arpOctaves` | 1…4 | 1 | Octave range |
| `arpGate` | 5…100 % | 80 % | Sounding part of the note length |
| `arpLength` | 1…4 steps | 1 | Note length (longer notes overlap) |
| `arpSwing` | 0…100 % | 0 | Off-beat steps up to half a step late |
| `arpVelocity` | As Played, 1…127 | As Played | Played or fixed velocity |
| `arpAccent` | 0…100 % | 30 % | Extra velocity on the beat and on accented custom steps |
| `arpLatch` | off/on | off | A released chord keeps playing until a new chord |
| `arpHold` | off/on | off | Released notes stay; new notes add |
| `arpRetrigger` | off/on | on | Each new note restarts the pattern |
| `arpDirection` | Forward / Reverse | Forward | Reverses the order |
| `arpPatternLength` | 1…16 | 16 (Full) | Steps of the custom pattern; other modes restart after N steps (16 = no restart) |
| `arpHumanize` | 0…100 % | 0 | Late timing (up to 20 ms) and velocity variation |
| `arpProbability` | 0…100 % | 100 % | Chance that a step plays |

### Sequencer (global)

| ID | Range | Default | Effect |
|----|-------|---------|--------|
| `seqEnabled` | off/on | off | Master switch |
| `seqSlot` | A–D | A | Slot played by sections set to Shared |
| `seqPatternA` … `seqPatternD` | 1…128 | 1…4 | Bank pattern in each slot |
| `seqMorphSlot`, `seqMorph` | A–D, 0…100 % | B, 0 | Morph toward another slot (continuous values blend; on/off and articulation switch step by step) |
| `seqRate` | as `arpRate` | 1/16 | Step length |
| `seqSwing` | 0…100 % | 0 | Swing |
| `seqGroove` | Straight, Shuffle, Laid Back, Pulse, Drive | Straight | Timing and accent template |
| `seqHumanize` | 0…100 % | 0 | Late timing up to 20 ms |
| `seqDirection` | Forward, Reverse, Ping-Pong, Random | Forward | Playback order |
| `seqProbability` | 0…100 % | 100 % | Scales every step's probability |

### Sequencer (per section)

| Suffix | Range | Default | Effect |
|--------|-------|---------|--------|
| `seqRouting` | Off / Shared / Own Pattern | Shared | Whether and what this section follows |
| `seqPattern` | 1…128 | 5 | Pattern used with Own Pattern |
| `seqDepth` | 0…200 % | 100 % | Section-specific modulation depth |
| `seqRotate` | 0…15 steps | 0 | Section-specific step offset |

Pattern data (128 patterns × 16 steps) and the five custom arpeggiator
patterns are stored in the session state (`Patterns`), not as parameters.

## Conductor and divisi (Phase 8)

| ID | Range | Default | Effect |
|----|-------|---------|--------|
| `condSharedDynamics`, `condSharedExpression` | 0…100 % | 0 | Sections follow the master (any-channel) dynamics / expression instead of their own channel |
| `condPhrasing` | 0…100 % | 0 | Common phrase arc at each phrase start |
| `condCommonAttack` | 0…100 % | 0 | Tighter entries and attacks |
| `condPhraseEnding` | 0…100 % | 0 | Longer, tapering last release of a phrase |
| `condInterTiming` | 0…100 % | 0 | Natural stagger (violas +4, cellos +8, basses +14 ms at 100 %) |
| `condSwell` | −100…+100 | 0 | Ensemble dynamics offset (automatable hairpin) |
| `condHairpinBeats` | 0.5…32 beats | 4 | Length of the Crescendo / Diminuendo buttons |
| `condArticulationLink` | off/on | off | An articulation change applies to all sections |
| `divisiMode` | Off / By Channel / Auto Voicing | Off | See MIDI.md |
| `divisiBassOctave` | off/on | off | Auto voicing: basses an octave below |
| `<s>_balance` | −12…+6 dB | 0 | Section balance (60 % level, the rest playing strength) |
| `<s>_timingOffset` | 0…40 ms | 0 | Extra entry delay of the section |

## Mixer channel, effects and stage (Phase 9, per section)

| Suffix | Range | Default | Effect |
|--------|-------|---------|--------|
| `eqLowCut` | 20…400 Hz | 20 (off) | 12 dB/oct high-pass |
| `eqLow`, `eqMid`, `eqHigh` | ±12 dB | 0 | Low shelf 180 Hz, mid peak (Q 0.8), high shelf 6 kHz |
| `eqMidFreq` | 200…8000 Hz | 1000 | Mid peak frequency |
| `resonance` | −100…+100 % | 0 | Body resonances ±9 / ±7 dB |
| `resonanceFocus` | 0.7…1.4 × | 1 | Moves the resonances |
| `saturation`, `saturationTone` | 0…100 % | 0, 50 % | ADAA saturation, tone tilt |
| `ensembleFx` | 0…100 % | 0 | Thickening (two slowly modulated voices) |
| `widener` | 0…100 % | 0 | Decorrelated side signal (above 300 Hz, mono-safe) |
| `fxBypass`, `mute`, `solo` | off/on | off | Channel switches |
| `output` | Main, Out 2…5 | Main | Output bus (falls back to Main if the bus is off) |
| `stageWidth` | 0…150 % | layout | Image width (shown on STAGE and MIXER) |
| `depth`, `distance` | 0…100 % | layout | Stage row / distance: delay, air absorption, level, more room |
| `early` | 0…100 % | layout | Early reflections from the section's position |
| `direct` | 0…100 % | 100 % | Direct sound |
| `reverbSend` | 0…100 % | layout | Room (reverb) send |

Pan and Volume are the section's `pan` and `volume`; Section Spread is `spread`.

## Master effects (Phase 9)

| IDs | Range | Default |
|-----|-------|---------|
| `delayOn`, `delaySync`, `delayPingPong` | off/on | off, on, on |
| `delayDivision` / `delayTime` | divisions / 10…2500 ms | 1/8 / 350 ms |
| `delayFeedback`, `delayTone`, `delayMix` | 0…92 %, 0…100 %, 0…100 % | 30, 50, 20 % |
| `shaperLow`, `shaperBody`, `shaperPresence`, `shaperAir` | ±6 dB (120 Hz, 350 Hz, 3.2 kHz, 11 kHz) | 0 |
| `shaperTame` | 0…100 % | 0 (dynamic presence cut up to 6 dB) |
| `compOn`, `compThreshold`, `compRatio`, `compAttack`, `compRelease`, `compMakeup` | off/on, −40…0 dB, 1…10, 0.5…100 ms, 20…1000 ms, 0…12 dB | off, −18, 2, 20, 200, 0 |
| `limiterOn`, `limiterCeiling`, `limiterRelease` | off/on, −12…0 dB, 5…500 ms | on, −0.3, 80 |

## Reverb (Phase 10)

| ID | Range | Default |
|----|-------|---------|
| `reverbMode` | Room / Chamber / Lush Hall | Chamber |
| `reverbSize`, `reverbDiffusion`, `reverbDamping`, `reverbModulation` | 0…100 % | 50, 70, 50, 50 % |
| `reverbDecay` | 0.2…20 s | 2.2 s |
| `reverbPredelay` | 0…250 ms | 15 ms |
| `reverbWidth` | 0…150 % | 100 % |
| `reverbEarlyLate` | Early 100 … Late 100 | Balanced |
| `reverbLowCut`, `reverbHighCut` | 20…1000 Hz, 1…20 kHz | 80 Hz, 12 kHz |
| `reverbMix` | 0…100 % (50 % = dry and wet at full level) | 30 % |
| `grit` | 0…100 % | 0 |
| `gritTone` | 200 Hz…8 kHz | 1.3 kHz |
| `convLevel` | 0…100 % | 0 (needs a loaded impulse response) |

## Presets (Phase 11)

Not parameters: see docs/PRESETS.md.
