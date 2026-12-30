/* [TAIZO] T073 — cheats (user 2026-12-25: the same ones as Kongo, SMT1; 8 is T088), switched on from the launcher's Cheats tab
 * (environment variables). All off by default.
 *
 * Game data (found 2026-12-25 from the code that touches it):
 *   0x801FC8A8 = character records, 0x70 bytes each (0 = the hero, 1 = the heroine)
 *     record +0x00 (word) = EXP, +0x2E (half) = alignment
 *   0x801FC354 (word) = Macca, 0x801FC358 (word) = Magnetite
 *   0x801D1610 = battle rewards: +0x00/+0x02 EXP of the hero / heroine (half), +0x0A the one item (0xFF = none)
 *
 * 1. TAIZO_CHEAT_ALIGN=1  Alignment lock: the two routines that add alignment points (0x801FB168 toward Chaos,
 *                         0x801FB1D0 toward Law) do nothing. Story events that set the alignment outright still work.
 * 2. TAIZO_CHEAT_MACCA=1  Macca set to 9 999 999 (T089, user 2026-12-28; the game stops at 999 999, so the cheat
 *                         also raises that limit: [mod_immediate] in game.toml) after a save is unpacked (0x80027008), after a savestate, and in a new
 *                         game (0x800180A8 resets the play clock, 0x8002935C returning to 0x8001818C, and then the
 *                         party; the opening script takes all Macca a few frames later, so a
 *                         zero is replaced for the first 10 seconds). Spending works normally.
 * 3. TAIZO_CHEAT_MAG=1    Magnetite written back to 9 999 every frame.
 * 4. TAIZO_CHEAT_XP=N     Battle EXP x N. 0x80072004 stores the gain as the message's number (0x801FD534), shows the
 *                         message (0x80056840) and adds that number to the record. The number is 16 bits: what does not
 *                         fit goes straight to the record. The total stops at the EXP of the last level.
 * 5. TAIZO_CHEAT_POINTS=1 5 attribute points per level, hero and heroine: the same routine stores the levels gained at
 *                         0x801CD34C, the points the stat screen hands out, right before the "level up" message.
 * 6. TAIZO_CHEAT_DROPS=1  Every enemy that has an item (or a magic stone) drops it: 0x80079808 rolls rand & 0xFF against
 *                         r*r/2 (r = 4-bit rate, 0 = nothing, no roll). The game keeps one item per battle, so an
 *                         item about to be replaced goes to the bag first, without a message. Virtual Space battles
 *                         give no items, as in the game.
 * 7. TAIZO_CHEAT_FIENDS=1 The 30 places (0x801F1E48) where a fiend can appear always have one (demons 304 Alice,
 *                         305 Ghost Q, 306 Sage of Time, 307 Hell Biker, 308 Matador).
 *                         0x801EB230 rolls once per visit (story flag 0xC4): moon phase, 1/8, then which fiend, returned
 *                         as demon id - 256 (0 = none). Story flag 0xD8 makes the game itself skip the first two rolls
 *                         and never answer "none", so it is set just for the call; which of the five comes is still the
 *                         game's draw (Alice half of the time).
 * 8. TAIZO_CHEAT_RECRUIT=1 (T088, user 2026-12-28) Talking always recruits. 0x8007D348 starts a talk by giving
 *                         0x800574EC the first instruction of a dialogue script (interpreter 0x8007D864, state word
 *                         0x801FC378); every family's talk that goes well ends in the same piece, 0x800FCFA8: level
 *                         (instruction 0x30), alignment (0x25), full roster (0x26: the game offers to dismiss a demon),
 *                         "I am ...", joins (0x06). The cheat starts there. A demon above the hero's level or of the
 *                         opposite alignment gets the game's own talk, and refuses (user 2026-12-28). As in the game:
 *                         battles where nobody listens (the story's among them) are refused before 0x8007D348, a demon already in the roster only says goodbye, and families 8 and up (the ones that
 *                         only growl, threaten or beep) have no way to join.
 * 9. TAIZO_CHEAT_ESTOMA=1 (T092, user 2026-12-29) Estoma stops every random battle, until the next new moon.
 *                         0x801FDADC = the skill's effect (byte, kept in the save; 0 = off): the skill (0x80081498)
 *                         stores the moon phase (high 4 bits) + 1; the next phase makes it + 2, and with + 2 it ends
 *                         when that phase comes back, one whole cycle later. The cheat keeps "phase 0" there: 2 = ends
 *                         at the next new moon, 1 = used during a new moon, so it lasts until the following one.
 *                         0x800704E8 is the roll behind every random battle (walking in dungeons and on the map);
 *                         the game's Estoma only refuses demons below the hero's level, the cheat refuses all. The
 *                         steps counted toward the next battle (0x801D181E) stay at 0 meanwhile. Story battles and
 *                         the fiends' places do not use this roll. The skill's description (0x80113E7A, the game's
 *                         4-bit Huffman text) goes from "Fewer weak foes" to "No random battles", the same size.
 * 10. TAIZO_CHEAT_HPSKILLS=1 (T093, user 2026-12-29) The skills paid with HP (0x68 and up) cost nothing.
 *                         0x80112760 = skills, 6 bytes each; +3 = cost: MP below 0x68, % of the maximum HP from there
 *                         on. The battle (0x8007F6E0), the "not enough HP" checks and the lists that print the cost
 *                         ("HP  0") all read it, so it is the cost itself that goes to 0. Self-Destruct (0x97), which
 *                         kills its user, keeps its cost. Rest (0x9A) heals 3 times the HP it costs (0x80082AC0): it
 *                         still heals by the original cost. Enemies never pay.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "cpu_state.h"
#include "func_override.h"
#include "mod_immediate.h"
#include "mod_plugins.h"
#include "savestate.h"

uint32_t psx_read_word(uint32_t addr);
uint16_t psx_read_half(uint32_t addr);
uint8_t psx_read_byte(uint32_t addr);
void psx_write_byte(uint32_t addr, uint8_t value);
void psx_write_word(uint32_t addr, uint32_t value);
void psx_write_half(uint32_t addr, uint16_t value);

#define RECORDS        0x801FC8A8u
#define RECORD_SIZE    0x70u
#define MACCA          0x801FC354u
#define MAGNETITE      0x801FC358u
#define MACCA_VALUE    9999999u
#define MACCA_LIMIT    999999u      /* the game's own; above it, without the raised limits, the shop miscounts */
#define MACCA_GROUP    1u           /* game.toml [mod_immediate] */
#define MAG_VALUE      9999u
#define ALIGN_CHAOS    0x801FB168u
#define ALIGN_LAW      0x801FB1D0u
#define UNPACK_SAVE    0x80027008u
#define RESET_CLOCK    0x8002935Cu
#define NEW_GAME_RA    0x8001818Cu
#define NEW_GAME_FRAMES 300

#define SHOW_MESSAGE   0x80056840u  /* (message id) */
#define MESSAGE_NUMBER 0x801FD534u  /* half */
#define EXP_MESSAGE_RA 0x800720C4u  /* s1 = record */
#define LEVEL_MESSAGE_RA 0x80072194u
#define LEVEL_POINTS   0x801CD34Cu
#define POINTS_PER_LEVEL 5u
#define EXP_MAX        1676500u     /* the game's own limit (0x1994D4) */

#define GAME_RAND      0x800D10DCu
#define STONE_ROLL_RA  0x800799ECu  /* rand & 0xFF (% 192) < s1 */
#define ITEM_ROLL_RA   0x80079A68u  /* rand & 0xFF < s0 */
#define REWARD_ITEM    0x801D161Au
#define ITEM_NONE      0xFFu
#define ITEM_ID        0x801FD900u  /* half: item the bag routines work on */
#define ADD_ITEM       0x8006B674u  /* ids below 0x100 */
#define ADD_ITEM_HIGH  0x8006B940u

#define FIEND_ROLL     0x801EB230u  /* returns 0 or 0x30-0x34 */
#define STORY_FLAGS    0x801FC080u
#define FLAG_NO_REWARD 0x01u        /* either one set: the game drops Macca, Magnetite and items (Virtual Space) */
#define FLAG_NO_REWARD2 0xB7u
#define FLAG_ROLLED    0xC4u
#define FLAG_ALWAYS    0xD8u
#define SET_FLAG       0x80066FC0u  /* (flag, flags) */

#define TALK_START     0x8007D348u
#define TALK_CUT_IN    0x8007D7D8u  /* 1: one of the party's demons speaks to its own kind instead */
#define SCRIPT_START   0x800574ECu  /* (first instruction) */
#define SCRIPT_PC      0x801D15E8u  /* while an instruction runs */
#define TALK_STATE     0x801FC378u
#define TALK_OUTRIGHT  0x2Fu        /* the state of a talk without the opening "Friendly / Intimidating" */
#define TALK_DEMON     0x801FC348u  /* half */
#define DEMON_LEVEL    0x801046DEu  /* + id * 32 */
#define DEMON_ALIGN    0x801046E9u  /* + id * 32 */
#define DEMON_FAMILY   0x801046FDu  /* + id * 32, high 4 bits */
#define FIRST_WILD     8u
#define JOIN           0x800FCFA8u

#define MOON           0x801FC7F1u  /* byte: phase (0 = new, 8 = full) in the high 4 bits */
#define ESTOMA         0x801FDADCu
#define ESTOMA_TEXT    0x80113E7Au
#define BATTLE_ROLL    0x800704E8u  /* returns 1 = battle */
#define BATTLE_STEPS   0x801D181Eu  /* byte */
#define MOON_SKILL     0x80082180u  /* in battle: moves the moon 4 phases */

#define SKILL_COST     0x80112763u  /* + skill * 6 */
#define FIRST_HP_SKILL 0x68u
#define SELF_DESTRUCT  0x97u
#define REST           0x9Au
#define HP_COST        0x8007FF88u  /* returns maximum HP * cost / 100 of who acts */
#define REST_HEAL_RA   0x80082B2Cu
#define ACTOR          0x801FD8F0u  /* half: record number */

static int g_macca, g_points, g_mag, g_drops, g_estoma, g_hpskills;
static uint32_t g_xp = 1;

static int skip(CPUState *cpu) { (void)cpu; return 1; }

static int g_new_game;  /* frames left */
static int reset_clock(CPUState *cpu) {
    if (cpu->gpr[31] == NEW_GAME_RA) g_new_game = NEW_GAME_FRAMES;
    return 0;  /* the original runs */
}

static int unpack_save(CPUState *cpu) {
    func_override_call_original(cpu);
    psx_write_word(MACCA, MACCA_VALUE);
    return 1;
}

/* The numbers are printed with room for 6 digits; the 7th takes one of the spaces before them. A savestate keeps the
 * texts, so they also go back when the cheat is off (the shop's then has the original x: game.toml). */
static void macca_width(int seven) {
    static const struct { uint32_t at; const char *text[2]; } T[] = {
        {0x80011788u, {"^  %6d", "^ %7d"}},  /* exploring and menus */
        {0x80014C64u, {"^  %6d", "^ %7d"}},  /* healing */
        {0x80015EC8u, {"%6d", "%7d"}},        /* shops */
    };
    for (unsigned i = 0; i < sizeof T / sizeof *T; i++) {
        const char *want = T[i].text[seven], *other = T[i].text[!seven];
        unsigned k = 0;
        while (other[k] && psx_read_byte(T[i].at + k) == (uint8_t)other[k]) k++;
        if (other[k] || psx_read_byte(T[i].at + k)) continue;  /* already done, or not this text */
        k = 0;
        do psx_write_byte(T[i].at + k, (uint8_t)want[k]); while (want[k++]);
    }
}

static void macca_limit(void) {
    if (psx_mod_immediate_selector(MACCA_GROUP)) return;
    psx_mod_immediate_begin_activation();
    const int ok = psx_mod_set_immediate_selector(MACCA_GROUP, 1);
    psx_mod_immediate_end_activation();
    if (!ok) {
        fprintf(stderr, "taizo: Macca cheat: the raised limit is missing from this build (generate the game again)\n");
        exit(1);
    }
}

/* A savestate keeps the text, so the original also goes back when the cheat is off. */
static void estoma_text(int cheat) {
    static const uint8_t T[2][11] = {
        {0xB4, 0xCE, 0x1C, 0x9D, 0xE1, 0xCA, 0xF0, 0xDF, 0x38, 0xC4, 0xF8},  /* Fewer weak foes */
        {0xB2, 0x8D, 0x9A, 0x20, 0x8F, 0xCD, 0xE7, 0xA5, 0x57, 0xC4, 0xF8},  /* No random battles */
    };
    for (unsigned k = 0; k < 11; k++)
        if (psx_read_byte(ESTOMA_TEXT + k) != T[!cheat][k]) return;  /* already done, or not this text */
    for (unsigned k = 0; k < 11; k++) psx_write_byte(ESTOMA_TEXT + k, T[cheat][k]);
}

static const uint8_t HP_COSTS[] = {  /* the game's own, skills 0x68 to 0x9C */
    3, 3, 5, 5, 3, 5, 5, 5, 5, 8, 8, 8, 8, 10, 6, 10,
    10, 5, 1, 10, 10, 12, 15, 12, 15, 5, 3, 6, 10, 9, 4, 8,
    12, 2, 4, 8, 20, 20, 10, 10, 20, 10, 20, 10, 1, 10, 20, 50,
    5, 10, 5, 8, 10
};

/* Like the text above, the costs go back when the cheat is off. */
static void hp_skill_costs(int cheat) {
    const uint32_t n = sizeof HP_COSTS;
    int changed = 0;
    for (uint32_t i = 0; i < n; i++) {
        const uint8_t now = psx_read_byte(SKILL_COST + (FIRST_HP_SKILL + i) * 6);
        const int keep = i == SELF_DESTRUCT - FIRST_HP_SKILL;
        if (now != HP_COSTS[i] && (now || keep)) return;  /* not this table */
        if (now != (cheat && !keep ? 0 : HP_COSTS[i])) changed = 1;
    }
    if (!changed) return;
    for (uint32_t i = 0; i < n; i++)
        if (i != SELF_DESTRUCT - FIRST_HP_SKILL)
            psx_write_byte(SKILL_COST + (FIRST_HP_SKILL + i) * 6, cheat ? 0 : HP_COSTS[i]);
}

static int hp_cost(CPUState *cpu) {
    if (cpu->gpr[31] != REST_HEAL_RA) return 0;
    const uint32_t max = psx_read_half(RECORDS + psx_read_half(ACTOR) * RECORD_SIZE + 0x12);
    cpu->gpr[2] = max * HP_COSTS[REST - FIRST_HP_SKILL] / 100;
    return 1;
}

/* Every frame, so a new moon that goes by where the game does not roll for battles also counts. */
static void estoma_until_new_moon(void) {
    const uint32_t on = psx_read_byte(ESTOMA), phase = psx_read_byte(MOON) >> 4;
    if (!on) return;
    uint32_t want = on;
    if (on >> 4) want = phase ? 2 : 1;  /* just used, or used without the cheat */
    else if (phase) want = 2;
    else if (on == 2) want = 0;
    if (want != on) psx_write_byte(ESTOMA, (uint8_t)want);
}

/* Called once per drawn frame (taizo_name_color.c). */
void taizo_cheats_frame(void) {
    macca_width(g_macca);
    if (!g_macca && psx_read_word(MACCA) > MACCA_LIMIT && psx_read_word(MACCA) <= MACCA_VALUE)
        psx_write_word(MACCA, MACCA_LIMIT);  /* a save made with the cheat */
    if (g_macca) {
        macca_limit();
        if (g_new_game && g_new_game-- && !psx_read_word(MACCA)) psx_write_word(MACCA, MACCA_VALUE);
        static uint32_t seen;
        PSXSavestateStatus st;
        savestate_get_status(&st);
        if (st.generation != seen) {
            seen = st.generation;
            if (st.last_load && st.last_ok) psx_write_word(MACCA, MACCA_VALUE);
        }
    }
    estoma_text(g_estoma);
    hp_skill_costs(g_hpskills);
    if (g_estoma) estoma_until_new_moon();
    if (g_mag && psx_read_word(MAGNETITE) != MAG_VALUE) psx_write_word(MAGNETITE, MAG_VALUE);
}

static int show_message(CPUState *cpu) {
    if (g_xp > 1 && cpu->gpr[31] == EXP_MESSAGE_RA) {
        uint32_t rec = RECORDS + cpu->gpr[17] * RECORD_SIZE, have = psx_read_word(rec);
        uint32_t gain = psx_read_half(MESSAGE_NUMBER), total = gain * g_xp;  /* at most 65535 * 9999: fits */
        uint32_t room = have < EXP_MAX ? EXP_MAX - have : 0;
        if (total > room) total = room > gain ? room : gain;
        uint32_t shown = total > 0xFFFFu ? 0xFFFFu : total;
        psx_write_half(MESSAGE_NUMBER, (uint16_t)shown);
        if (total != shown) psx_write_word(rec, have + total - shown);  /* the game adds the shown part */
    } else if (g_points && cpu->gpr[31] == LEVEL_MESSAGE_RA) {
        psx_write_word(LEVEL_POINTS, psx_read_word(LEVEL_POINTS) * POINTS_PER_LEVEL);
    }
    return 0;  /* the original runs */
}

static int story_flag(uint32_t f) { return psx_read_word(STORY_FLAGS + (f >> 5) * 4) >> (f & 31) & 1u; }

static void bank_reward_item(CPUState *cpu) {
    uint16_t item = psx_read_half(REWARD_ITEM), keep = psx_read_half(ITEM_ID);
    if (item == ITEM_NONE || story_flag(FLAG_NO_REWARD) || story_flag(FLAG_NO_REWARD2)) return;
    uint32_t ra = cpu->gpr[31];
    psx_write_half(ITEM_ID, item);
    psx_mod_call_guest_uncharged(cpu, item < 0x100 ? ADD_ITEM : ADD_ITEM_HIGH, ra, 0, 0, 0, 0, 0, NULL);
    psx_write_half(ITEM_ID, keep);
    cpu->gpr[31] = ra;
}

static int game_rand(CPUState *cpu) {
    int limit = cpu->gpr[31] == ITEM_ROLL_RA ? 16 : cpu->gpr[31] == STONE_ROLL_RA ? 17 : 0;
    if (!limit) return 0;
    if (limit == 16) bank_reward_item(cpu);
    if (!cpu->gpr[limit]) cpu->gpr[limit] = 1;  /* rate 1 rounds down to 0 */
    cpu->gpr[2] = 0;                            /* the lowest roll: always under the rate */
    return 1;
}

static int fiend_roll(CPUState *cpu) {
    const uint32_t always = STORY_FLAGS + (FLAG_ALWAYS >> 5) * 4;
    const uint32_t bit = 1u << (FLAG_ALWAYS & 31);
    if (story_flag(FLAG_ALWAYS)) return 0;  /* the game already guarantees it */
    if (story_flag(FLAG_ROLLED)) { cpu->gpr[2] = 0; return 1; }
    uint32_t ra = cpu->gpr[31];
    psx_mod_call_guest_uncharged(cpu, SET_FLAG, ra, FLAG_ROLLED, STORY_FLAGS, 0, 0, 0, NULL);
    cpu->gpr[31] = ra;
    psx_write_word(always, psx_read_word(always) | bit);
    func_override_call_original(cpu);
    psx_write_word(always, psx_read_word(always) & ~bit);
    return 1;
}

static int recruitable(void) {
    const uint32_t id = psx_read_half(TALK_DEMON);
    if (id >= 256 || psx_read_byte(DEMON_FAMILY + id * 32) >> 4 >= FIRST_WILD) return 0;
    /* the hero's level, and law (below 0x70) against chaos (0x90 and up): as the instructions 0x30 and 0x25 check */
    if (psx_read_byte(DEMON_LEVEL + id * 32) > psx_read_half(RECORDS + 0x0E)) return 0;
    const uint32_t hero = psx_read_half(RECORDS + 0x2E) >> 8, demon = psx_read_byte(DEMON_ALIGN + id * 32);
    if ((demon < 0x70 && hero >= 0x90) || (demon >= 0x90 && hero < 0x70)) return 0;
    for (uint32_t i = 2; i < 14; i++) {  /* already in the roster */
        const uint32_t r = RECORDS + i * RECORD_SIZE;
        if ((psx_read_half(r + 4) & 0x8000u) && psx_read_half(r + 8) == id) return 0;
    }
    return 1;
}

static int g_talk;  /* inside TALK_START */
static int talk_start(CPUState *cpu) {
    g_talk = 1;
    func_override_call_original(cpu);
    g_talk = 0;
    return 1;
}

static int talk_cut_in(CPUState *cpu) {
    if (!recruitable()) return 0;
    cpu->gpr[2] = 0;
    return 1;
}

static int script_start(CPUState *cpu) {
    if (g_talk && recruitable()) {
        cpu->gpr[4] = JOIN;
        psx_write_word(TALK_STATE, TALK_OUTRIGHT);
    }
    return 0;  /* the original runs */
}

static int battle_roll(CPUState *cpu) {
    if (!psx_read_byte(ESTOMA)) return 0;
    func_override_call_original(cpu);  /* also keeps the danger indicator up to date */
    psx_write_byte(BATTLE_STEPS, 0);
    cpu->gpr[2] = 0;
    return 1;
}

static int moon_skill(CPUState *cpu) {
    const uint8_t before = psx_read_byte(MOON);
    func_override_call_original(cpu);
    if (psx_read_byte(MOON) < before) psx_write_byte(ESTOMA, 0);  /* jumped past the new moon, or onto it */
    return 1;
}

static int env_on(const char *n) {
    const char *v = getenv(n);
    return v && *v && *v != '0';
}

__attribute__((constructor)) static void taizo_cheats_register(void) {
    if (env_on("TAIZO_CHEAT_ALIGN")) {
        func_override_add("taizo.cheat.align_chaos", ALIGN_CHAOS, skip, 0);
        func_override_add("taizo.cheat.align_law", ALIGN_LAW, skip, 0);
    }
    g_macca = env_on("TAIZO_CHEAT_MACCA");
    if (g_macca) {
        func_override_add("taizo.cheat.macca", UNPACK_SAVE, unpack_save, 0);
        func_override_add("taizo.cheat.macca_new", RESET_CLOCK, reset_clock, 0);
    }
    g_mag = env_on("TAIZO_CHEAT_MAG");
    g_points = env_on("TAIZO_CHEAT_POINTS");
    const char *x = getenv("TAIZO_CHEAT_XP");
    long m = x ? strtol(x, NULL, 10) : 1;
    if (m > 1 && m <= 9999) g_xp = (uint32_t)m;
    if (g_points || g_xp > 1) func_override_add("taizo.cheat.exp", SHOW_MESSAGE, show_message, 0);
    g_drops = env_on("TAIZO_CHEAT_DROPS");
    if (g_drops) func_override_add("taizo.cheat.drops", GAME_RAND, game_rand, 0);
    if (env_on("TAIZO_CHEAT_FIENDS")) func_override_add("taizo.cheat.fiends", FIEND_ROLL, fiend_roll, 0);
    g_estoma = env_on("TAIZO_CHEAT_ESTOMA");
    if (g_estoma) {
        func_override_add("taizo.cheat.estoma", BATTLE_ROLL, battle_roll, 0);
        func_override_add("taizo.cheat.estoma_moon", MOON_SKILL, moon_skill, 0);
    }
    g_hpskills = env_on("TAIZO_CHEAT_HPSKILLS");
    if (g_hpskills) func_override_add("taizo.cheat.hp_skills", HP_COST, hp_cost, 0);
    if (env_on("TAIZO_CHEAT_RECRUIT")) {
        func_override_add("taizo.cheat.talk", TALK_START, talk_start, 0);
        func_override_add("taizo.cheat.talk_cut_in", TALK_CUT_IN, talk_cut_in, 0);
        func_override_add("taizo.cheat.talk_script", SCRIPT_START, script_start, 0);
    }
}
