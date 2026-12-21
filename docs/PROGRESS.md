# Progress report

Build status: the **JUCE-free engine and its test suite are compiled and
pass** (51 tests, GCC, `-Wall -Wextra -Wpedantic`, no warnings). The JUCE
plugin layer (processor, parameters, GUI) is written but **not compiled yet**:
JUCE is not available in the development environment, and no plugin or
platform build has been run.

## Phase 1: core architecture

| Item | State |
|------|-------|
| CMake project, JUCE via submodule or FetchContent, AU/VST3/Standalone targets | Written |
| JUCE-free DSP/engine library `resona_dsp` + separate test executable | Compiled, tested |
| Parameter system (APVTS, 165 parameters, grouped, stable IDs) | Written |
| Lock-free parameter snapshot per block | Written |
| Sample-accurate MIDI (note on/off, CC1/CC2/CC11, CC120/123, pitch bend) | Engine tested; plugin glue written |
| Per-section MIDI channel filter and range-based routing | Tested |
| State save/restore with schema version | Written |
| GUI: wooden frame, anthracite body, MAIN, PHYSICAL, ENSEMBLE and ARTICULATION pages, 50–150 % sizes, hover values, activity lamps | Written |

Still open for Phase 1 acceptance: an automated "no allocation in the audio
callback" test (malloc hook around `ResonaEngine::render`), and the manual
checks in [`VALIDATION_CHECKLIST.md`](VALIDATION_CHECKLIST.md), which need a
plugin build.

## Phase 2: physical modeling

Implemented: waveguide string with Lagrange delay lines; stick-slip bow
junction; frequency-dependent and T60-calibrated loss; stiffness dispersion;
modal body per section; bow gesture (attack, sustain, lift, ring-out,
re-bow); voice pool with click-free stealing.

### What the first test build revealed, and the fixes

1. **Tuning.** A sticking bow shortens the effective loop, so bowed notes ran
   sharp (up to +12 cents in the violin top register). Part of the measured
   error also came from a biased pitch estimator (autocorrelation peak
   interpolation on short periods), which was replaced by a phase-based
   estimator accurate to a fraction of a cent.
   *Fix:* a feed-forward loop-length correction plus an **intonation servo**
   ("the player's ear"): the fundamental's period is measured from zero
   crossings of a band-passed output and the loop is slowly rescaled
   (τ ≈ 0.1 s, limited to ±60 cents, frozen when the bow is lifted).
   Result: sustained notes within a few tenths of a cent; worst measured case
   in the playing range 4.4 cents (bass open E at 44.1 kHz).
2. **Stability ("playability").** At ff and on the lowest notes the string
   could leave Helmholtz motion (octave flips, whistling, choked notes), as
   real strings do outside the Schelleng bow-force window.
   *Fixes:* the friction curve is normalised to bow speed and contact point
   (a faster bow needs proportionally more force); low strings get a longer
   free decay (less loss per period, as on real instruments); in-loop rosin
   jitter was reduced (it randomised the slip timing on long strings); the
   bow-position knob is limited to the measured reliable window (9–12 %);
   each section has its own **bow response** (pressure at pp, pressure range
   to ff, movement toward the bridge), found by an automated search over every
   section × register × dynamic at 44.1, 48 and 96 kHz.
3. **Timbre vs. dynamics.** After normalisation ff was no longer brighter
   than pp. *Fix:* bow-force-dependent **corner rounding** (Cremer): more bow
   force keeps the Helmholtz corner sharper, modelled as a bow-load-dependent
   loss corner frequency. ff is now about 1.4× brighter than pp (spectral
   centroid), up to 2× with more pressure.
4. **Release.** The longer low-string decay would make released bass notes
   ring for seconds; after note-off the string is now damped like a finger
   and a resting bow would (T60 ≈ 0.8 s, scaled by instrument size). The
   Phase 6 ADSR will control this value.

## Phase 3: spectral residual

| Item | State |
|------|-------|
| `SpectralResidual` engine: additive harmonic layer (≤ 32 partials), harmonic noise bands, rosin hiss, attack and release bursts | Compiled, tested |
| Spectral envelope follows dynamics (tilt), bow position (node dips), warm↔bright morph, per-partial shimmer | Tested |
| Harmonic layer level tracks the physical string RMS (inherits its attack and decay) | Tested |
| Physical / Hybrid / Spectral modes, Residual Mix, Physical Blend, 30 ms click-free cross-fades | Tested |
| Harmonic layer phase-locked to the string (added in Phase 4, see below) | Tested |
| Body Resonance Layer: residual noise through a second body resonator per section | Compiled |
| 12 parameters per section (all spec controls of section 4.3) | Written |
| PHYSICAL page with all bow, string and residual controls per section | Written |
| Inactive layers are skipped (no CPU in Physical mode) | Measured |

Not sample playback: every layer is generated from the live bow and string
state. The spectral envelope is one function (`partialEnvelope`), so legally
sourced analysis data can replace it later without touching voice or
section code.

## Phase 4: ensemble

| Item | State |
|------|-------|
| Virtual performers: every performer is a modeled string with a fixed, seeded personality (intonation, drift, bow pressure and speed, contact point, attack, release, entry and release timing, timbre, first bow direction, seat) | Compiled, tested |
| Principal leads; others enter after (Natural ≈ 25 ms spread). A note-off before a late performer enters still lets them play the full length | Tested |
| Slow, irregular intonation drift per performer (the servo locks to each performer's own pitch) | Tested |
| TIGHT / NATURAL / LOOSE, Ensemble Tightness, Timing Variation | Tested |
| Players per section 1–24 / 1–12 / 1–12 / 1–8 (defaults 14 / 10 / 8 / 6) | Tested |
| Stereo seating: performers spread around the section pan (Section Spread) | Tested |
| Violins I / II: optional division, Violins II on their own MIDI channel and seated to the right | Tested |
| Quality ECO / NORMAL / HIGH / ULTRA: 2 / 6 / 12 / all modeled strings per note | Tested |
| Adaptive CPU management: global string budget (48 / 128 / 256 / 512); under load new notes get fewer strings, never none | Tested |
| Section level: +1.5 dB per doubling of players (fuller, not just louder) | Tested |
| ENSEMBLE page with live string meter | Written |

When fewer strings are modeled than there are players (ECO, NORMAL), each
modeled string stands for a desk of players: the modeled performers are
taken evenly across the section, and level and spread are scaled to the
full section size.

### Found and fixed while building Phase 4

- **Phase cancellation between the harmonic layer and the string.** Both
  produce the same partials; with free-running phases they added or
  cancelled by chance (Spectral mode was up to 4 dB quieter depending on bow
  direction). The harmonic layer is now **phase-locked** to the string: the
  intonation servo's zero-crossing reference sets the fundamental's phase,
  and the partials follow the measured Helmholtz phase pattern (alternating
  for down-bow, aligned for up-bow, with a smooth 10 ms transition at bow
  changes). The Physical Blend is now a linear cross-fade and holds its level
  within ±2 dB for both bow directions (test).
- **Low strings at pp** took up to ~2 s to settle in pitch; the intonation
  servo's time constant was shortened to 50 ms. (For vibrato in Phase 6, the
  servo must track the mean pitch only.)
- **CPU:** performer drift moved every string's pitch by tiny amounts each
  control block, forcing oscillator, filter and waveguide recomputation;
  changes below audibility (0.02 cents; 0.5 % for the wide noise bands) are
  now skipped, and oscillator coefficients use angle-addition recursion
  (about 18 % faster overall).

## Phase 5: articulations

All 19 articulations of the spec are **physical gestures** applied to the
waveguide (bow speed, force, contact, contact point, finger, excitation), not
envelopes on a sound. Test: every articulation available in every section
sounds, stays below 0 dBFS and ends without hanging voices.

| Articulation | Model |
|---|---|
| Legato | finger change on the sounding string, no new bow stroke (pitch glide, brief bow ease, finger click in the residual); 40 ms chord window keeps chords intact |
| Sustain, Détaché, Tenuto, Portato, Marcato | bow gestures: attack speed, accent (force + speed) and its decay, louré lean (portato), release speed; détaché/marcato stop crisply |
| Tremolo, Measured, Unmeasured, Flutter bow | bow direction changes at the stroke rate with speed following each stroke; free rate, host-tempo divisions (1/8 … 1/32, triplets), as-fast-as-possible with individual rates, light irregular flutter near the fingerboard |
| Staccato | on-string stroke; the stopped bow rests on (damps) the string, then lifts |
| **Spiccato** | the bow lands and bounces: 20–150 ms contact with a force and speed pulse (Intensity, Length, Attack sharpness), optional rebound (Bow Bounce), free ring-out (Release), per-note randomness (Humanize) and slow drift across repetitions (Performance Variation); alternating bow direction |
| Pizzicato | pluck pulse into the string at the fingerboard end; the string rings; note-off = finger damping |
| Bartók pizzicato | stronger pluck plus a second, very sharp pulse when the string snaps against the fingerboard |
| Col legno | very short strike of the stick, woody impact, quick damping |
| Sul ponticello / Sul tasto | contact point at the edges of the stable window, much brighter / darker loop, lighter bow, residual colour; ponticello measured 3× brighter than tasto |
| Harmonics | **real finger touch**: the neck side of the waveguide is split by a light dashpot at the octave node; the fundamental and odd partials die out and the written note sounds (measured in tune within ±1–2 cents) |
| Trill | the finger alternates between the note and the upper half/whole step at the trill rate, with finger clicks |

Selection: per-section articulation parameter, GUI (backlit buttons show the
playing articulation, keyswitches included), **keyswitches** (a note per
articulation, three quick layouts from C-1, C0, C1), **articulation CC**
(value range split over the list), **automatic legato** (optional, for
monophonic lines), **short-note detection** (fast repetitions become détaché;
very short sustained notes end crisply), live switching of colour and bowing
motion on held notes (click-free, tested). Basses do not offer trills or
flutter bow.

### Found and fixed while building Phase 5

- **NaN from rounding.** `sin(pi * x)` can return a tiny negative value near
  x = 1 (float pi is slightly larger than pi); `pow()` of it is NaN, which
  silenced a measured-tremolo performer at a particular stroke phase. All
  half-sine shapes are now clamped, and the waveguide sanitises non-finite
  control input as a second line of defence.
- **Auto legato vs chords.** Enabled by default, it would have merged
  overlapping notes of sustained chords into a line. It is now off by
  default (the Legato articulation always connects).
- **Harmonics needed the right geometry** (the finger's share of the neck
  loop) and a light touch (strength ≈ 0.3); a firm touch damps the harmonic too.
- **Section level test** used too short a window: detuned performers beat
  slowly; averaged over 4 s the level matches the design (+5.7 dB for 14
  players vs 1).

### Not yet in Phase 5

Sequencer-driven articulation changes come with the Performance Sequencer
(Phase 7). The MAIN page shows the articulation in Phase 11 (final GUI); for
now it is selected and displayed on the ARTICULATION page. Portamento,
glissando and expressive legato types are Phase 6.

## Phase 6: ADSR, vibrato, legato and expression

- **Section ADSR** (one per section, independent): shapes the bow gesture —
  attack blends the natural velocity-driven attack toward the envelope attack
  by Envelope Amount; decay and sustain set the held bow level (with velocity
  sensitivity); release sets the bow deceleration and the ring-out after the
  note-off. Curves −1…+1, Legato Continue/Retrigger, Retrigger From
  Current/From Zero, Bypass. Plucked notes use the release for their damping.
- **Vibrato** per section with per-performer personality: rate, depth, delay,
  attack, irregularity, pitch drift, timbre vibrato (pressure and brightness
  follow the pitch), ensemble spread. The intonation servo follows the
  vibrato centre (slower time constant while vibrato is active), so the
  vibrato stays centred on the note.
- **Legato types**: Natural, Expressive (dip and swell of the bow),
  Portamento (exponential slide), Glissando (linear slide over the set time);
  steps above 5 semitones cross strings; ensemble glide spread, glide timbre
  and bow-change probability.
- **Expression MIDI**: CC74 brightness, channel and polyphonic aftertouch
  with a selectable target, MPE lower zone with per-note bend / timbre /
  pressure, CC64 sustain pedal, **MIDI Learn** (right-click a knob) saved
  with the session.
- **GUI**: tab row with six pages — MAIN, PERFORMANCE (vibrato, legato and
  glide per section, global expression), ARTICULATION, **ADSR** (four
  envelope modules, each with a live envelope graphic and Reset), PHYSICAL,
  ENSEMBLE.
- **Tests**: 16 new (67 in total, all passing): ADSR independence between
  sections, attack / sustain / release effect, Amount 0; vibrato depth, rate,
  centring, delay and ensemble spread; glissando and portamento timing and
  landing pitch, cross-string legato; CC74; aftertouch targets; polyphonic
  aftertouch; MPE per-note and master bend; sustain pedal.

Measured (48 kHz, cello D3, one player): slow attack (1.5 s) −16.7 dB at
0.1–0.3 s vs a fast one, identical once settled; sustain 30 % −10.5 dB;
vibrato depth 15 / 30 ct → 29.4 / 58.9 ct peak-to-peak at 5.50 Hz, mean
+0.3 ct; glissando 600 ms half way at 0.32 s, arrived at 0.62 s; all legato
types land within 0.1 ct; CC74 0→127 centroid 6.0 → 10.3 harmonics;
aftertouch → Dynamics +9.7 dB; MPE bend +1 st = 100.2 ct.

### Found and fixed while building Phase 6

- **Envelope ignored on a voice's first note.** A voice only learned its
  section's parameters when it first rendered, so the first note on each
  voice used the default ADSR attack. Voices are now bound to their section's
  parameters at prepare time.
- **Vibrato broke the raw-model tests** (they measure pitch and spectrum):
  those tests now switch vibrato off; vibrato has its own tests.
- **Double-bass bow response.** A full semitone scan (instead of the earlier
  search grid) found 7 of 114 note/dynamic cases outside Helmholtz motion.
  A new search gave pressure base / range 0.55 / 0.20: 0 of 114 unstable at
  48 kHz. **Remaining edge cases:** at 44.1 kHz notes 43 and 48 at mf, and at
  96 kHz note 51 at ff (2 and 1 of 114). They will be revisited with the
  sample-rate-independent loss filter in Phase 12.
- **Harmonics seemed weak.** The cause was the measurement (a fixed DFT bin
  over a long window) plus +4.5 ct of sharpness. The servo now aims at the
  sounding harmonic and stiffness is zero while the finger touches: harmonics
  are within ±0.01 ct, with the fundamental suppressed ≈ 500×.

### Not yet in Phase 6

The ADSR and PERFORMANCE pages and MIDI Learn are written but, like all the
JUCE code, not yet compiled (JUCE is not available in this environment).

## Phase 7: arpeggiator and performance sequencer

New JUCE-free layer `Source/perf/` between MIDI input and the sections:

- **Clock** (`PerformanceClock`): Internal tempo, Host (locked to the host's
  position while it plays; free-running at the host tempo when stopped) or
  MIDI Clock (24 ppq, Start / Stop / Continue / Song Position, tempo from the
  tick spacing). A free-running clock starts with the first note after
  silence, so the first step plays with the note.
- **Arpeggiator**: Up, Down, Up/Down, Down/Up, Order Played, Random (never
  the same note twice), Chord, As Played (key presses in order, repeats
  kept), Custom (16-step pattern of chord degrees with octave, accent, tie).
  Rate 1/2 … 1/32 with triplets and dotted values, octaves, gate, note
  length (overlap), swing, fixed or played velocity, accent, latch, hold,
  retrigger, direction, pattern length, humanize, probability.
  **Routing**: Global (one arpeggio, each section plays the notes in its
  range), Independent (each section its own settings, e.g. violins Up/Down
  1/16, cellos Down 1/8, the others sustaining), Selective (global settings,
  chosen sections). Articulation and expression of the sections are kept.
- **Performance sequencer**: 16 steps, Trigger (re-bows the held notes),
  Modulation (the note sustains; bow pressure, speed, expression, vibrato,
  pitch, articulation and ensemble spread change per step) and Hybrid.
  Per step: on/off, skip, velocity, gate, pressure, speed, expression,
  vibrato, articulation, pitch, probability, spread, ratchet 1–4. Swing,
  groove (Straight, Shuffle, Laid Back, Pulse, Drive), humanize, direction
  (Forward, Reverse, Ping-Pong, Random), global probability, pattern length
  1–16, pattern morph between two slots. **128 pattern slots**; slots A–D
  point into the bank (factory patterns 1–4: Rhythmic Bow, Articulation
  Sequence, Expression Modulation, Hybrid Performance; 5–128 start neutral).
  Per section: Off / Shared / Own pattern, plus depth and step offset
  (section-specific deviations).
- **Arpeggiator + sequencer together**: on an arpeggiated section the
  arpeggiator owns note timing and the sequencer only modulates, so the two
  never send conflicting notes.
- **Note ownership**: the router tracks every generated note per section. A
  mode or routing change, transport start / stop / jump, MIDI Stop, latch
  release or All Notes Off ends every generated note at once (stale queued
  events are discarded), and held keys continue as sustained notes when a
  section leaves arpeggio / trigger mode. Every step and note lands on its
  exact sample.
- **Plugin**: about 113 new parameters, sequencer patterns and the five
  custom arpeggiator patterns saved in the session (only patterns that
  differ from their factory state), MIDI clock input, host transport.
- **GUI**: ARPEGGIATOR page (routing, clock, master and section switches,
  global and per-section settings, custom-pattern grid) and SEQUENCER page
  (slots A–D, morph, playback, section routing and deviations, 16-step
  editor with on/off and skip rows, 11 parameter lanes, playhead, Randomize,
  Clear, Factory, Copy / Paste).
- **Tests**: 18 new (85 in total, all passing): every arpeggiator mode,
  latch / hold / probability; step timing to the sample (internal, host
  grid, triplets, swing, MIDI clock); note-off behaviour; mode changes;
  transport stop / loop / All Notes Off; the three routings; sequencer
  Trigger / Modulation / Hybrid; arp + sequencer interaction; skip, reverse,
  ping-pong, rotation, depth, own pattern, morph, probability; a 60-second
  random stress test (≈ 9,700 note events, nothing left sounding); and two
  tests through the real engine (arp strokes, expression swell +3.9 dB).

Demo: `resona-phase7-arp-sequencer.wav` (global arpeggio; independent
sections; Rhythmic Bow and Hybrid patterns; expression and articulation
sequences).

### Limits in Phase 7

- Pattern edits in the GUI are not host-undoable and are saved with the
  session (not as automation). Presets (Phase 11) will include them.
- On the host grid a note played between steps waits for the next step
  (quantised start); in free time the first step plays with the note.
- Global routing: one arpeggio for all sections; notes outside a section's
  range are rests for that section.


## Phase 8: conductor and divisi

- `engine/Conductor`: **shared dynamics / expression** (sections blend from
  their own channel toward the master controllers), **coordinated
  phrasing** (one phrase arc for all sections: a brief settle and a swell to
  ~0.6 s), **phrase endings** (the last release of a phrase is longer and
  tapers), **crescendo / diminuendo** gestures over a tempo-synced length
  plus an automatable **swell**, **common attack** (tighter entries and
  attacks), **inter-section timing** (natural stagger of lower / farther
  sections plus a per-section delay), **section balance** (level and
  playing strength), **articulation link** (one change, every section).
- **Divisi** in the router: Off (by range / section channel), By Channel (1
  Violins I, 2 Violins II, 3 Violas, 4 Cellos, 5 Basses), Auto Voicing
  (chords voiced top to bottom over the parts, out-of-range notes moved to
  the nearest section, optional bass octave doubling; 20 ms gather window).
- CONDUCTOR page. Tests: shared dynamics +15.8 dB, swell +5.7 / -9.4 dB,
  balance -12 dB -> -10.7 dB, crescendo +5.0 dB over 4 beats, section delay
  measured +26 ms for 30 ms (threshold onset), common attack, phrase ending
  +34 dB tail, phrase arc, articulation link, divisi (voicing, Violins II,
  bass octave, 20 ms latency, channels, short notes).

## Phase 9: stage, mixer and effects

- `mix/SectionStrip` per section: EQ (low cut, low shelf, mid peak, high
  shelf), resonance shaper (the section's body resonances, focus),
  saturation (ADAA, tone tilt), ensemble thickening, widener
  (decorrelation), FX bypass; stage: image width, depth and distance
  (arrival delay, air absorption, level), early reflections from the
  section's position (image sources in a 24 m hall), direct level, room
  send; mute / solo; output routing to the main or section outputs 2-5.
- `mix/MasterBus`: tempo-synced / free ping-pong delay, spectral shaper (4
  bands + dynamic presence "tame"), RMS compressor with soft knee,
  look-ahead limiter (constant 1.5 ms latency).
- Stage layouts: Traditional Symphony, Modern Orchestra, Chamber Ensemble,
  Wide Cinematic, Surround Layout (stereo fold), Experimental Stage; manual
  placement by dragging on the STAGE page. MIXER page with meters.
- Engine defaults are neutral (existing tests unchanged); the plugin's
  parameter defaults place the sections on a traditional stage.

## Phase 10: reverb with GRIT

- `mix/Reverb`: Room (8 short lines, dense close reflections, almost no
  modulation), Chamber (8 longer lines, rich diffused early cluster, 4
  diffusers, warm tail), Lush Hall (16 long lines, 6 diffusers, slow
  multi-rate and random modulation, sparse late reflections, wide output).
  Controls: mode, size, decay, pre-delay, diffusion, damping, width,
  early / late, modulation, low / high cut, wet / dry.
- **GRIT**: band-focused saturation inside the feedback network, extra
  early-reflection density, tail distortion, spectral roughness, irregular
  modulation, grainier diffusion; **GRIT TONE** 200 Hz-8 kHz. Bounded and
  level compensated: 0-100 % changes the level by under 1 dB.
- `mix/Convolution`: uniformly partitioned FFT convolution for user impulse
  responses, lock-free kernel swap; level on the REVERB page.
- Section sends are independent; all share the reverbs.
- Tests: mode structure (early centre 43 / 47 / 59 ms, early density
  140 / 84 / 23, warmer chamber tail, decay holds in every mode), GRIT
  (3rd-harmonic ratio 0.0001 -> 0.019, level within 1 dB, no clipping),
  GRIT TONE moves the region, sends, mode switching while playing,
  convolution exact to 2e-7.

## Phase 11: presets and GUI

- 200 factory presets generated from recipes (docs/PRESETS.md), QC tests
  (counts, names, ranges, minimum 5 differing parameters between any two).
- User bank (500), Save / Rename / Delete / Init, version-safe recall,
  preset bar in the header; preset audio QC tool (plugin build).
- GUI: 12 pages (MAIN, PERFORMANCE, ARTICULATION, ADSR, ARPEGGIATOR,
  SEQUENCER, CONDUCTOR, PHYSICAL, ENSEMBLE, STAGE, MIXER, REVERB), base
  size 1280 x 780 (50-150 %), MAIN page status row with each section's
  playing articulation and ARP / SEQ lamps, reverb mode and GRIT.

## Phase 12: optimisation and validation

- Idle skipping (strips, reverbs), control-rate reverb modulation,
  benchmark tool and measured CPU table (docs/CPU.md).
- 40 s stability test with every module active (finite, bounded, silent
  after release); AddressSanitizer run of the Phase 7-11 tests: clean.
- Documentation: build instructions, CPU, presets, known limitations.

### Found and fixed in Phases 8-12

- Conductor settings only reached the sections at the next render, so a
  note played right after a change missed them: applied immediately.
- Mixer channels were silent until their first settings: smoothers now
  start at their targets.
- Delay time reset ignored a tempo set before it; widener all-pass chains
  had nearly equal phase (no width) - redesigned; air absorption too weak.
- GRIT calibrated for real send levels (it was inaudible at typical levels).
- Limiter latency was one sample shorter than reported.

## Measured CPU, Phases 1-6 (engine only, one core of a shared 2.3 GHz Xeon, 48 kHz, scalar code, flush-to-zero on)

Per modeled string: **≈ 0.2 % (Physical), 0.3–0.5 % (Hybrid)**; measurements
on the shared build machine vary ±20 % between runs.

| Quality (Hybrid, default players, 4-note chord in all sections) | Strings | Core load |
|------|------|------|
| ECO | 32 | ~12–16 % |
| NORMAL | 96 | ~40–45 % |
| HIGH | 144 | ~46–73 % |
| ULTRA | 152 | ~48–75 % |

These are pre-SIMD numbers. Phase 12 targets 4–8 strings per instruction
(SIMD) and per-section threading.

## Not yet implemented (later phases)

Arpeggiator and sequencer (7), conductor and divisi (8), stage and mixer (9),
reverb with GRIT (10), presets and remaining pages (11), optimisation (12).
