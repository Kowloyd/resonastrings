# MIDI implementation (Phases 1–12)

| Message | Behaviour |
|---------|-----------|
| Note On | Plays in every enabled section whose range contains the note and whose channel matches. Velocity sets the attack; with Dynamics Source = Velocity it also sets the dynamic. Velocity 0 = Note Off. |
| Note Off | Bow decelerates and lifts; the string rings out with its natural decay. |
| Repeated pitch while held | Re-bows the same voice (bow change), no new voice. |
| CC1 Mod Wheel | Continuous dynamic (default source). |
| CC2 Breath | Continuous dynamic when selected as source. |
| CC11 Expression | Level, smoothed. |
| Pitch Bend | ±Bend Range semitones, per channel. |
| CC64 Sustain | Notes released while the pedal is down keep sounding until it is lifted; a note replayed under the pedal re-bows. In MPE the master channel's pedal holds every member channel. |
| CC74 Timbre | Brightness (string loss corner ±1 octave and residual colour), scaled by CC74 Brightness Amount. In MPE: per note on member channels. |
| Channel Aftertouch | Routed by Aftertouch Target: Vibrato Depth (up to 2.5 × depth), Dynamics (toward ff) or Brightness (up to +1 octave). |
| Polyphonic Aftertouch | Same target, for the named note only. |
| CC120 All Sound Off | Immediate silence. |
| CC123 All Notes Off | Releases all notes, including notes held by the pedal (the pedal state itself is unchanged). |

## Articulations

- **Keyswitches** (default C-1 … F#0, i.e. MIDI notes 0–18, below every
  section's range; editable per articulation, quick layouts from C-1, C0, C1):
  Legato, Sustain, Détaché, Tenuto, Portato, Tremolo, Staccato, Spiccato,
  Marcato, Pizzicato, Bartók Pizz, Col Legno, Sul Ponticello, Sul Tasto,
  Harmonics, Trill, Flutter Bow, Measured Trem, Unmeasured Trem. A keyswitch
  applies to every section listening on its channel and does not sound.
- **Articulation CC** (default CC 32): value × 19 / 128 selects the
  articulation in list order (0–6 Legato, 7–13 Sustain, …).
- **Legato**: an overlapping note moves the most recent held note with a
  finger change; notes within 40 ms of the previous note-on are treated as a
  chord. With Auto Legato on, sustained bowings behave the same way.
- **Short-note detection**: in sustained articulations, notes repeated faster
  than the threshold are played détaché; notes released before the threshold
  end with a crisp bow stop.
- Measured tremolo follows the host tempo.

Section ranges (sounding pitch, MIDI note numbers):

| Section | Low | High |
|---------|-----|------|
| Violins | 55 (G3) | 100 (E7) |
| Violas | 48 (C3) | 88 (E6) |
| Cellos | 36 (C2) | 81 (A5) |
| Double Basses | 28 (E1) | 67 (G4) |

Violins I / II: with `violinsDivided` on, notes on the Violins II channel
(default 2) are played by the second half of the violin players; all other
notes the violins accept go to Violins I.

Ensemble timing: a note-on starts the principal immediately; the other
players enter within the ensemble's timing window. A note-off releases each
player after their own small release delay; players who had not entered yet
still play the note's full length.

Channel state: each section with a fixed channel follows that channel's
controllers. Omni sections follow the most recent value from any channel.

## MPE (Phase 6)

With MPE on: lower zone, master channel 1, member channels 2–16. Each note
follows its own channel's pitch bend (± MPE Bend Range, default 48), CC74 and
channel pressure; the master channel's bend (± Pitch Bend Range), CC1/CC11
and pedal apply to all notes. Sections set to a fixed MIDI channel are
ignored for member channels (sections in Omni accept them).

## MIDI Learn

Right-click a knob → MIDI Learn, then move a controller. A learned controller
keeps any built-in meaning it has (CC1 still drives dynamics, for example),
so learn spare controllers. Bank select (CC0/32), CC64, CC74 and the channel
mode messages (120–127) are never learned. Note: the default Articulation CC
is 32, so it is reserved by that rule; change the Articulation CC if needed.

## Arpeggiator, sequencer and clock (Phase 7)

- Keyswitches and the sustain pedal act before the arpeggiator: keyswitches
  never get arpeggiated; notes held by the pedal stay in the arpeggio.
- Arpeggiated and triggered notes keep the channel of the key that produced
  them, so MPE per-note expression and channel routing still apply.
- **MIDI Clock** (Clock Source = MIDI Clock): 0xF8 ticks (24 per quarter),
  0xFA Start (position 0), 0xFB Continue, 0xFC Stop (ends every generated
  note; latched arpeggios are dropped), 0xF2 Song Position. Many hosts do
  not pass MIDI clock to instruments; the standalone app receives it from
  the selected MIDI input.
- Host transport: start, stop and jumps (loops, relocation) end every
  generated note and restart the patterns at the new position.

## Divisi (Phase 8)

- **Off**: every section plays the notes in its range (and on its own MIDI
  channel if set).
- **By Channel**: channel 1 Violins I, 2 Violins II (with Violins I / II
  divided; otherwise the violins), 3 Violas, 4 Cellos, 5 Double Basses.
  Each part keeps its own notes, articulation (keyswitches act per channel)
  and expression. Leave the sections' MIDI Channel at Omni in this mode.
- **Auto Voicing**: notes arriving within 20 ms form a chord, voiced from the
  top: Violins I, Violins II, Violas, Cellos, with the lowest note in the
  basses (and cellos with four notes); one note is played tutti, two notes
  split upper / lower strings. Notes a section cannot reach go to the
  nearest section that can. Bass Octave doubles the lowest note an octave
  down in the basses. Latency in this mode: 20 ms.
- Conductor Articulation Link makes a keyswitch on any channel switch all sections.
