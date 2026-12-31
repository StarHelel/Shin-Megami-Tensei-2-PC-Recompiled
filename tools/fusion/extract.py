#!/usr/bin/env python3
"""Read the demon fusion data of Shin Megami Tensei II (PS1, SLPM-86924) from the user's own disc image.

    python extract.py DISC_EN.bin SITE_DATA_DIR OUT.json

The fusion rules, tables, levels, races, skills, names and conditions come from the game. Resistances, attack values
and skill descriptions come from aqiu384/megaten-fusion-tool (public domain), matched to the game's demons by level, HP
and MP. The output is game-derived, so it belongs in build/, never in git (Constitution art. I.2).
"""
import json
import pathlib
import struct
import sys
import unicodedata

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "disc"))
from iso9660 import Disc  # noqa: E402

EXE_TA, OVL = 0x80010000, 0x801E40F8                    # load addresses of the EXE and of BIN/UNITE.BIN
DEMONS, NDEMON, SKILLS = 0x801046DE, 255, 0x80112760    # 32 and 6 bytes each
SPECIES, FIRST, LOCK_OUT, LOCK_IN = 0x801FBF2C, 0x801FBF90, 0x801FBE20, 0x801FBE70
# Skills that always come together, so elimination cannot tell them apart (the lists have the same order).
TWINS = {138: "Autofire", 139: "Shrapnel", 124: "Needle Rush", 107: "Stone Bite"}
RESIST = 0x801172AC                                     # 16 resistances of 4 bits for each type (demon record +0x0D)
# Where the game's code disagrees with the site: Howl moves the moon 4 phases (0x80082180).
FIXES = {"Howl": {"effect": "Advance Moon by 4 phases"}}
TREE, LEAF = 0x80117EC4, 0x801187A4                     # the game's text compression: a 16-way Huffman tree


class Game:
    def __init__(self, disc):
        d = Disc(disc)
        files = {p.rsplit("/", 1)[-1]: (lba, size) for p, lba, size in d.walk()}
        self.exe, self.unite = d.read(*files["SLPM_869.24"]), d.read(*files["UNITE.BIN"])

    def ex(self, a, n):
        return self.exe[a - EXE_TA + 0x800:a - EXE_TA + 0x800 + n]

    def ov(self, a, n):
        return self.unite[a - OVL:a - OVL + n]

    def u16(self, a):
        return struct.unpack("<H", self.ex(a, 2))[0]

    def text(self, a):
        out, high, node = "", True, 0
        while len(out) < 200:
            b = self.ex(a, 1)[0]
            n = b >> 4 if high else b & 15
            a, high = a + (not high), not high
            e, s = self.u16(TREE + node + n * 2), self.u16(LEAF + node + n * 2)
            if e == 0x7FFF:
                break
            if not e & 0x8000:
                node = e & 0xFFFE
                continue
            node = 0
            if e & 0x4000:                               # control code
                if s == 0x4544:                          # "ED": end
                    out = unicodedata.normalize("NFKC", out)
                    return out.replace("\u2010", "-").replace("\u2019", "'").strip()
                out += " "
            else:
                out += s.to_bytes(2, "big").decode("cp932")
        sys.exit(f"text at {a:08x} could not be read: is this the patched English disc?")

    def names(self, base, n, two_level):
        if two_level:
            data = base + self.u16(base)
            return [self.text(data + self.u16(base + 2 * i + 2)) for i in range(n)]
        return [self.text(base + self.u16(base + 2 * i)) for i in range(n)]


def groups(b, k):
    r = []
    for i in range(0, len(b), k):
        if b[i] == 255:
            return r
        r.append(list(b[i:i + k]))
    sys.exit("a table has no end mark")


def main(disc, site, out):
    g = Game(disc)
    ov = lambda a, n: list(g.ov(a, n))
    site = pathlib.Path(site)
    load = lambda n: json.loads((site / n).read_text(encoding="utf8"))
    sdem, sskill, comp = load("demon-data.json"), load("skill-data.json"), load("comp-config.json")
    gname, grace = g.names(0x80102962, NDEMON, False), g.names(0x801043F8, 41, False)
    gskill, gitem = g.names(0x80113486, 160, True), g.names(0x80114952, 300, True)
    assert gname[0] == "Satan" and gname[251] == "Slime" and grace[35] == "Tyrant" and gskill[1] == "Agilao", "names moved"

    first = list(g.ex(FIRST, 41))
    tribe, k = list(g.ex(SPECIES, 48)), {}
    for n, v in sdem.items():
        k.setdefault((v["stats"][0], v["stats"][1]), []).append(n)
    demons, seen, ids_of, race_site, res = [], set(), {}, {}, {}
    for i in range(NDEMON):
        r = g.ex(DEMONS + 32 * i, 32)
        hp, mp = struct.unpack_from("<HH", r, 1)
        race = next(j for j in range(1, 41) if i < first[j])
        e = {"id": i, "race": race, "lvl": r[0], "lc": 0 if r[11] < 0x70 else 1 if r[11] < 0x90 else 2,
             "game": gname[i], "hp": hp, "mp": mp, "sk": [x for x in r[16:22] if x != 255]}
        item = r[25] | (r[29] & 1) << 8                  # 9 bits: the gems are 288 to 299
        e["drop"] = None if r[25] == 255 else gitem[item]
        near = k.get((hp, mp), [])
        s = next((n for n in near if sdem[n]["lvl"] == r[0]), near[0] if near else None)
        if s:
            assert s not in seen, s
            v = sdem[s]
            seen.add(s)
            race_site.setdefault(race, v["race"])
            # What the site says must agree with the game: CP, and one text per value of the resistance table.
            assert v["stats"][2] == r[27], f"CP of {s}"
            low = [n for b in g.ex(RESIST + 8 * r[13], 8) for n in (b >> 4, b & 15)]
            assert all(res.setdefault(n, c) == c for n, c in zip(low, v["resists"])), f"resistances of {s}"
            e.update(site=s, stats=list(r[5:11]), cp=v["stats"][2], atks=v["atks"], resists=v["resists"],
                     align=v["align"], dropSite=e["drop"] if item >= 288 else v.get("drop"))
            for x in e["sk"]:
                ids_of.setdefault(x, []).append(set(v["skills"]))
            if len(e["sk"]) != len(v["skills"]):
                print(f"note: {s} has {len(e['sk'])} skills in the game and {len(v['skills'])} on the site")
        demons.append(e)
    assert seen == set(sdem), f"demons of the site not found in the game: {set(sdem) - seen}"

    # Skill id -> the site's entry: the same name, or the one that every demon with that id has in common.
    fold = lambda t: "".join(c for c in t.lower() if c.isalnum())
    byname, skill_site = {}, {}
    for n in sskill:
        byname[fold(n)] = n
    cand = {x: set.intersection(*v) for x, v in ids_of.items()}
    assert all(n in cand[x] for x, n in TWINS.items())
    skill_site.update(TWINS)
    used = set(TWINS.values())
    for x, v in cand.items():
        if x in skill_site:
            continue
        n = byname.get(fold(gskill[x]))
        if n in v:
            skill_site[x] = n
            used.add(n)
    while True:
        left = {x: v - used for x, v in cand.items() if x not in skill_site}
        one = [x for x, v in left.items() if len(v) == 1]
        if not one:
            break
        skill_site[one[0]] = left[one[0]].pop()
        used.add(skill_site[one[0]])
    skills = []
    for x in range(160):
        n = skill_site.get(x) or (byname.get(fold(gskill[x])) if byname.get(fold(gskill[x])) not in used else None)
        used.add(n)
        rec = dict(sskill.get(n, {}), id=x, game=gskill[x], site=n or gskill[x])
        if x < 0x68 and rec.get("cost", 0) > 1000:
            assert rec["cost"] - 1000 == g.ex(SKILLS + 6 * x + 3, 1)[0], f"cost of {gskill[x]}"
        rec.update(FIXES.get(gskill[x], {}))
        if n or x in cand:
            skills.append(rec)
    for n, v in sskill.items():
        if n not in used:
            skills.append(dict(v, id=1000 + len(skills), game=n, site=n))
    assert all(x in skill_site for x in cand), "skills of the game not matched to the site"

    lock = lambda a, n: {i: f for i, f in groups(g.ex(a, n), 2)}
    tables = {
        "first": first, "tribe": tribe, "race2": ov(0x801EB5A0, 676), "same": ov(0x801EB4C0, 44),
        "elemPair": ov(0x801EB480, 64), "human": ov(0x801EB4EC, 8), "elem": ov(0x801EB4F4, 172),
        "tribeRaces": [[x for x in ov(0x801EB844 + 3 * t, 3) if x != 255] for t in range(14)],
        "elem3": ov(0x801EB870, 8), "tribePair": ov(0x801EB878, 144), "triRace": ov(0x801EB908, 176),
        "pairs": groups(g.ov(0x801EB9B8, 64), 3), "trios": groups(g.ov(0x801EB9D8, 64), 4),
        "lockOut": lock(LOCK_OUT, 0x50), "lockIn": lock(LOCK_IN, 0x30),
        "inherit": [g.ex(DEMONS + 32 * i + 0x1C, 1)[0] & 15 for i in range(NDEMON)],
        "skills": [list(g.ex(DEMONS + 32 * i + 0x10, 6)) for i in range(NDEMON)],
        "skillType": [g.ex(SKILLS + 6 * i, 1)[0] & 15 for i in range(160)],
    }
    races = [{"game": grace[i], "site": race_site.get(i, grace[i])} for i in range(41)]
    blob = {"demons": demons, "races": races, "skills": skills, "t": tables}
    pathlib.Path(out).write_text(json.dumps(blob, ensure_ascii=False, separators=(",", ":")), encoding="utf8")
    print(f"{out}: {len(seen)} demons, {len(skills)} skills ({len(skill_site)} matched), {len(races)} races")


if __name__ == "__main__":
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    main(*sys.argv[1:])
