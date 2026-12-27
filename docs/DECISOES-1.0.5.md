# CFMatrix 6000 Heritage · Registro da versão 1.0.5

A referência reproduzível do produto é a tag mpc-v1.0.5, revisão e4cf897b07619ac2cee51b9aaa5c7438ccd8dbf1. Este registro foi acrescentado após a publicação, sem mudanças no som ou nos binários.

## Plataforma e desempenho

O alvo inicial é o MPC Key 61 com MPC OS 3.11. O pacote contém ARM32 e ARM64. A Gen 1 limita o sequenciador a quatro pistas porque o usuário observou 60–65% de CPU com quatro e mais de 80% com seis, com falhas nos menus. São observações anteriores à versão atual. A Gen 2 permite 16 pistas. O limite segue a arquitetura do binário. Ainda é preciso medir a carga com LIVE e os medidores ativos no equipamento.

## Som e compatibilidade

O motor interno funciona sem ROM. O firmware de sistema e os dados dos timbres são opcionais e distintos. A imagem 1C de 65.536 bytes contém oito blocos de 100 registros. A VAULT usa os números 200–999 e os nomes do Patch Book. O editor mantém o campo de oito caracteres. Crie uma nova instância após adicionar a imagem para atualizar a quantidade de programas do host.

Vintage controla variações entre vozes. A compensação de ressonância busca preservar o nível do filtro. Body e Drive permitem ajustar o peso. Cada efeito tem bypass próprio. Os efeitos processam a soma das pistas. Créditos e licenças estão em LICENSING.md. ROMs, bancos pessoais, projetos, PDF do catálogo e amostras proprietárias ficam fora do arquivo público.

## Interface e armazenamento

A identidade segue a segunda proposta aprovada, inspirada no Matrix-6, com visor e elementos do Matrix-1000. O gerador platform/mpc/skin.py produz os painéis. A barra inferior dá acesso a MAIN, STEP SEQUENCER, BROWSER e FILTER. Em grupos secundários, RETURN restaura a página anterior e os Q-Links continuam associados ao grupo original.

A VAULT substituiu as duas páginas de arquivos. A pasta DATA fica dentro da pasta do instrumento. Roms é reservada às imagens. Matrix-1000, Matrix-6 e User recebem SYX e MID. Favorites contém cópias individuais. As edições geram SYX em USER sem alterar o banco de origem. Preserve DATA antes de atualizar. O rodapé coloca PATCH ROM e RECARREGAR nas extremidades e remove o caminho redundante.

## Sequenciador e mixers

Cada pista tem seu próprio timbre, sequência, volume, mute e solo. Mute prevalece sobre solo. O sequenciador registra até 128 passos por pista e seis notas por acorde. A última tecla solta confirma o passo. O visor acompanha grupos de oito passos. SAVE grava o arquivo CFS selecionado e pode substituir uma sequência anterior.

Com PLAY e HOLD ligados e REC desligado, LIVE envia as notas tocadas à pista selecionada sem transpor o loop. Um loop já iniciado mantém a transposição atual. Quando parado, começa na altura gravada. O teclado e a sequência compartilham a polifonia. Notas coincidentes compartilham a liberação para evitar cortes prematuros.

Os dois mixers ficam entre o sequenciador e a VAULT. Os medidores mostram picos digitais após fader, mute e solo, antes da soma e dos efeitos. A escala usa 3 dB por segmento. As prévias com níveis e notas usam valores ilustrativos.

## Validação e continuidade

Consulte platform/mpc/TESTES-1.0.5.txt e platform/mpc/README.md para resultados e instruções. O simulador verificou os 800 timbres, 100.800 parâmetros, isolamento das pistas, LIVE e 50 ciclos de restauração. O SDK registrou seis textos e 27 controles abaixo das dimensões recomendadas. Verificar no MPC físico a legibilidade, o toque, o rotary, a montagem do SSD e a carga de áudio.

Para recuperar o código exato, use a tag mpc-v1.0.5 ou o ZIP Fonte. A versão original dos downloads permanece no commit 58fb8c6758433ca6b6198390a7cb653f1d616b35. O arquivo de preservação reúne o pacote completo original, este registro, as prévias e as somas de verificação.
