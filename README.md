# CFMatrix 6000 Heritage para Akai MPC

**Pré-lançamento v1.0.5 · Synth Patch Vault · MPC Key 61 · MPC OS 3.11**

Sintetizador de seis vozes inspirado nos Oberheim Matrix-6, Matrix-6R e Matrix-1000. A versão para MPC adapta o **Matrix 6000 de Frederico Conte (Conte Audio Lab)** e integra os efeitos do **InfeKt-FM1 de J0KERPACK**. Funciona com 100 timbres incluídos, sem exigir ROM externa.

[**Baixar o plugin para MPC**](https://raw.githubusercontent.com/chlfeijao/CFMatrix-6000-MPC/downloads-mpc-v1.0.5/CFMatrix-1.0.5-MPC.zip) · [Guia de instalação](platform/mpc/README.md) · [Todos os arquivos](https://github.com/chlfeijao/CFMatrix-6000-MPC/releases/tag/mpc-v1.0.5) · [Aviso legal / Legal disclaimer](AVISO-LEGAL.md)

![Tela inicial com seleção de timbres e controles do CFMatrix 6000](docs/CFMatrix-6000-MPC.png)

## Instalação e uso

1. Faça uma cópia dos seus projetos e da versão anterior. Descompacte o ZIP **MPC** e copie a pasta do instrumento para `VST2 Plugins` na mídia da MPC. Preserve seus bancos e ROMs em `CFMatrix`.
2. Habilite o suporte a plugins externos na MPC e abra **CFMatrix 6000**. Comece com volume baixo.

A aba **VAULT** do Synth Patch Vault Kit v1.1 substitui as páginas FILES e SSD. A interface mantém as duas listas de dez linhas do kit, com as cores do CFMatrix e a logo no rodapé.

1. Faça backup da versão anterior e dos bancos antes de atualizar. Instale a pasta do plugin em `VST2 Plugins`.
2. No computador, copie os arquivos para `VST2 Plugins/Synth Patch Vault - VST - CFMatrix 6000/DATA/`. Use uma pasta por banco, por exemplo `DATA/Matrix-1000/MATRIX0.SYX`. Arquivos soltos aparecem no banco DATA.
3. Abra **VAULT** ou toque em **FILES** no painel inicial. Toque em **RECARREGAR** após alterar a pasta. Selecione o banco à esquerda e o arquivo à direita. Use o seletor de foco, as setas ou o Q-Link 13 em modo Screen.
4. Cada arquivo SYX, MID ou MIDI ocupa uma linha. Em arquivos com vários programas, use **− / +** no painel inicial para percorrer os timbres. O limite é de 2 MiB por arquivo.

## Favoritos e migração para DATA

Copie os bancos da antiga pasta `Patches` para `DATA` dentro da pasta do plugin. Copie as ROMs opcionais da antiga `CFMatrix/ROM` para `DATA/Roms`, inclusive OS111.bin. Guarde um backup. A atualização não move arquivos pessoais.

**FAV +** salva um SYX individual em `DATA/Favorites`. **FAVORITES** abre a pasta, inclusive vazia. Selecione um timbre antes de tocar em **FAV −**. A remoção confere nome e conteúdo da cópia criada pelo plugin. Alterar o timbre ou renomear o arquivo pode impedir a remoção. Com Step Sequencer ligado, os favoritos usam o timbre da pista selecionada.

Na VAULT, **PATCH ROM** fica à esquerda e **RECARREGAR** à direita. O rodapé mantém FAV −, FAVORITES e FAV +. A seleção aparece na lista de patches.

![VAULT](docs/CFMatrix-VAULT.png)

## Step Sequencer

Prévias do SDK com valores ilustrativos de notas e níveis.

![Step Sequencer](docs/CFMatrix-Step-Sequencer.png)
![Mixer](docs/CFMatrix-Mixer.png)

**Para improvisar sobre o loop**, ligue PLAY e HOLD, desligue REC e ligue LIVE. Toque com o timbre da pista selecionada. A sequência mantém a transposição em curso. Com o loop parado, a primeira tecla inicia a sequência no tom gravado. LIVE e a sequência compartilham as seis vozes da pista. Para voltar a transpor, desligue LIVE.

**NOTE MONITOR** mostra a nota ou as notas do acorde durante a gravação. A faixa de oito passos acompanha a posição atual. O sinal + identifica acordes. O total em STEPS aumenta ao soltar a última tecla ou inserir REST ou TIE. Os indicadores de passos são de leitura.

**Mixers**. Arraste o fader vertical ou use o Q-Link indicado. MUTE e SOLO ficam abaixo de cada canal. As barras mostram picos após o fader e o silenciamento, antes da soma e dos efeitos. Cada segmento representa 3 dB, com 0 dBFS no topo. A leitura é de pico digital e não segue a balística de um VU analógico.

Os quatro pots em modo Screen seguem os marcadores A1–A4, B1–B4, C1–C4 e D1–D4. Os grupos correspondem respectivamente aos Q-Links 13–16, 9–12, 5–8 e 1–4. Na VAULT, A1 percorre a lista ativa, A2 muda o banco, A3 muda o arquivo e A4 muda a página.

MUTE silencia a pista atual. SOLO deixa tocar somente as pistas em solo. MUTE tem prioridade. As edições dos parâmetros do timbre geram cópias SYX em `DATA/USER` após cerca de 750 ms sem mudanças. Confira USER / SAVED na VAULT. O banco original é preservado. A pasta Roms permanece oculta. Para recuperar todas as pistas e os estados Mute e Solo, use SAVE e LOAD. A versão atual lê os arquivos CFS anteriores. Guarde uma cópia antes de gravar no formato novo.

A barra inferior oferece **MAIN**, **STEP SEQUENCER**, **BROWSER** e **FILTER**. Nos demais grupos, **RETURN** volta à página de origem e os Q-Links continuam associados ao grupo original. Após o sequenciador vêm os mixers 1–8 e 9–16 com volume, mute e solo. A VAULT encerra esse grupo. Na Gen 1 (ARM32, incluindo Key 61), as pistas 5–16 ficam indisponíveis. Na Gen 2 (ARM64), as 16 estão disponíveis.

**PATCH ROM** na VAULT abre os bancos 2 a 9, com os programas 200–999 identificados pelo Matrix-1000 Patch Book. Extraia o BIN de 65.536 bytes do RAR para `DATA/Roms` na pasta do plugin. A imagem Presets 1C pode manter o nome original ou usar `PATCH.bin`. Crie uma nova instância após instalar a imagem. Selecione o banco à esquerda e o timbre à direita. **RECARREGAR** volta às pastas de bancos SYX e MID. A pasta Roms é reservada às imagens e não aparece como banco.

1. Ligue **PLAY**, selecione de 1 a 4 pistas na Gen 1 ou de 1 a 16 na Gen 2 em **TRACKS** e escolha a pista em **TRACK**. Use as setas de PATCH para escolher um timbre ou abra **VAULT** e toque no arquivo. Mantenha PLAY ligado ao escolher o arquivo. VOICE fica no grupo de PLAY e EUCLID.
2. Ligue **REC**. Solte todas as teclas para concluir cada nota ou acorde de até seis notas. Cada pista aceita até 128 passos. REST insere pausa, TIE prolonga e UNDO desfaz o último passo. C1, C#1 e D1 acionam essas funções na gravação. CLEAR limpa a pista atual.
3. Desligue REC e toque a nota ROOT para disparar as pistas na altura gravada. Com LIVE desligado, outras notas transpõem. HOLD mantém a execução. CRANK permite avançar manualmente com CRANK POS. CLOCK em MPC acompanha a grade com o transporte em execução. Arraste para escolher andamento próprio.
4. Arraste o número de **SEQ FILE** para selecionar um dos 99 arquivos. **SAVE** substitui a sequência desse número em `DATA/Sequence-N.cfs`. **LOAD** recupera as pistas, timbres e ajustes. Use SAVE antes de fechar o projeto. Preserve os arquivos CFS junto com os bancos.

A reprodução usa um motor nativo de seis vozes por pista acionada, com efeitos compartilhados. O modo OS ROM vale para o instrumento principal. A carga aumenta com o número de pistas e os efeitos. Comece com uma ou duas pistas e volume baixo. Os testes de 16 pistas ocorreram em computador, sem medição de desempenho no MPC Key 61.

![Step Sequencer](docs/CFMatrix-Step-Sequencer.png)

![VAULT com nomes ilustrativos](docs/CFMatrix-VAULT.png)

As 24 telas incluem gráficos de envelopes e tracking, matriz de dez modulações, arpejador, acordes e sequenciador euclidiano. Vintage ajusta as diferenças entre vozes. Body, Drive e Res Comp controlam graves, saturação e compensação de ressonância. Chorus, phaser, distorção, boost, EQ, delay, reverb e shimmer têm interruptores independentes.

**Estado dos testes.** Compilado para ARM32 e ARM64. A validação do SDK e os [testes em computador](platform/mpc/TESTES-1.0.5.txt) passaram com dois avisos de tamanho do SDK para textos e controles do kit. A operação no MPC Key 61 físico ainda precisa de confirmação.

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

CFMatrix 6000 Heritage is a six-voice MPC instrument based on Frederico Conte's Matrix 6000 with eight effects from J0KERPACK's InfeKt-FM1. Back up your previous installation. Copy SYX or MIDI files into the plugin's DATA directory, one subfolder per bank. Select a bank and file in VAULT. Use − / + on the main panel for multi-program files. Favorites are saved in DATA/Favorites. Move optional ROMs into DATA/Roms inside the plugin. Step Sequencer records up to 4 independent parts on Gen 1 and 16 on Gen 2. With HOLD on and REC off, enable LIVE to play over the loop without transposing it. Save songs explicitly with SAVE. Hardware performance remains unverified.

## Aviso legal e termo de responsabilidade — CFMatrix 6000 Heritage

**Versão 1.0.5 para MPC** · [English below](#legal-disclaimer--end-user-responsibility--cfmatrix-6000-heritage)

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

**Version 1.0.5 for MPC**

### 1. Proprietary files

**CFMatrix 6000 Heritage** is an independent virtual instrument. The plugin and this project's MPC packages **do not contain or distribute Oberheim ROM images, proprietary firmware, audio samples or factory sound banks**. The included presets come from the Matrix 6000 project. The project credits and license notices identify third-party code and assets redistributed under license.

### 2. User responsibility

The instrument runs with its built-in engine and included presets. **ROMs are optional.** If you load a system ROM, patch ROM, SysEx/MIDI bank or any other external file, you are responsible for acquiring and using it lawfully under the laws of your jurisdiction and the applicable licenses. This may include dumping a hardware unit you own where permitted by law. The CFMatrix team does not supply, host, link to or assist in acquiring proprietary ROMs.

### 3. Trademarks and affiliation

This project is independent and is not affiliated with, sponsored by, endorsed by or approved by Oberheim, inMusic Brands, Inc. (Akai Professional) or the other trademark owners mentioned here. Oberheim, Matrix-6, Matrix-6R, Matrix-1000, Akai, MPC and MPC Key 61 are names and marks of their respective owners. They are used solely to identify reference instruments and intended compatibility.

### 4. Intellectual property and limitation of liability

This project combines original work with adaptations of open-source software. Each author retains the rights to their contributions. By downloading, installing or using the instrument, you acknowledge your responsibility for external files. To the extent permitted by law, the developers accept no liability for claims, damages or obligations arising from your acquisition or misuse of those files. The software is provided without warranty under the applicable licenses, particularly sections 15 and 16 of GNU GPL v3. This notice does not limit non-waivable legal rights or impose additional restrictions on free software licenses.

[Registro de decisões e validação da v1.0.5](docs/DECISOES-1.0.5.md)
