# M-Vave Matrix 6000: owner's manual

A six-voice synthesizer for the M-VAVE FM-1, after the Oberheim Matrix-1000, Matrix-6 and Matrix-6R. By Conte Audio Lab.

## 1. Getting started

Install the `.fwsc` package with the FM-1 Firmware Hub or any FM-1 installer. To go back, install M-VAVE's firmware or
another one the same way. **Installing another firmware may erase your patches and loaded ROMs: back them up first
(section 9).**

At power-on the start screen shows the boot progress, and the instrument is ready. Play the keys: they sense velocity
and pressure. The volume knob sets the level.

## 2. Banks and patches

A patch is three digits: the bank, then the patch in it. `057` is patch 57 of bank 0.

| Bank | Holds | Can be written |
|---|---|---|
| 0 FACTORY | 100 sounds of our own; the first sixteen show the instrument off | yes |
| 1 USER | 100 places for your own sounds and for packs, each a plain starting patch | yes |
| 2 to 9 | your own patch ROM's, when loaded (section 9) | no |

| To change | Do |
|---|---|
| Patch, one at a time | Turn PRESET |
| Ten at a time | On the main screen, turn ALGO |
| Bank | Tap SEL (the next one), hold SEL and turn PRESET, or turn SELECT on the main screen |

## 3. The main screen

The green display shows the patch and its name. K1 to K4 turn:

| Knob | Turns |
|---|---|
| K1 FREQ | The filter's cutoff |
| K2 RES | The filter's resonance |
| K3 ENV1 | How far envelope 1 moves the filter |
| K4 REL | Envelope 2's release, which closes the amplifier |

OCT- and OCT+ shift the keys by up to two octaves. HOME returns to the main screen from any page; pressed on the main
screen, it silences all notes.

## 4. Editing a patch

| Button | Pages (press again for the next) |
|---|---|
| EDIT | DCO 1, DCO 2, VCF, VOICE, RAMPS (with the tracking generator) |
| ENV | Envelope 1, 2, 3 |
| LFO | LFO 1, 2 |
| FX | The modulation matrix (the instrument has no effects) |

On a page, SELECT chooses the line and ALGO turns its value; K1 to K4 turn the first four lines directly.

The modulation matrix connects a source (an envelope, an LFO, a ramp, velocity, pressure and so on) to a destination
(a pitch, a pulse width, the filter, an envelope's time...) by an amount from -63 to +63, in up to ten rows.

Edits are lost on changing patch unless you save them.

## 5. Saving

1. Press SAVE. The screen shows where the patch will go.
2. Choose another place if you wish: PRESET (one), ALGO (ten), SELECT or SEL (bank).
3. Press SAVE again to write it, or HOME to leave.

From banks 2 to 9 a place in bank 0 or 1 must be chosen first. A saved patch keeps its sound and, with it, the
arpeggiator, sequencer, chords and tempo in use.

## 6. Arpeggiator, sequencer and chords

**Arpeggiator (ARP).** ARP turns it on and shows its page; pressed there, turns it off. SELECT chooses, ALGO changes:
mode (up, down, up and down, as played, random), range (1 to 4 octaves), tempo, division (1/4 to 1/32), gate, latch.

**Sequencer (SEQ, PLAY).** A Euclidean sequencer with four tracks, A to D. SEQ shows its page, PLAY starts and stops
it from anywhere. On a track, K1 sets the steps, K2 how many of them sound, K3 rotates the pattern and K4 chooses the
note. The last line is the clock: K1 tempo, K2 division, K3 gate. While it runs, a key sets its key; with the
arpeggiator on it follows the lowest note held, and in chord mode the chord's root. OCT- and OCT+ then transpose it.

**Chords (REC).** Tap REC for one-key chords, in a key and scale. K1 key, K2 scale, K3 chord, K4 voicing. Holding REC
and pressing a key sets the key.

A MIDI clock or an Ableton Link session sets the tempo when present.

## 7. Global settings (GLO)

SELECT chooses, ALGO changes, **SAVE keeps them**.

| Line | What |
|---|---|
| Octave | The keys' octave |
| Ableton Link | Tempo and beat shared over Wi-Fi (section 8) |
| Preset extras | Off: patches no longer bring their arpeggio, sequence or chords |
| Bluetooth | Bluetooth MIDI on or off |

## 8. Ableton Link

1. With the FM-1 on USB, open the page, then MASTER: search, pick your network, type its password and join. The FM-1
   uses 2.4 GHz WPA2 networks and keeps the ones you join.
2. On the FM-1, GLO: Ableton Link on, then SAVE.
3. Turn Link on in Live, or another Link app on the same network.

## 9. The editor page

Open the page in Chrome or Edge with the FM-1 connected by USB, and click NOT CONNECTED. It follows the FM-1 both ways.

- **Panel:** every parameter; click a section's blue bar for all of its settings.
- **BANKS:** the patches by name; STORE writes a patch with its extras to bank 0 or 1.
- **Files:** SAVE keeps a patch and DUMP a bank, as `.calpreset` (sound and extras) or `.syx` (sound alone); LOAD reads
  both. Patches and banks of a Matrix-1000, Matrix-6 or Matrix-6R load as `.syx`; a Matrix-6's splits and master
  settings are ignored.
- **ROM:** optional. Loads your own OS ROM (32 KB, version 1.11 only) and patch ROM (64 KB), which adds banks 2 to 9.
  Remove goes back to what the firmware came with.
- **MASTER:** tuning, vibrato and Wi-Fi.

## 10. MIDI

Over USB and Bluetooth, the FM-1 takes what a Matrix-1000 takes: notes with velocity and pressure, pitch bend, the
controllers, program change, and Oberheim's SysEx (`F0 10 06 ...`), so editors and librarians for it work.

## 11. If something is wrong

| Symptom | Try |
|---|---|
| No sound | The volume knob; HOME on the main screen; choose a patch in bank 0 |
| A note hangs | HOME on the main screen |
| The page does not connect | Use Chrome or Edge; close other programs that use MIDI |
| Ableton Link finds no one | Same network for both; on a Mac, let Live accept incoming connections |

---

M-Vave Matrix 6000 is not affiliated with Oberheim or M-VAVE. Oberheim and the Matrix names are their owners'
trademarks, named only to say what this firmware plays.
