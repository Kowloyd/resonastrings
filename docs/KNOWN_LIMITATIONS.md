# Known limitations and remaining tasks

## Not yet done

1. **macOS and Linux plugin builds have not run yet.** The JUCE plugin
   layer (processor, ~430 parameters, preset manager, 12 GUI pages) compiles
   and links with MSVC and the real JUCE 8.0.4 on Windows, so the remaining
   macOS/Linux risk is small. Still to do everywhere: GUI layout review at
   every scale (50-150 %) and host tests (see VALIDATION_CHECKLIST.md).
2. **Windows**: compiled and linked with MSVC (VS 2026) on 26 Dec 2026,
   tests pass; not yet played in a host. See docs/WINDOWS.md.
3. **Audio check of the 200 presets** (Tools/PresetQC.cpp) needs that
   build. The JUCE-free checks (count, names, ranges, no duplicates) pass.
4. **SIMD / multithreading** of the string models (docs/CPU.md).
5. **Adaptive oversampling** is not implemented (ADAA in the saturator; the
   waveguide runs at the base rate).
6. **Double-bass playability edge cases**: at 44.1 kHz notes 43 and 48 at
   mf, and at 96 kHz note 51 at ff, can leave Helmholtz motion (2 and 1 of
   114 note/dynamic cases); 48 kHz is clean. A sample-rate-independent loss
   filter design should fix this.
7. **Surround layout** is a stereo fold-down (the plugin is stereo, with
   stereo section outputs 2-5); there is no multichannel surround output.
8. **Convolution reverb**: user impulse responses only (WAV / AIFF / FLAC,
   up to 4 s); it adds 256 samples (5 ms at 48 kHz) of pre-delay. No IRs
   are shipped.
9. **MIDI clock**: most hosts do not pass MIDI clock to instruments; it is
   mainly for the standalone app. Song Position is honoured in sixteenths.
10. **Pattern editing** in the GUI is not host-undoable (patterns are not
   parameters); patterns are saved with the session and in user presets.
11. **Auto divisi** gathers chords for 20 ms (adds 20 ms of latency in that
    mode only). Violins II in auto divisi are played through the Violins II
    channel, so that channel's controllers apply to them.

## Design choices worth knowing

- The ADSR shapes the bow gesture; with Envelope Amount 0 (or Bypass) the
  natural, velocity-driven gesture plays.
- The sequencer's trigger steps do not apply on arpeggiated sections (the
  arpeggiator owns note timing); its modulation lanes still do.
- Stage Width (stage and mixer pages) is one parameter; the per-section
  Widener is a separate decorrelation effect. Section Spread is the players'
  spread within the section.
- The limiter's 1.5 ms look-ahead is a constant latency reported to the
  host, also when the limiter is off.
- Reverb Wet/Dry: 0 dry only, 50 % both at full level, 100 % wet only; the
  sections feed the reverb through their own sends.
