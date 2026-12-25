/* [TAIZO] T071 — battle music remix (user 2026-12-24).
 *
 * The music of regular battles is replaced by "Battle Theme (Shin Megami Tensei II) - GaMetal Remix", by GaMetal
 * (https://www.youtube.com/watch?v=a0TfDzOGcfY); original music by Tsukasa Masuko. tools/music/make_music.py turns the
 * user's copy of the remix into <exe dir>/music/battle_remix.tbgm (stereo S16 44100 Hz, level matched, loop points).
 *
 * The game's battle music is a SEQ (file 0x2F0) that stays in RAM from the title screen on (0x80188E28, the game's
 * sequence slot 0x1B), so an encounter starts it without reading the disc; slot 0x1A (0x80185628) gets the songs that
 * are loaded when needed, and is checked too. The game keeps the libsnd access number of each slot at 0x8016AE30.
 *
 * With the remix on, that SEQ still plays, but at volume 0: the volume the game asks for goes to the remix instead.
 * Its timing stays as it was, and no music data is changed in guest RAM: that would stay in save states and leave
 * battles silent after going back to the original music. The remix starts on libsnd's play and follows the SEQ's own
 * "playing" flag, read once per VBlank, so it also starts right after loading a state made in the middle of a battle.
 * It is mixed into the SPU output (spu_set_pcm_overlay), before the host volume.
 *
 * TAIZO_BATTLE_MUSIC=original (launcher: Audio tab) keeps the game's own battle music; so does a missing file.
 * Dev: TAIZO_WAV=<file> writes the final mix as raw stereo S16 44100 Hz. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "cpu_state.h"
#include "func_override.h"
#include "spu.h"

uint32_t psx_read_word(uint32_t addr);
uint16_t psx_read_half(uint32_t addr);
extern void mod_register_frame_hook(void (*hook)(void));

/* libsnd; the first argument is the access number */
#define SS_SEQ_PLAY        0x800AC59Cu
#define SS_SEQ_SET_VOL     0x800AD7D4u  /* (access, left, right) */
#define SS_SEQ_DECRESCENDO 0x800A8E30u  /* (access, volume, ticks) */
#define SS_SEQ_CRESCENDO   0x800A8C6Cu
#define SS_SEQ_TABLE       0x801DA510u  /* pointer to each open sequence's state */
#define ST_VOL_L 0x58u
#define ST_VOL_R 0x5Au
#define ST_FLAGS 0x98u                  /* bit 0: playing */

static const struct { uint32_t access, seq; } k_slot[] = {{0x8016AE66u, 0x80188E28u}, {0x8016AE64u, 0x80185628u}};

/* First 64 bytes of the battle song's SEQ (unique on the disc) */
static const uint32_t k_battle_seq[16] = {
    0x53455170u, 0x01000000u, 0xBB06E001u, 0x00020158u, 0xC10000C0u, 0x02C20001u, 0x0003C300u, 0xC50004C4u,
    0x07B00205u, 0x07B1007Fu, 0x07B2007Fu, 0x07B3007Fu, 0x07B4007Fu, 0x07B5007Fu, 0x931E817Fu, 0x21286421u};

#define XFADE 2205u        /* 50 ms crossfade into the loop */
#define FULL_VOLUME 100.0f /* what the game sets for battle music */

static int16_t *g_pcm;
static uint32_t g_loop_start, g_loop_end, g_pos;
static int g_playing;
static float g_vol = FULL_VOLUME, g_target = FULL_VOLUME, g_step;  /* step: per VBlank */
static FILE *g_wav;

static int load_remix(void) {
    const char *m = getenv("TAIZO_BATTLE_MUSIC");
    if (m && !strcmp(m, "original")) return 0;
    wchar_t path[MAX_PATH + 32];
    DWORD n = GetModuleFileNameW(NULL, path, MAX_PATH);
    if (!n || n >= MAX_PATH) return 0;
    while (n && path[n - 1] != L'\\' && path[n - 1] != L'/') n--;
    wcscpy(path + n, L"music\\battle_remix.tbgm");
    FILE *f = _wfopen(path, L"rb");
    if (!f) return 0;
    uint32_t h[5];  /* "TBGM", rate, frames, loop start, loop end */
    int ok = fread(h, 4, 5, f) == 5 && h[0] == 0x4D474254u && h[1] == 44100u && h[2] < 44100u * 1200u &&
             h[3] >= XFADE && h[3] < h[4] && h[4] <= h[2];
    if (ok) {
        g_pcm = malloc((size_t)h[2] * 4u);
        ok = g_pcm && fread(g_pcm, 4, h[2], f) == h[2];
    }
    fclose(f);
    if (!ok) { free(g_pcm); g_pcm = NULL; return 0; }
    g_loop_start = h[3]; g_loop_end = h[4];
    return 1;
}

static int16_t sat16(float v) { return (int16_t)(v > 32767.f ? 32767.f : v < -32768.f ? -32768.f : v); }

static void bgm_mix(int16_t *stereo, uint32_t frames) {
    if (g_playing) {
        const float vol = g_vol / FULL_VOLUME;
        for (uint32_t i = 0; i < frames; i++) {
            float l = g_pcm[g_pos * 2], r = g_pcm[g_pos * 2 + 1];
            const uint32_t left = g_loop_end - g_pos;
            if (left <= XFADE) {  /* blend into what comes before the loop start, so the jump keeps the beat */
                const uint32_t j = g_loop_start - left;
                const float t = (float)(XFADE - left) / XFADE;
                l += (g_pcm[j * 2] - l) * t;
                r += (g_pcm[j * 2 + 1] - r) * t;
            }
            stereo[i * 2] = sat16(stereo[i * 2] + l * vol);
            stereo[i * 2 + 1] = sat16(stereo[i * 2 + 1] + r * vol);
            if (++g_pos >= g_loop_end) g_pos = g_loop_start;
        }
    }
    if (g_wav) fwrite(stereo, 4, frames, g_wav);
}

/* Access number of the battle song in slot i, -1 if that slot holds something else. */
static int battle_access(unsigned i) {
    const int a = (int16_t)psx_read_half(k_slot[i].access);
    if (a < 0 || a > 31) return -1;
    for (unsigned w = 0; w < 16; w++)
        if (psx_read_word(k_slot[i].seq + w * 4u) != k_battle_seq[w]) return -1;
    return a;
}

static int is_battle(uint32_t arg) {
    const int a = (int16_t)(arg & 0xFFFFu);
    return a >= 0 && (battle_access(0) == a || battle_access(1) == a);
}

static uint32_t seq_state(int access) {
    const uint32_t p = psx_read_word(SS_SEQ_TABLE + (uint32_t)access * 4u);
    return (p & 0x1FFFFFFFu) < 0x200000u && p ? p : 0;
}

static void mute_guest(uint32_t st) {
    if (psx_read_half(st + ST_VOL_L) | psx_read_half(st + ST_VOL_R)) {
        psx_write_half(st + ST_VOL_L, 0);
        psx_write_half(st + ST_VOL_R, 0);
    }
}

static int on_play(CPUState *cpu) {
    if (is_battle(cpu->gpr[4])) {
        const uint32_t st = seq_state((int)(cpu->gpr[4] & 0xFFFFu));
        if (st) mute_guest(st);
        g_pos = 0;
        g_vol = g_target = FULL_VOLUME;
    }
    return 0;
}

static int on_set_vol(CPUState *cpu) {
    if (is_battle(cpu->gpr[4])) {
        const uint32_t l = cpu->gpr[5] & 0xFFFFu, r = cpu->gpr[6] & 0xFFFFu;
        g_vol = g_target = (float)((l > 127u ? 127u : l) + (r > 127u ? 127u : r)) / 2.f;
        cpu->gpr[5] = cpu->gpr[6] = 0;
    }
    return 0;
}

/* The game's fades go all the way down or up. The volume argument of a fade-out is the current volume, which the game
 * reads back from the muted sequence (0), so it is not used. */
static int fade(CPUState *cpu, float target) {
    if (!is_battle(cpu->gpr[4])) return 0;
    const uint32_t ticks = cpu->gpr[6] & 0xFFFFu;
    g_target = target;
    g_step = FULL_VOLUME / (float)(ticks ? ticks : 1u);
    return 1;  /* the muted sequence has nothing to fade */
}
static int on_decrescendo(CPUState *cpu) { return fade(cpu, 0.f); }
static int on_crescendo(CPUState *cpu) {
    const uint32_t v = cpu->gpr[5] & 0xFFFFu;
    return fade(cpu, (float)(v > 127u ? 127u : v));
}

static void bgm_vblank(void) {
    int on = 0;
    if (g_pcm) {
        for (unsigned i = 0; i < 2 && !on; i++) {
            const int a = battle_access(i);
            const uint32_t st = a >= 0 ? seq_state(a) : 0;
            if (st && (psx_read_word(st + ST_FLAGS) & 1u)) { on = 1; mute_guest(st); }
        }
        if (g_vol < g_target) g_vol = g_vol + g_step > g_target ? g_target : g_vol + g_step;
        else if (g_vol > g_target) g_vol = g_vol - g_step < g_target ? g_target : g_vol - g_step;
    }
    g_playing = on;
    spu_set_pcm_overlay(bgm_mix);  /* again every time: the runtime clears it when a mod plan activates */
}

__attribute__((constructor)) static void taizo_bgm_register(void) {
    const char *w = getenv("TAIZO_WAV");
    if (w && *w) g_wav = fopen(w, "wb");
    const int on = load_remix();
    if (!on && !g_wav) return;
    mod_register_frame_hook(bgm_vblank);
    if (!on) return;
    func_override_add("taizo.bgm.play", SS_SEQ_PLAY, on_play, 0);
    func_override_add("taizo.bgm.set_vol", SS_SEQ_SET_VOL, on_set_vol, 0);
    func_override_add("taizo.bgm.decrescendo", SS_SEQ_DECRESCENDO, on_decrescendo, 0);
    func_override_add("taizo.bgm.crescendo", SS_SEQ_CRESCENDO, on_crescendo, 0);
}
