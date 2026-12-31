#!/usr/bin/env python3
"""T071, T080, T081, T091, T096: build the replacement music for the game (port/Taizo/src/taizo_bgm.c), on the user's PC.

  battle_remix    "Battle Theme (Shin Megami Tensei II) - GaMetal Remix" by GaMetal
                  https://www.youtube.com/watch?v=a0TfDzOGcfY (original music: Tsukasa Masuko)
  fiend_nocturne  "Fiend" by Kenichi Tsuchiya, from Shin Megami Tensei III: Nocturne
                  https://www.youtube.com/watch?v=N411-lFRIKk (uploaded by Megaten Music)
  alice_triple_mix  "Shin Megami Tensei If... & IMAGINE - Alice's Theme (Triple Mix)" by Yaoguai Kai
                  https://www.youtube.com/watch?v=e6N6oxS-rZ0 (music: Kenichi Tsuchiya)
  cathedral_nocturne  "Heretic Mansion - Shining Heaven" by Kenichi Tsuchiya, from Shin Megami Tensei III: Nocturne
                  https://www.youtube.com/watch?v=0dZvx9AVL3Q (uploaded by Megaten Music)
  major_boss_remix  "Shin Megami Tensei II - Major Boss Battle [Remix]" by Tonica Glamourfool (Foolish Glamrock)
                  https://www.youtube.com/watch?v=sIxl0STgcmg (original music: Tsukasa Masuko)

Source: music/<name>.<mp3|m4a|webm|opus|ogg|flac|wav> (the user's own file), else the one in music/pack (the installer's
download, deps.json "packs"). The loop points are times in the track, so any faithful copy of
it works (another encode only moves both points by the same few ms of encoder delay, which keeps the loop seamless).
A file whose length is not the track's is skipped with a warning: the install goes on and the game keeps its own music.
Output: <exe dir>/music/<name>.tbgm = header "TBGM", rate, frames, loop start, loop end (u32 LE each), then stereo S16
44100 Hz. Without the source this does nothing and the game keeps its own music.

Loops (50 ms crossfade in the runtime): the remix is at 144 BPM and repeats itself 68 bars (113.333 s, exactly 4998000
samples) later: 180.0 s back to 66.667 s, before the quiet ending. "Fiend" repeats itself 4233577 samples (96.0 s)
later: 123.0 s back to 27.0 s. The Triple Mix repeats itself 3528859 samples (80.0 s) later: 145.0 s back to 65.0 s,
before the long quiet ending. "Heretic Mansion" repeats itself 4088052 samples (92.7 s) later: 177.0 s back to 84.3 s,
before its fade-out. The boss remix is at 117 BPM and plays whole: its orchestral ending stops 128 bars (11579077 samples)
after the beat first comes in, so 282.6 s goes back to 20.0 s, on that beat. The level is matched to the music each one replaces (dbfs, measured from the game's SPU
output).
    python -I tools/music/make_music.py [<repo root>] [--out <dir>]
"""
import argparse
import hashlib
import os
import shutil
import struct
import subprocess
import sys

EXTS = (".mp3", ".m4a", ".webm", ".opus", ".ogg", ".flac", ".wav")
LEN_TOLERANCE = 22050   # ±0.5 s at 44.1 kHz
RATE = 44100
TRACKS = (  # frames: the reference mp3 decoded at 44.1 kHz
    {"name": "battle_remix", "what": "o remix do GaMetal", "kept": "a música de batalha original",
     "sha256": "f36fc08d8fb2eb915974cccda021435de96157187f4c440b8b20482039edbb4f",
     "frames": 9920512, "loop": (2940000, 7938000), "dbfs": -18.0},
    {"name": "fiend_nocturne", "what": "a faixa \"Fiend\" do Nocturne", "kept": "a música original dos fiends",
     "sha256": "b4928c6d2b08bc6de1270a3a3629c127cb10d6afa6cf869f600435a922331b8d",
     "frames": 9033728, "loop": (1190700, 1190700 + 4233577), "dbfs": -16.8},
    {"name": "alice_triple_mix", "what": "o Triple Mix do Yaoguai Kai", "kept": "a música original da Alice",
     "sha256": "169801d9f7073ff35117715687fd492c3629fcc3918cd6ff76347f00b013be18",
     "frames": 12518400, "loop": (2866500, 2866500 + 3528859), "dbfs": -17.6},  # -16.8 in the loop
    {"name": "cathedral_nocturne", "what": "a faixa \"Heretic Mansion\" do Nocturne", "kept": "a música original da catedral",
     "sha256": "19af62d83374a9920df569c38665270da8279373fa8f8b91bdd31e51e7a7cffe",
     "frames": 9736192, "loop": (7805700 - 4088052, 7805700), "dbfs": -21.6},  # -21.3 in the loop
    {"name": "major_boss_remix", "what": "o remix do Tonica Glamourfool", "kept": "a música original dos chefes principais",
     "sha256": "1c0081e2f4d2dc836e80fbfb76366f7ac5fe201c91dac7adb7f9b0deb03ad62d",
     "frames": 12732416, "loop": (884000, 884000 + 11579077), "dbfs": -20.6},  # -20.4 in the loop
)


def fail(msg):
    print(f"ERRO: {msg}", file=sys.stderr)
    sys.exit(1)


def find_ffmpeg(root):
    for base, _, files in os.walk(os.path.join(root, "third_party", "ffmpeg")):
        if "ffmpeg.exe" in files:
            return os.path.join(base, "ffmpeg.exe")
    exe = shutil.which("ffmpeg")
    if not exe:
        fail("ffmpeg não encontrado (third_party\\ffmpeg)")
    return exe


def build(root, out_dir, t):
    name = t["name"]
    src = next((p for d in ("music", os.path.join("music", "pack")) for e in EXTS
                if os.path.isfile(p := os.path.join(root, d, name + e))), None)
    if not src:
        print(f"pulado: music\\{name}.mp3 não existe (o jogo usa {t['kept']})")
        return
    with open(src, "rb") as f:
        exact = hashlib.sha256(f.read()).hexdigest() == t["sha256"]
    r = subprocess.run([find_ffmpeg(root), "-v", "error", "-i", src, "-vn", "-ac", "2", "-ar", str(RATE),
                        "-f", "s16le", "-"], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if r.returncode:
        fail("ffmpeg: " + r.stderr.decode(errors="replace").strip())
    pcm = r.stdout
    frames = len(pcm) // 4
    if not exact and abs(frames - t["frames"]) > LEN_TOLERANCE:
        print(f"AVISO: {os.path.basename(src)} tem {frames / RATE:.1f} s; {t['what']} tem "
              f"{t['frames'] / RATE:.1f} s. Não parece ser a mesma faixa (ou foi cortada): o jogo usa {t['kept']}.")
        return
    n = len(pcm) // 2
    samples = struct.unpack(f"<{n}h", pcm[:n * 2])
    rms = (sum(s * s for s in samples) / n) ** 0.5 / 32768
    gain = min(1.0, 10 ** (t["dbfs"] / 20) / rms)
    scaled = struct.pack(f"<{n}h", *(int(round(s * gain)) for s in samples))
    os.makedirs(out_dir, exist_ok=True)
    path = os.path.join(out_dir, name + ".tbgm")
    start, end = t["loop"]
    with open(path + ".tmp", "wb") as f:
        f.write(b"TBGM" + struct.pack("<4I", RATE, frames, start, end))
        f.write(scaled)
    os.replace(path + ".tmp", path)
    print(f"ok: {path} ({frames / RATE:.1f} s, ganho {gain:.3f}, loop {start / RATE:.3f}-{end / RATE:.3f} s)")


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    ap = argparse.ArgumentParser()
    ap.add_argument("root", nargs="?", default=os.path.dirname(os.path.dirname(here)))
    ap.add_argument("--out", default=None)
    a = ap.parse_args()
    for t in TRACKS:
        build(a.root, a.out or os.path.join(a.root, "port", "Taizo", "build-release", "music"), t)


if __name__ == "__main__":
    main()
