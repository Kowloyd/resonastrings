# RESONA STRINGS

Hybrid physical-modeling orchestral string ensemble: four independent sections
(Violins, Violas, Cellos, Double Basses) built on an original bowed-string
waveguide engine. C++20, JUCE, CMake. Targets AU (macOS), VST3 and Standalone on
macOS, Windows and Linux.

> **Status: all 12 phases implemented in source.** Physical model,
> spectral residual, ensemble, articulations, ADSR / vibrato / legato /
> expression MIDI, arpeggiator and performance sequencer, conductor and
> divisi, stage / mixer / effects, three-mode reverb with GRIT and a
> convolution reverb, 200 factory presets and a 500-slot user bank, and the
> 12-page GUI. The JUCE-free engine and its **104 unit tests** are compiled
> and pass (also under AddressSanitizer for the newer modules). **The JUCE
> plugin layer (processor, parameters, presets, GUI) has never been
> compiled** - that is the next step, with your approval. See
> [`docs/PROGRESS.md`](docs/PROGRESS.md) and
> [`docs/KNOWN_LIMITATIONS.md`](docs/KNOWN_LIMITATIONS.md).

## Repository layout

```
CMakeLists.txt            Build definition (plugin + JUCE-free DSP lib + tests)
Source/
  dsp/                    JUCE-free DSP building blocks
    DspMath.h             helpers, smoothers, RNG, DC blocker, safety clip
    FractionalDelay.h     Lagrange-interpolated delay line
    Biquad.h              TDF-II biquad
    BodyResonator.*       modal instrument-body filter
    BowedString.*         waveguide string + stick-slip bow junction + intonation servo
    SpectralResidual.*    additive harmonic layer, noise layers, attack/release residuals
  engine/                 JUCE-free instrument engine
    EngineTypes.h         parameter snapshots, MIDI channel state
    SectionDefinitions.*  ranges, body modes and defaults per section
    StringVoice.*         one performer's note: bow gesture, dynamics, entry/release timing, seat
    EnsembleModel.*       performer personalities, Tight/Natural/Loose, quality caps and budgets
    Articulation.*        19 articulations, availability, settings, keyswitch layouts
    BowGesture.*          articulations as physical bow / finger / pluck gestures
    SectionEngine.*       performer groups, voice pool, Violins I/II, stereo body, mixer channel
    Conductor.*           shared dynamics / expression, phrasing, hairpins, timing, balance
    ResonaEngine.*        top level: MIDI, router, conductor, sections, mixer, reverb, master
  perf/                   JUCE-free arpeggiator, 16-step sequencer, clock, note router, divisi
  mix/                    JUCE-free section strips (effects + stage), master bus, reverb, convolution
  presets/                JUCE-free factory preset recipes (200 presets)
  params/                 parameter IDs (JUCE-free), JUCE layout + lock-free readers
  plugin/                 AudioProcessor, AudioProcessorEditor, PresetManager
  gui/                    look-and-feel, wood frame, 12 pages, preset bar
Tests/                    104 unit tests (no JUCE needed)
Tools/                    CPU benchmark (JUCE-free), preset audio QC (JUCE, optional)
docs/                     plan, progress, parameters, MIDI, presets, CPU, limitations
```

The sound engine (`Source/dsp`, `Source/engine`) never includes JUCE. The
plugin layer only translates host MIDI and parameters into engine calls. That
keeps every engine testable and replaceable on its own.

## Creating the Git repository

```bash
cd resona-strings
git init
git submodule add https://github.com/juce-framework/JUCE.git external/JUCE
git -C external/JUCE checkout 8.0.4
git add .
git commit -m "RESONA STRINGS: Phase 1-2 source"
# then, e.g. with the GitHub CLI:
gh repo create resona-strings --private --source . --push
```

Using JUCE as a submodule pins the exact framework version. Without the
submodule, CMake downloads JUCE (tag `RESONA_JUCE_TAG`, default `8.0.4`) at
configure time.

Note: this repo deliberately contains **no CI workflow**, so pushing it does
not start any GitHub Actions runs.

## Building (only when you decide to)

Requirements: CMake 3.22+, a C++20 compiler (Xcode 14+, Visual Studio 2022,
GCC 11+ / Clang 14+). On Linux, JUCE also needs the usual development packages
(ALSA, X11, Freetype, WebKit is disabled):
`libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libfreetype6-dev libfontconfig1-dev`.

### DSP unit tests only (fast, no JUCE, no plugin)

```bash
cmake -S . -B build-tests -DRESONA_BUILD_PLUGIN=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure
./build-tests/resona_tests "Reverb"     # only tests whose name contains "Reverb"
./build-tests/resona_benchmark          # CPU measurements (see docs/CPU.md)
```

### Preset audio check (optional, needs the plugin build)

```bash
cmake -S . -B build -DRESONA_BUILD_PRESET_QC=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build --target ResonaPresetQC
./build/ResonaPresetQC_artefacts/Release/Resona\ Preset\ QC
```

### macOS (AU, VST3, Standalone; universal binary)

Quick way: `./build_macos.sh --tests --auval` (details and troubleshooting in
[`docs/MACOS.md`](docs/MACOS.md)). Manual:

```bash
cmake -S . -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build --config Release --target ResonaStrings_All
```

Plugins appear under `build/ResonaStrings_artefacts/Release/`. Copy
`AU/Resona Strings.component` to `~/Library/Audio/Plug-Ins/Components/` and
`VST3/Resona Strings.vst3` to `~/Library/Audio/Plug-Ins/VST3/`. For Logic Pro
validate with `auval -v aumu RsSt Rsna`.

### Windows (VST3, Standalone)

Quick way (PowerShell): `.\build_windows.ps1 -Tests -Install` (details and
troubleshooting in [`docs/WINDOWS.md`](docs/WINDOWS.md)). Manual:

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target ResonaStrings_All
```

Copy `build\ResonaStrings_artefacts\Release\VST3\Resona Strings.vst3` to
`C:\Program Files\Common Files\VST3\`.

### Linux (VST3, Standalone)

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target ResonaStrings_All -j
```

Copy the `.vst3` bundle to `~/.vst3/`.

## Playing it

- One MIDI keyboard plays all four sections; each section only sounds inside
  its natural range, so a low note gets basses (and cellos), a high one violins.
- **Dynamics** (pp to ff) come from the Mod Wheel by default (switchable to
  Velocity or Breath CC2). Dynamics change bow speed, pressure and contact
  point, so the tone changes, not just the level. Velocity shapes the attack.
- CC11 is Expression (level). Pitch bend range is adjustable.
- Give a section its own MIDI channel to play separate parts (divisi
  groundwork).
- Each section's ENGINE selector picks Physical, Hybrid (default) or
  Spectral; the PHYSICAL page holds every bow, string and residual control
  for the selected section.
- The ENSEMBLE page sets players, ensemble behaviour and spread per section,
  the quality (CPU) mode, and the Violins I / II division.
- Articulations: keyswitches C-1 … F#0 (MIDI notes 0–18) by default, CC 32,
  or the ARTICULATION page, which also holds spiccato, legato, tremolo and
  trill settings and the keyswitch map.
- PERFORMANCE / ADSR: vibrato, legato types and glides, expression routing;
  one envelope per section shaping the bow (not just the level).
- ARPEGGIATOR / SEQUENCER: 9 arpeggiator modes (global, independent or
  selective routing) and the 16-step performance sequencer (Trigger,
  Modulation, Hybrid; slots A-D over 128 patterns). They follow the host
  tempo and transport, an internal tempo or MIDI clock.
- CONDUCTOR: shared dynamics and expression, phrasing, phrase endings,
  crescendo / diminuendo gestures, articulation link, section balance and
  timing, and divisi (by channel 1-5, or automatic voicing of chords).
- STAGE / MIXER / REVERB: drag the sections on the stage or pick a layout;
  per-section effects, mute / solo / outputs 2-5; master delay, spectral
  shaper, compressor, limiter; Room / Chamber / Lush Hall reverb with GRIT
  and GRIT TONE, a convolution reverb for your own impulse responses, and a
  reverb send per section.
- Presets: the bar in the header browses 200 factory presets in 8
  categories and your user presets (Save, Rename, Delete).
