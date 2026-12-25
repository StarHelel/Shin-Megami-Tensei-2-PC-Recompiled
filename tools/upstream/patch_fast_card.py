#!/usr/bin/env python3
"""[TAIZO] T078: let the title ask the runtime, once per VBlank, not to wait for real time (psx_fast_pace_hook), the way
the BIOS boot already runs. port/Taizo/src/taizo_loading.c uses it while the game waits for a long memory card operation.
The sound made in those VBlanks is dropped instead of queued, as for the BIOS boot. NULL hook = no change.
Idempotent; stops if an anchor moved (Constitution art. VI).

    python patch_fast_card.py <psxrecomp dir>
"""
import pathlib
import sys

FILE = "runtime/src/main.cpp"
EDITS = [
    ("/* Turbo-through-loads (step 4). C linkage: debug_server.c reads/toggles the\n",
     "/* [TAIZO] T078: set by the title (taizo_loading.c); nonzero = do not pace this VBlank to real time */\n"
     "extern \"C\" { int (*psx_fast_pace_hook)(void) = nullptr; }\n\n"
     "/* Turbo-through-loads (step 4). C linkage: debug_server.c reads/toggles the\n"),
    ("    if (psx_bios_hle_boot_turbo_active())\n        turbo_loads_active = 1;\n    probe_turbo = turbo_loads_active;\n",
     "    if (psx_bios_hle_boot_turbo_active())\n        turbo_loads_active = 1;\n"
     "    const int title_fast_pace = psx_fast_pace_hook && !psx_netplay_active() &&  /* [TAIZO] T078 */\n"
     "        !psx_selfcheck_resim_active() && psx_fast_pace_hook();\n"
     "    if (title_fast_pace)\n        turbo_loads_active = 1;\n"
     "    probe_turbo = turbo_loads_active;\n"),
    ("            (turbo_loads_active && g_turbo_audio_sink_enabled);\n",
     "            (turbo_loads_active && g_turbo_audio_sink_enabled) || title_fast_pace;  /* [TAIZO] T078 */\n"),
]


def patch(s):
    """The patched text, or None if it already is; ValueError if an anchor is missing."""
    crlf = "\r\n" in s
    s = s.replace("\r\n", "\n")
    if "psx_fast_pace_hook" in s:
        return None
    for old, new in EDITS:
        if s.count(old) != 1:
            raise ValueError("anchor not found: " + old.strip().splitlines()[0])
        s = s.replace(old, new)
    return s.replace("\n", "\r\n") if crlf else s


def main(argv):
    f = pathlib.Path(argv[1]) / FILE
    with f.open(encoding="utf-8", newline="") as fh:
        s = fh.read()
    try:
        s = patch(s)
    except ValueError as e:
        print("patch_fast_card: %s (PSXRecomp changed?)" % e, file=sys.stderr)
        return 1
    if s is None:
        print("patch_fast_card: already applied")
        return 0
    with f.open("w", encoding="utf-8", newline="") as fh:
        fh.write(s)
    print("patch_fast_card: applied")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
