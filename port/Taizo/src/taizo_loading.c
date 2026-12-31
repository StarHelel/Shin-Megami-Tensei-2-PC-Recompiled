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
 * T098 — demon fusion (user 2026-12-31): pressing L2 (LT, ZL, E on the keyboard) skips the animation. Always on.
 * Each capsule goes straight to the last frame of its last phase, where the game itself ends it, so the result, the
 * accident and the stock are the game's own; until the result's message the runtime does not wait for real time.
 * FUSION_SCENE is the scene's routine, called every frame, in a module the game loads from the disc for the Cathedral:
 * other code may be at that address, so its first instructions are checked.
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

#define FUSION_SCENE 0x801E95D0u
#define FUSION_STEP  0x801EBD54u  /* 0 the capsules, 1-2 an accident, 3-4 the new demon appears */
#define FUSION_OOPS  2u           /* an accident's message, waiting for the player: normal speed */
#define FUSION_RESULT 5u          /* its message */
#define FUSION_TIMER 0x801EBD90u  /* steps 1 (an accident's flashes, up to 6) and 4 (frames after the beam, up to 31) */
#define FUSION_LIGHT 0x801EBD5Cu  /* of the seal; 8 = at rest */
#define FUSION_BEAM  0x801D0E90u  /* half: 0 = the beam of light is over */
#define FUSION_LOADED 0x801D0E94u /* 1 = the new demon and the beam came from the disc (asked for as the first capsule ends) */
#define CAPSULES     0x801EBBC4u  /* 3 of them, 0x40 bytes each */
#define PAD_HELD     0x80123F54u  /* the first player's buttons, as the game keeps them (bytes swapped) */
#define PAD_L2       0x0001u

extern int sio_get_mc_cmd_count(void);
extern int (*psx_fast_pace_hook)(void);
extern uint32_t psx_read_word(uint32_t addr);
extern void psx_write_word(uint32_t addr, uint32_t val);
extern void psx_write_byte(uint32_t addr, uint8_t val);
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

static int g_card_on;
static int g_skip_on;   /* L2 was pressed in this fusion */
static int g_hurry;     /* skipping, and not waiting for the player */
static int g_scene_vbl; /* VBlanks left since the scene last ran */

static void skip_fusion(void) {
    const uint32_t step = psx_read_word(FUSION_STEP), timer = psx_read_word(FUSION_TIMER);
    if (step == 1 && timer < 5) psx_write_word(FUSION_TIMER, 5);
    if (step == 4 && timer < 30 && !(psx_read_word(FUSION_BEAM) & 0xFFFFu)) psx_write_word(FUSION_TIMER, 30);
    for (uint32_t c = CAPSULES; step == 0 && c < CAPSULES + 3 * 0x40; c += 0x40) {
        if (!psx_read_word(c + 0x34) || psx_read_word(c + 0x38) >= 4) continue;  /* not its turn, or ending */
        if (c != CAPSULES && !psx_read_word(FUSION_LOADED)) break;
        psx_write_byte(psx_read_word(c) + 0x1D, 0);  /* the demon inside is gone */
        psx_write_word(c + 0x18, 0x80);              /* its light, at rest */
        psx_write_word(FUSION_LIGHT, 8);
        psx_write_word(c + 0x30, 30);                /* frames of the last phase: one left */
        psx_write_word(c + 0x38, 4);
    }
}

static int on_fusion_scene(CPUState *cpu) {
    static int held = 1;
    const int l2 = (psx_read_word(PAD_HELD) & PAD_L2) != 0;
    (void)cpu;
    if (g_scene_vbl == 0) held = 1;  /* a new scene: only a new press counts */
    if (l2 && !held) g_skip_on = 1;
    held = l2;
    const uint32_t step = psx_read_word(FUSION_STEP);
    if (step >= FUSION_RESULT) g_skip_on = 0;
    if (g_skip_on) skip_fusion();
    g_hurry = g_skip_on && step != FUSION_OOPS;
    g_scene_vbl = IDLE_VBLANKS;
    return 0;  /* the original runs */
}

static int fast_pace(void) {
    const int card = g_card_on && fast_card();
    if (g_scene_vbl > 0 && --g_scene_vbl == 0) g_skip_on = g_hurry = 0;
    return card || g_hurry;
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

    psx_fast_pace_hook = fast_pace;
    static const uint32_t words[] = {0x27BDFFB8u, 0x3C02801Du, 0x3C05801Fu, 0x8CA4BD88u};
    func_override_add_guarded("taizo.skip_fusion", FUSION_SCENE, on_fusion_scene, words, 4, 0);

    e = getenv("TAIZO_FAST_CARD");
    if (e && !strcmp(e, "off")) return;
    g_card_on = 1;
    static const struct { const char *id; uint32_t addr; FuncOverrideFn fn; } hooks[] = {
        {"taizo.card_init", SMT2_BU_INIT, on_bu_init},     {"taizo.card_info", SMT2_CARD_INFO, on_card_info},
        {"taizo.card_load", SMT2_CARD_LOAD, on_card_load}, {"taizo.card_open", SMT2_OPEN, on_open},
        {"taizo.card_read", SMT2_READ, on_read},           {"taizo.card_write", SMT2_WRITE, on_write},
        {"taizo.card_erase", SMT2_ERASE, on_erase},        {"taizo.card_format", SMT2_FORMAT, on_format},
        {"taizo.card_find", SMT2_FIND_FILES, on_find_files},
    };
    for (size_t i = 0; i < sizeof hooks / sizeof *hooks; i++) func_override_add(hooks[i].id, hooks[i].addr, hooks[i].fn, 0);
}
