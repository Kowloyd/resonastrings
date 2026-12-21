# RESONA STRINGS: Implementation Plan

## 0. Starting point

No existing repository: the project starts from scratch, with no prior code
or architecture to preserve. JUCE comes in as a git submodule (or through
CMake FetchContent). The spec forbids builds without explicit approval, so
every phase delivers source code, tests and a written report, and is verified
only when you approve a build.

## 1. Architecture

```
            ┌────────────────────── Plugin layer (JUCE) ─────────────────────┐
 Host MIDI ─► PluginProcessor ── param snapshot (atomics) ──┐                 │
            │      │ sample-accurate event split            │   PluginEditor  │
            └──────┼──────────────────────────────────────────┼──── (GUI) ─────┘
                   ▼                                          ▼
            ┌──────────────── ResonaEngine (no JUCE) ────────────────────────┐
            │ MIDI → [Arp] → [Sequencer] → Conductor/Divisi router            │
            │        Phase 7    Phase 7       Phase 8                         │
            │   ┌─────────────── SectionEngine ×4 ───────────────┐            │
            │   │ voices: Performer×N (Phase 4)                    │            │
            │   │   StringVoice: bow gesture, articulation (P5),   │            │
            │   │   ADSR (P6), BowedString + SpectralResidual (P3) │            │
            │   │ body resonator → section FX → pan/width → sends  │            │
            │   └──────────────────────────────────────────────────┘            │
            │ Stage/spatial (P9) → shared Reverb + GRIT (P10) → master FX     │
            └──────────────────────────────────────────────────────────────────┘
```

Principles:

1. **The DSP never sees JUCE.** `Source/dsp` and `Source/engine` are plain
   C++20 and can be unit-tested, profiled and fuzzed without a host.
2. **Audio thread rules.** All memory is allocated in `prepare()`. Parameters
   arrive as one atomic snapshot per block and are smoothed inside the engine.
   No locks, no file I/O, no logging on the audio thread. Preset loads
   (Phase 11) build a new state off-thread and hand it over through a
   lock-free FIFO, with a short crossfade.
3. **Shared processing where the physics allows.** Linear stages (body
   resonance, reverb, stage early reflections) run once per section or once
   globally instead of once per voice.
4. **Stable parameter IDs.** IDs are part of saved sessions; they are only
   ever added, never renamed. State carries a schema version for migrations.
5. **Only working controls are exposed.** A parameter is added to the layout
   in the phase that makes it audible, never earlier.

## 2. Phases, deliverables and acceptance criteria

| # | Phase | Deliverables | Acceptance criteria |
|---|-------|--------------|---------------------|
| 1 | Core architecture | CMake + JUCE, parameter system, processor, sample-accurate MIDI, state save/load, basic GUI | Loads in a host; MIDI note on/off plays; parameters automate; state restores; tests pass; no allocation in `processBlock` (checked with a malloc hook in the test build) |
| 2 | Physical modeling | Waveguide string, stick-slip bow, body filter, dynamics mapping, intonation servo | Pitch within ±4 cents across all sections, registers and dynamics; stable Helmholtz motion pp–ff; pp→ff raises level *and* brightness; free string decays; output finite at all parameter extremes |
| 3 | Spectral residual | Per-section residual engine: noise and partial-envelope layer driven by pitch, dynamics and articulation; Physical/Hybrid/Spectral mode with continuous balance | Residual follows dynamics and register; mode morph is click-free; no sample playback |
| 4 | Ensemble | `Performer` objects per section (1–24 / 12 / 12 / 8) with seeded variation in tuning, pressure, speed, vibrato, timing, timbre; Tight/Natural/Loose; Violins I/II | Measured inter-performer detune and onset spread match mode targets; CPU stays within budget at default sizes |
| 5 | Articulations | Bow-gesture models: legato, sustain, détaché, tenuto, portato, tremolo, staccato, spiccato (bounce model), marcato, pizzicato/Bartók (pluck excitation), col legno, sul pont/tasto, harmonics (node damping), trills; keyswitches, CC switching, legato/short-note detection, maps | Switching while notes are held produces no clicks; spiccato repetitions show measurable variation; per-section articulation availability enforced |
| 6 | ADSR & performance | Section ADSR that shapes the bow gesture (attack = bow acceleration/pressure ramp, sustain = held dynamic, release = bow lift + damping), curves, retrigger modes, envelope display; vibrato; legato/portamento/glide | ADSR of one section never changes another (test); legato transitions keep the string vibrating |
| 7 | Arpeggiator & sequencer | Polyphonic arp (9 modes, sync, routing global/independent/selective); 16-step performance sequencer (trigger/modulation/hybrid, 4 slots, 128 patterns) | Hanging-note tests (transport stop, mode change, latch release) pass; host-tempo sync accurate to the sample |
| 8 | Conductor & divisi | Shared dynamics/phrasing, section balance, inter-section timing, divisi router | Parts routed per section with independent articulation and expression |
| 9 | Stage & mixer | Per-section pan/width/depth/distance, early reflections, stage presets, interactive stage view; mixer (solo/mute/bypass, routing), section FX | Solo/mute logic tested; spatial changes click-free |
| 10 | Reverb | Room (short ER network), Chamber (dense FDN), Lush Hall (large modulated FDN); GRIT (saturation in the tail loop, ER density, roughness, modulation irregularity) with GRIT TONE; per-section sends | Modes measurably different (ER pattern, RT60, density); GRIT at 100% never exceeds 0 dBFS (true-peak safety); sends independent |
| 11 | Presets & GUI | Preset manager (factory + 500 user), version-safe serialization, all pages, 50–150% scaling | Round-trip every parameter; old-version presets load; every visible control is connected |
| 12 | Optimization & validation | SIMD voice processing, quality modes, adaptive performer allocation, profiling, long-run soak tests, docs | CPU targets below met on reference machines; 8-hour soak without glitches |

## 3. Key technical risks

| Risk | Impact | Mitigation |
|------|--------|-----------|
| CPU of large ensembles (up to 56 performers × polyphony) | Dropouts | Shared body/reverb; performer count tied to quality mode; SIMD (4–8 strings per instruction stream) in Phase 12; voice stealing per section |
| Bowed-string model instability at extreme pressure/position | Noise bursts | Passive friction curve (coefficient ≤ 0.98), loop gain capped below 1, non-finite detection with reset, extreme-parameter tests |
| Pitch accuracy of short loops (high violin notes, 192 kHz quality vs 44.1 kHz) | Out-of-tune top register | Filter phase-delay compensation, Lagrange interpolation; optional oversampling of the string loop in HIGH/ULTRA |
| Spectral residual without recordings | Synthetic sound | Model-driven residual first (noise shaped by bow state, attack transients); keep the interface open for licensed or self-recorded analysis data later |
| Hanging notes across arp/sequencer/transport | Stuck notes in a DAW | Single note-ownership table in the router; tests for every stop/reset path |
| Preset changes while notes are held | Clicks, inconsistent state | Off-thread state construction, crossfaded swap, deferred structural changes (ensemble size) to voice boundaries |
| AU validation (Logic) | Plugin rejected | `auval` in the manual checklist; stable 4-char codes; no dynamic bus changes |
| Similarity to commercial products | Legal | Only textbook physics (published waveguide and friction models); original GUI; no reverse engineering |

## 4. CPU budget

Measured after Phase 4 (engine only, one core of a shared 2.3 GHz Xeon,
48 kHz, scalar code): about 0.2 % per modeled string in Physical mode and
0.3–0.5 % in Hybrid/Spectral. With default section sizes and a 4-note chord
in all sections: ECO 32 strings ≈ 12–16 %, NORMAL 96 ≈ 40–45 %, HIGH/ULTRA
~150 ≈ 50–75 % of one core. The adaptive string budget keeps the worst case
bounded per quality setting. Phase 12 adds SIMD (4–8 strings per
instruction stream) and per-section threading; target: NORMAL under 15 % of
one core for the same load.

## 5. Factory presets: quality plan (Phase 11)

The 200 factory presets will not be filled with near-duplicates. Each one
needs a written purpose (style, register, articulation focus), goes through a
listening check on a reference MIDI phrase set (legato line, chords, shorts,
pp–ff swell), a loudness check (−18 LUFS short-term ±2 dB) and a CPU check per
quality mode. Categories follow the spec (30/25/30/25/20/20/25/25). If a
category cannot reach its count with distinct, useful sounds, it ships smaller
and this is documented.
