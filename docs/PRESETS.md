# Preset architecture (Phase 11)

## Format and recall

- A preset sets **every** parameter: recall first resets all parameters to
  their defaults, then applies the stored values. Parameters added in later
  versions keep their defaults; unknown IDs from newer versions are ignored.
  Values are stored un-normalised (plain units, choice index, 0/1), so
  changing a parameter's range never shifts a stored value.
- User presets are XML files `*.resonapreset` in
  `<user application data>/Resona Strings/User Presets/` (`ResonaPreset`
  element: `name`, `presetVersion`, `pluginVersion`; `Parameters` with one
  `P id= value=` per parameter; `Patterns` with the 128 sequencer patterns
  that differ from their factory state and the five custom arpeggiator
  patterns). At most 500 user presets; the menu shows the count.
- Sessions store the preset name; the full state is the session itself.
- Not stored in presets: the MIDI Learn map (a controller setup, kept in the
  session) and the convolution impulse response file (kept in the session).

## Factory bank: generation plan

The 200 factory presets are generated in code (`Source/presets/FactoryPresets.cpp`)
from recipes, not hand-copied variations. Each category combines a set of
**ensemble styles** (which sections play, their sizes, stage layout, room,
tone, tuning of the model) with a set of **performance programs**
(articulations, envelopes, vibrato, legato type, arpeggiator, sequencer,
conductor). Every preset is one style x program combination:

| Category | Styles x programs | Presets |
|---|---|---|
| Classical Orchestra | Viennese Hall, Concertgebouw, Opera Pit, Baroque Strings, Romantic Grand, Scoring Stage x Sustained, Legato, Detache, Pizzicato, Tremolo | 30 |
| Chamber Ensemble | String Quartet, String Sextet, Chapel Octet, Sinfonietta, Dry Chamber x Sustain, Legato, Spiccato, Harmonics, Sul Tasto | 25 |
| Cinematic Strings | Epic Wide, Dark Thriller, Heroic Adventure, Intimate Drama, Hybrid Score, Fantasy Lush x Swell, Ostinato, Tremolo Tension, Soaring Legato, Marcato Hits | 30 |
| Expressive Legato | Solo Line, Warm Section, Portamento Romance, Glissando Noir, Expressive Hall x Molto Vibrato, Senza Vibrato, Late Vibrato, Phrased, Pressure Vibrato | 25 |
| Rhythmic Strings | Tight Studio, Driving Hall, Minimal Pulse, Folk Room x Arp Up-Down 16ths, Arp Chord Eighths, Rhythmic Bow, Hybrid Groove, Spiccato Ostinato | 20 |
| Contemporary | Pop Strings, Neo-Classical, Lo-Fi Strings, Indie Chamber x Sustain Pad, Pizz Groove, Staccato Chops, Octave Legato, Spiccato Riff | 20 |
| Ambient & Textures | Cloud Hall, Frozen Air, Spectral Mist, Far Choir, Shimmer Delay x Slow Swell, Evolving, Flautando Drift, Tremolo Haze, Harmonic Glass | 25 |
| Experimental | GRIT Chamber, Ponticello Noise, Col Legno Machine, Detuned Mass, Inverted Stage x Glitch Sequencer, GRIT Swell, Bartok Percussion, Cluster Drift, Ratchet Bursts | 25 |

Names are "Style - Program"; each preset's description combines the two.
Factory presets use the factory sequencer patterns (slots A-D = Rhythmic
Bow, Articulation Sequence, Expression Modulation, Hybrid Performance).

## Quality control

Automated (`Tests/TestPresets.cpp`, JUCE-free, runs with the unit tests):
1. 200 presets, the planned count per category, unique names, a
   description and at least one value each.
2. Every value names a parameter the generator knows, within its range.
3. No duplicates: every pair of presets differs in at least 3 parameters
   (currently the closest pair differs in 5).

Audio (`Tools/PresetQC.cpp`, built with `-DRESONA_BUILD_PRESET_QC=ON`, needs
the plugin build): every preset is loaded into the real processor, an
eight-note chord over all ranges is played for 2 s and released; a preset
fails if it produces non-finite samples, peaks above 0 dBFS, is silent, or
still sounds 4 s after the release. The ID check of the plugin side is a
`jassert` in `PresetManager::setPlain` (an unknown ID stops a debug build).

Listening review (manual, recommended before release): play each preset
with its category's typical material; adjust recipe values, not single
presets, so the bank stays consistent.
