#!/usr/bin/env python3
"""Cheat Engine table that edits the skills of the demons in the party (T100).

    python make_ct.py DISC_EN.bin OUT.CT

Skill names, costs and the bytes that locate the game's memory are read from the player's own disc, so the table is
game data: it stays out of the repository.

Character records: 0x801FC8A8, 0x70 bytes each. 0 hero, 1 heroine (their magic is stored elsewhere), 2..13 the twelve
demons, 14..21 enemies. +0x34..+0x39 = six skills, any kind in any place: the game lists ids below 0x40 under MAGIC and
the others under EXTRA. +0x3A = one more, only for demons met as enemies (Flee, Guard, Call Ally...): the player's
menus never offer it, so it is left out. 0xFF = empty. +0x5D = name.

The list leaves out the enemies' skills: only those that some demon knows by itself, plus Eltra and Mapper, the
heroine's.

The port keeps the console's RAM in a static array whose address changes with every build, so the table searches
Taizo.exe for a piece of the game's code (24 bytes at 0x80069000; it is there once) and addresses are relative to it.
"""
import pathlib
import sys
from xml.sax.saxutils import escape

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "fusion"))
from extract import DEMONS, NDEMON, SKILLS, Game  # noqa: E402

RECORDS, SIZE, FIRST, COUNT = 0x801FC8A8, 0x70, 2, 12
SKILL, NAME, EXTRA, HP_COST, EMPTY = 0x34, 0x5D, 0x40, 0x68, 255
ANCHOR = 0x80069000
HEROINE = {32, 57}                                      # Eltra and Mapper: magic that no demon knows by itself
LIST = "Lista de skills"

SCRIPT = """[ENABLE]
aobscanmodule(taizo_ram,Taizo.exe,{sig})
registersymbol(taizo_ram)

[DISABLE]
unregistersymbol(taizo_ram)
"""


def skill_list(g):
    names = g.names(0x80113486, 160, True)
    own = {x for d in range(NDEMON) for x in g.ex(DEMONS + 32 * d + 0x10, 6)} | HEROINE
    rows = [(EMPTY, "(vazio)")]
    for i, n in enumerate(names):
        if i not in own:
            continue
        cost = g.ex(SKILLS + 6 * i + 3, 1)[0]
        t = f"{'EXTRA' if i >= EXTRA else 'MAGIC'} - {n} ({f'HP {cost}%' if i >= HP_COST else f'MP {cost}'})"
        rows.append((i, t))
    return rows


def main(disc, out):
    g, ids = Game(disc), iter(range(1000))
    assert g.names(0x80113486, 160, True)[1] == "Agilao", "names moved: is this the patched English disc?"
    rows = "\n".join(f"{i}:{t}" for i, t in skill_list(g))

    def entry(desc, body, kids=(), options=""):
        inner = f"<CheatEntries>\n{''.join(kids)}</CheatEntries>\n" if kids else ""
        return (f'<CheatEntry>\n<ID>{next(ids)}</ID>\n<Description>"{escape(desc)}"</Description>\n{options}{body}'
                f"{inner}</CheatEntry>\n")

    def at(a):
        return f"<Address>taizo_ram+{a - ANCHOR:X}</Address>\n"

    byte = "<ShowAsSigned>0</ShowAsSigned>\n<VariableType>Byte</VariableType>\n"
    demons = []
    for d in range(COUNT):
        r = RECORDS + SIZE * (FIRST + d)
        kids = [entry(f"Skill {s + 1}",
                      f"<DropDownListLink>{LIST}</DropDownListLink>\n" + byte + at(r + SKILL + s)) for s in range(6)]
        demons.append(entry(f"Demônio {d + 1}", "<VariableType>String</VariableType>\n<Length>16</Length>\n"
                            "<Unicode>0</Unicode>\n<CodePage>0</CodePage>\n<ZeroTerminate>1</ZeroTerminate>\n"
                            + at(r + NAME), kids, '<Options moHideChildren="0"/>\n'))
    # The one entry that holds the list; the others link to it by name.
    holder = entry(LIST, f'<DropDownList ReadOnly="1" DescriptionOnly="1" DisplayValueAsItem="1">{escape(rows)}\n'
                   "</DropDownList>\n" + byte + at(RECORDS + SIZE * FIRST + SKILL))
    sig = g.ex(ANCHOR, 24).hex(" ").upper()
    root = entry("Marque aqui com o jogo aberto (Taizo.exe)", "<VariableType>Auto Assembler Script</VariableType>\n"
                 f"<AssemblerScript>{escape(SCRIPT.format(sig=sig))}</AssemblerScript>\n", demons + [holder],
                 '<Options moHideChildren="1" moDeactivateChildrenAsWell="1"/>\n')
    notes = ("SMT2 (Taizo): skills dos demônios do grupo.\n\n"
             "1. Abra o jogo, carregue o save e anexe o Cheat Engine ao Taizo.exe (não ao launcher).\n"
             "2. Marque a primeira linha. Os 12 demônios aparecem com o nome que têm no jogo.\n"
             "3. Dois cliques no valor de uma skill abrem a lista.\n\n"
             "MAGIC e EXTRA dividem os mesmos 6 espaços: o jogo põe cada skill no menu certo pelo tipo dela.\n"
             "Se fechar o jogo, desmarque e marque de novo a primeira linha. Salve no jogo para manter a troca.\n")
    pathlib.Path(out).write_text('<?xml version="1.0" encoding="utf-8"?>\n<CheatTable CheatEngineTableVersion="45">\n'
                                 f"<CheatEntries>\n{root}</CheatEntries>\n<UserdefinedSymbols/>\n"
                                 f"<Comments>{escape(notes)}</Comments>\n</CheatTable>\n", encoding="utf-8")
    print(f"{out}: {COUNT} demons, {rows.count(chr(10))} skills")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(*sys.argv[1:])
