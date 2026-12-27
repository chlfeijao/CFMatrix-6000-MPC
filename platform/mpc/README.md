# CFMatrix 6000 Heritage · 1.0.5

Instrumento externo para o AKAI MPC Key 61 com MPC OS 3.11. O pacote inclui ARM32 e ARM64, interface com 24 telas e o ícone soundsmode.png. Validado no simulador do SDK. O teclado físico ainda não foi testado. O teste da ROM 1.11 ocorreu no computador. Use volume baixo e um projeto de teste. Esta versão pode tocar sensivelmente mais alto que a 0.1.0.

## Instalação e atualização

1. Salve uma cópia do projeto e guarde a pasta da versão anterior fora de VST2 Plugins. O identificador CfM6 foi mantido. Evite duas versões ativas.
2. Descompacte o pacote MPC. Copie a pasta `VST2 Plugins/Synth Patch Vault - VST - CFMatrix 6000` para o mesmo caminho na raiz da mídia, preservando os demais plugins. O arquivo plugin.json deve estar diretamente nessa pasta.
3. Preserve DATA dentro do plugin, inclusive os arquivos de sequência.
4. Em Preferences → Enhancements (Beta), habilite Enable Enhancements e External Plugin Support. Insira a mídia e procure CFMatrix 6000 em External Plugins. Se necessário, reinicie a MPC.
5. Comece com 000 GOLDWALL. Confira a presença de VINTAGE ao lado de FILES. Para retornar à versão anterior, feche o projeto e recoloque a pasta antiga com a MPC desligada.

## Painel e som

Nos seletores, toque na metade esquerda do valor para voltar ou na direita para avançar. Arraste os potenciômetros ou use os Q-Links. Toque nos interruptores para alternar. As janelas sobrepostas foram removidas.

Toque nos grupos da tela PATCHES para abrir o editor. Use as subabas da MPC para alternar as páginas de cada grupo. O teclado numérico seleciona pelo índice global, com três dígitos ou quatro quando há mais de mil posições. Após cerca de um segundo uma entrada parcial é confirmada. Os botões + e − percorrem o banco ativo. Trocar o timbre substitui as edições.

- PATCHES / VOICE. O interruptor VINTAGE fica desligado inicialmente. Ao ligar, AGE começa em 25. Mover AGE ativa a variação. Em 100, DCO SPREAD e VCF SPREAD em 100 permitem desvios fixos por voz de aproximadamente ±3 cents e ±0,35 semitom no corte do filtro. Cada controle SPREAD reduz independentemente seu desvio. Não há deriva lenta.
- VOICE e FILTER. BODY soma graves e médios-graves a partir de um filtro de 175 Hz antes da saturação. DRIVE aumenta a excitação da saída com compensação parcial do ganho. Valores iniciais 55 e 30. RES COMP em FILTER aumenta a compensação da perda de nível na realimentação. No fim do curso, parte do reforço atua abaixo da frequência de corte para limitar o ganho do pico. Não garante volume constante em todos os timbres.
- Para comparar com o ajuste da 0.1.0, use BODY e DRIVE em zero, RES COMP, VINTAGE e todos os efeitos desligados. Os novos controles são globais da instância e acompanham a troca de timbre. Salve o projeto para guardar os ajustes.
- ENV e TRACKING exibem gráficos esquemáticos que acompanham os controles. O arrasto direto dos pontos ainda não está disponível. MOD contém dez rotas. Em PLAY, habilite ARP, LATCH, CHORD ou SEQUENCE. O sequenciador acompanha o transporte, com quatro pistas na página EUCLID. Tempo de 40 a 240 BPM.

## Efeitos estéreo

Os oito efeitos começam desligados. Ligue apenas os desejados. Cada interruptor preserva os ajustes do efeito e faz uma transição curta ao desligar. Os demais continuam funcionando.

- FX MOD reúne Chorus e Phaser.
- FX TONE reúne Dist, Boost e EQ.
- FX SPACE permite usar Delay e Reverb separados ou juntos, cada um com seu próprio envio e nível direto.
- SHIMMER tem seu próprio reverb interno. Pode ser usado sozinho.

Ordem do sinal em série — Dist, Chorus, Delay, Reverb, Shimmer, Phaser, EQ e Boost. Para ouvir somente o reverb aplicado ao timbre, ligue apenas REVERB ON. Para remover também o sinal direto, reduza REVERB DRY a zero.

Em projetos antigos, confira os efeitos antes de salvar. O antigo FX ON passa a controlar Chorus, e FX Mode e FX Send passam a controlar Delay. Os modos de delay foram reordenados. Refaça a configuração de efeitos e revise as automações em uma cópia do projeto.

A entrada do rack é mono. Os efeitos produzem dois canais. O processamento trabalha a 44,1 kHz. O plugin informa 160 amostras de latência de processamento, cerca de 3,6 ms nessa taxa, inclusive em bypass. A latência total depende da MPC.

## VAULT

A aba **VAULT** do Synth Patch Vault Kit v1.1 substitui as páginas FILES e SSD. A interface mantém as duas listas de dez linhas do kit, com as cores do CFMatrix e a logo no rodapé.

1. Faça backup da versão anterior e dos bancos antes de atualizar. Instale a pasta do plugin em `VST2 Plugins`.
2. No computador, copie os arquivos para `VST2 Plugins/Synth Patch Vault - VST - CFMatrix 6000/DATA/`. Use uma pasta por banco, por exemplo `DATA/Matrix-1000/MATRIX0.SYX`. Arquivos soltos aparecem no banco DATA.
3. Abra **VAULT** ou toque em **FILES** no painel inicial. Toque em **RECARREGAR** após alterar a pasta. Selecione o banco à esquerda e o arquivo à direita. Use o seletor de foco, as setas ou o Q-Link 13 em modo Screen.
4. Cada arquivo SYX, MID ou MIDI ocupa uma linha. Em arquivos com vários programas, use **− / +** no painel inicial para percorrer os timbres. O limite é de 2 MiB por arquivo.

## Favoritos e migração para DATA

Copie os bancos da antiga pasta `Patches` para `DATA` dentro da pasta do plugin. Copie as ROMs opcionais da antiga `CFMatrix/ROM` para `DATA/Roms`, inclusive OS111.bin. Guarde um backup. A atualização não move arquivos pessoais.

**FAV +** salva um SYX individual em `DATA/Favorites`. **FAVORITES** abre a pasta, inclusive vazia. Selecione um timbre antes de tocar em **FAV −**. A remoção confere nome e conteúdo da cópia criada pelo plugin. Alterar o timbre ou renomear o arquivo pode impedir a remoção. Com Step Sequencer ligado, os favoritos usam o timbre da pista selecionada.

Na VAULT, **PATCH ROM** fica à esquerda e **RECARREGAR** à direita. O rodapé mantém FAV −, FAVORITES e FAV +. A seleção aparece na lista de patches.

## Step Sequencer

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


## ROMs opcionais

No grupo TRACKING → PLAY → EUCLID → ROM, abra a subaba ROM. Os dois interruptores são independentes. Deixe ambos desligados para trabalhar somente com o motor nativo e SYX/MID. Troque de modo com as teclas soltas e o transporte parado, pois a placa emulada é reiniciada.

- OS ROM reconhece qualquer arquivo `.bin` ou `.rom` em `DATA/Roms` com o conteúdo do Matrix-1000 1.11, 32.768 bytes e CRC-32 0B56BF5C. Use a imagem binária descompactada. As versões 1.13 a 1.21 e os firmwares do Matrix-6 e 6R não são compatíveis com este modo. Os bancos SYX e MIDI desses modelos continuam disponíveis com o motor interno. O modo experimental usa o 6809 e envia o patch ao buffer de edição por SysEx. Aguarde a inicialização antes de tocar. Há atraso ao editar e trocas rápidas podem interromper notas. ACTIVE indica que a imagem foi selecionada e passou o tempo de inicialização, sem confirmar a resposta da ROM.
- O leitor também aceita o nome PATCH.rom. No seletor de programas do host, os 100 timbres internos precedem os 800 de ROM.
- MISSING indica ausência, INVALID indica rejeição, UNZIP pede que você descompacte o ZIP no computador e READY indica arquivo disponível. Ligue os interruptores na subaba ROM.
- RECARREGAR na VAULT permite detectar uma imagem de sistema antes ausente. Para substituir uma ROM já carregada, adicionar a ROM de timbres (REOPEN), crie uma nova instância do plugin. Arquivos inválidos ou ausentes deixam o respectivo modo desligado. Nenhuma imagem de firmware ou banco proprietário acompanha esta distribuição.

## Resultados e limites

O teste de referência usa GOLDWALL, nota MIDI 36, velocidade 95, corte 120, FM, pressão, acompanhamento de teclado e ENV 1 do VCF zerados. Em ressonâncias 0 e 48, a queda medida passou de 6,78 para 0,01 dB RMS com RES COMP. No valor 63 houve aumento de 0,32 dB. Não há comparação calibrada com o instrumento físico.

O teste com OS111.bin produziu silêncio nos três primeiros segundos e som após a nota MIDI. A ROM de timbres foi testada com a imagem 1C fornecida localmente. Os testes de navegação usam volumes simulados e eventos de parâmetros. O SDK aponta seis textos abaixo de 22 px e 27 controles menores que 48 × 48 px. Confira leitura, toque e encoder no teclado físico.

## Compilação a partir da raiz do código

O diretório app contém o projeto original de firmware. Para a versão da MPC, use exclusivamente os comandos abaixo. O SDK está incluído. Ambiente usado para o teste em Linux, Python 3.12, Zig 0.13.0 e g++ para o teste de importação.

```sh
export ZIG=/caminho/para/zig
python3 platform/mpc/build.py
sh platform/mpc/tests/run.sh  # requer NumPy, g++ e Python
python3 platform/mpc/package.py
python3 third_party/mpc-plugin-sdk/tools/preview_ui.py platform/mpc/CFMatrix
```

A saída fica em `platform/mpc/CFMatrix/build/Synth Patch Vault - VST - CFMatrix 6000`. Os recursos visuais já estão no código-fonte. Para regenerá-los antes de compilar use `python3 platform/mpc/skin.py` com NumPy, Pillow e DejaVu Sans Bold. A base gráfica de base013 contém a logo renderizada. Para validar o firmware opcional, informe o caminho absoluto em OS111 ao chamar tests/run.sh. Textos dinâmicos dependem da fonte do host.

## Créditos

Navegador Synth Patch Vault Kit v1.1 de Carlos H L Feijão. Consulte LICENSING.md e vault/LICENSE-original para os créditos de referência.

Código sob GPL-3.0-only. Base chlfeijao/CFMatrix-6000-MPC em 6ce6b02, motor de Conte Audio Lab e contribuições identificadas em LICENSING.md. Integração MPC para Synth Patch Vault. Build adaptado de chlfeijao/InfeKt-MPC em e9188e9. MPC Plugin SDK 1.2 da inMusic, licença MIT incluída em third_party/mpc-plugin-sdk. Produto independente, sem afiliação ou suporte oficial da Akai ou da Oberheim.

O rack estéreo incorpora os módulos de efeitos do InfeKt-FM1 1.26 de J0KERPACK, via chlfeijao/InfeKt-MPC e9188e9, em platform/mpc/infekt. O adaptador e a integração com o Matrix ficam no código-fonte. A licença e a permissão adicional acompanham o pacote.
