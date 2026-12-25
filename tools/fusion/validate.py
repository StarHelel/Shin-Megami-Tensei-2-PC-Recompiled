#!/usr/bin/env python3
"""Run the game's own fusion code (MIPS, in Unicorn) and compare it with engine.js.

    python validate.py DISC.bin DATA.json [TRIPLES [SEED]]     needs `pip install unicorn` and node on PATH
"""
import itertools
import json
import pathlib
import random
import struct
import subprocess
import sys
import tempfile

from unicorn import UC_ARCH_MIPS, UC_HOOK_CODE, UC_MODE_LITTLE_ENDIAN, UC_MODE_MIPS32, Uc
from unicorn.mips_const import UC_MIPS_REG_2, UC_MIPS_REG_29, UC_MIPS_REG_31, UC_MIPS_REG_4, UC_MIPS_REG_PC

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from extract import OVL, Game as Files  # noqa: E402

TWO, THREE, SKILLS = 0x801E4270, 0x801E5874, 0x801E7154
RAND, FLAG, SLOT = 0x800D10DC, 0x8006706C, 0x801FB238
IDS, RESULT, HERO, PARTY, NEWSK = 0x1FC342, 0x1FC60E, 0x1FC8B6, 0x1FC8A8, 0x1FD4AC
STACK, STOP = 0x80008000, 0x80000100


class Game:
    def __init__(self, disc, flags):
        g = Files(disc)
        self.u = u = Uc(UC_ARCH_MIPS, UC_MODE_MIPS32 | UC_MODE_LITTLE_ENDIAN)
        u.mem_map(0, 0x200000)                      # KSEG0 is physical memory + 0x80000000
        u.mem_write(0x10000, g.exe[0x800:])
        u.mem_write(OVL & 0x1FFFFF, g.unite)
        self.flags, self.steps = flags, 0
        for a, f in ((RAND, self.on_rand), (FLAG, self.on_flag), (SLOT, self.on_slot)):
            u.hook_add(UC_HOOK_CODE, f, begin=a, end=a)

    def ret(self, v):
        self.u.reg_write(UC_MIPS_REG_2, v)
        self.u.reg_write(UC_MIPS_REG_PC, self.u.reg_read(UC_MIPS_REG_31))

    def on_rand(self, *_):
        self.ret(self.rand[self.i % len(self.rand)])
        self.i += 1

    def on_flag(self, *_):
        f = self.u.reg_read(UC_MIPS_REG_4)
        self.ret(1 if self.have >> self.flags.index(f) & 1 else 0)

    def on_slot(self, *_):                           # where in the party a demon is: the ingredient's own number
        self.ret(2 + self.ids.index(self.u.reg_read(UC_MIPS_REG_4) & 0xFFFF))

    def call(self, f):
        self.u.reg_write(UC_MIPS_REG_29, STACK)
        self.u.reg_write(UC_MIPS_REG_31, STOP)
        self.u.emu_start(f, STOP)

    def fuse(self, ids, rand, have, hero):
        self.rand, self.have, self.i, self.ids = rand, have, 0, ids
        u = self.u
        a, b, c = (list(ids) + [0xFFFF])[:3]
        u.mem_write(IDS, struct.pack("<HHHH", a, b, 0, c))
        u.mem_write(HERO, struct.pack("<H", hero))
        u.mem_write(RESULT, b"\0\0")
        self.call(TWO if len(ids) == 2 else THREE)
        return struct.unpack("<H", u.mem_read(RESULT, 2))[0]

    def inherit(self, new, ids, known):
        self.ids, u = ids, self.u
        a, b, c = (list(ids) + [0xFFFF])[:3]
        u.mem_write(IDS, struct.pack("<HHHH", a, b, 0, c))
        u.mem_write(RESULT, struct.pack("<H", new))
        for i, k in enumerate(known):
            u.mem_write(PARTY + 0x70 * (2 + i) + 0x34, bytes((k + [255] * 6)[:6]))
        self.call(SKILLS)
        return [x for x in u.mem_read(NEWSK, 6) if x != 255]


NODE = r"""
const fs=require("fs"),{makeEngine}=require(process.argv[1]);
const E=makeEngine(JSON.parse(fs.readFileSync(process.argv[2],"utf8")));
const {cases,skills}=JSON.parse(fs.readFileSync(process.argv[3],"utf8"));
const out=cases.map(([ids,rand,have,hero])=>{
  let i=0; const opt={have,hero,rand:()=>rand[i++%rand.length]};
  return ids.length===2?E.two(ids[0],ids[1],opt):E.three(ids[0],ids[1],ids[2],opt)});
process.stdout.write(JSON.stringify({flags:E.FLAGS,out,skills:skills.map(s=>E.inherit(...s))}));
"""


def node(data, cases, skills=()):
    with tempfile.TemporaryDirectory() as tmp:       # a file: node can cut a large standard input short
        f = pathlib.Path(tmp) / "cases.json"
        f.write_text(json.dumps({"cases": cases, "skills": skills}))
        r = subprocess.run(["node", "-e", NODE, str(HERE / "engine.js"), str(pathlib.Path(data).resolve()), str(f)],
                           capture_output=True, text=True)
    return json.loads(r.stdout) if r.returncode == 0 else sys.exit(r.stderr)


def main(disc, data, triples=100000, seed=1):
    dem = {e["id"]: e for e in json.loads(pathlib.Path(data).read_text(encoding="utf8"))["demons"]}
    flags = node(data, [])["flags"]
    g, rnd, every = Game(disc, flags), random.Random(int(seed)), 2 ** len(flags) - 1
    ids = list(dem)
    dice = lambda: [rnd.randrange(256) for _ in range(97)]
    cases = []
    if int(seed) == 1:                               # the fixed part; other seeds only add random triples
        cases += [([a, b], dice(), every, rnd.randrange(1, 100)) for a in ids for b in ids if a != b]
        cases += [([a, b], dice(), rnd.randrange(every + 1), rnd.randrange(1, 100)) for a in ids for b in ids if a < b]
        cases += [([a, b], [0], every, h) for a in range(50, 58) for b in range(50, 58) if a != b for h in range(1, 100)]
    n2 = len(cases)
    if int(seed) == 1:
        el = list(range(50, 58))
        cases += [(list(t), [0], every, 50) for t in itertools.permutations(el, 3)]
        cases += [([a, b, c], dice(), every, 50) for a in el for b in el if a < b for c in ids if c not in (a, b)]
    human = [i for i in ids if dem[i]["race"] in (15, 26)]
    light = [i for i in ids if dem[i]["race"] < 27]
    sp = json.loads(pathlib.Path(data).read_text(encoding="utf8"))["t"]["trios"]
    for t in sp:
        cases += [(list(p), [0], h, 50) for p in itertools.permutations(t[:3]) for h in (0, every)]
    for _ in range(int(triples)):
        t = rnd.sample(rnd.choice((ids, ids, light, light)), 3)
        if rnd.random() < 0.1:
            t[rnd.randrange(3)] = rnd.choice(human)
            if len(set(t)) < 3:
                continue
        cases.append((t, dice() + list(range(256)), rnd.choice((every, every, rnd.randrange(every + 1))), rnd.randrange(5, 100)))
    skills = []
    for _ in range(20000):
        t = rnd.sample(ids, rnd.choice((3, 4)))
        skills.append((t[0], t[1:], [rnd.sample(range(90), rnd.randrange(7)) if rnd.random() < 0.7
                                     else dem[x]["sk"] for x in t[1:]]))
    js = node(data, cases, skills)
    name = lambda x: f"{dem[x]['game']}/{dem[x]['race']}/{dem[x]['lvl']}" if x in dem else str(x)
    bad = 0
    for c, r in zip(cases, js["out"]):
        q = g.fuse(*c)
        if q != r:
            bad += 1
            if bad <= 25:
                print("DIFF", [name(x) for x in c[0]], f"have={c[2]:#x} hero={c[3]} game={name(q)} engine={name(r)}")
    wrong = 0
    for s, r in zip(skills, js["skills"]):
        q = g.inherit(*s)
        if q != r:
            wrong += 1
            if wrong <= 5:
                print("DIFF skills", s, f"game={q} engine={r}")
    print(f"{n2} pairs and {len(cases) - n2} triples checked against the game's code: {bad} differences")
    print(f"{len(skills)} skill lists: {wrong} differences")
    return 1 if bad or wrong else 0


if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    sys.exit(main(*sys.argv[1:]))
