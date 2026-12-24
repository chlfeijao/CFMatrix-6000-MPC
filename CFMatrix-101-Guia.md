# CFMatrix 6000 Heritage · 1.0.1

Instrumento externo para o AKAI MPC Key 61 com MPC OS 3.11. O pacote inclui ARM32 e ARM64, interface com 21 telas e o ícone soundsmode.png. Validado no simulador do SDK. O teclado físico ainda não foi testado. O teste da ROM 1.11 ocorreu no computador. Use volume baixo e um projeto de teste. Esta versão pode tocar sensivelmente mais alto que a 0.1.0.

## Instalação e atualização

1. Salve uma cópia do projeto e guarde a pasta da versão anterior fora de VST2 Plugins. O identificador CfM6 foi mantido. Evite duas versões ativas.
2. Descompacte o pacote MPC. Copie a pasta `VST2 Plugins/Synth Patch Vault - VST - CFMatrix 6000` para o mesmo caminho na raiz da mídia, preservando os demais plugins. O arquivo plugin.json deve estar diretamente nessa pasta.
3. Mescle a pasta CFMatrix do pacote com a pasta de dados da mídia. Preserve todos os seus arquivos. Não é necessário ter ROMs ou bancos externos para tocar.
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
2. No computador, copie os arquivos para `VST2 Plugins/Synth Patch Vault - VST - CFMatrix 6000/Patches/`. Use uma pasta por banco, por exemplo `Patches/Matrix-1000/MATRIX0.SYX`. Arquivos soltos aparecem no banco Patches.
3. Abra **VAULT** ou toque em **FILES** no painel inicial. Toque em **RECARREGAR** após alterar a pasta. Selecione o banco à esquerda e o arquivo à direita. Use o seletor de foco, as setas ou o Q-Link 13 em modo Screen.
4. Cada arquivo SYX, MID ou MIDI ocupa uma linha. Em arquivos com vários programas, use **− / +** no painel inicial para percorrer os timbres. O limite é de 2 MiB por arquivo.

A VAULT funciona somente para leitura. As pastas antigas em `CFMatrix` e a biblioteca .cfb/.cfp não são indexadas. Preserve os originais e copie os SYX ou MID para Patches. As ROMs opcionais continuam em `CFMatrix/ROM` na raiz da mídia.

## ROMs opcionais

No grupo TRACKING → PLAY → EUCLID → ROM, abra a subaba ROM. Os dois interruptores são independentes. Deixe ambos desligados para trabalhar somente com o motor nativo e SYX/MID. Troque de modo com as teclas soltas e o transporte parado, pois a placa emulada é reiniciada.

- OS ROM reconhece qualquer arquivo `.bin` ou `.rom` em `CFMatrix/ROM` com o conteúdo do Matrix-1000 1.11, 32.768 bytes e CRC-32 0B56BF5C. Use a imagem binária descompactada. As versões 1.13 a 1.21 e os firmwares do Matrix-6 e 6R não são compatíveis com este modo. Os bancos SYX e MIDI desses modelos continuam disponíveis com o motor interno. O modo experimental usa o 6809 e envia o patch ao buffer de edição por SysEx. Aguarde a inicialização antes de tocar. Há atraso ao editar e trocas rápidas podem interromper notas. ACTIVE indica que a imagem foi selecionada e passou o tempo de inicialização, sem confirmar a resposta da ROM.
- PATCH ROM usa `CFMatrix/ROM/PATCH.bin` ou `PATCH.rom`, 65.536 bytes. Há verificação de tamanho e rejeição de conteúdo uniforme, sem autenticação dos timbres. Depois de ligar, use os índices 100 a 899 no teclado numérico para acessar os oito bancos 2 a 9. Os programas usam nomes numéricos. Ao desligar com um programa de ROM selecionado o plugin retorna a 000.
- MISSING indica ausência, INVALID indica rejeição, UNZIP pede que você descompacte o ZIP no computador e READY indica arquivo disponível. Ligue os interruptores na subaba ROM.
- RECARREGAR na VAULT permite detectar uma imagem de sistema antes ausente. Para substituir uma ROM já carregada, adicionar a ROM de timbres (REOPEN), crie uma nova instância do plugin. Arquivos inválidos ou ausentes deixam o respectivo modo desligado. Nenhuma imagem de firmware ou banco proprietário acompanha esta distribuição.

## Resultados e limites

O teste de referência usa GOLDWALL, nota MIDI 36, velocidade 95, corte 120, FM, pressão, acompanhamento de teclado e ENV 1 do VCF zerados. Em ressonâncias 0 e 48, a queda medida passou de 6,78 para 0,01 dB RMS com RES COMP. No valor 63 houve aumento de 0,32 dB. Não há comparação calibrada com o instrumento físico.

O teste com OS111.bin produziu silêncio nos três primeiros segundos e som após a nota MIDI. A ROM de timbres foi testada com dados sintéticos. Os testes de navegação usam volumes simulados e eventos de parâmetros. O SDK aponta seis textos abaixo de 22 px e 22 controles menores que 48 × 48 px. Mantivemos as dimensões do kit. Confira leitura, toque e encoder no teclado físico.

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
