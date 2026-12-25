#!/usr/bin/env python3
"""Launcher icon (SMT2.exe), drawn from scratch (no game or cover art, Constitution art. I.1).

An eight-petal lotus inside a ring (the Taizōkai mandala's centre, after which Taizo is named) in dark red on black,
with a roman "II" in the middle. Writes smt2.ico (16..256 px) next to taizo.rc; build.sh embeds it.

    python tools/launcher/make_icon.py   (needs Pillow)
"""
import math
import os

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
SIZES = (16, 20, 24, 32, 40, 48, 64, 96, 128, 256)
S = 1024  # drawn large, then reduced (smooth edges)


def draw():
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    c = S / 2
    d.ellipse((24, 24, S - 24, S - 24), fill=(14, 8, 10, 255), outline=(150, 28, 34, 255), width=40)
    for k in range(8):  # petals: ellipses rotated around the centre
        a = k * math.pi / 4
        petal = Image.new("RGBA", (S, S), (0, 0, 0, 0))
        pd = ImageDraw.Draw(petal)
        pd.ellipse((c - 95, c - 400, c + 95, c - 110), fill=(120, 20, 28, 255), outline=(200, 60, 60, 255), width=12)
        im.alpha_composite(petal.rotate(-math.degrees(a), resample=Image.BICUBIC, center=(c, c)))
    d.ellipse((c - 170, c - 170, c + 170, c + 170), fill=(20, 10, 12, 255), outline=(200, 60, 60, 255), width=18)
    font = None
    for name in ("C:/Windows/Fonts/timesbd.ttf", "C:/Windows/Fonts/georgiab.ttf", "C:/Windows/Fonts/arialbd.ttf"):
        if os.path.exists(name):
            font = ImageFont.truetype(name, 250)
            break
    if font is None:
        font = ImageFont.load_default()
    d.text((c, c + 8), "II", font=font, fill=(236, 214, 190, 255), anchor="mm")
    return im


def main():
    im = draw()
    out = os.path.join(HERE, "smt2.ico")
    im.save(out, sizes=[(s, s) for s in SIZES])
    im.resize((256, 256), Image.LANCZOS).save(os.path.join(HERE, "smt2_icon.png"))
    print("wrote", out)


if __name__ == "__main__":
    main()
