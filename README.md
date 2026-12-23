# CFMatrix 6000 Heritage para Akai MPC

**v1.0.0 · Synth Patch Vault · MPC Key 61 · MPC OS 3.11**

Sintetizador de seis vozes inspirado nos Oberheim Matrix-6, Matrix-6R e Matrix-1000. A versão para MPC adapta o **Matrix 6000 de Frederico Conte (Conte Audio Lab)** e integra os efeitos do **InfeKt-FM1 de J0KERPACK**. Funciona com 100 timbres incluídos, sem exigir ROM externa.

[**Baixar o plugin para MPC**](https://raw.githubusercontent.com/chlfeijao/CFMatrix-6000-MPC/downloads-mpc-v1.0.0/CFMatrix-1.0.0-MPC.zip) · [Guia de instalação](platform/mpc/README.md) · [Todos os arquivos](https://github.com/chlfeijao/CFMatrix-6000-MPC/releases/tag/mpc-v1.0.0) · [Aviso legal / Legal disclaimer](AVISO-LEGAL.md)

![Tela inicial com seleção de timbres e controles do CFMatrix 6000](docs/CFMatrix-6000-MPC.png)

## Instalação e uso

1. Faça uma cópia dos seus projetos e da versão anterior. Descompacte o ZIP **MPC** e copie a pasta do instrumento para `VST2 Plugins` na mídia da MPC. Preserve seus bancos e ROMs em `CFMatrix`.
2. Habilite o suporte a plugins externos na MPC e abra **CFMatrix 6000**. Comece com volume baixo.
3. Toque em **FILES** e depois em **SCROLL**. Gire o rotary para mover a seleção uma linha por vez. Pressione o rotary para abrir uma pasta, um banco SYX/MID ou um timbre. **↻** atualiza as unidades, a pasta e a busca de ROMs.

O navegador segue o modelo do **CFSample Suite 1.0.0**. Um toque seleciona e outro abre. Dentro do banco, tocar em um timbre ou mover a seleção já o carrega.

Selecione o SYX ou MID, toque em **+ IMPORT BANK** e aguarde **BANK SAVED**. Abra **LIBRARY** para usar os timbres sem o arquivo original. **± FAV** adiciona ou remove o timbre selecionado de **FAVORITES**. Preserve a pasta pessoal `CFMatrix/Library` ao atualizar o plugin.

Em **FILES → ROM**, o plugin refaz a busca de `CFMatrix/ROM/OS111.bin`. A imagem compatível aparece como **OS 1.11**. Ligue OS ROM na subaba ROM depois de conferir **READY**.

Em modo **Screen**, os quatro Q-Links percorrem a lista em **1×, 1,5×, 2× e 3×**. As colunas **ROW** e **PAGE** têm a seta para cima sobre a seta para baixo. Os atalhos e o histórico continuam na tela. A pasta `CFMatrix` fica na raiz do SSD e contém `Matrix-1000`, `Matrix-6`, `User` e `ROM`. O firmware opcional compatível é o do Matrix-1000 1.11. O [guia](platform/mpc/README.md) explica os formatos e os avisos.

![Navegador SSD com pastas e bancos de exemplo, prévia do SDK](docs/CFMatrix-SSD.png)

As 22 telas incluem gráficos de envelopes e tracking, matriz de dez modulações, arpejador, acordes e sequenciador euclidiano. Vintage ajusta as diferenças entre vozes. Body, Drive e Res Comp controlam graves, saturação e compensação de ressonância. Chorus, phaser, distorção, boost, EQ, delay, reverb e shimmer têm interruptores independentes.

**Estado dos testes.** Compilado para ARM32 e ARM64. A validação do SDK e os [testes em computador](platform/mpc/TESTES-1.0.0.txt) passaram. A operação no MPC Key 61 físico ainda precisa de confirmação.

## Créditos e licenças

| Contribuição | Autoria e origem |
|---|---|
| Motor original, sistema interno e timbres | **Frederico Conte / Conte Audio Lab** · [Matrix 6000](https://github.com/fredconte-code/matrix-6000) |
| Efeitos estéreo | **J0KERPACK** · [InfeKt-FM1](https://github.com/j0kerpack/InfeKt-FM1), incorporado via [InfeKt-MPC](https://github.com/chlfeijao/InfeKt-MPC/tree/e9188e9967f976742a14067c90a69d6d398c7427) |
| Adaptação para MPC, interface e integração | **Carlos H L Feijão / Synth Patch Vault** |
| Modelo CEM3396 e circuito de controle | **George Reales / discoDSP** · [Retromulator](https://github.com/reales/retromulator), via [MTRX-1K](https://github.com/gprmusicproject/mtrx-1k) do **GPR Music Project** |
| MPC Plugin SDK 1.2 | **inMusic Brands, Inc.** · [MIT](third_party/mpc-plugin-sdk/LICENSE) |

O plugin é distribuído sob [GNU GPL v3 somente](LICENSE). Consulte o [mapa de licenças](LICENSING.md) e a [permissão adicional do InfeKt-FM1](platform/mpc/infekt/LICENSE-ADDITIONAL-PERMISSION.md). A documentação da versão para M-VAVE FM-1 está em [README-FM1.md](README-FM1.md).

## English

CFMatrix 6000 Heritage is a six-voice MPC instrument based on **Frederico Conte's Matrix 6000 (Conte Audio Lab)** with eight independently switchable effects from **J0KERPACK's InfeKt-FM1**. The built-in engine and 100 presets work without external ROMs. This release has been tested in the SDK simulator. Physical MPC Key 61 operation remains unverified. Open FILES, tap SCROLL, turn the data wheel to browse one row at a time and press it to open. The four Screen Q-Links scroll at 1×, 1.5×, 2× and 3×. Use the MPC ZIP for installation and the Fonte ZIP for corresponding source.

## Aviso legal e termo de responsabilidade — CFMatrix 6000 Heritage

**Versão 1.0.0 para MPC** · [English below](#legal-disclaimer--end-user-responsibility--cfmatrix-6000-heritage)

### 1. Arquivos proprietários

O **CFMatrix 6000 Heritage** é um instrumento virtual independente. O plugin e os pacotes MPC deste projeto **não contêm nem distribuem imagens de ROM, firmware proprietário, amostras de áudio ou bancos de fábrica da Oberheim**. Os timbres incluídos são do projeto Matrix 6000. O código e os recursos de terceiros redistribuídos sob licença estão identificados nos créditos e nas licenças do projeto.

### 2. Responsabilidade do usuário

O instrumento funciona com o motor interno e os timbres incluídos. **O uso de ROMs é opcional.** Se optar por carregar uma imagem de sistema ou de timbres, um banco SysEx/MIDI ou outro arquivo externo, você é responsável por obtê-lo e utilizá-lo legalmente, de acordo com a legislação da sua jurisdição e as licenças aplicáveis. Isso pode incluir a extração de uma unidade física de sua propriedade quando permitida por lei. A equipe do CFMatrix não fornece, hospeda ou indica links para ROMs proprietárias e não presta assistência para obtê-las.

### 3. Vínculos e marcas

Este projeto é independente e não tem afiliação, patrocínio, endosso ou aprovação da Oberheim, da inMusic Brands, Inc. (Akai Professional) ou dos demais titulares das marcas citadas. Oberheim, Matrix-6, Matrix-6R, Matrix-1000, Akai, MPC e MPC Key 61 são nomes e marcas de seus respectivos titulares. Seu uso identifica os equipamentos de referência e a compatibilidade pretendida.

### 4. Propriedade intelectual e responsabilidade

O projeto reúne trabalhos originais e adaptações de código aberto. Cada autor mantém os direitos sobre suas contribuições. Ao baixar, instalar ou usar o instrumento, você reconhece sua responsabilidade pelo uso de arquivos externos. Na medida permitida por lei, os desenvolvedores não respondem por danos, reclamações ou obrigações decorrentes da obtenção ou do uso indevido desses arquivos pelo usuário. O software é fornecido sem garantia, conforme as licenças aplicáveis, em especial as seções 15 e 16 da GNU GPL v3. Este aviso não limita direitos legais irrenunciáveis nem acrescenta restrições às licenças de software livre.

---

## Legal disclaimer & end-user responsibility — CFMatrix 6000 Heritage

**Version 1.0.0 for MPC**

### 1. Proprietary files

**CFMatrix 6000 Heritage** is an independent virtual instrument. The plugin and this project's MPC packages **do not contain or distribute Oberheim ROM images, proprietary firmware, audio samples or factory sound banks**. The included presets come from the Matrix 6000 project. The project credits and license notices identify third-party code and assets redistributed under license.

### 2. User responsibility

The instrument runs with its built-in engine and included presets. **ROMs are optional.** If you load a system ROM, patch ROM, SysEx/MIDI bank or any other external file, you are responsible for acquiring and using it lawfully under the laws of your jurisdiction and the applicable licenses. This may include dumping a hardware unit you own where permitted by law. The CFMatrix team does not supply, host, link to or assist in acquiring proprietary ROMs.

### 3. Trademarks and affiliation

This project is independent and is not affiliated with, sponsored by, endorsed by or approved by Oberheim, inMusic Brands, Inc. (Akai Professional) or the other trademark owners mentioned here. Oberheim, Matrix-6, Matrix-6R, Matrix-1000, Akai, MPC and MPC Key 61 are names and marks of their respective owners. They are used solely to identify reference instruments and intended compatibility.

### 4. Intellectual property and limitation of liability

This project combines original work with adaptations of open-source software. Each author retains the rights to their contributions. By downloading, installing or using the instrument, you acknowledge your responsibility for external files. To the extent permitted by law, the developers accept no liability for claims, damages or obligations arising from your acquisition or misuse of those files. The software is provided without warranty under the applicable licenses, particularly sections 15 and 16 of GNU GPL v3. This notice does not limit non-waivable legal rights or impose additional restrictions on free software licenses.
