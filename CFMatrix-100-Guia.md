# CFMatrix 6000 Heritage · 1.0.0

O navegador da v1.0.0 segue o modelo do CFSample Suite 1.0.0. A lista de oito linhas fica à esquerda, com seleção azul. À direita ficam os botões de navegação e o controle SCROLL. O rodapé reúne a biblioteca e os favoritos.

Para testar, abra uma instância nova, toque em FILES e depois em ROM. Com a imagem descompactada em `CFMatrix/ROM/OS111.bin`, procure **OS 1.11** ao lado do arquivo. O atalho ROM também atualiza a busca. Na subaba ROM, confira **READY** e ligue OS ROM. O leitor tenta abrir OS111.bin diretamente e verifica o tamanho e o CRC antes de aceitar o arquivo.

Instrumento externo para o AKAI MPC Key 61 com MPC OS 3.11. O pacote inclui ARM32 e ARM64, interface com 22 telas e o ícone soundsmode.png. Validado no simulador do SDK. O teclado físico ainda não foi testado. O teste da ROM 1.11 ocorreu no computador. Use volume baixo e um projeto de teste. Esta versão pode tocar sensivelmente mais alto que a 0.1.0.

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

## FILES e organização da mídia

### Abrir bancos diretamente

1. Em PATCHES, toque em **FILES**. Escolha **DRIVES** para ver as unidades ou use os atalhos no alto da tela. O botão **↻** atualiza as unidades, a lista e as ROMs.
2. Toque uma vez na linha para selecionar a unidade, pasta ou banco. Toque de novo na mesma linha ou use **OPEN** para abrir. **BACK** sobe um nível. **←** e **→** percorrem o histórico.
3. Toque em **SCROLL** para dar foco ao rotary. Gire para percorrer as linhas e pressione para abrir. **ROW** move uma linha e **PAGE** troca a página. Dentro do banco, tocar em um timbre ou mover a seleção já o carrega. Toque as teclas para ouvi-lo. Salve as edições antes de trocar.
4. **BANKS** abre as coleções automáticas. **BROWSE SSD / USB** retorna ao navegador. Em modo Screen, use o primeiro banco de Q-Links.

### Biblioteca e favoritos

- Selecione um arquivo SYX, MID ou MIDI e toque em **+ IMPORT BANK**. Também funciona quando o banco está aberto. **BANK SAVED** confirma a gravação. **ALREADY SAVED** indica que a cópia já existe.
- Entre em **LIBRARY** para abrir os bancos importados. O plugin grava os timbres válidos já decodificados em arquivos próprios .cfb. Os oito últimos bancos abertos pela biblioteca ficam em memória até atualizar a lista ou fechar a instância.
- Com um timbre selecionado em um banco aberto, toque em **± FAV**. **FAVORITES** reúne esses timbres. O mesmo botão remove o favorito. Cada .cfp guarda o timbre do banco, sem as edições posteriores do painel.
- Preserve **CFMatrix/Library** na raiz da mídia do plugin. É onde ficam as cópias pessoais. Inclua essa pasta no backup e leve-a junto se mudar de mídia. Se aparecer **NOT WRITABLE** ou **WRITE ERROR**, confira espaço livre e permissão de gravação.
- Para confirmar uma importação, reabra o banco por LIBRARY. Esse acesso independe do SYX ou MID de origem. As coleções automáticas de BANKS continuam lendo os arquivos presentes nas pastas originais. Mantenha esses arquivos para projetos antigos que dependam da numeração das coleções.

| Q-Link | Comando | Função |
|---|---|---|
| 1 | 1× | Uma linha por passo, como o rotary |
| 2 | 1,5× | Alterna entre uma e duas linhas |
| 3 | 2× | Duas linhas por passo |
| 4 | 3× | Três linhas por passo |

Os quatro controles percorrem pastas, bancos e timbres nos dois sentidos. Use a coluna ROW para avançar ou voltar uma linha e PAGE para trocar de página. A seta superior sobe e a inferior desce. Os atalhos e o histórico ficam no alto da tela. A versão 1.0.0 conta as mudanças do rotary antes do arredondamento. A relação entre cada clique físico e os eventos enviados pelo MPC ainda precisa ser verificada no Key 61.

O navegador lê arquivos `.SYX`, `.MID` ou `.MIDI` de até 2 MiB. Um MIDI precisa conter mensagens SysEx de timbres Matrix. **NO MATRIX PATCH** indica que o arquivo não tem timbres válidos. **NO DRIVE** indica que o plugin não encontrou unidades. Verifique se a mídia está montada na MPC e use ↻. A busca inclui a mídia do plugin, /media, /mnt, /run/media e os volumes montados nesses caminhos. O navegador ignora pastas ocultas e links simbólicos. Os arquivos de origem são abertos somente para leitura.

### Coleções automáticas opcionais

Na raiz da mídia, crie a estrutura abaixo. A busca aceita variações de maiúsculas e minúsculas. Os arquivos ficam diretamente em cada pasta.

```text
CFMatrix/
    Matrix-1000/    arquivos .syx ou .mid do Matrix-1000
    Matrix-6/       arquivos .syx ou .mid do Matrix-6 e 6R
    User/           coleções pessoais
    Library/        bancos importados e favoritos
    ROM/            OS111.bin e PATCH.bin opcionais
```

FILES → BANKS → COLLECTION oferece FACTORY, MATRIX-1000, MATRIX-6 / 6R, USER e PATCH ROM. BANK muda de arquivo. PREV e NEXT percorrem páginas de oito posições do banco. Toque na linha para carregar. Os botões de banco ou página já selecionam o primeiro timbre de destino. A coleção vazia mostra EMPTY / ROM OFF e mantém o som atual.

Cada SYX ou MID é um banco. A pasta indica o modelo, pois os dois usam o mesmo formato de timbre. Arquivos soltos na raiz de CFMatrix aparecem em USER. Os 100 programas de FACTORY são do projeto Matrix 6000. A numeração global dos externos depende da ordem dos arquivos, por isso mantenha a mesma mídia ao reabrir projetos.

A busca automática dessas coleções ocorre na criação da instância nas mesmas unidades do navegador. Para atualizar COLLECTION, recrie a instância. No navegador SSD basta usar ↻. Limites de 2 MiB por arquivo, 8 MiB totais de SYX/MID, 2.000 timbres externos. O leitor aceita mensagens Oberheim 10 06 com comandos 01 e 0D de 275 bytes e checksum válido. Ignora mensagens incompatíveis, splits, master e eventos musicais. A exportação de bancos em SysEx não faz parte desta versão.

## ROMs opcionais

No grupo TRACKING → PLAY → EUCLID → ROM, abra a subaba ROM. Os dois interruptores são independentes. Deixe ambos desligados para trabalhar somente com o motor nativo e SYX/MID. Troque de modo com as teclas soltas e o transporte parado, pois a placa emulada é reiniciada.

- OS ROM reconhece qualquer arquivo `.bin` ou `.rom` em `CFMatrix/ROM` com o conteúdo do Matrix-1000 1.11, 32.768 bytes e CRC-32 0B56BF5C. Use a imagem binária descompactada. As versões 1.13 a 1.21 e os firmwares do Matrix-6 e 6R não são compatíveis com este modo. Os bancos SYX e MIDI desses modelos continuam disponíveis com o motor interno. O modo experimental usa o 6809 e envia o patch ao buffer de edição por SysEx. Aguarde a inicialização antes de tocar. Há atraso ao editar e trocas rápidas podem interromper notas. ACTIVE indica que a imagem foi selecionada e passou o tempo de inicialização, sem confirmar a resposta da ROM.
- PATCH ROM usa `CFMatrix/ROM/PATCH.bin` ou `PATCH.rom`, 65.536 bytes. Há verificação de tamanho e rejeição de conteúdo uniforme, sem autenticação dos timbres. Depois de ligar, use FILES → BANKS → COLLECTION → PATCH ROM para acessar os oito bancos 2 a 9. Os programas usam nomes numéricos. Ao desligar com um programa de ROM selecionado o plugin retorna a 000.
- MISSING indica ausência, INVALID indica rejeição, UNZIP pede que você descompacte o ZIP no computador e READY indica arquivo disponível. O atalho ROM mostra os arquivos e seus tipos. Ligue os interruptores na subaba ROM.
- ↻ permite detectar uma imagem de sistema antes ausente. Para substituir uma ROM já carregada, adicionar a ROM de timbres (REOPEN) ou atualizar o índice de BANKS, crie uma nova instância do plugin. Arquivos inválidos ou ausentes deixam o respectivo modo desligado. Nenhuma imagem de firmware ou banco proprietário acompanha esta distribuição.

## Resultados e limites

O teste de referência usa GOLDWALL, nota MIDI 36, velocidade 95, corte 120, FM, pressão, acompanhamento de teclado e ENV 1 do VCF zerados. Em ressonâncias 0 e 48, a queda medida passou de 6,78 para 0,01 dB RMS com RES COMP. No valor 63 houve aumento de 0,32 dB. Não há comparação calibrada com o instrumento físico.

O teste com OS111.bin produziu silêncio nos três primeiros segundos e som após a nota MIDI. A ROM de timbres foi testada com dados sintéticos. Os testes de navegação usam volumes simulados e eventos de parâmetros. Confira a sensibilidade do rotary e o push no teclado físico.

## Compilação a partir da raiz do código

O diretório app contém o projeto original de firmware. Para a versão da MPC, use exclusivamente os comandos abaixo. O SDK está incluído. Ambiente usado para o teste em Linux, Python 3.12, Zig 0.13.0 e g++ para o teste de importação.

```sh
export ZIG=/caminho/para/zig
python3 platform/mpc/build.py
sh platform/mpc/tests/run.sh  # requer NumPy, g++ e Python
python3 platform/mpc/package.py
python3 third_party/mpc-plugin-sdk/tools/preview_ui.py platform/mpc/CFMatrix
```

A saída fica em `platform/mpc/CFMatrix/build/Synth Patch Vault - VST - CFMatrix 6000`. Os recursos visuais já estão no código-fonte. Para regenerá-los antes de compilar use `python3 platform/mpc/skin.py` com Pillow e DejaVu Sans Bold. A base gráfica de base013 contém a logo renderizada. Para validar o firmware opcional, informe o caminho absoluto em OS111 ao chamar tests/run.sh. Textos dinâmicos dependem da fonte do host.

## Créditos

Código sob GPL-3.0-only. Base chlfeijao/CFMatrix-6000-MPC em 6ce6b02, motor de Conte Audio Lab e contribuições identificadas em LICENSING.md. Integração MPC para Synth Patch Vault. Build adaptado de chlfeijao/InfeKt-MPC em e9188e9. MPC Plugin SDK 1.2 da inMusic, licença MIT incluída em third_party/mpc-plugin-sdk. Produto independente, sem afiliação ou suporte oficial da Akai ou da Oberheim.

O rack estéreo incorpora os módulos de efeitos do InfeKt-FM1 1.26 de J0KERPACK, via chlfeijao/InfeKt-MPC e9188e9, em platform/mpc/infekt. O adaptador e a integração com o Matrix ficam no código-fonte. A licença e a permissão adicional acompanham o pacote.
