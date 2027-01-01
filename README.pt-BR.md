# Taizo — Shin Megami Tensei II (PS1) nativo no PC

*Read in English: [README.md](README.md)*

Port de PC do *Shin Megami Tensei II* de PlayStation (Japão, Rev 1, SLPM-86924) por **recompilação estática**: o
código MIPS do jogo vira C e é compilado como programa nativo do Windows sobre o
[PSXRecomp](https://github.com/RetroPortingToolKit/psxrecomp). Feito sobre a mesma base do Kongo, o nosso port do
*Shin Megami Tensei* (PS1).

**Estado: jogável do começo ao fim.** O jogo foi zerado neste port em janeiro de 2027. Áreas opcionais e as outras rotas
da história ainda podem ter defeitos.

O texto é trocado para **inglês** automaticamente na instalação, com a tradução de fãs
[v0.2.3 de Roman215](https://github.com/Roman215/smt2-psx-translation) e as **melhorias dela ligadas**: o Compêndio de
Demônios na Catedral das Sombras, uma seta no mapa que gira conforme o alinhamento e o ○ completando a caixa de texto.

Projeto de fãs **gratuito**, sem relação com Atlus, SEGA ou Sony. **Não inclui nenhum arquivo do jogo**: você usa o
seu próprio disco. O jogo é recompilado **no seu PC** durante a instalação.

## Este port ou um emulador de PS1?

Os emuladores atuais são muito bons, e a tradução em inglês também funciona neles. A diferença é que este port foi feito só
para este jogo, e por isso muda coisas que um emulador não conhece:

| | Este port | Emulador de PS1 |
|---|---|---|
| Inimigos na batalha | Todos desenhados, cada um com a sua barra de HP | Uma figura por grupo, sem mostrar o HP |
| 16:9 | Feito para este jogo: mais cenário, com moldura, painéis e menus reorganizados para a tela larga | Um hack genérico alarga a visão 3D; telas 2D, como a interface deste jogo, ficam esticadas ou em 4:3 |
| 60 FPS | Frame Generation embutido (DLSS ou FSR), sobre a velocidade original do jogo | Depende do emulador ou de programas à parte |
| Suavização de bordas | DLAA (placas RTX) ou FSR nativo, embutidos | Em geral, os filtros do próprio emulador (MSAA, SSAA) e shaders |
| Áreas com ondulação de calor na tela | Rodam a 30 FPS | 20 FPS, como no PS1 |
| Carregar e salvar | Disco em até 16x, com filmes e vozes na velocidade certa, e memory card sem espera | Muitos aceleram o disco; o memory card em geral mantém a espera |
| Animação de fusão | Pulada com um botão | Avanço rápido |
| Ícones de botão | Seguem o seu controle (Xbox, Switch, teclado) | Os do PlayStation, a não ser com um pacote de texturas |
| Alinhamento | Aparece na cor do nome do herói | Só nas telas do próprio jogo |
| Trapaças | Feitas e testadas para este jogo, no launcher | Códigos que você procura e digita |
| Música | Trocas opcionais por tipo de batalha, escolhidas no launcher | A original |
| Tradução em inglês | Conferida e aplicada na instalação | Você mesmo aplica no disco |

Onde o emulador é a melhor escolha: roda em outros sistemas (Linux, macOS, Android), serve para os seus outros jogos, aceita a
versão em japonês e a primeira prensagem (Rev 0), e dispensa uma instalação que compila o jogo.

## Requisitos

- Windows 10 ou 11 de 64 bits, placa de vídeo com **DirectX 12**, uns **5 GB** livres e internet durante a instalação.
- O `.cue`/`.bin` do **seu próprio disco de Shin Megami Tensei II (Japan) (Rev 1)** (222.694.416 bytes) e o patch
  `SMT2_EN_v0.2.3.xdelta`. A primeira prensagem (Rev 0) não funciona com a tradução e é recusada.

Python, Git, PSXRecomp, a toolchain (clang, CMake, Ninja), AMD FSR, os ícones de botão e, em placas NVIDIA RTX, o
DLSS: **o instalador confere e baixa** o que faltar; a aba **Instalação** do launcher mostra o que o PC já tem.

## Como instalar

1. Baixe o `SMT2_pc.zip` na [página de Releases](../../releases) e extraia numa pasta de caminho curto e sem acentos (ex.: `C:\Jogos\SMT2_pc`).
2. Deixe o `.cue`/`.bin` e o patch `.xdelta` juntos (o patch também pode ficar numa pasta `translation` ou
   `translation+enhancements` ao lado do disco).
3. Abra o **`SMT2.exe`** → aba **Instalação** → **Procurar...** → escolha o `.cue` ou o `.bin` → **Instalar**.
   O disco é conferido (SHA-1) antes de qualquer download; a tradução é aplicada numa **cópia** dele.
   O registro fica em `build\install.log`. Se algo falhar, rodar de novo continua de onde parou.
4. Clique em **JOGAR**.

## Gráficos e controles

- Resolução interna de 1x (320×240) até 4K.
- **16:9 sem esticar**: a exploração e as batalhas mostram mais cenário dos lados, e a moldura, os painéis, os menus e as
  mensagens usam a largura toda, com letras, personagens e inimigos na proporção original. As salas de fundo pintado são
  ampliadas por igual para preencher a janela, e por isso perdem a borda de cima. Abertura, filmes e tela de título
  continuam em 4:3, e o launcher permite voltar o jogo todo para 4:3.
- **Carregar e salvar mais rápido**: dados do disco em até 16x (8x por padrão; filmes e vozes ficam na velocidade
  original) e memory card sem a espera do PS1. Os dois podem ser desligados no launcher.
- **Animação de fusão pulável**: aperte L2 (LT, ZL ou a tecla E no teclado) durante a cena de fusão para ir direto ao
  resultado.
- **Todos os inimigos visíveis, cada um com a sua barra de HP**: o original desenha um sprite por grupo de inimigos; aqui
  cada inimigo tem o próprio sprite, com a barra e o HP atual acima. Chefes não têm barra: com menos de 20% do HP, piscam em vermelho de forma suave.
- **O nome do herói mostra o alinhamento.** Em todas as telas da interface o nome fica azul em Law, vermelho em Chaos e na cor original em Neutral, e muda na hora em que o alinhamento muda. Nas mensagens e nos diálogos o nome continua na cor do texto.
- **60 FPS pelo Frame Generation**: o jogo mantém os 30 FPS originais e o Frame Generation desenha um quadro entre cada
  dois. **NVIDIA DLSS** (DLAA, preset K forçado, + DLSS Frame Generation 2x, placas RTX) com **NVIDIA Reflex**
  (Ligado / Ligado + Boost), ou **AMD FSR** AA nativo + FSR Frame Generation nas outras placas.
- Controles Xbox / PlayStation 4 / PlayStation 5 / Switch; ✕/A ou ○ para confirmar.
- Ícones de botão por controle (Xbox LB/RB/LT/RT/Y, Switch L/R/ZL/ZR/X, teclas do teclado), redesenhados dos glifos do
  próprio HUD do jogo e baixados na instalação; no modo automático, seguem o controle conectado.

## Cheats (aba Cheats do launcher)

Todos vêm desligados. Valem a partir da próxima vez que o jogo for aberto.

| Cheat | O que faz |
|---|---|
| Travar alinhamento | Os pontos de alinhamento ganhos não mudam o alinhamento atual (Law / Neutral / Chaos) |
| Dinheiro 9.999.999 | O dinheiro vira 9.999.999 ao começar ou carregar um jogo; gastar funciona normalmente |
| Magnetita 9.999 (travada) | A magnetita fica sempre em 9.999 |
| 5 pontos de atributo por nível | Cada nível do herói e da heroína dá 5 pontos para distribuir, em vez de 1 |
| Drops de inimigos garantidos | Todo inimigo que tem um item sempre o deixa ao morrer (a mensagem da vitória cita só o último). As lutas do Virtual Space continuam sem dar itens, como no jogo original |
| Fiends garantidos | Os 30 lugares onde um fiend pode aparecer (Alice, Ghost Q, Sage of Time, Hell Biker ou Matador) sempre têm um |
| Recrutamento garantido | Converse com um demônio recrutável e ele sempre entra no grupo, sem pedir nada. Demônios de nível acima do herói ou de alinhamento oposto continuam recusando, como no jogo original. Com a lista cheia, o jogo pergunta quem dispensar. Demônios que você já tem, os que nunca entram no jogo original e as lutas da história continuam iguais |
| Estoma total até a lua nova | Depois de usar a Estoma, nenhum combate aleatório acontece até a próxima lua nova, nem com demônios acima do seu nível (a original só afasta os mais fracos e dura uma volta inteira da lua). Usada durante a lua nova, dura até a seguinte. A descrição da magia no jogo vira "No random battles". Combates da história e os lugares com fiends continuam iguais |
| Skills de HP sem custo | As skills pagas com HP custam 0, e o menu de combate mostra "HP 0". A Self-Destruct, que mata quem usa, mantém o custo. A Rest cura o mesmo que antes, e o dano que algumas skills causam no próprio grupo (Suicide Wave) não muda |
| XP ganho em batalhas | Multiplica o XP: 3x, 5x, 10x, 16x, 99x, 255x ou 9999x (a EXP continua parando em 1.676.500; a mensagem mostra no máximo 65.535) |

## Outras músicas (opcional)

| Onde | Música | Launcher, aba **Áudio** |
|---|---|---|
| Combates comuns | **"Battle Theme (Shin Megami Tensei II) - GaMetal Remix", do GaMetal** ([YouTube](https://www.youtube.com/watch?v=a0TfDzOGcfY), [jonnyatma.com](https://www.jonnyatma.com)) | Música de batalha |
| Ghost Q, Sage of Time, Hell Biker, Matador | **"Fiend", de Kenichi Tsuchiya**, do *Shin Megami Tensei III: Nocturne* ([YouTube](https://www.youtube.com/watch?v=N411-lFRIKk), publicada por Megaten Music) | Música dos fiends |
| Alice | **"Shin Megami Tensei If... & IMAGINE - Alice's Theme (Triple Mix)", do Yaoguai Kai**, música de Kenichi Tsuchiya ([YouTube](https://www.youtube.com/watch?v=e6N6oxS-rZ0)). O começo é baixinho: a batida entra depois de uns 15 segundos | Música da Alice |
| Catedral das Sombras | **"Heretic Mansion - Shining Heaven", de Kenichi Tsuchiya**, do *Shin Megami Tensei III: Nocturne* ([YouTube](https://www.youtube.com/watch?v=0dZvx9AVL3Q), publicada por Megaten Music) | Música da catedral |
| Chefes principais | **"Shin Megami Tensei II - Major Boss Battle [Remix]", de Tonica Glamourfool** ([YouTube](https://www.youtube.com/watch?v=sIxl0STgcmg), [canal](https://www.youtube.com/@Tonica_Glamourfool)) | Música dos chefes principais |

Cada uma pode voltar para *Original* quando você quiser. O instalador baixa todas; se o download falhar, toca a música
original, e instalar de novo tenta outra vez. As obras são dos seus autores, não do Taizo.

Para usar a sua própria cópia, ponha a faixa completa, sem cortes, numa pasta `music` ao lado do `SMT2.exe`, com o nome
`battle_remix`, `fiend_nocturne`, `alice_triple_mix`, `cathedral_nocturne` ou `major_boss_remix` (`.mp3`, `.m4a`, `.webm`, `.opus`, `.ogg`, `.flac` ou `.wav`): ela
vem antes do download. Depois clique em **Instalar**, ou rode `python -I tools\music\make_music.py` na pasta do Taizo.

## Calculadora de fusão

`SMT2FusionCalculator.exe` (Windows) e `SMT2FusionCalculator.apk` (Android 8.0 ou mais novo, interface para toque)
mostram todas as fusões, inclusive as receitas com três demônios, com as regras tiradas do código do próprio jogo. São
montados a partir do seu disco, então não vêm no download: veja [tools/fusion/README.md](tools/fusion/README.md) (em
inglês).

## Tabela do Cheat Engine

Edita as seis skills de cada demônio do grupo (MAGIC e EXTRA), escolhidas pelo nome. É feita a partir do seu disco,
então não vem no download: `python tools/cheatengine/make_ct.py disc/smt2_en.bin SMT2Skills.CT`. Com o jogo aberto,
anexe o Cheat Engine ao `Taizo.exe` e marque a primeira linha.

## Créditos

- *Shin Megami Tensei II* © ATLUS.
- Tradução inglesa e melhorias: Roman215 (MIT).
- Remix da música de batalha: **GaMetal** — ["Battle Theme (Shin Megami Tensei II) - GaMetal Remix"](https://www.youtube.com/watch?v=a0TfDzOGcfY).
  Música original: Tsukasa Masuko.
- Música dos fiends: **Kenichi Tsuchiya** — ["Fiend"](https://www.youtube.com/watch?v=N411-lFRIKk), do *Shin Megami
  Tensei III: Nocturne* © ATLUS. Música original: Tsukasa Masuko.
- Música da Alice: **Yaoguai Kai** — ["Shin Megami Tensei If... & IMAGINE - Alice's Theme (Triple Mix)"](https://www.youtube.com/watch?v=e6N6oxS-rZ0).
  Composição: Kenichi Tsuchiya. Música original: Tsukasa Masuko.
- Música da Catedral das Sombras: **Kenichi Tsuchiya** — ["Heretic Mansion - Shining Heaven"](https://www.youtube.com/watch?v=0dZvx9AVL3Q), do
  *Shin Megami Tensei III: Nocturne* © ATLUS. Música original: Tsukasa Masuko.
- Música dos chefes principais: **Tonica Glamourfool** (Tonica ★GF★, Foolish Glamrock) — ["Shin Megami Tensei II - Major Boss Battle [Remix]"](https://www.youtube.com/watch?v=sIxl0STgcmg),
  arranjo, mixagem e masterização próprios ([canal no YouTube](https://www.youtube.com/@Tonica_Glamourfool)). Música original: Tsukasa Masuko.
- Base: [PSXRecomp](https://github.com/RetroPortingToolKit/psxrecomp) (PolyForm Noncommercial).
- Calculadora de fusão: resistências e descrições das habilidades do [megaten-fusion-tool](https://github.com/aqiu384/megaten-fusion-tool),
  de aqiu384 (domínio público).
- NVIDIA DLSS (Streamline) e AMD FidelityFX: baixados dos sites oficiais durante a instalação.

## Para desenvolvedores

Regras do projeto: [CONTRIBUTING.md](CONTRIBUTING.md). Tarefas: [docs/dev/tasks.md](docs/dev/tasks.md). Mudanças no
PSXRecomp: [docs/UPSTREAM.md](docs/UPSTREAM.md). Launcher: `bash tools/launcher/build.sh` (MSYS2 UCRT64 em
`C:\msys64`). Testes: `python -I tests/run_all.py`.
