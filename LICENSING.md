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

## CFMatrix 6000 Heritage for MPC

| Component | Source | License |
|---|---|---|
| MPC integration, browser, UI and tests in `platform/mpc/` | Carlos H L Feijão / Synth Patch Vault, adapted from Matrix 6000 by Frederico Conte / Conte Audio Lab | [GPL-3.0-only](LICENSE) |
| Effects in `platform/mpc/infekt/` | Copyright © 2026 J0KERPACK, [InfeKt-FM1](https://github.com/j0kerpack/InfeKt-FM1) via [InfeKt-MPC](https://github.com/chlfeijao/InfeKt-MPC/tree/e9188e9967f976742a14067c90a69d6d398c7427) | [GPL-3.0-only](platform/mpc/infekt/LICENSE-GPL-3.0) and [upstream section 7 permission](platform/mpc/infekt/LICENSE-ADDITIONAL-PERMISSION.md) for the covered upstream files |
| MPC Plugin SDK 1.2 | Copyright © 2026 inMusic Brands, Inc. | [MIT](third_party/mpc-plugin-sdk/LICENSE) |
| SDK tooling fonts | Roboto and Titillium Web | [Roboto OFL](third_party/mpc-plugin-sdk/tools/fonts/OFL-Roboto.txt) and [Titillium Web OFL](third_party/mpc-plugin-sdk/tools/fonts/OFL-TitilliumWeb.txt) |

The MPC adaptation changes voice initialization, oscillator and filter variation, output processing and resonance compensation in the original engine. The effects adapter provides separate processing and bypass for eight effects. The MPC build does not require the FM-1 base submodule. See [the bilingual notice](AVISO-LEGAL.md).

### Synth Patch Vault Kit v1.1

The VAULT tab uses the catalog and controls headers and artwork supplied by Carlos H L Feijão / Synth Patch Vault. CFMatrix generates its native controls with its MPC skin generator. The kit's reference component templates and parameter table are omitted. The kit credits Nuked-SC55 (nukeykt) and juce-jv880 (giulioz). The [original notice](platform/mpc/vault/LICENSE-original) is retained for that reference material, including its commercial use restrictions and source distribution conditions.

### Step Sequencer

The MIDI step sequencer in `platform/mpc/CFMatrix/src/endless_seq.h` comes from CFSample-Suite, Synth Patch Vault / Carlos H L Feijão, version 1.2.0 (MIT). See [MIT terms](platform/mpc/LICENSE-ENDLESS). CFMatrix adds 16-part playback, storage, routing and controls under GPL-3.0-only.

### Catálogo do Matrix-1000

Os nomes dos programas 200–999 em `patchbook.inc` seguem o Matrix-1000 Patch Book da Oberheim fornecido pelo usuário para identificação dos timbres. O PDF e as imagens de ROM não integram os pacotes. A licença do código não concede direitos sobre esses materiais.

### CFMatrix MPC 1.0.5

A adaptação do sequenciador de CFSample inclui monitoramento MIDI em LIVE e leitura dos passos. O módulo mantém a licença MIT em `platform/mpc/LICENSE-ENDLESS`. A integração dos medidores e os gráficos criados pelo gerador do painel seguem a licença do projeto.
