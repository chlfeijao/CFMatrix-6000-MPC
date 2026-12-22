# M-Vave Matrix 6000: firmware for the FM-1

By Conte Audio Lab. Copyright (c) 2026 Conte Audio Lab. GPL-3.0-only.

A six-voice Oberheim Matrix-1000 for the M-VAVE FM-1. It plays on an operating system of its own, written in C to
behave as Oberheim's 1.11 does, or on the player's own 1.11 OS ROM on an emulated 6809, loaded from the page. **No
Oberheim ROM comes with it.**

Comments that name `rea.md`, `tools/emu/` or "the research repository" refer to the author's reverse-engineering notes
and reference emulator, which are not published.

## Layout

| Path | What |
|---|---|
| `app.c`, `app.h`, `fm1.toml`, `words.tsv` | The fm1-base app: the board's glue, SysEx, the flash, the build settings |
| `engine/` | Our OS (`os.c`, `os_voice.c`, `os_tables.c`), the 6809 core and board for the player's ROM, the CEM3396 voices (`mx_cem.c`, after Retromulator and MTRX-1K) and the synth on two cores |
| `ui/` | The screens, the arpeggiator, the sequencer, chord mode, Ableton Link's clock, the ROM loader, the presets |
| `presets/presets.tsv` | The presets it comes with, made into `ui/presets_data.c` by `tools/gen_presets.py` |
| `tools/` | The patch's format (`patch.py`), the OS's tables (`gen_os_tables.py`), the presets, the page's art |
| `web/` | The page: editor, banks, ROM loader, Wi-Fi |
| `host/`, `tests/`, `run_tests.sh`, `build_host.sh` | The host renderer and the tests |

## Tests

`./run_tests.sh` compiles the FM-1 units without libc, runs the panel's tests and the page's modules. With `BASE` set to
fm1-base, also the host simulator's scripts. With `MATRIX_DATA` set to a folder holding your own ROM and patch dumps
(the paths are in the script), also our OS against 1.11, step by step.

## The presets

Bank 0 is 100 sounds of Conte Audio Lab's own. Bank 1 is the player's: a starting patch in every place. Only
banks 0 and 1 can be written; a player's patch ROM adds banks 2 to 9.
