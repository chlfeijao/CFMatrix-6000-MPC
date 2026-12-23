# M-Vave Matrix 6000

A six-voice synthesizer for the M-VAVE FM-1, after the Oberheim Matrix-1000, Matrix-6 and Matrix-6R. Open source
(GPL-3.0), by Conte Audio Lab.

<p align="center">
  <a href="https://youtu.be/lFaIPh1DFf0"><img src="https://img.youtube.com/vi/lFaIPh1DFf0/maxresdefault.jpg" width="640" alt="Watch the Matrix 6000 film on YouTube"></a>
</p>

<p align="center">
  <img src="docs/card.png" width="240" alt="The Matrix 6000's start screen on the FM-1">
  <img src="docs/screen.png" width="240" alt="The main screen with a patch">
</p>
<p align="center">
  <a href="https://fredconte-code.github.io/matrix-6000/"><img src="docs/editor.png" width="720" alt="Open the Matrix 6000's editor page"></a>
</p>

- **The voice**: two DCOs, a 4-pole filter and a VCA per voice as the CEM3396 does them, three envelopes, two LFOs,
  two ramps, the tracking generator and the ten-slot modulation matrix.
- **Plays out of the box** on an operating system of its own that behaves as Oberheim's 1.11 does, or on your own 1.11
  OS ROM, loaded once from the page. **No Oberheim ROM comes with it.**
- **Patches**: 100 sounds of its own, and a bank of 100 places for yours.
  Patches and banks of a Matrix-1000, Matrix-6 or Matrix-6R load as `.syx` (a Matrix-6's splits and master settings
  are ignored).
- **Made to play**: an arpeggiator, a Euclidean sequencer, chord mode, MIDI over USB and Bluetooth, the originals'
  SysEx.
- **Ableton Link over Wi-Fi**: the arpeggiator and the sequencer on the session's tempo and beat.
- **A page for it**, <https://fredconte-code.github.io/matrix-6000/>: the panel as an editor that follows the FM-1, the banks, the
  ROM loader and the Wi-Fi network. Open it in Chrome or Edge, with the FM-1 on USB.

The [owner's manual](app/MANUAL.md) has every page and button.

## Install

1. Download the latest `matrix6000-X.Y.Z.fwsc` from the
   [releases](https://github.com/fredconte-code/matrix-6000/releases/latest).
2. Install it with the [FM-1 Firmware Hub](https://thefirmwarehub.com/) or any FM-1 installer. The package carries the
   update loader: to go back, install M-VAVE's firmware or another one the same way.
3. Play.

Installing another firmware may erase loaded ROMs and the patches you wrote: back your banks up on the page first.

## On the FM-1

| Button | What |
|---|---|
| Keys, PRESET | Play; choose a patch |
| SEL | The next bank; held, PRESET chooses it |
| K1-K4, SELECT, ALGO | Turn the parameters on the screen |
| EDIT | The patch: DCO 1, DCO 2, VCF, the voice, the tracking and ramps, a page a press |
| ENV, LFO | The envelopes 1 to 3, the LFOs 1 and 2 |
| FX | The modulation matrix (the instrument has no effects) |
| ARP | The arpeggiator: mode, division, octaves, gate, latch |
| SEQ, PLAY | The Euclidean sequencer and its transport |
| REC | Chord mode; held, a key sets the key |
| GLO | The octave, Ableton Link, the presets' extras, Bluetooth |
| SAVE | The patch with its arpeggio, sequence and chords: a press shows where, a second writes |

## Your own ROMs and patches

The page's ROM tab takes your own files and sends them to the FM-1 over USB, nowhere else: the OS ROM (32 KB, version
1.11 only) and the patch ROM (64 KB), whose banks 2 to 9 follow the firmware's two. Remove goes back to what it came
with. Patch files (`.syx`) load into banks 0 and 1 from the page.

## Build

```sh
git clone --recursive https://github.com/fredconte-code/matrix-6000
cd matrix-6000
sh tests/run_tests.sh                       # the panel, the simulator, the page (cc, node, python3, uv)
base/tools/setup_toolchain.sh --only jieli,ac79-sdk,python   # once: fm1-base's pinned toolchain
./build.sh                                  # app/build/matrix6000.fwsc
./build.sh --release 1.0.0                  # app/build/matrix6000-1.0.0.fwsc
```

The toolchain is JieLi's (Linux x86-64; on macOS it runs in Docker). Releases are built and signed on GitHub from a
`vX.Y.Z` tag (`.github/workflows/release.yml`); the page deploys from `app/web` on every push to `main`.
[app/README.md](app/README.md) has the layout and the tests.

## Credits

- The CEM3396 voice and the CV network come from the Matrix-1000 emulation of
  [Retromulator](https://github.com/reales/retromulator), by discoDSP, by way of
  [MTRX-1K](https://github.com/gprmusicproject/mtrx-1k), by GPR Music Project (both GPL-3.0).
- [fm1-base](https://github.com/charlesvestal/fm1-base), by Charles Vestal and contributors, and
  [felucca-bsp](https://github.com/hugelton/felucca-bsp), by Leo Kuroshita, run it on the FM-1.

## Licence

GPL-3.0-only ([LICENSE](LICENSE)), by Conte Audio Lab, built on fm1-base (MPL-2.0).
[LICENSING.md](LICENSING.md) says where each part comes from.

Not affiliated with Oberheim or M-VAVE. Oberheim, Matrix-1000 and Matrix-6 are their owners' trademarks, named here
only to say what this firmware plays.
