# Licensing

| Part | From | Licence |
|---|---|---|
| `app/` (our OS, the 6809 core, the screens, the ROM loader, the tools, the tests, the page) | Conte Audio Lab | GPL-3.0-only ([LICENSE](LICENSE)) |
| `app/engine/mx_cem.c`, `mx_cem.h` | ported to C from `cem3396.cpp` of [Retromulator](https://github.com/reales/retromulator), by discoDSP (George Reales), as [MTRX-1K](https://github.com/gprmusicproject/mtrx-1k) (GPR Music Project) carries it | GPL-3.0 |
| `app/engine/mx_machine.c`, `mx_machine.h`, `mx_synth.c`, `mx_synth.h`: the CV network, and the constants and timing between the board and the chip | after `matrixHardware.cpp` and `matrixMachine.cpp` of the same two projects | GPL-3.0 |
| `app/app.h`, `app/fm1.toml`, `app/words.tsv`: their layout | fm1-base's template | MPL-2.0 (base/LICENSE) |
| `app/web/panel.jpg`, `app/web/parts/` | Conte Audio Lab's drawing of the panel | GPL-3.0-only |
| `app/web/fonts/` | Roboto | SIL OFL 1.1 (`app/web/fonts/OFL.txt`) |
| `base/` (a submodule) | [fm1-base](https://github.com/charlesvestal/fm1-base), with [felucca-bsp](https://github.com/hugelton/felucca-bsp) in `base/bsp/` | MPL-2.0 and the licences in `base/LICENSING.md` |
| `.github/workflows/release.yml` | fm1-base's template | MPL-2.0 |

The firmware package (`.fwsc`) links the app with fm1-base and felucca-bsp; fm1-base's build writes every part's
licence text into it.

No Oberheim ROM is in this repository or in its packages. A ROM a player loads is their own.
