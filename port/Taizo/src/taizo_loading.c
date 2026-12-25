/* [TAIZO] T078 — faster loading and memory card (user 2026-12-24).
 *
 * Disc: data reads run at a multiple of the drive speed. TAIZO_DISC_SPEED = 1, 2, 4, 8 (default) or 16; 1 = original
 * timing. Only the sector delay of DATA reads is divided (cdrom.c apply_read_speed): XA audio and FMV/STR streams keep
 * the original timing. The runtime resets its speed at boot and when a savestate is loaded, so the divisor is applied
 * again right before every CD command the game sends: 0x800B98E8 is the game's CD command writer (libcd; the same
 * machine code as SMT1's 0x8006F8D8, tools/dev/find_function.py).
 *
 * Memory card: the BIOS moves one 128-byte sector every 2 VBlanks, so the "Checking Memory Card..." screen took 5 s and
 * a save (one write() of 0x3500 bytes, the game blocked in it) 3.5 s. Nothing of that is changed for the game: while one
 * of its long card operations runs, the runtime just does not wait for real time between VBlanks
 * (psx_fast_pace_hook, tools/upstream/patch_fast_card.py), as it already does for the BIOS boot. TAIZO_FAST_CARD=off
 * turns it off.
 *
 * An open menu also asks the card for its status every 2 VBlanks (_card_info), and must keep its normal speed. So "card
 * traffic" is not the test: the calls that start a long operation arm a budget of card commands, and the status poll,
 * the end of the budget or 8 VBlanks without a command end it.
 *
 * TAIZO_LOAD_TRACE=<file> logs, per run of VBlanks with disc or card activity, how long it took, and the CD commands. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cdrom.h"
#include "cpu_state.h"
#include "func_override.h"

#define SMT2_CD_COMMAND 0x800B98E8u
/* the game's card calls: BIOS stubs, and its own functions around them */
#define SMT2_BU_INIT    0x800D07ACu
#define SMT2_CARD_INFO  0x800D07BCu
#define SMT2_CARD_LOAD  0x800D07CCu
#define SMT2_OPEN       0x800D1B2Cu
#define SMT2_READ       0x800D1B3Cu
#define SMT2_WRITE      0x800D1B4Cu
#define SMT2_ERASE      0x800D1B7Cu
#define SMT2_FORMAT     0x800216ECu  /* writes all 0x400 sectors */
#define SMT2_FIND_FILES 0x80021784u  /* firstfile / nextfile, with a _card_info before each */
#define SMT2_FIND_END   0x800218A0u

#define IDLE_VBLANKS 8

extern int sio_get_mc_cmd_count(void);
extern int (*psx_fast_pace_hook)(void);
extern void mod_register_frame_hook(void (*hook)(void));
extern unsigned long long GetTickCount64(void);

static int g_divisor = 8;
static int g_budget;  /* card commands left in the armed operation; 0 = normal speed */
static int g_idle;
static FILE *g_trace;
static uint32_t g_vblank;

static int cd_command(CPUState *cpu) {
    if (g_trace) {
        fprintf(g_trace, "vbl %u: cd command %02X, %llu ms\n", g_vblank, cpu->gpr[4] & 0xFFu, GetTickCount64());
        fflush(g_trace);
    }
    if (cdrom_get_speed() != g_divisor) cdrom_set_speed(g_divisor);
    return 0;  /* the original runs */
}

/* trace: how long the game was held by the card, from the first call to the end of the budget */
static uint32_t g_op_vbl;
static unsigned long long g_op_ms;
static void disarm(const char *why) {
    if (g_budget != 0 && g_trace) {
        fprintf(g_trace, "vbl %u: end (%s): %u VBlanks in %llu ms\n", g_vblank, why, g_vblank - g_op_vbl, GetTickCount64() - g_op_ms);
        fflush(g_trace);
    }
    g_budget = 0;
}

static void arm(const char *what, int commands) {
    if (g_budget == 0) { g_op_vbl = g_vblank; g_op_ms = GetTickCount64(); }
    if (commands > g_budget) g_budget = commands;
    g_idle = 0;
    if (g_trace) { fprintf(g_trace, "vbl %u: %s, budget %d\n", g_vblank, what, g_budget); fflush(g_trace); }
}

/* Bytes of a read()/write() in card sectors, with room for the BIOS's own directory access. The whole card is 0x400. */
static int sectors(uint32_t bytes) { return (int)((bytes > 0x20000u ? 0x20000u : bytes) / 128u) + 8; }

/* Each one lets the original run. */
static int on_bu_init(CPUState *cpu)    { (void)cpu; arm("card init", 90); return 0; }  /* both directories: 74 */
static int on_card_load(CPUState *cpu)  { (void)cpu; arm("directory", 48); return 0; }
static int on_find_files(CPUState *cpu) { (void)cpu; arm("find files", 12); return 0; }
static int on_open(CPUState *cpu)       { (void)cpu; arm("open", 24); return 0; }
static int on_erase(CPUState *cpu)      { (void)cpu; arm("erase", 24); return 0; }
static int on_format(CPUState *cpu)     { (void)cpu; arm("format", 0x400 + 32); return 0; }
static int on_read(CPUState *cpu)       { arm("read", sectors(cpu->gpr[6])); return 0; }
static int on_write(CPUState *cpu)      { arm("write", sectors(cpu->gpr[6])); return 0; }
static int on_card_info(CPUState *cpu) {
    const uint32_t ra = cpu->gpr[31];
    if (ra < SMT2_FIND_FILES || ra >= SMT2_FIND_END) disarm("status poll");  /* the menus */
    return 0;
}

/* Once per VBlank, from the runtime's pacing: nonzero = do not wait for real time. */
static int fast_card(void) {
    static int last;
    const int now = sio_get_mc_cmd_count(), done = now - last;
    last = now;
    if (g_budget <= 0) return 0;
    if (done > 0) {
        g_idle = 0;
        if (done >= g_budget) disarm("budget used");
        else g_budget -= done;
    } else if (++g_idle > IDLE_VBLANKS) {
        disarm("card idle");
    }
    return g_budget > 0;
}

static void trace_vblank(void) {
    static struct { int on, gap, count; uint32_t first, last; unsigned long long t0, t1; } run[2];
    static int last_cmd;
    g_vblank++;
    const int cmd = sio_get_mc_cmd_count(), act[2] = {cdrom_data_load_read_now(), cmd - last_cmd};
    last_cmd = cmd;
    const unsigned long long now = GetTickCount64();
    for (int i = 0; i < 2; i++) {
        if (act[i] > 0) {
            if (!run[i].on) { run[i].on = 1; run[i].count = 0; run[i].first = g_vblank; run[i].t0 = now; }
            run[i].count += act[i]; run[i].last = g_vblank; run[i].t1 = now; run[i].gap = 0;
        } else if (run[i].on && ++run[i].gap > 20) {
            fprintf(g_trace, "%s: vbl %u..%u = %u VBlanks, %llu ms, %d %s\n", i ? "card" : "disc", run[i].first, run[i].last,
                    run[i].last - run[i].first + 1, run[i].t1 - run[i].t0, run[i].count, i ? "commands" : "VBlanks reading");
            fflush(g_trace);
            run[i].on = 0;
        }
    }
}

__attribute__((constructor)) static void taizo_loading_register(void) {
    const char *t = getenv("TAIZO_LOAD_TRACE");
    if (t && *t && (g_trace = fopen(t, "w"))) mod_register_frame_hook(trace_vblank);

    const char *e = getenv("TAIZO_DISC_SPEED");
    if (e && *e) {
        const long v = strtol(e, NULL, 10);
        g_divisor = (v == 2 || v == 4 || v == 8 || v == 16) ? (int)v : 1;
    }
    if (g_divisor > 1 || g_trace) func_override_add("taizo.fast_loading", SMT2_CD_COMMAND, cd_command, 0);

    e = getenv("TAIZO_FAST_CARD");
    if (e && !strcmp(e, "off")) return;
    static const struct { const char *id; uint32_t addr; FuncOverrideFn fn; } hooks[] = {
        {"taizo.card_init", SMT2_BU_INIT, on_bu_init},     {"taizo.card_info", SMT2_CARD_INFO, on_card_info},
        {"taizo.card_load", SMT2_CARD_LOAD, on_card_load}, {"taizo.card_open", SMT2_OPEN, on_open},
        {"taizo.card_read", SMT2_READ, on_read},           {"taizo.card_write", SMT2_WRITE, on_write},
        {"taizo.card_erase", SMT2_ERASE, on_erase},        {"taizo.card_format", SMT2_FORMAT, on_format},
        {"taizo.card_find", SMT2_FIND_FILES, on_find_files},
    };
    for (size_t i = 0; i < sizeof hooks / sizeof *hooks; i++) func_override_add(hooks[i].id, hooks[i].addr, hooks[i].fn, 0);
    psx_fast_pace_hook = fast_card;
}
