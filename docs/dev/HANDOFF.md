# Handoff — Taizo (2026-12-24)

Estado ao parar:

- `port/Taizo/build-release/Taizo.exe` compila e roda: abertura em inglês, tela título, NEW GAME → NORMAL/EXPERT.
  ○ (tecla S) confirma e ✕ (tecla X) volta, como no original japonês.
- DirectX 12 com DLAA preset K + DLSS Frame Generation 2x + Reflex Boost verificado (RTX 4060 Ti, janela 1280×960):
  60 VBlanks/s, cerca de 30 imagens/s para a swapchain e FG status 0.
- Launcher `SMT2.exe` compilado; as 4 abas foram conferidas com `--shot`.
- O despejo de texturas (T031) usado nos testes foi desligado de novo (`mods/state.toml` voltou ao padrão); os 6 PNGs
  despejados ficam em `build/texdump/dumps`.
- Testes: `python -I tests/run_all.py` → 33 ok.

Próximos passos:

1. Savestate do usuário em `saves/openbios/state_800A7AF0_slot00.pst` (`PSX_LOAD_SLOT=0`). Atenção: savestate zera o rastreio de uploads, então para testar texturas substituídas entre pelo LOAD GAME do cartão.
   (antes: gravar um savestate dentro do jogo (F5 = quick save; `PSX_LOAD_SLOT=N` carrega na partida). O tempo da abertura
   varia entre execuções, então roteiros por tempo são frágeis.
2. T031 (feito: verificado na ficha de status; pacote no Google Drive, link em tools/deps.json "packs", download testado): despejar as texturas de menus/HUD/diálogo e achar os glifos de botão (L1/R1, △ HELP, ○ ✕ da fonte), depois
   gerar as variantes Xbox/PS/Switch a partir desses pixels e o launcher instala a escolhida em `replacements/`.
3. T061: rodar `tools/install_run.ps1` de ponta a ponta (de preferência num PC/usuário limpo).
4. T078 (feito): loadings e memory card rápidos. Para medir: `TAIZO_LOAD_TRACE=<arquivo>`. Salvar no jogo: academia (GYM) de Valhalla,
   atrás do personagem no savestate do slot 0; copie `port/Taizo/saves` antes de testar gravação.
5. T071 (feito): remix da batalha. A música só começa ao escolher FIGHT ou AUTO no encontro. `TAIZO_WAV=<arquivo>` grava o som final
   (S16 estéreo 44,1 kHz) para conferir o que tocou.
6. T084 (feito): calculadora de fusão em `tools/fusion/`. `bash tools/fusion/build.sh` gera o `.exe`; `ANDROID_HOME=... bash
   tools/fusion/android/build.sh` gera o `.apk` (precisa do Pillow no Python).
