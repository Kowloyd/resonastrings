# Manual validation checklist (Phases 1–5)

Run these after the first approved build. Tick each in a test log with
host name/version, OS, sample rate and buffer size.

## Hosts and formats
- [ ] macOS: `auval -v aumu RsSt Rsna` passes; loads in Logic Pro
- [ ] VST3 loads in at least two hosts (e.g. Reaper, Cubase/Bitwig) on each OS
- [ ] Standalone opens, selects MIDI input and audio device

## Sound and MIDI
- [ ] Held note in each section sounds in tune (tuner within ±10 cents at mf)
- [ ] Mod wheel sweep pp→ff: level and brightness rise smoothly, no zipper noise
- [ ] Velocity changes attack bite; with Dynamics Source = Velocity also the level
- [ ] Note-off: bow lift + natural ring-out, no click
- [ ] Fast repeated notes on one key re-bow without clicks
- [ ] 24-note cluster: voice stealing without clicks or dropouts
- [ ] Pitch bend ±range, smooth; CC11 fades smoothly
- [ ] Section MIDI channels: separate parts on channels 1–4 play only their sections
- [ ] Section off while notes are held: notes fade naturally; on again: new notes play
- [ ] Extreme knob settings (pressure/speed/rosin 0 and 100 %, position 9 and 12 %): no blow-ups, output never exceeds 0 dBFS

## Spectral residual (Phase 3)
- [ ] Switching Physical / Hybrid / Spectral while a chord is held: no clicks
- [ ] Spectral mode, Physical Blend 0→100 %: smooth balance, steady level
- [ ] Residual Mix, Bow Noise Layer, Density, Morph audibly change the noise colour, not just level
- [ ] Attack / Release Residual audible on short repeated notes
- [ ] Body Layer: noise takes on the body colour of each section
- [ ] PHYSICAL page: section buttons switch sections; every knob changes the sound

## Ensemble (Phase 4)
- [ ] Players 1 vs full: a solo player sounds like one instrument, the full section like a section (no chorus character)
- [ ] Tight / Natural / Loose audibly differ in intonation and entry spread
- [ ] Timing Variation 0 %: entries exactly together; 100 %: clearly staggered but musical
- [ ] Spread 0 % vs 100 %: narrow vs wide section image
- [ ] Violins I / II: channel 2 notes come from the right of Violins I
- [ ] Very short notes (staccato-like key taps) at Loose: no hanging notes
- [ ] ENSEMBLE page string meter follows playing; ECO/NORMAL/HIGH/ULTRA change CPU load in the host meter
- [ ] Large chords at ULTRA: notes thin out under load but none are dropped

## Articulations (Phase 5)
- [ ] Every articulation button / keyswitch / CC value selects the expected articulation; the backlit button follows keyswitches
- [ ] Legato lines connect without gaps; chords stay chords with Auto Legato off
- [ ] Spiccato runs at 8–12 notes/s sound bounced and lively; Length, Bounce, Attack, Release, Humanize, Variation audibly act
- [ ] Pizzicato / Bartók / col legno: natural ring-out; note-off damps pizzicato
- [ ] Measured tremolo locks to the host tempo for each division
- [ ] Harmonics sound the written pitch; trills alternate at the set interval and rate
- [ ] Switching tasto ↔ ponticello / tremolo on held notes is click-free
- [ ] Changing articulation while notes are held does not leave hanging notes
- [ ] Basses: Trill and Flutter Bow are unavailable

## Expression (Phase 6)
- [ ] ADSR page: changing one section's envelope does not affect the others; Reset restores defaults; the graphic follows the knobs and automation
- [ ] Slow attack swells the bow in; sustain lowers the held level; long release rings out; Amount 0 / Bypass = natural gesture
- [ ] Vibrato depth and rate match the knobs; delay keeps the note start straight; spread makes the section shimmer
- [ ] Legato types: Natural, Expressive, Portamento and Glissando differ audibly; glissando time follows the knob; large intervals land in tune
- [ ] CC74 brightens; aftertouch follows the selected target; polyphonic aftertouch affects only its note
- [ ] MPE controller (e.g. Roli, Linnstrument, Osmose): per-note bend, timbre and pressure; master bend and pedal apply to all
- [ ] CC64: held notes ring until the pedal lifts; no hanging notes after transport stop
- [ ] MIDI Learn: map, move, save session, reopen — mapping restored; Clear removes it

## Arpeggiator and sequencer (Phase 7)
- [ ] Every arp mode and rate (incl. triplets / dotted) in time with the host at 60, 120, 180 BPM
- [ ] Global, Independent (e.g. violins Up/Down 1/16, cellos Down 1/8, others sustaining) and Selective routing
- [ ] Latch / Hold; releasing keys stops the arpeggio; no hanging notes when switching modes, routing or rate while playing
- [ ] Host: stop transport during an arpeggio and a sequence — silence within the release; loop a region — no stuck or doubled notes
- [ ] MIDI clock (standalone): Start / Stop / Continue, tempo follows the clock
- [ ] Sequencer slots A–D, Trigger / Modulation / Hybrid; morph; per-section Off / Shared / Own, depth, offset
- [ ] Step editor: on/off, skip, all lanes, articulation menu, Randomize / Clear / Factory / Copy / Paste; playhead follows
- [ ] Save session, reopen: patterns and custom arp patterns restored
- [ ] Arpeggiator + sequencer on the same section: no extra notes, modulation applies

## Conductor and divisi (Phase 8)
- [ ] Shared dynamics: sections on their own channels follow the master mod wheel
- [ ] Crescendo / Diminuendo buttons follow the hairpin length at different tempos; Swell automates smoothly
- [ ] Phrase endings, phrasing, common attack, inter-section timing are audible but natural
- [ ] Divisi By Channel (1-5) and Auto Voicing with chords of 1-8 notes; bass octave; no hanging notes

## Stage, mixer, effects, reverb (Phases 9-10)
- [ ] Drag sections on the stage; every layout button; Surround and Experimental sound plausible in stereo
- [ ] Mute / solo / FX bypass; outputs 2-5 in a host with multi-out instruments (routing falls back to Main when off)
- [ ] Every channel effect and master effect; delay sync at several tempos; limiter holds the ceiling; latency is compensated by the host
- [ ] Room / Chamber / Lush Hall clearly different; all reverb controls; GRIT 0/25/50/75/100 %: clean -> extreme, no clipping; GRIT TONE
- [ ] Section sends independent; convolution: load WAV / AIFF IRs (mono / stereo, 44.1-96 kHz), clear, reload a session with an IR

## Presets and GUI (Phase 11)
- [ ] Browse all 200 factory presets (menu, < >); each sounds as named
- [ ] Save, rename, delete user presets; 500 limit message; presets from an older build load
- [ ] Every page at 50 / 75 / 100 / 125 / 150 %; MAIN status lamps follow articulation, arpeggiator, sequencer, reverb mode
- [ ] Run Tools/PresetQC (all presets pass)

## Rates and buffers
- [ ] 44.1, 48, 96, 192 kHz: pitch correct and stable at each rate
- [ ] Buffer sizes 32, 64, 512, 2048 and variable block sizes (e.g. Reaper "random" in debug)

## State
- [ ] Save session, reopen: all parameters restored
- [ ] Automation of every parameter plays back correctly
- [ ] Duplicate track / copy plugin state between instances

## GUI
- [ ] 50 / 75 / 100 / 125 / 150 % sizes: everything readable and aligned
- [ ] Corner resize keeps aspect ratio; size menu follows
- [ ] Hover over knob shows value; double-click resets to default
- [ ] Activity lamp lights while a section sounds

## Windows (build_windows.ps1, docs/WINDOWS.md)
- [x] `.\build_windows.ps1 -Tests` builds and passes the 104 engine tests with MSVC (CI, VS 2026)
- [x] VST3 and Standalone build in Release x64 without errors (CI, 26 Dec 2026)
- [ ] Standalone: WASAPI device and MIDI input work, all 12 pages render at 100 % and 150 % (high-DPI)
- [ ] VST3 loads in Cubase / Reaper / Ableton Live / FL Studio / Studio One; project save and reload restores state
- [ ] Outputs 2-5 (per-section routing) appear in the host
- [ ] User presets saved to Documents\Resona Strings and reloaded
