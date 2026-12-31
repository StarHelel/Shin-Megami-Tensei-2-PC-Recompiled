# SMT2 Fusion Calculator

A single Windows program with every demon fusion of Shin Megami Tensei II (PS1), including all three-demon recipes. It
does what the [megaten-fusion-tool page for SMT2](https://aqiu384.github.io/megaten-fusion-tool/smt2/demons) does, and
adds what the game's own code says: triples, dark races, elements, the exact chances of random fusions, inherited skills
and the story events that unlock some demons. Some fusions depend on your hero's level: set it at the top of the window.

Build it with `bash tools/fusion/build.sh`. It needs `disc/smt2_en.bin` (your own disc with the English patch) and
writes `SMT2FusionCalculator.exe` at the repository root. The data comes from the disc, so it never goes into git.

**Android:** `ANDROID_HOME=/path/to/sdk bash tools/fusion/android/build.sh` writes `SMT2FusionCalculator.apk` (Android
8.0 or newer, no permissions, works offline) with the same content and a touch layout. Copy the file to the phone and
open it to install. The signing key is made on the first build in `cache/android`: keep that folder, or updates will not
install over the app.

| File | What it does |
|---|---|
| `extract.py` | Reads demons, races, skills, fusion tables and conditions from the disc (EXE and `BIN/UNITE.BIN`) |
| `engine.js` | The fusion rules, ported from the game's code |
| `validate.py` | Runs the original MIPS code in Unicorn and compares it with `engine.js` |
| `app.html`, `ui.js` | The interface |
| `android/` | The Android app: one WebView with the page inside, and its build script |
| `fusion.cpp`, `fusion.rc` | The window (WebView2, included in Windows 11) |

Last validation: 102,699 pairs (every ordered pair, plus random story flags and element pairs at all hero levels) and
about 3.8 million triples, with no differences. The chances shown for fusions with humans were compared with simulated
fusions in the ported engine.

The game stores one flag per story condition. The event behind each one comes from a
[Japanese page about the PS1 game](http://daisanhinanjo.nobody.jp/). The one for Cerberus is not there: it was deduced from
the event code and a player's log, and has not been confirmed in the game.

A demon's own skills are the ones in the game's table. A fused demon also inherits skills until it knows six, so the one
in your party can know more: its page lists what it can inherit, and each recipe shows what it passes on.

Resistances, attack values and skill descriptions come from megaten-fusion-tool (public domain). `extract.py` stops if
the resistances, CP or MP costs differ from the game's. The items demons drop come from the game: megaten-fusion-tool
differs for Tiamat, Parvati and Bodyconian. Its Howl moves the moon 8 phases, but the game's code moves it 4. That page also lists
Ashtar + Ishtar = Astaroth as a special fusion. The PS1 game's table does not have it, so it is not here.
