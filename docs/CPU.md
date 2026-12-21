# CPU usage and optimisation (Phase 12)

## Measured (engine only)

`resona_benchmark` (Tools/Benchmark.cpp), one core of a shared 2.3 GHz Xeon
(cloud VM, results vary about +-15 % between runs), 48 kHz, 256-sample
blocks, flush-to-zero on, scalar code. A four-note chord (C3 G3 C4 E4) in
all four sections at the default section sizes (14 / 10 / 8 / 6 players),
traditional stage with early reflections, reverb return at 30 %, limiter on.

| Quality | Sound | Reverb | Modeled strings | Core load |
|---|---|---|---|---|
| ECO | Hybrid | Lush Hall | 30 | 14.5 % |
| NORMAL | Hybrid | Lush Hall | 90 | 34.9 % |
| HIGH | Hybrid | Lush Hall | 120 | 45.6 % |
| ULTRA | Hybrid | Lush Hall | 120 | 45.9 % |
| NORMAL | Physical | Room | 90 | 22.0 % |
| idle (no notes, all modules on) | | | 0 | 1.4 % |

(HIGH and ULTRA are equal here because the default section sizes are below
HIGH's 12-strings-per-note cap; ULTRA differs with larger sections.)

Per modeled string: about 0.2 % (Physical) and 0.3-0.4 % (Hybrid) of one
core. The mixer, stage, master bus and reverb together cost about 2-4 %.

## Estimates for typical machines

A current desktop / laptop core (Apple M1-M3, recent Intel / AMD) is
roughly 1.5-2.5x faster per core than the measuring VM. Expected load of
one instance, four-note chords in all sections:

| Ensemble | Setting | Measuring VM | Typical modern core |
|---|---|---|---|
| Chamber (2-4 players / section) | HIGH, Hybrid | ~15 % | 6-10 % |
| Default orchestra (38 players) | NORMAL, Hybrid | ~35 % | 15-25 % |
| Default orchestra | HIGH / ULTRA, Hybrid | ~46 % | 20-30 % |
| Large (24 / 12 / 12 / 8) | ULTRA, Hybrid | ~70-80 % | 30-50 % |

Dense chords (8+ notes per section) scale linearly until the string budget
(48 / 128 / 256 / 512) limits the modeled performers: then each modeled
string stands for more players (thinner, never dropped notes). The
arpeggiator and sequencer reduce load (shorter notes).

## Implemented optimisations

- Adaptive voice allocation: the quality mode caps modeled strings per note
  (2 / 6 / 12 / all players) and in total (48 / 128 / 256 / 512); the
  budget is shared across sections at note-on; voice stealing beyond it.
- Inactive layers are skipped (Physical mode does not run the additive and
  noise layers; Spectral mode attenuates the waveguide work), cached
  spectral envelopes, control-rate (16-sample) gesture and expression updates.
- Recomputation thresholds for the waveguide's delay and filter settings.
- Idle sections cost nothing; a silent mixer channel skips its effects and
  stage after 0.25 s; the reverbs stop when their tail has died away.
- Reverb modulation runs at control rate (every 32 samples, interpolated).
- The saturator uses first-order antiderivative anti-aliasing (ADAA)
  instead of oversampling.

## Not done (see KNOWN_LIMITATIONS.md)

- SIMD across strings (planned 4-8 strings per instruction) and
  per-section multithreading: the largest remaining gain (estimated 2-3x).
- Adaptive oversampling: not implemented. The bow-friction nonlinearity
  runs inside a band-limited waveguide (loss filter, stiffness all-pass)
  and the saturator uses ADAA; listening tests in the plugin should decide
  whether oversampling of the bow junction is worth its cost.
