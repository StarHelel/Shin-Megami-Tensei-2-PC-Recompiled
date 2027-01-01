/* [TAIZO] T070 — every enemy visible, each with its own HP bar (user 2026-12-24; same feature as Kongo's T070).
 *
 * SMT2 draws one picture per enemy group (4 Zombie Dogs = one dog) and shows the count only as status icons at the
 * top of the view. Here the picture is drawn once per living enemy, side by side, and each enemy gets the party
 * panel's HP bar above its picture, with its current HP over the bar. Bosses have none:
 * under 20% of their HP the picture itself glows red, slowly in and out (user 2026-12-28).
 *
 * Pictures: 0x8004DAA0(object, image) draws one picture object with whichever of the game's sprite routines fits it;
 * the objects are listed at 0x800F9DB4 (0-terminated): +0x14 image data, +0x1D visible, +0x1E/+0x20 position,
 * +0x26/+0x28 animation offset (rewritten every frame), +0x356 demon id. The hook moves +0x26 and calls the routine
 * once per enemy. Every call takes fresh primitives from the frame's packet memory, so no primitive can be linked twice
 * (what froze Kongo with two groups).
 *
 * That memory is 0x2280 bytes a frame, sized for one picture per group, with the game's own variables right after it: a
 * party of six against eight enemies ran over the status icons (T095). So nothing drawn here is left in it: copies and
 * bars go to the memory of the frame's 3D packets (some 78 KB, nearly empty in battles).
 *
 * Enemies: records 14..21 of 0x70 bytes at 0x801FC8A8: +4 bit 15 = present, +8 demon id,
 * +0x10/+0x12 HP and maximum. Their status icons are drawn
 * by 0x8002B9D4 from 0x801CD3A0 (0x1C bytes each: +4 y, +0x10 = 1 while dying); the
 * bars are added right after it, under the same conditions, so they come and go with the icons.
 * The game puts a group's icons side by side over its one picture; here each goes over its own enemy, and the frame
 * around a group's icons spans them (T104). Only what is drawn moves: the game's table keeps its places.
 *
 * The bars go to the lowest layer of the interface's ordering table: over the pictures, under every menu and message.
 * Host state is only what was measured of a picture's pixels; the guest gets no lasting change (savestate safe).
 * Always on, with no switch (user 2026-12-25: this is how the port plays, one of its improvements); the bosses' glow
 * too (user 2026-12-28). */
#include <math.h>
#include <stdint.h>

#include "cpu_state.h"
#include "func_override.h"
#include "mod_plugins.h"

uint32_t psx_read_word(uint32_t addr);
uint16_t psx_read_half(uint32_t addr);
uint8_t psx_read_byte(uint32_t addr);
const uint16_t *gpu_get_vram(void);

#define PICTURE_DRAW     0x8004DAA0u  /* (picture object, image) */
#define PICTURE_DRAW_RA  0x8004E738u
#define SPRITE_3D_LAYER  0x80020E14u  /* (attribute, x, y, w, [10] h, tpage, u, v, clut x, clut y, ...), origin 160,80 */
#define SPRITE_UI_LAYER  0x8001F610u  /* (x, y, u, v, [10] w, h, r, g, b, tpage, clut, OT) */
#define ICONS_DRAW       0x8002B9D4u
#define ICON_DRAW        0x8001F334u  /* (x, y, ...): the interface's sprites; 0x8002BDFC draws an icon, its enemy in s3 */
#define ICON_DRAW_RA     0x8002BE04u
#define FRAME_DRAW       0x80046DBCu  /* (frame): a box around a group's icons, its rectangle (x, y, w, h) at *(frame + 4) */
#define FRAME_DRAW_RA_1  0x8002BB38u  /* ... of the first group, id at 0x801FC68C */
#define FRAME_DRAW_RA_2  0x8002BB74u  /* ... of the second, id at 0x801FC690 */
#define GROUP_ID_1       0x801FC68Cu
#define GROUP_ID_2       0x801FC690u
#define PICTURES         0x800F9DB4u  /* pointers to the picture objects, 0-terminated */
#define RECORDS          0x801FC8A8u
#define ICONS            0x801CD3A0u
#define ICONS_EXIST      0x801CD38Cu  /* word: the battle's status icons exist */
#define ICONS_ACTIVE     0x800EAF20u  /* half: ... and run */
#define ICONS_SHOWN      0x800EA180u  /* half: ... and are drawn */
#define FRAME_BUFFER     0x8015F598u  /* pointer to the frame's block; the interface's ordering table is at +0x1B58C */
#define PACKET_NEXT      0x801277F0u  /* the frame's packet memory, taken by adding to this pointer (0x80021090) */
#define PACKET_3D        0x801DE130u  /* the same for the 3D library's packets (GsOUT_PACKET_P) */
#define SPRITE_3D_SIZE   0x24u        /* PACKET_NEXT memory of a SPRITE_3D_LAYER sprite: read at once, never linked */
#define DIGITS           0x800F7EF4u  /* panel digits: 8 bytes each, u and v first */

#define FIRST_ENEMY 14
#define MAX_ENEMIES 8
#define GLOW_FRAMES 48          /* one glow of a dying boss: 1.6 s at the game's 30 FPS */
#define FIRST_BOSS 256          /* 0x8006EF98: an id of 256 or more makes it a boss battle (0x801D178C); fiends too */
#define MAX_PICTURES 8
#define VIEW_LEFT 16
#define VIEW_W 288
#define ICON_BOTTOM 32          /* screen row under the status icons */
#define BAR_W 70                /* the panel's bar: black box 70 x 8, fill 68 x 6 */
#define BAR_W_MIN 16
#define BAR_W_LABEL 44          /* narrower than this, the "HP" label is left out */

static int s16(uint32_t a) { return (int16_t)psx_read_half(a); }

/* ---- what is known of each picture's pixels -------------------------------------------------------------------- */
typedef struct {
    uint32_t image; int id;     /* what was measured */
    int centre;                 /* middle of the drawn rectangle, from the object's x */
    int half;                   /* widest distance of an opaque pixel from it, over the animation frames seen */
    int top;                    /* highest opaque row seen, from the object's y */
    int known;
} Shape;
static Shape g_shape[MAX_PICTURES];

static struct { int on, n; struct { int x, y, w, h, tx, ty, u, v, cx, cy; } r[4]; } g_cap;

static void measure(Shape *s, int ox, int oy) {
    const uint16_t *vram = gpu_get_vram();
    if (!vram || !g_cap.n) return;
    int l = 1 << 20, r = -l, left = l, right = -l, top = l;
    for (int i = 0; i < g_cap.n; i++) {
        if (g_cap.r[i].x < l) l = g_cap.r[i].x;
        if (g_cap.r[i].x + g_cap.r[i].w > r) r = g_cap.r[i].x + g_cap.r[i].w;
        for (int y = 0; y < g_cap.r[i].h; y++) {
            const uint16_t *row = vram + ((g_cap.r[i].ty + g_cap.r[i].v + y) & 511) * 1024;
            for (int x = 0; x < g_cap.r[i].w; x++) {
                const int u = (g_cap.r[i].u + x) & 255;
                const int c = row[(g_cap.r[i].tx + u / 4) & 1023] >> ((u & 3) * 4) & 15;
                if (!vram[(g_cap.r[i].cy & 511) * 1024 + ((g_cap.r[i].cx + c) & 1023)]) continue;
                const int px = g_cap.r[i].x + x, py = g_cap.r[i].y + y;
                if (px < left) left = px;
                if (px + 1 > right) right = px + 1;
                if (py < top) top = py;
            }
        }
    }
    if (left >= right) return;  /* nothing uploaded yet */
    const int c = (l + r) / 2;
    int half = c - left > right - c ? c - left : right - c;
    if (!s->known) { s->half = 0; s->top = 1 << 20; }
    s->centre = c - ox;
    if (half > s->half) s->half = half;
    if (top - oy < s->top) s->top = top - oy;
    s->known = 1;
}

/* The red of a boss about to fall, 0 to 1. The picture's colour goes with every sprite as three words r, g, b. */
static float g_red;
static unsigned g_frame;

static void redden(uint32_t rgb) {
    if (g_red <= 0.0f) return;
    const float r = (float)(psx_read_word(rgb) & 255u);
    const float up = r * 1.5f > 255.0f ? 255.0f : r * 1.5f;
    psx_write_word(rgb, (uint32_t)(r + (up - r) * g_red));
    for (uint32_t i = 4; i <= 8; i += 4)
        psx_write_word(rgb + i, (uint32_t)((float)(psx_read_word(rgb + i) & 255u) * (1.0f - 0.6f * g_red)));
}

static uint32_t g_sprites_3d;   /* sprites of the current copy that need no memory after it */

static int on_sprite_3d(CPUState *cpu) {
    g_sprites_3d++;
    redden(cpu->gpr[29] + 0x28);
    if (!g_cap.on || g_cap.n >= 4) return 0;
    const uint32_t sp = cpu->gpr[29], tp = psx_read_word(sp + 0x14);
    const int i = g_cap.n++;
    g_cap.r[i].x = (int16_t)cpu->gpr[5] + 160; g_cap.r[i].y = (int16_t)cpu->gpr[6] + 80;
    g_cap.r[i].w = (int16_t)cpu->gpr[7];       g_cap.r[i].h = s16(sp + 0x10);
    g_cap.r[i].tx = (int)(tp & 15u) * 64;      g_cap.r[i].ty = (int)(tp >> 4 & 1u) * 256;
    g_cap.r[i].u = psx_read_byte(sp + 0x18);   g_cap.r[i].v = psx_read_byte(sp + 0x1C);
    g_cap.r[i].cx = s16(sp + 0x20);            g_cap.r[i].cy = s16(sp + 0x24);
    return 0;
}

static int on_sprite_ui(CPUState *cpu) {
    redden(cpu->gpr[29] + 0x18);
    if (!g_cap.on || g_cap.n >= 4) return 0;
    const uint32_t sp = cpu->gpr[29], tp = psx_read_word(sp + 0x24), cl = psx_read_word(sp + 0x28);
    const int i = g_cap.n++;
    g_cap.r[i].x = (int16_t)cpu->gpr[4];       g_cap.r[i].y = (int16_t)cpu->gpr[5];
    g_cap.r[i].w = s16(sp + 0x10);             g_cap.r[i].h = s16(sp + 0x14);
    g_cap.r[i].tx = (int)(tp & 15u) * 64;      g_cap.r[i].ty = (int)(tp >> 4 & 1u) * 256;
    g_cap.r[i].u = (int)(cpu->gpr[6] & 255u);  g_cap.r[i].v = (int)(cpu->gpr[7] & 255u);
    g_cap.r[i].cx = (int)(cl & 0x3Fu) * 16;    g_cap.r[i].cy = (int)(cl >> 6 & 0x1FFu);
    return 0;
}

/* ---- who stands where ------------------------------------------------------------------------------------------
 * Enemies with the same demon id form a group. Every living enemy gets one slot in a row, group by group in record
 * order, and each group's slots belong to the picture with its demon id. */
typedef struct {
    int n, groups;                               /* living enemies (slots), groups */
    int id[MAX_ENEMIES], first[MAX_ENEMIES], count[MAX_ENEMIES];
    uint32_t pic[MAX_ENEMIES]; int shape[MAX_ENEMIES];  /* per group: its picture (0 = none) and its Shape */
    int slot_of[MAX_ENEMIES], group_of[MAX_ENEMIES];    /* per enemy, -1 = not alive */
    int spacing;
} Layout;

static int in_battle(void) { return psx_read_word(ICONS_EXIST) != 0 && psx_read_half(ICONS_ACTIVE) != 0; }

static int is_ram(uint32_t p) { return p >= 0x80010000u && p < 0x80200000u && !(p & 3u); }

static uint32_t picture(int i) {
    for (int k = 0; k <= i; k++) if (!is_ram(psx_read_word(PICTURES + 4u * (uint32_t)k))) return 0;
    return psx_read_word(PICTURES + 4u * (uint32_t)i);
}

static int copy_offset(int slot, int n, int spacing) { return (2 * slot - (n - 1)) * spacing / 2; }

static void layout_get(Layout *L) {
    L->n = L->groups = 0;
    for (int e = 0; e < MAX_ENEMIES; e++) {
        const uint32_t r = RECORDS + (uint32_t)(FIRST_ENEMY + e) * 0x70u;
        L->slot_of[e] = L->group_of[e] = -1;
        L->pic[e] = 0; L->shape[e] = -1; L->count[e] = L->first[e] = 0;
        if (!(psx_read_half(r + 4) & 0x8000u)) continue;
        const int id = psx_read_half(r + 8);
        int g = 0;
        while (g < L->groups && L->id[g] != id) g++;
        if (g == L->groups) L->id[L->groups++] = id;
        L->group_of[e] = g;
        L->count[g]++;
    }
    for (int g = 0; g < L->groups; g++) {
        L->first[g] = L->n;
        for (int e = 0; e < MAX_ENEMIES; e++) if (L->group_of[e] == g) L->slot_of[e] = L->n++;
    }
    int visible = 0, only = -1;
    for (int i = 0; i < MAX_PICTURES; i++) {
        const uint32_t p = picture(i);
        if (!p) break;
        if (!psx_read_byte(p + 0x1D)) continue;
        visible++; only = i;
        for (int g = 0; g < L->groups; g++)
            if (!L->pic[g] && psx_read_half(p + 0x356) == L->id[g]) { L->pic[g] = p; L->shape[g] = i; break; }
    }
    if (L->groups == 1 && visible == 1 && !L->pic[0]) { L->pic[0] = picture(only); L->shape[0] = only; }
    int half = 0;
    for (int g = 0; g < L->groups; g++) {
        const int h = L->shape[g] >= 0 && g_shape[L->shape[g]].known ? g_shape[L->shape[g]].half : 0;
        if (h > half) half = h;
    }
    const int w = half ? 2 * half : 128;
    L->spacing = 0;
    if (L->n > 1) {
        L->spacing = (VIEW_W - w) / (L->n - 1);
        if (L->spacing > w + 2) L->spacing = w + 2;
    }
}

/* How far slot's copy stands from where the game draws its picture: the row is centred on the view. One group as well:
 * it may be what is left of two, its picture still on its side, and a row around it went past the view (T104). */
static int slot_dx(const Layout *L, int g, int slot) {
    const int off = copy_offset(slot, L->n, L->spacing);
    const Shape *s = &g_shape[L->shape[g]];
    return VIEW_LEFT + VIEW_W / 2 + off - (s16(L->pic[g] + 0x1E) + (s->known ? s->centre : 64));
}

static float boss_red(const Layout *L, int slot) {
    for (int e = 0; e < MAX_ENEMIES; e++) {
        if (L->slot_of[e] != slot || L->id[L->group_of[e]] < FIRST_BOSS) continue;
        const uint32_t r = RECORDS + (uint32_t)(FIRST_ENEMY + e) * 0x70u;
        const uint32_t hp = psx_read_half(r + 0x10), maxhp = psx_read_half(r + 0x12);
        if (!hp || hp * 5u >= maxhp) return 0.0f;
        return 0.5f - 0.5f * cosf((float)(g_frame % GLOW_FRAMES) * (6.2831853f / GLOW_FRAMES));
    }
    return 0.0f;
}

/* Draws the picture once with its primitives in the 3D packets' memory. The sprites of the 3D layer write there as well,
 * so the picture's own part starts a little further on, and is kept only if something in it was linked. */
static void draw_copy(CPUState *cpu, uint32_t obj, uint32_t image) {
    const uint32_t next = psx_read_word(PACKET_NEXT), own = psx_read_word(PACKET_3D) + 0x400u;
    if (!is_ram(own)) return;
    g_sprites_3d = 0;
    psx_write_word(PACKET_NEXT, own);
    psx_mod_call_guest_uncharged(cpu, PICTURE_DRAW, PICTURE_DRAW_RA, obj, image, 0, 0, 0, 0);
    const uint32_t end = psx_read_word(PACKET_NEXT);
    if (end - own != g_sprites_3d * SPRITE_3D_SIZE) psx_write_word(PACKET_3D, end);
    psx_write_word(PACKET_NEXT, next);
}

/* ---- the copies ------------------------------------------------------------------------------------------------- */
static int on_picture(CPUState *cpu) {
    static int inside;
    if (inside || !in_battle()) return 0;
    const uint32_t obj = cpu->gpr[4], image = cpu->gpr[5];
    int i = 0;
    while (i < MAX_PICTURES && picture(i) != obj) i++;
    if (i == MAX_PICTURES) return 0;
    Shape *s = &g_shape[i];
    if (s->image != psx_read_word(obj + 0x14) || s->id != psx_read_half(obj + 0x356)) {
        s->image = psx_read_word(obj + 0x14); s->id = psx_read_half(obj + 0x356);
        s->known = 0; s->centre = 64;
    }
    Layout L;
    layout_get(&L);
    int g = 0;
    while (g < L.groups && L.pic[g] != obj) g++;
    if (g == L.groups) return 0;  /* not an enemy's picture: as the game draws it */

    const int off = s16(obj + 0x26), count = L.n > 1 ? L.count[g] : 1;
    inside = 1;
    for (int k = 0; k < count; k++) {
        const int dx = L.n > 1 ? slot_dx(&L, g, L.first[g] + k) : 0;
        psx_write_half(obj + 0x26, (uint16_t)(off + dx));
        g_cap.on = k == 0; g_cap.n = 0;
        g_red = boss_red(&L, L.first[g] + k);
        draw_copy(cpu, obj, image);
        if (k == 0) { g_cap.on = 0; measure(s, s16(obj + 0x1E) + off + dx, s16(obj + 0x20) + s16(obj + 0x28)); }
    }
    inside = 0;
    g_red = 0.0f;
    psx_write_half(obj + 0x26, (uint16_t)off);
    return 1;
}

/* ---- the bars --------------------------------------------------------------------------------------------------- */
static uint32_t g_words[48];
static int g_nwords;
static void put(uint32_t w) { if (g_nwords < 48) g_words[g_nwords++] = w; }
static uint32_t xy(int x, int y) { return (uint32_t)(uint16_t)y << 16 | (uint16_t)x; }
static uint32_t uvc(uint32_t hi, int u, int v) { return hi << 16 | (uint32_t)v << 8 | (uint32_t)u; }

#define TPAGE_HUD   0x1Cu    /* the interface sheet, 4-bit */
#define CLUT_LABEL  0x7F13u
#define CLUT_BAR    0x7ED3u

static void draw_bar(int cx, int by, int bw, int hp, int maxhp) {
    if (hp < 0) hp = 0;
    if (maxhp < 1) maxhp = 1;
    if (hp > maxhp) maxhp = hp;
    const int bx = cx - bw / 2, inner = bw - 2;
    int fill = (inner * hp + maxhp - 1) / maxhp;        /* any HP left shows at least one pixel, as in the panel */
    int tex = 68 * hp / maxhp;
    if (hp && !tex) tex = 1;
    g_nwords = 0;
    put(0xE1000000u | TPAGE_HUD);
    put(0x60000000u); put(xy(bx, by)); put(8u << 16 | (uint32_t)bw);                      /* black box */
    if (hp) {                                                                              /* red to orange fill */
        put(0x2C808080u);
        put(xy(bx + 1, by + 1));        put(uvc(CLUT_BAR, 0x90, 0xEB));
        put(xy(bx + 1 + fill, by + 1)); put(uvc(TPAGE_HUD, 0x90 + tex, 0xEB));
        put(xy(bx + 1, by + 7));        put(uvc(0, 0x90, 0xF1));
        put(xy(bx + 1 + fill, by + 7)); put(uvc(0, 0x90 + tex, 0xF1));
    }
    if (bw >= BAR_W_LABEL) {
        put(0x64808080u); put(xy(bx - 2, by - 3)); put(uvc(CLUT_LABEL, 0xD4, 0xEB)); put(8u << 16 | 13u);
    }
    int d[5], nd = 0;
    do { d[nd++] = hp % 10; hp /= 10; } while (hp && nd < 5);
    int x = cx - nd * 5;
    for (int i = nd - 1; i >= 0; i--, x += 10) {
        const uint32_t g = DIGITS + (uint32_t)d[i] * 8u;
        put(0x64808080u); put(xy(x, by - 9)); put(uvc(CLUT_LABEL, psx_read_byte(g), psx_read_byte(g + 2)));
        put(8u << 16 | 10u);
    }
    const uint32_t p = psx_read_word(PACKET_3D), ot = psx_read_word(FRAME_BUFFER) + 0x1B58Cu;
    if (!is_ram(p) || !is_ram(ot)) return;
    psx_write_word(PACKET_3D, p + 4u + 4u * (uint32_t)g_nwords);
    for (int i = 0; i < g_nwords; i++) psx_write_word(p + 4u + 4u * (uint32_t)i, g_words[i]);
    const uint32_t head = psx_read_word(ot);
    psx_write_word(p, (uint32_t)g_nwords << 24 | (head & 0xFFFFFFu));
    psx_write_word(ot, (head & 0xFF000000u) | (p & 0xFFFFFFu));
}

/* Middle of enemy e's picture on the screen; 0 = not known yet. */
static int enemy_centre(const Layout *L, int e, int *cx) {
    const int slot = L->slot_of[e], g = L->group_of[e];
    if (slot < 0 || !L->pic[g] || !g_shape[L->shape[g]].known) return 0;
    *cx = s16(L->pic[g] + 0x1E) + g_shape[L->shape[g]].centre + (L->n > 1 ? slot_dx(L, g, slot) : 0);
    return 1;
}

/* Where each icon goes this frame. A picture can be hidden for a moment: its icons wait where they were. */
static struct { int on, known[MAX_ENEMIES], id[MAX_ENEMIES], x[MAX_ENEMIES]; } g_icon;

static void icons_place(void) {
    Layout L;
    layout_get(&L);
    for (int e = 0; e < MAX_ENEMIES; e++) {
        int cx;
        if (L.slot_of[e] < 0) { g_icon.known[e] = 0; continue; }
        const int id = L.id[L.group_of[e]];
        if (enemy_centre(&L, e, &cx)) { g_icon.known[e] = 1; g_icon.id[e] = id; g_icon.x[e] = cx - 8; }
        else if (g_icon.id[e] != id) g_icon.known[e] = 0;
    }
}

static int on_icon(CPUState *cpu) {
    const uint32_t e = cpu->gpr[19];
    if (g_icon.on && cpu->gpr[31] == ICON_DRAW_RA && e < MAX_ENEMIES && g_icon.known[e])
        cpu->gpr[4] = (uint32_t)g_icon.x[e];
    return 0;
}

static int on_icon_frame(CPUState *cpu) {
    const uint32_t ra = cpu->gpr[31], rect = psx_read_word(cpu->gpr[4] + 4);
    if (!g_icon.on || (ra != FRAME_DRAW_RA_1 && ra != FRAME_DRAW_RA_2) || !is_ram(rect)) return 0;
    const int id = psx_read_half(ra == FRAME_DRAW_RA_1 ? GROUP_ID_1 : GROUP_ID_2);
    int lo = 1 << 20, hi = -lo;
    for (int e = 0; e < MAX_ENEMIES; e++) {
        if (!g_icon.known[e] || g_icon.id[e] != id) continue;
        if (g_icon.x[e] < lo) lo = g_icon.x[e];
        if (g_icon.x[e] > hi) hi = g_icon.x[e];
    }
    if (lo > hi) return 0;
    const uint16_t x = psx_read_half(rect), w = psx_read_half(rect + 4);
    psx_write_half(rect, (uint16_t)(lo - 4));
    psx_write_half(rect + 4, (uint16_t)(hi - lo + 24));
    func_override_call_original(cpu);
    psx_write_half(rect, x);
    psx_write_half(rect + 4, w);
    return 1;
}

static int on_icons(CPUState *cpu) {
    g_icon.on = in_battle();
    if (g_icon.on) icons_place();
    func_override_call_original(cpu);
    g_icon.on = 0;
    g_frame++;
    if (!in_battle() || !psx_read_half(ICONS_SHOWN)) return 1;
    Layout L;
    layout_get(&L);
    if (!L.n) return 1;
    int bw = BAR_W;  /* from 4 or so enemies on, as narrow as the space between neighbours */
    if (L.n > 1 && L.spacing - 4 < bw) bw = L.spacing - 4 < BAR_W_MIN ? BAR_W_MIN : L.spacing - 4;
    for (int e = 0; e < MAX_ENEMIES; e++) {
        const int g = L.group_of[e];
        const uint32_t ic = ICONS + (uint32_t)e * 0x1Cu;
        if (g < 0 || !L.pic[g] || psx_read_half(ic + 0x10) == 1) continue;
        if (L.id[g] >= FIRST_BOSS) continue;  /* it glows instead */
        const int iy = (int)psx_read_word(ic + 4);
        if (iy <= 0 || iy > 17) continue;  /* the icon has not settled yet */
        const Shape *s = &g_shape[L.shape[g]];
        int cx;
        if (!enemy_centre(&L, e, &cx)) continue;
        int by = s16(L.pic[g] + 0x20) + s->top - 10;
        if (by - 9 < ICON_BOTTOM + 1) by = ICON_BOTTOM + 10;  /* never over the status icons */
        const uint32_t r = RECORDS + (uint32_t)(FIRST_ENEMY + e) * 0x70u;
        draw_bar(cx, by, bw, s16(r + 0x10), s16(r + 0x12));
    }
    return 1;
}

__attribute__((constructor)) static void taizo_battle_ui_register(void) {
    func_override_add("taizo.battle.pictures", PICTURE_DRAW, on_picture, 0);
    func_override_add("taizo.battle.sprite_3d", SPRITE_3D_LAYER, on_sprite_3d, 0);
    func_override_add("taizo.battle.sprite_ui", SPRITE_UI_LAYER, on_sprite_ui, 0);
    func_override_add("taizo.battle.hp_bars", ICONS_DRAW, on_icons, 0);
    func_override_add("taizo.battle.icon", ICON_DRAW, on_icon, 0);
    func_override_add("taizo.battle.icon_frame", FRAME_DRAW, on_icon_frame, 0);
}
