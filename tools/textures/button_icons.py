#!/usr/bin/env python3
"""T031: button icons per controller, made from the game's own HUD glyphs (Constitution art. I: built from the
player's disc on their PC; nothing from the game is stored in the repository).

SMT2 shows PlayStation buttons in three 4-bit HUD sheets of BIN/PACKA.BIN that share the CLUT block at VRAM (0,480):
the L1/R1 and L2/R2 page tabs, the single L1/R1 badges, and the round △ button of "△ = HELP" / "△ = STATUS". This
tool redraws those glyphs at palette-index level and writes the whole sheets as replacement textures (PSXRecomp /
DuckStation "texupload" names, keyed by the stock pixels the game uploads), for every palette the sheets are drawn
with: the 16 CLUT rows on the disc plus the palettes the game builds at run time (tools/textures/runtime_palettes.json,
found by tools/dev/find_palettes.py; the three sheets share them because they share the CLUT block).

New letters come from the game's own strokes: L, R, 1 and 2 are read from the stock tabs and badges; B is R with its
bar repeated, T is L's bar on a 2-texel stem, Z is the 2's bar and diagonal, a narrow letter drops one of the gap
columns. Inside the △ button the triangle's own colours (indices 6 and 11) draw the new letter.

    python tools/textures/button_icons.py <disc .bin> <out folder>
        -> <out>/<variant>/replacements/*.png for variant in xbox, switch, keyboard (PlayStation = the stock look)
"""
import json
import os
import shutil
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "disc"))
import extract  # noqa: E402
from iso9660 import Disc  # noqa: E402
from xxh3 import xxh3_64  # noqa: E402

SOURCE = "BIN/PACKA.BIN"
# stock pixel hash -> glyphs on that sheet: (kind, x0, x1, y, label key); x0..x1 = the key box's inside
SHEETS = {
    "D804A47BAA89B728": [("tab", 154, 167, 199, "L1"), ("tab", 169, 182, 199, "R1"),
                         ("tab", 218, 231, 67, "L2"), ("tab", 233, 246, 67, "R2"),
                         ("badge", 193, 202, 161, "R1"), ("badge", 209, 218, 165, "L1"),
                         ("tri", 16, 0, 148, "T"), ("tri", 48, 0, 208, "T")],
    "BCABB733612C4C3F": [("tri", 48, 0, 48, "T")],
    "E3421165365770CF": [("tab", 138, 151, 43, "L1"), ("tab", 153, 166, 43, "R1"),
                         ("badge", 129, 138, 25, "R1"), ("badge", 145, 154, 29, "L1"),
                         ("tri", 192, 0, 112, "T")],
}
# where the stock letters are read (2821 = D804...): tab letters 7 rows from y 199 / 67, badge letters 6 rows
STOCK = {"tabL": ("D804A47BAA89B728", 155, 160, 199), "tabR": ("D804A47BAA89B728", 170, 176, 199),
         "tab1": ("D804A47BAA89B728", 162, 165, 199), "tab2": ("D804A47BAA89B728", 225, 229, 67),
         "bR": ("D804A47BAA89B728", 193, 197, 161), "b1": ("D804A47BAA89B728", 200, 202, 161),
         "bL": ("D804A47BAA89B728", 209, 213, 165)}
VARIANTS = {
    "xbox": {"L1": "LB", "R1": "RB", "L2": "LT", "R2": "RT", "T": "Y"},
    "switch": {"L1": "L", "R1": "R", "L2": "ZL", "R2": "ZR", "T": "X"},
    "keyboard": {"L1": "Q", "R1": "W", "L2": "E", "R2": "R", "T": "A"},  # keybinds.ini defaults
}
STROKE, BACK, SHADE = 7, 12, 6          # tab / badge: letter, key face, face shading
TRI_HI, TRI_LO, TRI_FACE = 6, 11, 5     # △ button: the triangle's light and dark colours, the button face
# 5x5 letters for the round button and 1-texel letters the stock font lacks (drawn in the game's own colours)
SMALL = {
    "Y": ["#...#", ".#.#.", "..#..", "..#..", "..#.."],
    "X": ["#...#", ".#.#.", "..#..", ".#.#.", "#...#"],
    "A": [".###.", "#...#", "#####", "#...#", "#...#"],
}
THIN = {  # 1-texel strokes, 6 rows (badges): Q, W, E for the keyboard variant
    "Q": [".###.", "#...#", "#...#", "#.#.#", "#..#.", ".##.#"],
    "W": ["#...#", "#...#", "#.#.#", "#.#.#", "##.##", "#...#"],
    "E": ["#####", "#....", "####.", "#....", "#....", "#####"],
}
WIDE = {  # 2-texel strokes, 7 rows (tabs): Q, W, E, A for the keyboard variant
    "Q": [".####.", "##..##", "##..##", "##..##", "##.###", "##..##", ".###.#"],
    "W": ["##...##", "##...##", "##.#.##", "##.#.##", "#######", "###.###", "##...##"],
    "E": ["######", "##....", "##....", "#####.", "##....", "##....", "######"],
}


def fail(msg):
    print(f"button_icons: {msg}", file=sys.stderr)
    sys.exit(1)


class Sheet:
    def __init__(self, tim):
        _, self.fl, self.clut, self.rect, self.pix = tim
        self.w, self.h = self.rect[2] * 4, self.rect[3]
        self.idx = extract.texels(self.pix, self.rect[2], self.h, 0)

    def get(self, x, y):
        return self.idx[y * self.w + x]

    def put(self, x, y, v):
        self.idx[y * self.w + x] = v


def mask(sheet, x0, x1, y, rows, ink=STROKE):
    return ["".join("#" if sheet.get(x, y + r) == ink else "." for x in range(x0, x1 + 1)) for r in range(rows)]


def narrow(g):
    """Drop the middle gap column (a column with no ink in the letter's middle rows)."""
    w = len(g[0])
    for c in range(w // 2 - 1, w // 2 + 2):
        if 0 < c < w - 1 and all(row[c] == "." for row in g[1:3]):
            return [row[:c] + row[c + 1:] for row in g]
    return g


def fonts(sheets):
    st = {k: mask(sheets[h], x0, x1, y, 7 if k.startswith("tab") else 6) for k, (h, x0, x1, y) in STOCK.items()}
    L, R, one, two = st["tabL"], st["tabR"], st["tab1"], st["tab2"]
    w = len(R[0])
    B = [R[0], R[1], R[2], R[4], R[5], R[6], R[0]]          # R's bowl twice, closed by its bar
    B[3] = R[4]                                             # (the middle bar is R's second bar)
    T = [L[-1]] + ["." * ((len(L[-1]) - 2) // 2) + "##" + "." * ((len(L[-1]) - 1) // 2)] * 6
    Z = [two[-1], two[3], two[3], two[4], two[5], "##" + "." * (len(two[-1]) - 2), two[-1]]
    tab = {"L": L, "R": R, "1": one, "2": two, "B": B, "T": T, "Z": Z, **WIDE}
    tab["A"] = [".####.", "##..##", "##..##", "######", "##..##", "##..##", "##..##"]
    bR, bL = st["bR"], st["bL"]
    bB = [bR[0], bR[1], bR[0], bR[1], bR[1], bR[0]]
    bB[5] = bR[0]
    badge = {"R": bR, "L": bL, "1": st["b1"], "B": bB, **THIN}
    if w < 6:
        fail("unexpected stock R in the L1/R1 tab")
    return tab, badge


def layout(text, font, width):
    """Glyphs side by side with one blank column; narrowed until the label fits the box."""
    gl = [font[c] for c in text]
    for _ in range(3):
        total = sum(len(g[0]) for g in gl) + len(gl) - 1
        if total <= width:
            break
        k = max(range(len(gl)), key=lambda i: len(gl[i][0]))
        gl[k] = narrow(gl[k])
    total = sum(len(g[0]) for g in gl) + len(gl) - 1
    if total > width:
        fail(f"label {text!r} does not fit {width} texels")
    rows = ["" for _ in gl[0]]
    for i, g in enumerate(gl):
        for r in range(len(rows)):
            rows[r] += ("." if i else "") + g[r]
    return rows


def draw_label(sheet, x0, x1, y, text, font, rows):
    for r in range(rows):              # clear the stock letters to the key face
        for x in range(x0, x1 + 1):
            if sheet.get(x, y + r) in (STROKE, SHADE, 8):
                sheet.put(x, y + r, BACK)
    lab = layout(text, font, x1 - x0 + 1)
    lx = x0 + (x1 - x0 + 1 - len(lab[0]) + 1) // 2
    for r, row in enumerate(lab):
        for c, ch in enumerate(row):
            if ch == "#":
                sheet.put(lx + c, y + r, STROKE)


def draw_tri(sheet, x, y, letter):
    """The 9x9 round button at (x, y): the triangle becomes the button face, then a 5x5 letter in its colours."""
    for r in range(9):
        for c in range(9):
            if sheet.get(x + c, y + r) in (TRI_HI, TRI_LO) and 2 <= r <= 5:
                sheet.put(x + c, y + r, TRI_FACE)
    g = SMALL[letter]
    for r, row in enumerate(g):
        for c, ch in enumerate(row):
            if ch == "#":
                sheet.put(x + 2 + c, y + 2 + r, TRI_HI)
                if c + 1 < 5 and r + 1 < 5 and g[r + 1][c + 1] != "#" and g[r][c + 1] != "#":
                    sheet.put(x + 3 + c, y + 3 + r, TRI_LO)


def palettes(sheet, extra):
    """(name, 16-word palette) for every CLUT row of the TIM and every run-time palette of the shared CLUT block."""
    src = xxh3_64(sheet.pix)
    w, h = sheet.rect[2], sheet.rect[3]
    cdata = sheet.clut[4]
    words = struct.unpack("<%dH" % (len(cdata) // 2), cdata)
    seen = set()
    for k in range(0, len(words) - 15, 16):
        pal = tuple(words[k:k + 16])
        name = f"texupload-P4-{src:016X}-{xxh3_64(cdata[2 * k:2 * k + 32]):016X}-{w}x{h}-0-0-{w * 4}x{h}-P0-15"
        if name not in seen:
            seen.add(name)
            yield name, pal
    # A run-time palette is known only up to its range's end. Its other colours come from the full palette (a CLUT
    # row, or a full run-time one) that starts with the same words: when several keys match one draw, every image
    # then agrees. (Padding with CLUT row 0 painted the status-screen tabs yellow, 2026-12-24.)
    full = [tuple(words[k:k + 16]) for k in range(0, len(words) - 15, 16)]
    full += [tuple(ws) for lo, hi, ws in extra if lo == 0 and hi == 15 and len(ws) >= 16]
    for lo, hi, ws in sorted(extra, key=lambda e: -e[1]):
        known = tuple(ws)[:hi + 1]
        base = next((f for f in full if f[:hi + 1] == known), None)
        if base is None:  # no full palette shares the colours: keep the range but leave the unknown ones out
            print(f"  P{lo}-{hi} {src:016X}: no full palette starts with it, unknown colours transparent")
            base = known + (0,) * (16 - len(known))
        pal = known + base[len(known):16]
        full.append(pal)
        ph = xxh3_64(b"".join(v.to_bytes(2, "little") for v in tuple(ws)[:hi - lo + 1]))
        name = f"texupload-P4-{src:016X}-{ph:016X}-{w}x{h}-0-0-{w * 4}x{h}-P{lo}-{hi}"
        if name not in seen:
            seen.add(name)
            yield name, pal


def st_rgba(rgba, classes):
    out = bytearray(rgba)
    for k, c in enumerate(classes):
        if c == 0 or out[4 * k + 3] < 128:
            out[4 * k:4 * k + 4] = b"\0\0\0\0"
        else:
            out[4 * k + 3] = c
    return bytes(out)


def main(argv):
    if len(argv) != 3:
        print(__doc__)
        return 2
    disc, out = Disc(argv[1]), argv[2]
    lba, size = disc.find(SOURCE)
    tims = {f"{xxh3_64(t[4]):016X}": t for t in extract.scan_tims(disc.read(lba, size))}
    missing = [h for h in SHEETS if h not in tims]
    if missing:
        fail(f"HUD sheets not on this disc ({', '.join(missing)}): needs SMT2 Rev 1 with the v0.2.3 translation")
    extra_all = []
    if os.path.exists(extract.RUNTIME_PALETTES):
        with open(extract.RUNTIME_PALETTES, encoding="utf-8") as f:
            extra_all = [(e["min"], e["max"], e["words"]) for e in json.load(f)["palettes"] if e["texture"] in SHEETS]
    stock = {h: Sheet(tims[h]) for h in SHEETS}
    tab, badge = fonts(stock)
    total = 0
    for variant, labels in VARIANTS.items():
        rep = os.path.join(out, variant, "replacements")
        if os.path.isdir(rep):
            shutil.rmtree(rep)
        os.makedirs(rep)
        for h, glyphs in SHEETS.items():
            s = Sheet(tims[h])
            for kind, x0, x1, y, key in glyphs:
                if kind == "tab":
                    draw_label(s, x0, x1, y, labels[key], tab, 7)
                elif kind == "badge":
                    draw_label(s, x0, x1, y, labels[key], badge, 6)
                else:
                    draw_tri(s, x0, y, labels[key])
            for name, pal in palettes(s, extra_all):
                rgba = extract.to_rgba(s.idx, s.w, s.h, pal)
                extract.write_png(os.path.join(rep, name + ".png"), s.w, s.h, rgba)
                classes = extract.stp_classes(s.idx, pal)
                if classes:
                    extract.write_png(os.path.join(rep, extract.st_name(name) + ".png"), s.w, s.h,
                                      st_rgba(rgba, classes))
                total += 1
        # The game writes into part of a HUD sheet's VRAM after uploading it; without splitting, that drops the
        # sheet's upload identity and nothing matches (seen 2026-12-24: status screen L1/R1 unchanged until set)
        with open(os.path.join(out, variant, "config.yaml"), "w", encoding="utf-8", newline="\n") as f:
            f.write("MaxVRAMWriteSplits: 16\n")
        print(f"{variant}: {len(os.listdir(rep))} images")
    print(f"button icons -> {out} ({total} palettes)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
