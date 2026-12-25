#!/usr/bin/env python3
"""T071: build the battle music remix for the game (port/Taizo/src/taizo_bgm.c), on the user's PC.

Remix: "Battle Theme (Shin Megami Tensei II) - GaMetal Remix" by GaMetal — https://www.youtube.com/watch?v=a0TfDzOGcfY
(original music: Tsukasa Masuko).
Source: music/battle_remix.<mp3|m4a|webm|opus|ogg|flac|wav>. The loop points are times in the track, so any faithful
copy of it works (another encode only moves both points by the same few ms of encoder delay, which keeps the loop
seamless). A file whose length is not the track's is skipped with a warning: the install goes on and the game keeps
its own battle music.
Output: <exe dir>/music/battle_remix.tbgm = header "TBGM", rate, frames, loop start, loop end (u32 LE each), then
stereo S16 44100 Hz. Without the source this does nothing and the game keeps its own battle music.

The remix is at 144 BPM and repeats itself 68 bars (113.333 s, exactly 4998000 samples) later; the game loops from
180.0 s back to 66.667 s, before the quiet ending, with a 50 ms crossfade in the runtime. The level is matched to the
game's own battle music (TARGET_DBFS, measured from the game's SPU output).
    python -I tools/music/make_music.py [<repo root>] [--out <dir>]
"""
import argparse
import hashlib
import os
import shutil
import struct
import subprocess
import sys

SRC = os.path.join("music", "battle_remix.mp3")
EXTS = (".mp3", ".m4a", ".webm", ".opus", ".ogg", ".flac", ".wav")
REF_FRAMES = 9920512   # 224.955 s, the reference mp3 decoded at 44.1 kHz
LEN_TOLERANCE = 22050   # ±0.5 s at 44.1 kHz
SRC_SHA256 = "f36fc08d8fb2eb915974cccda021435de96157187f4c440b8b20482039edbb4f"
RATE = 44100
LOOP_START = 2940000   # 66.667 s
LOOP_END = 7938000     # 180.0 s
TARGET_DBFS = -18.0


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


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    ap = argparse.ArgumentParser()
    ap.add_argument("root", nargs="?", default=os.path.dirname(os.path.dirname(here)))
    ap.add_argument("--out", default=None)
    a = ap.parse_args()
    src = next((p for p in (os.path.join(a.root, "music", "battle_remix" + e) for e in EXTS) if os.path.isfile(p)),
               os.path.join(a.root, SRC))
    out_dir = a.out or os.path.join(a.root, "port", "Taizo", "build-release", "music")
    if not os.path.isfile(src):
        print("pulado: music\\battle_remix.mp3 não existe (o jogo usa a música de batalha original)")
        return
    with open(src, "rb") as f:
        exact = hashlib.sha256(f.read()).hexdigest() == SRC_SHA256
    r = subprocess.run([find_ffmpeg(a.root), "-v", "error", "-i", src, "-vn", "-ac", "2", "-ar", str(RATE),
                        "-f", "s16le", "-"], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if r.returncode:
        fail("ffmpeg: " + r.stderr.decode(errors="replace").strip())
    pcm = r.stdout
    frames = len(pcm) // 4
    if not exact and abs(frames - REF_FRAMES) > LEN_TOLERANCE:
        print(f"AVISO: {os.path.basename(src)} tem {frames / RATE:.1f} s; o remix do GaMetal tem "
              f"{REF_FRAMES / RATE:.1f} s. Não parece ser a mesma faixa (ou foi cortada): o jogo usa a música original.")
        return
    n = len(pcm) // 2
    samples = struct.unpack(f"<{n}h", pcm[:n * 2])
    rms = (sum(s * s for s in samples) / n) ** 0.5 / 32768
    gain = 10 ** (TARGET_DBFS / 20) / rms
    if gain > 1:
        gain = 1.0
    scaled = struct.pack(f"<{n}h", *(int(round(s * gain)) for s in samples))
    os.makedirs(out_dir, exist_ok=True)
    path = os.path.join(out_dir, "battle_remix.tbgm")
    with open(path + ".tmp", "wb") as f:
        f.write(b"TBGM" + struct.pack("<4I", RATE, frames, LOOP_START, LOOP_END))
        f.write(scaled)
    os.replace(path + ".tmp", path)
    print(f"ok: {path} ({frames / RATE:.1f} s, ganho {gain:.3f}, loop {LOOP_START / RATE:.3f}-{LOOP_END / RATE:.3f} s)")


if __name__ == "__main__":
    main()
