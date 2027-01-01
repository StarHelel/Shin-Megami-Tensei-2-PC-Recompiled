# Taizo — Shin Megami Tensei II (PS1) native on PC

*Leia em português: [README.pt-BR.md](README.pt-BR.md)*

A PC port of the PlayStation *Shin Megami Tensei II* (Japan, Rev 1, SLPM-86924) by **static recompilation**: the
game's MIPS code is turned into C and compiled as a native Windows program on top of
[PSXRecomp](https://github.com/RetroPortingToolKit/psxrecomp). Built on the same base as Kongo, our
*Shin Megami Tensei* (PS1) port.

**Status: playable from start to finish.** The game was completed on this port in January 2027. Optional areas and the
other story routes may still hold bugs.

The text is switched to **English** automatically during installation, with the fan translation
[v0.2.3 by Roman215](https://github.com/Roman215/smt2-psx-translation) and its **enhancements turned on**: the Demon
Compendium at the Cathedral of Shadows, an overhead-map marker that turns by alignment, and ○ filling the current text box.

A **free** fan project, not affiliated with Atlus, SEGA or Sony. **No game files are included**: you use your own
disc. The game is recompiled **on your PC** during installation.

## This port or a PS1 emulator?

Modern emulators are very good, and the English patch works on them too. The difference is that this port was made for this
one game, so it can change things an emulator knows nothing about:

| | This port | PS1 emulator |
|---|---|---|
| Enemies in battle | Every enemy drawn, each with its own HP bar | One picture per group, no HP shown |
| 16:9 | Made for this game: more scenery, and the frame, panels and menus laid out again for the wider screen | A general hack widens the 3D view; 2D screens like this game's interface are stretched or stay in 4:3 |
| 60 FPS | Frame Generation built in (DLSS or FSR), over the game's original speed | Depends on the emulator or on outside programs |
| Anti-aliasing | DLAA (RTX cards) or FSR native AA built in | Usually the emulator's own filters (MSAA, SSAA) and shaders |
| Areas with a heat ripple over the view | Run at 30 FPS | 20 FPS, as on the PS1 |
| Loading and saving | Disc up to 16x with movies and voices at their own speed, and a memory card with no wait | Many speed up the disc; the memory card usually keeps its wait |
| Fusion animation | Skipped with one button | Fast-forward |
| Button icons | Follow your controller (Xbox, Switch, keyboard) | PlayStation's, unless you install a texture pack |
| Alignment | Shown by the colour of the hero's name | Only on the game's own screens |
| Cheats | Made and tested for this game, in the launcher | Codes you find and type in |
| Music | Optional replacements per battle type, chosen in the launcher | The original |
| English patch | Checked and applied for you during installation | You patch the disc yourself |

Where an emulator is the better choice: it runs on other systems (Linux, macOS, Android), plays your other games, takes the
Japanese version and the first pressing (Rev 0), and needs no installation that compiles the game.

## Requirements

- Windows 10 or 11, 64-bit, a **DirectX 12** graphics card, about **5 GB** free and an internet connection during
  installation.
- The `.cue`/`.bin` of **your own Shin Megami Tensei II (Japan) (Rev 1)** disc (222,694,416 bytes) and the
  `SMT2_EN_v0.2.3.xdelta` patch. The first pressing (Rev 0) does not work with the translation and is refused.

Python, Git, PSXRecomp, the toolchain (clang, CMake, Ninja), AMD FSR, the button icons and, on NVIDIA RTX cards, DLSS: **the installer
checks for and downloads** whatever is missing; the launcher's **Install** tab shows what the PC already has.

## How to install

1. Download `SMT2_pc.zip` from the [Releases page](../../releases) and extract it to a folder with a short path and no accented characters (e.g. `C:\Games\SMT2_pc`).
2. Put the `.cue`/`.bin` and the `.xdelta` patch together (the patch may also be in a `translation` or
   `translation+enhancements` folder next to the disc).
3. Open **`SMT2.exe`** → **Install** tab → **Browse...** → select the `.cue` or `.bin` → **Install**.
   The disc is checked (SHA-1) before anything is downloaded; the translation is applied to a **copy** of it.
   The log is in `build\install.log`. If something fails, running it again resumes where it stopped.
4. Click **PLAY**.

## Graphics

- Internal resolution from 1x (320×240) to 4K.
- **16:9 without stretching**: exploration and battles show more scenery at the sides, and the frame, panels, menus and
  messages use the whole width while text, characters and enemies keep their original proportions. Painted rooms are
  zoomed in evenly to fill the view, so their top edge is cropped. The opening, movies and title screen stay in 4:3, and
  the launcher can put the whole game back in 4:3.
- **Faster loading and saving**: disc data at up to 16x (8x by default; movies and voices keep their speed) and a memory
  card without the PS1's wait. Both can be turned off in the launcher.
- **Skippable fusion animation**: press L2 (LT, ZL or E on the keyboard) during the demon fusion scene to go straight to
  the result.
- **Every enemy visible, with its own HP bar**: the original draws one sprite per enemy group; here each enemy has its own
  sprite, with an HP bar and its current HP above it. Bosses have no bar: under 20% HP they glow red, softly.
- **The hero's name shows your alignment.** On every interface screen the name is blue for Law, red for Chaos and the original colour for Neutral, and it changes the moment your alignment does. Names inside messages and dialogue keep the text colour.
- **60 FPS through Frame Generation**: the game keeps its original 30 FPS and Frame Generation draws one frame between
  every two. **NVIDIA DLSS** (DLAA, preset K forced, + DLSS Frame Generation 2x, RTX cards) with **NVIDIA Reflex**
  (On / On + Boost), or **AMD FSR** native AA + FSR Frame Generation on other cards.
- Xbox / PlayStation 4 / PlayStation 5 / Switch controllers; ✕/A or ○ to confirm.
- Button icons per controller (Xbox LB/RB/LT/RT/Y, Switch L/R/ZL/ZR/X, keyboard keys), redrawn from the game's own
  HUD glyphs and downloaded during installation; automatic mode follows the connected controller.

## Cheats (launcher's Cheats tab)

All off by default. They take effect the next time the game starts.

| Cheat | What it does |
|---|---|
| Lock alignment | Alignment points you earn don't change your current alignment (Law / Neutral / Chaos) |
| Money 9,999,999 | Money becomes 9,999,999 when you start or load a game; spending works normally |
| Magnetite 9,999 (locked) | Magnetite stays at 9,999 |
| 5 attribute points per level | Each level of the hero and the heroine gives 5 points to spend instead of 1 |
| Guaranteed enemy drops | Every enemy that carries an item always drops it (the victory message names only the last one). Virtual Space battles still give no items, as in the original game |
| Guaranteed fiends | The 30 places where a fiend can appear (Alice, Ghost Q, Sage of Time, Hell Biker or Matador) always have one |
| Guaranteed recruitment | Talk to a demon that can be recruited and it always joins, asking for nothing. Demons above the hero's level or of the opposite alignment still refuse, as in the original game. With a full roster the game asks which demon to dismiss. Demons you already have, demons that never join in the original game and story battles stay as they are |
| Full Estoma until the new moon | After you use Estoma, no random battle happens until the next new moon, not even with demons above your level (the original only keeps weaker demons away, and lasts one whole moon cycle). Used during a new moon, it lasts until the following one. The skill's description in the game becomes "No random battles". Story battles and the places where a fiend waits stay as they are |
| HP skills cost nothing | Skills paid with HP cost 0, and the battle menu shows "HP 0". Self-Destruct, which kills its user, keeps its cost. Rest still heals as much as before, and the damage some skills do to your own party (Suicide Wave) does not change |
| Battle XP | Multiplies the XP you earn: 3x, 5x, 10x, 16x, 99x, 255x or 9999x (EXP still stops at 1,676,500; the message shows at most 65,535) |

## Replacement music (optional)

| Where | Music | Launcher, **Audio** tab |
|---|---|---|
| Regular battles | **"Battle Theme (Shin Megami Tensei II) - GaMetal Remix" by GaMetal** ([YouTube](https://www.youtube.com/watch?v=a0TfDzOGcfY), [jonnyatma.com](https://www.jonnyatma.com)) | Battle music |
| Ghost Q, Sage of Time, Hell Biker, Matador | **"Fiend" by Kenichi Tsuchiya**, from *Shin Megami Tensei III: Nocturne* ([YouTube](https://www.youtube.com/watch?v=N411-lFRIKk), uploaded by Megaten Music) | Fiend music |
| Alice | **"Shin Megami Tensei If... & IMAGINE - Alice's Theme (Triple Mix)" by Yaoguai Kai**, music by Kenichi Tsuchiya ([YouTube](https://www.youtube.com/watch?v=e6N6oxS-rZ0)). It starts softly: the beat comes in after about 15 seconds | Alice music |
| Cathedral of Shadows | **"Heretic Mansion - Shining Heaven" by Kenichi Tsuchiya**, from *Shin Megami Tensei III: Nocturne* ([YouTube](https://www.youtube.com/watch?v=0dZvx9AVL3Q), uploaded by Megaten Music) | Cathedral music |
| Major boss battles | **"Shin Megami Tensei II - Major Boss Battle [Remix]" by Tonica Glamourfool** ([YouTube](https://www.youtube.com/watch?v=sIxl0STgcmg), [channel](https://www.youtube.com/@Tonica_Glamourfool)) | Major boss music |

Each one can go back to *Original* at any time. The installer downloads them; if that fails, the original music plays, and
installing again retries. These works belong to their authors, not to Taizo.

To use your own copy, put the full, uncut track in a `music` folder next to `SMT2.exe`, named `battle_remix`,
`fiend_nocturne`, `alice_triple_mix`, `cathedral_nocturne` or `major_boss_remix` (`.mp3`, `.m4a`, `.webm`, `.opus`, `.ogg`, `.flac` or `.wav`): it comes before the
download. Then click **Install**, or run `python -I tools\music\make_music.py` in the Taizo folder.

## Fusion calculator

`SMT2FusionCalculator.exe` (Windows) and `SMT2FusionCalculator.apk` (Android 8.0 or newer, touch layout) list every
demon fusion, including all three-demon recipes, with the rules taken from the game's own code. They are built from
your disc, so they are not in the download: see [tools/fusion/README.md](tools/fusion/README.md).

## Cheat Engine table

A table that edits the six skills of each demon in the party (MAGIC and EXTRA), choosing them by name. It is made from
your disc, so it is not in the download: `python tools/cheatengine/make_ct.py disc/smt2_en.bin SMT2Skills.CT`. Attach
Cheat Engine to `Taizo.exe` with the game running and tick the first line. Its labels are in Portuguese.

## Credits

- *Shin Megami Tensei II* © ATLUS.
- English translation and enhancements: Roman215 (MIT).
- Battle music remix: **GaMetal** — ["Battle Theme (Shin Megami Tensei II) - GaMetal Remix"](https://www.youtube.com/watch?v=a0TfDzOGcfY).
  Original music: Tsukasa Masuko.
- Fiend music: **Kenichi Tsuchiya** — ["Fiend"](https://www.youtube.com/watch?v=N411-lFRIKk), from *Shin Megami Tensei
  III: Nocturne* © ATLUS. Original music: Tsukasa Masuko.
- Alice music: **Yaoguai Kai** — ["Shin Megami Tensei If... & IMAGINE - Alice's Theme (Triple Mix)"](https://www.youtube.com/watch?v=e6N6oxS-rZ0).
  Music composed by Kenichi Tsuchiya. Original music: Tsukasa Masuko.
- Cathedral of Shadows music: **Kenichi Tsuchiya** — ["Heretic Mansion - Shining Heaven"](https://www.youtube.com/watch?v=0dZvx9AVL3Q), from
  *Shin Megami Tensei III: Nocturne* © ATLUS. Original music: Tsukasa Masuko.
- Major boss music: **Tonica Glamourfool** (Tonica ★GF★, Foolish Glamrock) — ["Shin Megami Tensei II - Major Boss Battle [Remix]"](https://www.youtube.com/watch?v=sIxl0STgcmg),
  rearranged, mixed and mastered by them ([YouTube channel](https://www.youtube.com/@Tonica_Glamourfool)). Original music: Tsukasa Masuko.
- Base: [PSXRecomp](https://github.com/RetroPortingToolKit/psxrecomp) (PolyForm Noncommercial).
- Fusion calculator: resistances and skill descriptions from [megaten-fusion-tool](https://github.com/aqiu384/megaten-fusion-tool)
  by aqiu384 (public domain).
- NVIDIA DLSS (Streamline) and AMD FidelityFX: downloaded from the official sources during installation.

## For developers

Project rules: [CONTRIBUTING.md](CONTRIBUTING.md). Tasks: [docs/dev/tasks.md](docs/dev/tasks.md). Changes to
PSXRecomp: [docs/UPSTREAM.md](docs/UPSTREAM.md). Launcher: `bash tools/launcher/build.sh` (MSYS2 UCRT64 in
`C:\msys64`). Tests: `python -I tests/run_all.py`.
