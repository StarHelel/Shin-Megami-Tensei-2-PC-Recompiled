/* [TAIZO] T079 — the hero's name shows the alignment (user 2026-12-25): Neutral = the game's own colour, Law = blue,
 * Chaos = red, on every interface screen, changing the moment the alignment does. Names inside messages and
 * dialogue keep the text colour (user 2026-12-25).
 *
 * The game writes names into 4-bit textures, one palette index for the letters (1, light grey) and one for the shadow
 * (2). All of them are shown with the palette at VRAM (304,511), whose entries 10-15 the game leaves empty. The hero's
 * name is written with index 10 instead, and that palette entry follows the alignment every frame, so nothing has to be
 * written again when it changes. (10 also contains the shadow's bit, which the game ORs in while writing.)
 *
 * Interface text passes the name's own address to the text writers; messages copy or append it, so they never match.
 * Alignment = what the game's STATUS screen uses: record 0 +0x2E (half), high byte < 0x70 Law, < 0x90 Neutral, else
 * Chaos.
 *
 * No host state: everything is read from and written to guest memory and VRAM (savestate safe).
 * Always on, with no switch (user 2026-12-25: one of the port's improvements). */
#include <stdint.h>

#include "cpu_state.h"
#include "func_override.h"

uint32_t psx_read_word(uint32_t addr);
uint16_t psx_read_half(uint32_t addr);
uint8_t psx_read_byte(uint32_t addr);
void psx_write_word(uint32_t addr, uint32_t value);
void psx_write_half(uint32_t addr, uint16_t value);
void psx_write_byte(uint32_t addr, uint8_t value);
const uint16_t *gpu_get_vram(void);
void taizo_cheats_frame(void);  /* taizo_cheats.c (T073) */
void taizo_widescreen_list(uint32_t ot, int frame_list);  /* taizo_widescreen.c (T083); every list, not only the frame's */

#define HERO_NAME   0x801FC905u  /* record 0 (0x801FC8A8) + 0x5D */
#define ALIGNMENT   0x801FC8D6u
#define TEXT_LIST   0x8004C7C0u  /* (writer, string): panel, lists; writer +9 byte = colour index */
#define TEXT_SHEET  0x800482A4u  /* (writer, string): status, equip...; writer +0x28 half = colour index */
#define DRAW_OTAG   0x800CD08Cu  /* (first node of the ordering table) */
#define DRAW_OTAG_FRAME_RA 0x80022CCCu
#define PACKET_PTR  0x801277F0u
#define PARTY_ORDER 0x801FD8D8u  /* 6 halves: the record shown in each panel, 0xFFFF = empty */
#define PANELS      0x800EB41Cu  /* 6 of 0x268 bytes, +0x10 = the name's text writer */
#define PANEL_SIZE  0x268u
#define NAMES_DIRTY 0x800D256Bu  /* set: the game writes the panel names again */
#define TEXT_INDEX  1u
#define NAME_INDEX  10u
#define CLUT_X      304
#define CLUT_Y      511

#define BGR555(r, g, b) ((uint16_t)((b) << 10 | (g) << 5 | (r)))

static int on_text_list(CPUState *cpu) {
    uint32_t w = cpu->gpr[4];
    if (cpu->gpr[5] != HERO_NAME || psx_read_byte(w + 9) != TEXT_INDEX) return 0;
    psx_write_byte(w + 9, NAME_INDEX);
    func_override_call_original(cpu);
    psx_write_byte(w + 9, TEXT_INDEX);
    return 1;
}

static int on_text_sheet(CPUState *cpu) {
    uint32_t w = cpu->gpr[4];
    if (cpu->gpr[5] != HERO_NAME || psx_read_half(w + 0x28) != TEXT_INDEX) return 0;
    psx_write_half(w + 0x28, NAME_INDEX);
    func_override_call_original(cpu);
    psx_write_half(w + 0x28, TEXT_INDEX);
    return 1;
}

/* A savestate made without this feature has the panel name written in the plain colour: have the game write it again. */
static void refresh_old_names(void) {
    for (uint32_t i = 0; i < 6; i++) {
        if (psx_read_half(PARTY_ORDER + i * 2) != 0) continue;
        uint32_t w = psx_read_word(PANELS + i * PANEL_SIZE + 0x10);
        if (w < 0x80010000u || w >= 0x80200000u || (w & 3u)) return;
        if (psx_read_half(w + 0x12) != 932 || psx_read_half(w + 0x14) != 256 + i * 10) return;
        uint32_t tex = psx_read_word(w + 4), plain = 0;
        if (tex < 0x80010000u || tex >= 0x801FF000u || (tex & 3u)) return;
        for (uint32_t k = 0; k < 20 * 10 / 2; k++)
            for (uint32_t v = psx_read_word(tex + k * 4); v; v >>= 4) {
                if ((v & 15u) == NAME_INDEX) return;
                plain |= (v & 15u) == TEXT_INDEX;
            }
        if (plain) psx_write_byte(NAMES_DIRTY, 1);
        return;
    }
}

/* Just before the frame is drawn: bring the palette entry up to date with an image upload at the head of the list. */
static int on_draw(CPUState *cpu) {
    taizo_widescreen_list(cpu->gpr[4], cpu->gpr[31] == DRAW_OTAG_FRAME_RA);
    if (cpu->gpr[31] != DRAW_OTAG_FRAME_RA) return 0;
    taizo_cheats_frame();
    const uint16_t *clut = gpu_get_vram() + CLUT_Y * 1024 + CLUT_X;
    uint32_t a = psx_read_half(ALIGNMENT) >> 8;
    uint16_t want = a < 0x70 ? BGR555(11, 16, 31) : a < 0x90 ? clut[TEXT_INDEX] : BGR555(31, 11, 11);
    refresh_old_names();
    if (clut[NAME_INDEX] == want) return 0;
    uint32_t p = psx_read_word(PACKET_PTR);
    psx_write_word(p, 4u << 24 | (cpu->gpr[4] & 0xFFFFFFu));
    psx_write_word(p + 4, 0xA0000000u);
    psx_write_word(p + 8, (uint32_t)CLUT_Y << 16 | (CLUT_X + NAME_INDEX));
    psx_write_word(p + 12, 1u << 16 | 1u);
    psx_write_word(p + 16, want);
    psx_write_word(PACKET_PTR, p + 20);
    cpu->gpr[4] = p;
    return 0;
}

__attribute__((constructor)) static void taizo_name_color_register(void) {
    func_override_add("taizo.name.list", TEXT_LIST, on_text_list, 0);
    func_override_add("taizo.name.sheet", TEXT_SHEET, on_text_sheet, 0);
    func_override_add("taizo.name.palette", DRAW_OTAG, on_draw, 0);
}
