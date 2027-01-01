/* [TAIZO] T083 — 16:9 (user 2026-12-25: without stretching the game). TAIZO_WIDE=1, from the launcher.
 *
 * The runtime's native-wide mode draws every command a second time on a surface 426 pixels wide (53 more on each side)
 * and shows that one. The 3D scenery already goes past the sides of its window, so it just appears. This file lays out
 * the rest, command by command, through psx_wide_prim_hook (tools/upstream/patch_widescreen.py); the game's memory and
 * its own coordinates are never changed:
 *   - the ornate frame: the sides move outwards, the top, bottom and middle bars repeat their tiles;
 *   - backgrounds of panels and boxes get wider; text, icons and pictures only move, so they keep their proportions;
 *   - whatever has no rule stays where it was, in the middle.
 * Only a picture that has the frame is wide (map, menus, conversations, battles). Movies, title and the rest stay 4:3.
 *
 * The drawing list of the interface is read right before it is sent (0x800CD08C, from taizo_name_color.c) and each
 * command gets its rule, by its layer, shape and the routine that made it (packets are taken in order from
 * 0x801277F0, so what a routine drew is an address range).
 *
 * The city maps are the one thing the game draws only as wide as its own view: what lies at both sides comes from the
 * map in memory, tiles by repeating commands (city_side), objects by adding commands to the list (city_objects).
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "cpu_state.h"
#include "func_override.h"
#include "mod_plugins.h"

#define PACKET_NEXT 0x801277F0u
#define HUD_DRAW    0x8003D48Cu /* moon phase, MAG, Macca, compass */
#define DIALOG_DRAW 0x8003E690u /* the message box, growing from the middle when it opens */
#define PARTY_DRAW  0x8003FD2Cu /* the six panels */
#define PLACE_DRAW  0x80025CA0u /* the painted place, called every frame: a picture of any size, and some places' lights */
#define PACKET_3D   0x801DE130u /* the 3D library's packets, taken by adding to this pointer; the place is made there */
#define EFFECT_DRAW 0x800A628Cu /* the running effect over the view (fog, machines, teleports...), every frame */
#define EVENT_DRAW  0x8006BD1Cu /* the same effects and some more, called directly by a story event (T101) */
#define KEYPAD_DRAW 0x8003CAC4u /* the keypad for door codes and for buying coins */
#define MAP_COMPASS 8189        /* first of the front layers of the map: arrows and compass */
#define PANELS_LO   0x0EB380u   /* their name pictures (fixed packets) */
#define PANELS_HI   0x0EC290u

#define TALK_LO     0x0EE880u   /* the message's text (fixed packets, sent apart from the lists) */
#define TALK_HI     0x0EEAA4u   /* up to its last column, 16 pixels wide */
#define MOON_LO     0x0F0B00u   /* the moon's picture (fixed packets) */
#define MOON_HI     0x0F0D00u

/* The city map seen from above (T101): 64 tiles of 16 pixels a row, one byte each, over it a second set of tiles. */
#define CITY_TILES   0x801EA9E0u
#define CITY_OVER    0x801EC9E0u
#define CITY_KIND    0x801F09E0u /* low 4 bits: 2 = a tile that a story flag uncovers; the rest, see city_objects */
#define CITY_LOOK    0x801EA980u /* halves: page and 8 colors (4 bytes apart) of the tiles, +0x1C page of the objects */
#define CITY_BLINK   0x801EA958u /* word: which of the 8 colors */
#define CITY_ID      0x801DA3C0u /* word: which map */
#define CITY_TIME    0x801DA3C4u
#define CITY_SCROLL  0x801EA9ACu /* words: pixels to the right, pixels down */
#define CITY_ROWS    128
#define CITY_COLUMNS 19          /* what the game draws of a row: the old view and the part that scrolls in */
#define STORY_FLAGS  0x801FC080u
#define GAME_MODE    0x801FD8FCu /* word: 2 = city map, 5 and 9 = battle */
#define BATTLE_ICONS 0x801CD38Cu /* word: the enemies' status icons exist */

#define SIDE   53               /* pixels gained on each side */
#define VIEW_W 288              /* the 3D view, x 16..304, and its width in 16:9 */
#define WIDE_W (VIEW_W + 2 * SIDE)
#define COLUMN 35               /* how far the middle of a side panel moves */

extern int (*psx_wide_prim_hook)(uint32_t source, uint32_t *words, int count, int pass);
extern int (*psx_state_layout_hook)(uint32_t cookie);
extern void (*psx_state_done_hook)(int loaded);
extern const uint16_t *gpu_get_vram(void);
extern int psx_wide_rect_w, psx_wide_rect_h;
extern void gl_renderer_set_wide_fast(int on);
extern int gl_renderer_get_wide_fast(void);
extern uint32_t psx_read_word(uint32_t addr);
extern uint8_t psx_read_byte(uint32_t addr);
extern uint16_t psx_read_half(uint32_t addr);
extern void psx_write_word(uint32_t addr, uint32_t value);
extern int gr_wide_rows(int keep, int base_x, int y, int h, int from_y);
extern void mod_register_frame_hook(void (*hook)(void));

enum { KEEP, LEFT, RIGHT, COL_LEFT, COL_RIGHT, WIDEN, EDGES, SCENE_EDGES, MAP_LINE, FADE, GROW, TILE_MID, STRIP_MID, ZOOM, ZOOM_VIEW, PANEL, GRID, CITY_LEFT, CITY_RIGHT, STAY, BLUR };
enum { BY_HUD = 1, BY_PARTY, BY_DIALOG, BY_KEYPAD, BY_EFFECT };

static uint8_t g_rule[0x200000 >> 2];
static uint32_t g_marked[8192];
static int g_marks, g_wide;
static struct { uint32_t lo, hi; int by; } g_range[16];
static int g_ranges;
static uint32_t g_frames;          /* interface lists sent so far */
static struct { uint32_t lo, hi; } g_place[2];   /* the painted place in each of the two frames' packets */
static int g_place_next;

static int sx(uint32_t w) { return (int)((int32_t)(w << 21) >> 21); }
static int sy(uint32_t w) { return (int)((int32_t)(w << 5) >> 21); }
static uint32_t xy(int x, int y) { return ((uint32_t)x & 0x7FFu) | (((uint32_t)y & 0x7FFu) << 16); }
static int widen(int x) { return 160 + ((x - 160) * WIDE_W + (x < 160 ? -VIEW_W : VIEW_W) / 2) / VIEW_W; }

/* words of a drawing command, 0 = not one (or a polyline) */
static int command_words(uint32_t op) {
    if (op >= 0x20 && op < 0x40) {
        const int n = op & 8 ? 4 : 3;
        return 1 + n + (op & 4 ? n : 0) + (op & 0x10 ? n - 1 : 0);
    }
    if (op >= 0x40 && op < 0x60) return op & 8 ? 0 : op & 0x10 ? 4 : 3;
    if (op >= 0x60 && op < 0x80) return 2 + (op & 4 ? 1 : 0) + ((op & 0x18) ? 0 : 1);
    return 0;
}

/* index of vertex v's word; 0 = no such vertex */
static int vertex_word(uint32_t op, int v) {
    if (op < 0x40) return v < (op & 8 ? 4 : 3) ? 1 + v * (1 + (op & 4 ? 1 : 0) + (op & 0x10 ? 1 : 0)) : 0;
    if (op < 0x60) return v < 2 ? 1 + v * (op & 0x10 ? 2 : 1) : 0;
    return v < 1 ? 1 : 0;
}

static int story_flag(uint32_t n) { return psx_read_word(STORY_FLAGS + (n >> 5) * 4) >> (n & 31) & 1; }

/* The city map's tile at a column (any: past the edges it is all tile 0, as the map's own edges are) and row.
 * over: the one on top of it, or -1. */
static int city_tile(int column, int row, int over) {
    const uint32_t at = (uint32_t)(row * 64 + column);
    if (column < 0 || column >= 64 || row < 0 || row >= CITY_ROWS) return over ? -1 : 0;
    if (!over) return psx_read_byte(CITY_TILES + at);
    const int tile = psx_read_byte(CITY_OVER + at);
    if (tile) return tile;
    if ((psx_read_byte(CITY_KIND + at) & 15) != 2) return -1;
    return story_flag(0x64) ? 0xFE : -1;
}

/* One of the first or last tiles of a row: it, then the map's next ones towards that side. */
static int city_side(uint32_t *w, int pass, int side) {
    const int x = sx(w[1]), y = sy(w[1]);
    const int column = (x - 16 + (int)psx_read_word(CITY_SCROLL)) >> 4;
    const int row = (y - 16 + (int)psx_read_word(CITY_SCROLL + 4)) >> 4;
    int drawn = 0;
    for (int i = 1; i <= (SIDE + 15) / 16; i++)
        for (int over = 0; over < 2; over++) {
            const int tile = city_tile(column + side * i, row, over);
            if (tile < 0) continue;
            if (++drawn == pass) {
                w[1] = xy(x + side * 16 * i, y);
                w[2] = (w[2] & 0xFFFF0000u) | (uint32_t)(tile & 0xF0) << 8 | (uint32_t)(tile & 15) << 4;
            }
        }
    return pass < drawn;
}

/* Some areas ripple (heat): once the view is drawn, the game sends a list of its own that copies it onto itself line by
 * line, each from one to five lines below. It knows only the 320 columns of 4:3, so the sides went black (T102): the
 * rows are moved whole, by gr_wide_rows, and sharp. */
#define WAVE_LISTS 0x801243B8u   /* the two lists, one for each of the game's two frames */
#define WAVE_LINES 0x80124194u
enum { WAVE_MAX = 120, WAVE_KEPT = 128 };
static struct {
    uint32_t first, last;   /* commands */
    int on, moved, top, lines, from[WAVE_MAX];
} g_wave;

static void wave_read(uint32_t list) {
    const int lines = (int)psx_read_word(WAVE_LINES);
    uint32_t a = list;
    g_wave.on = 0;
    if (list != (psx_read_word(WAVE_LISTS) & 0x1FFFFCu) && list != (psx_read_word(WAVE_LISTS + 4) & 0x1FFFFCu)) return;
    if (lines <= 0 || lines > WAVE_MAX) return;
    for (int i = 0; i < lines * 3; i++) {   /* of each line: a black one, then two pictures (256 + 64 columns) */
        const uint32_t p = 0x80000000u | a, head = psx_read_word(p), one = i % 3 ? p + 16 : p + 4;
        if (head >> 24 != (i % 3 ? 7u : 3u) || psx_read_word(one) >> 24 != (i % 3 ? 0x64u : 0x60u)) return;
        if (psx_read_word(one + 4) >> 16 != (uint32_t)(i / 3)) return;
        if (i % 3 == 1)
            g_wave.from[i / 3] = (int)((psx_read_word(p + 4) >> 4 & 1) * 256 + (psx_read_word(one + 8) >> 8 & 0xFF));
        if (i == 0) g_wave.first = one & 0x1FFFFCu;
        g_wave.last = one & 0x1FFFFCu;
        if ((head & 0x800000u) && i != lines * 3 - 1) return;
        a = head & 0x1FFFFCu;
    }
    g_wave.top = g_wave.from[lines / 2] >= 240 ? 240 : 0;
    for (int i = 0; i < lines; i++)
        if (g_wave.from[i] < g_wave.top || g_wave.from[i] >= g_wave.top + WAVE_KEPT) return;
    g_wave.lines = lines;
    g_wave.moved = 0;
    g_wave.on = 1;
}

/* One command of that list. When the rows of the 4:3 picture are moved as well the game's own commands draw nothing;
 * else they go first, as they are. */
static int wave_prim(uint32_t command, uint32_t *w, int pass) {
    if (command == g_wave.first) g_wave.moved = gr_wide_rows(1, 0, g_wave.top, WAVE_KEPT, 0);
    if (command == g_wave.last) {
        if (!g_wave.moved && pass == 0) return 1;
        for (int i = 0, n; i < g_wave.lines; i += n) {
            for (n = 1; i + n < g_wave.lines && g_wave.from[i + n] == g_wave.from[i] + n;) n++;
            gr_wide_rows(0, 0, g_wave.top + i, n, g_wave.from[i]);
        }
        g_wave.on = 0;
        w[3] = 0;
    } else if (g_wave.moved) w[w[0] >> 24 == 0x60 ? 2 : 3] = 0;
    return 0;
}

static int on_prim(uint32_t source, uint32_t *w, int count, int pass) {
    static const int tile_x[] = {64 - SIDE, 128 - SIDE, 192 - SIDE, 256 - SIDE, 192 + SIDE};
    static const int strip_x[] = {80 - SIDE, 144 - SIDE, 208 - SIDE, 272 - SIDE, 208 + SIDE};
    const uint32_t op = w[0] >> 24;
    int k, rule;
    (void)count;
    if (source == 0xFFFFFFFFu) return 0;
    if (g_wave.on && (g_wave.moved || (source & 0x1FFFFCu) == g_wave.first || (source & 0x1FFFFCu) == g_wave.last))
        return wave_prim(source & 0x1FFFFCu, w, pass);
    rule = g_rule[(source & 0x1FFFFFu) >> 2];
    if (rule == KEEP && op >= 0x60 && op < 0x64 && (w[2] & 0xFFFFu) == VIEW_W) {
        /* a plain rectangle as wide as the view (the one that clears it is sent apart from the lists) */
        const int half = VIEW_W / 2 + SIDE;
        w[1] = xy(sx(w[1]) + (pass == 0 ? -SIDE : VIEW_W / 2), sy(w[1]));
        w[2] = (w[2] & 0xFFFF0000u) | (uint32_t)half;
        return pass < 1;
    }
    if ((source & 0x1FFFFFu) >= TALK_LO && (source & 0x1FFFFFu) < TALK_HI) rule = LEFT;
    switch (rule) {
    case LEFT: k = -SIDE; break;
    case RIGHT: k = SIDE; break;
    case COL_LEFT: k = -COLUMN; break;
    case COL_RIGHT: k = COLUMN; break;
    case TILE_MID: w[1] = xy(tile_x[pass], sy(w[1])); return pass < 4;
    case STRIP_MID: w[1] = xy(strip_x[pass], sy(w[1])); return pass < 4;
    case EDGES:
    case SCENE_EDGES: {
        const int middle = rule == EDGES ? 160 : 0;
        for (int v = 0, i; (i = vertex_word(op, v)) != 0; v++)
            w[i] = xy(sx(w[i]) + (sx(w[i]) < middle ? -SIDE : SIDE), sy(w[i]));
        return 0;
    }
    case CITY_LEFT: return city_side(w, pass, -1);
    case CITY_RIGHT: return city_side(w, pass, 1);
    case FADE:   /* in two halves: the renderer takes a rectangle wider than the screen for one over all of it */
        for (int v = 0, i; (i = vertex_word(op, v)) != 0; v++) {
            const int left = sx(w[i]) < 160;
            w[i] = xy(pass == 0 ? (left ? 16 - SIDE : 160) : (left ? 160 : 304 + SIDE), sy(w[i]));
        }
        return pass < 1;
    case GROW:   /* 24..296 ends as far out as EDGES puts it, and so do the lists' boxes */
        for (int v = 0, i; (i = vertex_word(op, v)) != 0; v++)
            w[i] = xy(160 + (sx(w[i]) - 160) * (136 + SIDE) / 136, sy(w[i]));
        return 0;
    case PANEL:   /* the frame around a member of the party, as wide as the panel */
        psx_wide_rect_w = widen(sx(w[1]) + (int)(w[3] & 0xFFFF)) - widen(sx(w[1]));
        psx_wide_rect_h = (int)(w[3] >> 16);
        w[1] = xy(widen(sx(w[1])), sy(w[1]));
        return 0;
    case BLUR: {   /* the same picture goes on at the side, as in a mirror (words: color, then position and texture) */
        const int edge = sx(w[1]) < 160 ? 16 : 304, out = edge == 16 ? -SIDE : SIDE;
        int u[4], at_edge = 0;
        if (pass == 0) return 1;
        for (int v = 0; v < 4; v++) {
            u[v] = (int)(w[2 + 2 * v] & 0xFF);
            if (sx(w[1 + 2 * v]) == edge) at_edge |= 1 << v;
        }
        for (int v = 0; v < 4; v++) {
            if (at_edge >> v & 1) continue;
            w[1 + 2 * v] = xy(edge + out, sy(w[1 + 2 * v]));
            w[2 + 2 * v] = (w[2 + 2 * v] & ~0xFFu) | (uint32_t)(u[v ^ 1] + (u[v] - u[v ^ 1]) * SIDE / (VIEW_W / 2));
        }
        return 0;
    }
    case GRID:   /* paper with a line every 16 pixels */
        k = pass == 0 ? 0 : pass == 1 ? -VIEW_W : VIEW_W;
        for (int v = 0, i; (i = vertex_word(op, v)) != 0; v++) w[i] = xy(sx(w[i]) + k, sy(w[i]));
        return pass < 2;
    case MAP_LINE:   /* the map's paper has a line every 10 pixels: the same ones go on at both sides */
        k = pass == 0 ? 0 : pass == 1 ? -290 : 290;
        for (int v = 0, i; (i = vertex_word(op, v)) != 0; v++) w[i] = xy(sx(w[i]) + k, sy(w[i]));
        return pass < 2;
    case WIDEN:
        for (int v = 0, i; (i = vertex_word(op, v)) != 0; v++) w[i] = xy(widen(sx(w[i])), sy(w[i]));
        return 0;
    case ZOOM:
    case ZOOM_VIEW: {
        /* the painted places are only as wide as the old view: the same zoom both ways, from the bottom middle, which
         * the interface's list counts from the corner of the screen */
        const int ox = rule == ZOOM ? 0 : 160, oy = rule == ZOOM ? 56 : 136;
        const int x = sx(w[1]), y = sy(w[1]), x2 = x + (int)(w[3] & 0xFFFF), y2 = y + (int)(w[3] >> 16);
        const int nx = ox + (x - ox) * WIDE_W / VIEW_W, ny = oy + (y - oy) * WIDE_W / VIEW_W;
        if (op < 0x60) {
            for (int v = 0, i; (i = vertex_word(op, v)) != 0; v++)
                w[i] = xy(ox + (sx(w[i]) - ox) * WIDE_W / VIEW_W, oy + (sy(w[i]) - oy) * WIDE_W / VIEW_W);
            return 0;
        }
        w[1] = xy(nx, ny);
        psx_wide_rect_w = ox + (x2 - ox) * WIDE_W / VIEW_W - nx;
        psx_wide_rect_h = oy + (y2 - oy) * WIDE_W / VIEW_W - ny;
        return 0;
    }
    default: return 0;
    }
    for (int v = 0, i; (i = vertex_word(op, v)) != 0; v++) w[i] = xy(sx(w[i]) + k, sy(w[i]));
    return 0;
}

static void mark(uint32_t addr, int rule) {
    if (rule == KEEP || g_marks >= (int)(sizeof g_marked / sizeof *g_marked)) return;
    g_marked[g_marks++] = addr >> 2;
    g_rule[addr >> 2] = (uint8_t)rule;
}

static int made_by(uint32_t node) {
    for (int i = 0; i < g_ranges; i++)
        if (node >= g_range[i].lo && node < g_range[i].hi) return g_range[i].by;
    return node >= PANELS_LO && node < PANELS_HI ? BY_PARTY : 0;
}

typedef struct { int op, x0, y0, x1, y1, w, h; } Shape;

static int g_city;   /* the city map is on */
static struct { int layer, x0, y0, x1, y1; } g_box;   /* the last box as wide as the view */

/* Small boxes that were moved: what is drawn on one later goes with it. */
static struct { int x0, y0, x1, y1, rule; } g_popup[16];
static int g_popups;

static int popup_rule(const Shape *s) {
    for (int i = g_popups; i-- > 0;)
        if (s->x0 >= g_popup[i].x0 - 1 && s->x1 <= g_popup[i].x1 + 2 && s->y0 >= g_popup[i].y0 - 1 &&
            s->y1 <= g_popup[i].y1 + 2)
            return g_popup[i].rule;
    return KEEP;
}

static void add_popup(const Shape *s, int rule) {
    if (g_popups >= (int)(sizeof g_popup / sizeof *g_popup)) return;
    g_popup[g_popups].x0 = s->x0; g_popup[g_popups].y0 = s->y0;
    g_popup[g_popups].x1 = s->x1; g_popup[g_popups].y1 = s->y1;
    g_popup[g_popups++].rule = rule;
}

/* Boxes across the whole view (messages, lists): both edges go out. What is inside follows the left edge, or the
 * right one if it stood there (arrows, scroll bars, help). */
static int box_rule(int layer, const Shape *s) {
    const int textured = (s->op & 4) != 0, rect = s->op >= 0x60, line = s->op >= 0x40 && s->op < 0x60;
    const int spans = !rect && s->x0 <= 40 && s->x1 >= 280;
    if (!textured && !rect && !line && spans && s->x0 <= 24 && s->x1 >= 296) {
        if (layer == 11 && s->y0 < 100) {   /* a table over the view: as it was, in the middle */
            add_popup(s, STAY);
            return STAY;
        }
        g_box.layer = layer; g_box.x0 = s->x0; g_box.y0 = s->y0; g_box.x1 = s->x1; g_box.y1 = s->y1;
        return EDGES;
    }
    if (layer < g_box.layer || g_box.y0 < 130 || s->y0 < g_box.y0 - 1 || s->y1 < g_box.y0 || s->y1 > g_box.y1 + 24) return KEEP;
    if (spans) return EDGES;
    if (s->x0 >= 250 && !(rect && s->h >= 30)) return RIGHT;
    return s->x1 >= 0 && s->x0 < 320 ? LEFT : KEEP;
}

/* The ends of the city map's rows: known by being the very tile the map has there. */
static int city_rule(int layer, uint32_t node, const Shape *s) {
    if (layer == 8 && s->x0 >= 160 && s->y0 >= 200) return RIGHT;   /* the light bar in the corner */
    if (layer != 1 || s->op != 0x7C) return KEEP;
    const int x = s->x0 - 16 + (int)psx_read_word(CITY_SCROLL), y = s->y0 - 16 + (int)psx_read_word(CITY_SCROLL + 4);
    const int end = (x >> 4) - ((int)psx_read_word(CITY_SCROLL) >> 4);
    if ((end != 0 && end != CITY_COLUMNS - 1) || (x & 15) || (y & 15)) return KEEP;
    const uint32_t uv = psx_read_word(0x80000000u | (node + 24)) & 0xFFFF;   /* page, 0, 0, color, position, this */
    const int tile = city_tile(x >> 4, y >> 4, 0);
    if (uv != (uint32_t)((tile & 0xF0) << 8 | (tile & 15) << 4)) return KEEP;
    return end ? CITY_RIGHT : CITY_LEFT;
}

static int interface_rule(int layer, uint32_t node, const Shape *s) {
    const int by = made_by(node), rect = s->op >= 0x60;
    const int mid = (s->x0 + s->x1) / 2;
    /* past the screen: video memory that the effect clears or paints for later, not a part of the picture */
    /* the last pictures of the view laid over it, in two halves (video memory at 384,0) */
    if (s->op >= 0x2C && s->op < 0x30 && s->y0 == 16 && s->y1 == 136 && s->x1 - s->x0 == VIEW_W / 2 &&
        (s->x0 == 16 || s->x1 == 304) && (psx_read_word(0x80000000u | (node + 20)) >> 16 & 0x1F) == 6)
        return BLUR;
    if (by == BY_EFFECT) return s->y0 >= 240 || s->x0 >= 320 + SIDE ? KEEP : ZOOM_VIEW;
    if (g_city) {
        const int rule = city_rule(layer, node, s);
        if (rule != KEEP) return rule;
    }
    if (layer == 21 && rect) {   /* the frame: 16-pixel columns, 64-pixel top and bottom tiles */
        /* only those: the last column of a line of text is 16 wide too */
        if (s->w == 16 && (s->x0 == 0 || s->x0 == 304)) return s->x0 == 0 ? LEFT : RIGHT;
        if (s->w == 64 && s->h == 16 && (s->y0 == 0 || s->y0 == 224) && (s->x0 & 63) == 0)
            return s->x0 == 0 ? LEFT : s->x0 == 256 ? RIGHT : s->x0 == 64 ? TILE_MID : KEEP;
        return popup_rule(s);
    }
    if (layer == 6 && rect && s->y0 == 136 && s->h == 16 && s->w != 256) /* the bar between the view and the panels */
        return s->x0 == 16 ? LEFT : s->x0 == 272 ? RIGHT : s->x0 == 80 ? STRIP_MID : KEEP;
    if (by == BY_PARTY) {
        if (layer == 4 && !rect) return WIDEN;
        return mid < 112 ? COL_LEFT : mid > 208 ? COL_RIGHT : KEEP;
    }
    if (layer > 21 && !rect && s->x0 <= 16 && s->x1 >= 304) return FADE;   /* between places */
    if (by == BY_DIALOG && !rect && !(s->op & 4)) {
        if (s->x0 <= 24 && s->x1 >= 296 && s->y1 - s->y0 > 1) box_rule(layer, s);   /* what is inside follows it */
        return GROW;
    }
    /* It stays in the middle, cursor and all (T094); only the shade over the panels is as wide as they are. */
    if (by == BY_KEYPAD) return !rect && s->x0 <= 16 && s->x1 >= 304 ? EDGES : KEEP;
    if (by == BY_HUD) return mid < 130 ? LEFT : mid > 190 ? RIGHT : KEEP;
    if (!rect && layer == 6 && s->y0 == 143 && s->y1 == 145) return WIDEN; /* the light on the bar */
    if (layer == 16 && s->w == 16 && node >= MOON_LO && node < MOON_HI) return LEFT;
    if (rect && s->w == 96 && s->h == 36 && s->y0 >= 152) return PANEL;
    if (layer == 1 && s->op >= 0x40 && !rect) {   /* the paper behind status and equipment */
        if (s->x0 == s->x1 && s->y0 == 16 && s->y1 == 224) return GRID;
        if (s->x0 == 16 && s->x1 == 304) return EDGES;
    }
    if (layer < 16) {
        const int plain_box = !rect && s->op < 0x40 && !(s->op & 4) && s->x1 - s->x0 >= 24 && s->y1 - s->y0 >= 12;
        /* the left edge of the lists of magic and items (y 24) starts where the moon's box (y 18..41) does */
        const int list_edge = s->x0 == 18 && s->x1 == 18 && (s->y0 == 24 || s->y1 - s->y0 > 23);
        int rule = popup_rule(s);
        if (rule == KEEP) rule = box_rule(layer, s);
        if (rule == KEEP && !rect && !(s->op & 4) && layer == 11 && s->x1 - s->x0 <= 79)        /* the HUD's boxes */
            rule = list_edge ? KEEP : s->x0 <= 18 && s->x1 <= 97 ? LEFT : s->x0 >= 222 ? RIGHT : KEEP;
        if (plain_box && (rule == LEFT || rule == RIGHT)) add_popup(s, rule);
        if (rule != KEEP) return rule;
    }
    return layer == 21 ? popup_rule(s) : KEEP;   /* the chosen answer, lit up */
}

/* One more picture in the list, after the node `after`. object: with the objects' page and colors, else the tiles'. */
static void city_add(uint32_t after, int x, int y, int u, int v, int w, int h, int object) {
    const uint32_t blink = psx_read_word(CITY_BLINK) & 7u;
    const uint32_t page = psx_read_half(CITY_LOOK + (object ? 0x1C : 0)) & 0x9FFu;
    const uint32_t color = psx_read_half(CITY_LOOK + 2 + 4 * (object ? 7 - blink : blink));
    const uint32_t p = psx_read_word(PACKET_NEXT), link = psx_read_word(after);
    psx_write_word(p, 5u << 24 | (link & 0xFFFFFFu));
    psx_write_word(p + 4, 0xE1000600u | page);
    psx_write_word(p + 8, 0x64808080u);
    psx_write_word(p + 12, xy(x, y));
    psx_write_word(p + 16, color << 16 | (uint32_t)(v & 0xFF) << 8 | (uint32_t)(u & 0xFF));
    psx_write_word(p + 20, (uint32_t)h << 16 | (uint32_t)w);
    psx_write_word(after, (link & 0xFF000000u) | (p & 0xFFFFFFu));
    psx_write_word(PACKET_NEXT, p + 24);
}

/* What stands on the city map (towers, gates, signs...) at both sides of the columns the game looks at. Each map has
 * its own kinds, as in the game's routine (0x801E91C4..0x801E9D00). */
static void city_objects(uint32_t after) {
    const int scroll_x = (int)psx_read_word(CITY_SCROLL), scroll_y = (int)psx_read_word(CITY_SCROLL + 4);
    const int id = (int)psx_read_word(CITY_ID), time = (int)psx_read_word(CITY_TIME);
    const int first = scroll_x >> 4, top = scroll_y >> 4;
    const int tall = id == 9 || id == 10 || id == 12;   /* maps with pictures taller than a tile */
    const int end = first + CITY_COLUMNS + (tall ? 1 : 0);
    if (!tall && id != 3 && id != 4 && id != 13 && id != 14) return;
    /* the last added is drawn first: from the bottom up, so that the lower ones end in front */
    for (int row = top + 17; row >= top - 2; row--)
        for (int column = first - 5; column < end + 5; column++) {
            if (column >= first && column < end) continue;
            if (column < 0 || column >= 64 || row < 0 || row >= CITY_ROWS) continue;
            const int kind = psx_read_byte(CITY_KIND + (uint32_t)(row * 64 + column)) & 15, k = kind - 1;
            const int x = 16 + column * 16 - scroll_x, y = 16 + row * 16 - scroll_y;
            if (!kind) continue;
            if (tall && kind == 1) {
                const int open = !story_flag(0x65) && story_flag(0xCE);
                city_add(after, x - 18, y - 35, open ? time / 7 % 2 * 40 : 0, 0xBE, 40, 64, 1);
            } else if (id == 10 && kind == 5) {
                const int grown = story_flag(0x65);
                if (!grown) city_add(after, x, y - 32, 0x20, 0xE0, 16, 16, 0);
                city_add(after, x, y - 16, grown ? 0xD0 : 0x30, grown ? 0xF0 : 0xE0, 16, 16, 0);
                city_add(after, x, y, grown ? 0xC0 : 0x50, grown ? 0xF0 : 0xE0, 16, 16, 0);
            } else if (tall) {
                if (id != 10 && kind >= 5 && !story_flag(0xEC)) city_add(after, x, y, (kind - 5) * 16, 0x90, 16, 16, 0);
            } else if (id == 4) {
                if (story_flag(0xEB)) city_add(after, x, y, k % 2 * 16, k / 2 * 16 - 0x42, 16, 16, 1);
            } else if (k < 8) {
                if (story_flag(0x68))
                    city_add(after, x, y, (3 - time / 4 % 4) * 32 + k % 2 * 16, k / 2 * 16 - 0x42, 16, 16, 1);
            } else if (kind == 10 && story_flag(0x13)) city_add(after, x, y, 0x70, 0x90, 16, 16, 0);
        }
}

enum { WORLD, PAINTED, MAP };
static int g_scene, g_battle;

/* From the first frame of a battle, before its status icons exist, to the last one with an enemy on it. */
static int in_battle(void) {
    const uint32_t mode = psx_read_word(GAME_MODE);
    return mode == 5 || mode == 9 || psx_read_word(BATTLE_ICONS) != 0;
}

/* The other list, its origin in the middle of the view: the 3D place, a painted place, or the map. */
static int scene_rule(int layer, uint32_t node, const Shape *s) {
    const int rect = s->op >= 0x60, line = s->op >= 0x40 && !rect;
    /* The painted place, known by the routine that made it: its size changes (124 or 248 high...), hits shake it, and
     * some places have lights over it (T097). In a battle only it gets the zoom: demons and magic keep their own size
     * and place, the ones the HP bars and the 3D places' battles go by (T087). */
    for (int i = 0; i < 2; i++)
        if (node >= g_place[i].lo && node < g_place[i].hi) {
            if (!g_battle) g_scene = PAINTED;
            return ZOOM;
        }
    if (!rect && !line && !(s->op & 4) && s->x0 == -144 && s->x1 == 144 && s->y0 == -64 && s->y1 == 56) {
        g_scene = MAP;
        return SCENE_EDGES;
    }
    if (g_scene == MAP) {
        if (line && s->x0 == -144 && s->x1 == 144) return SCENE_EDGES;
        if (line && s->x0 == s->x1 && s->y0 == -64 && s->y1 == 56) return MAP_LINE;
        return layer >= MAP_COMPASS && s->x0 >= 88 ? RIGHT : KEEP;
    }
    if (!rect && !line && !(s->op & 4) && s->x0 <= -144 && s->x0 > -200 && s->x1 >= 144 && s->x1 < 200)
        return SCENE_EDGES;   /* plain sky and floor behind the 3D place */
    if (rect && (g_scene == PAINTED || (s->w == 144 && s->h == 120))) return ZOOM;
    return KEEP;
}

/* A battle in a 3D place has a still picture of it behind: the game takes it from the view when the battle begins, keeps
 * it beside the frames (288 x 120 at 320, 0) and copies it back every frame. The renderer keeps the same picture as wide
 * as shown, but a savestate only has the game's, and a battle loaded from one had stripes for a place (T105). There the
 * game's picture is drawn after the copy with the zoom of the painted places. */
#define PHOTO_FROM 0x00000140u
#define PHOTO_SIZE 0x00780120u
static struct {
    int battle, loaded;
    int wide;        /* the renderer's picture is from a battle begun in this session ... */
    uint32_t hash;   /* ... and this is the game's own, known once a savestate was made of it; 0 = not known */
    int zoom;        /* the picture in use has no wide one */
} g_photo;

static uint32_t photo_hash(void) {
    const uint16_t *vram = gpu_get_vram();
    uint32_t h = 2166136261u;
    if (!vram) return 0;
    for (int y = 0; y < 120; y++)
        for (int x = 320; x < 320 + VIEW_W; x++) h = (h ^ vram[y * 1024 + x]) * 16777619u;
    return h ? h : 1;
}

static void on_state(int loaded) {
    if (loaded) g_photo.loaded = 1;
    else if (in_battle() && !g_photo.zoom) g_photo.hash = photo_hash();
}

static void photo_frame(void) {
    const int battle = in_battle();
    if (g_photo.loaded) g_photo.zoom = battle && !(g_photo.wide && g_photo.hash && g_photo.hash == photo_hash());
    else if (battle && !g_photo.battle) { g_photo.wide = 1; g_photo.hash = 0; g_photo.zoom = 0; }
    g_photo.loaded = 0;
    g_photo.battle = battle;
}

/* After the node `after`: a black view (the picture's black is see-through), and the picture in three pieces. */
static void photo_add(uint32_t after) {
    const uint32_t p = psx_read_word(PACKET_3D), link = psx_read_word(after);
    uint32_t a = p + 4;
    if (p < 0x80010000u || p >= 0x801FF000u || (p & 3u)) return;
    mark(a & 0x1FFFFCu, ZOOM);
    psx_write_word(a, 0x60000000u);
    psx_write_word(a + 4, xy(-VIEW_W / 2, -64));
    psx_write_word(a + 8, 120u << 16 | VIEW_W);
    a += 12;
    for (int i = 0; i < 3; i++, a += 36) {
        static const uint32_t page[3] = {0x105, 0x105, 0x108}, u[3] = {0, 96, 0};
        const int x = -VIEW_W / 2 + 96 * i;
        mark(a & 0x1FFFFCu, ZOOM);
        psx_write_word(a, 0x2D808080u);
        for (int v = 0; v < 4; v++) {
            psx_write_word(a + 4 + 8 * (uint32_t)v, xy(x + (v & 1) * 96, -64 + (v >> 1) * 120));
            psx_write_word(a + 8 + 8 * (uint32_t)v,
                           (v == 1 ? page[i] << 16 : 0) | (uint32_t)(v >> 1) * 120u << 8 | (u[i] + (uint32_t)(v & 1) * 96u));
        }
    }
    psx_write_word(p, (a - p - 4) / 4 << 24 | (link & 0xFFFFFFu));
    psx_write_word(after, (link & 0xFF000000u) | (p & 0xFFFFFFu));
    psx_write_word(PACKET_3D, a);
}

/* Called with the first node of every drawing list, before it is sent. frame_list: the interface's, else the 3D one. */
void taizo_widescreen_list(uint32_t ot, int frame_list) {
    if (!psx_wide_prim_hook) return;
    for (int i = 0; i < g_marks; i++) g_rule[g_marked[i]] = 0;
    g_marks = 0;
    uint32_t a = ot & 0x1FFFFCu;
    int layer = 0, frame_pieces = 0;
    wave_read(a);
    g_scene = WORLD;
    g_battle = !frame_list && in_battle();
    g_city = frame_list && psx_read_word(GAME_MODE) == 2;
    g_popups = 0;
    g_box.layer = 0x7FFFFFFF;
    photo_frame();
    for (int k = 0; k < 20000; k++) {
        const uint32_t head = psx_read_word(0x80000000u | a);
        const int len = (int)(head >> 24);
        if (!len && ++layer == 5 && g_city) {   /* over the game's own objects (layers 2 and 4) */
            city_objects(0x80000000u | a);
            a = psx_read_word(0x80000000u | a) & 0x1FFFFCu;
            continue;
        }
        if (g_photo.zoom && !frame_list && len == 5 && psx_read_word(0x80000000u | (a + 8)) == 0x80000000u &&
            psx_read_word(0x80000000u | (a + 12)) == PHOTO_FROM && psx_read_word(0x80000000u | (a + 20)) == PHOTO_SIZE)
            photo_add(0x80000000u | a);   /* the rest of the list goes on from head, past it */
        for (int i = 1; i <= len;) {
            const uint32_t c = psx_read_word(0x80000000u | (a + 4u * (uint32_t)i)), op = c >> 24;
            const int n = command_words(op);
            if (op <= 0x01 || (op >= 0xE1 && op <= 0xE6)) { i++; continue; }
            if (!n || i + n - 1 > len) break;
            Shape s = {(int)op, 4096, 4096, -4096, -4096, 0, 0};
            for (int v = 0, vi; (vi = vertex_word(op, v)) != 0; v++) {
                const uint32_t p = psx_read_word(0x80000000u | (a + 4u * (uint32_t)(i + vi)));
                if (sx(p) < s.x0) s.x0 = sx(p);
                if (sx(p) > s.x1) s.x1 = sx(p);
                if (sy(p) < s.y0) s.y0 = sy(p);
                if (sy(p) > s.y1) s.y1 = sy(p);
            }
            if (op >= 0x60) {
                const uint32_t size = op & 0x18 ? 0 : psx_read_word(0x80000000u | (a + 4u * (uint32_t)(i + n - 1)));
                s.w = op & 0x18 ? ((op >> 3 & 3) == 3 ? 16 : (op >> 3 & 3) == 2 ? 8 : 1) : (int)(size & 0xFFFF);
                s.h = op & 0x18 ? s.w : (int)(size >> 16);
                s.x1 = s.x0 + s.w;
                s.y1 = s.y0 + s.h;
            }
            if (frame_list && layer == 21 && op >= 0x60 && s.w == 16 && (s.x0 == 0 || s.x0 == 304)) frame_pieces++;
            mark(a + 4u * (uint32_t)i, frame_list ? interface_rule(layer, a, &s) : scene_rule(layer, a, &s));
            i += n;
        }
        if (head & 0x800000u) break;
        a = head & 0x1FFFFCu;
    }
    if (frame_list) {
        g_wide = frame_pieces >= 8;
        g_ranges = 0;
        g_frames++;
    }
}

static void keep_range(CPUState *cpu, int by) {
    const uint32_t lo = psx_read_word(PACKET_NEXT) & 0x1FFFFFu, frame = g_frames;
    func_override_call_original(cpu);
    if (g_frames != frame) return;   /* some events run whole frames inside: lo belongs to one already sent */
    if (g_ranges < (int)(sizeof g_range / sizeof *g_range)) {
        g_range[g_ranges].lo = lo;
        g_range[g_ranges].hi = psx_read_word(PACKET_NEXT) & 0x1FFFFFu;
        g_range[g_ranges++].by = by;
    }
}
static int on_hud(CPUState *cpu) { keep_range(cpu, BY_HUD); return 1; }
static int on_party(CPUState *cpu) { keep_range(cpu, BY_PARTY); return 1; }

static int on_dialog(CPUState *cpu) { keep_range(cpu, BY_DIALOG); return 1; }

static int on_effect(CPUState *cpu) { keep_range(cpu, BY_EFFECT); return 1; }

static int on_event(CPUState *cpu) { keep_range(cpu, BY_EFFECT); return 1; }

static int on_keypad(CPUState *cpu) { keep_range(cpu, BY_KEYPAD); return 1; }

/* The two frames' packets are apart from each other. Without a painted place the routine makes nothing: an empty range. */
static int on_place(CPUState *cpu) {
    const uint32_t lo = psx_read_word(PACKET_3D) & 0x1FFFFFu;
    func_override_call_original(cpu);
    g_place[g_place_next].lo = lo;
    g_place[g_place_next].hi = psx_read_word(PACKET_3D) & 0x1FFFFFu;
    g_place_next ^= 1;
    return 1;
}

static int is_wide(void) { return g_wide; }

/* Every VBlank, not once at start: the runtime clears both when a session begins. */
static void on_vblank(void) {
    static int done;
    psx_mod_set_world_scene_predicate(is_wide);
    /* OpenGL's shortcut copies the middle of the wide picture from the 4:3 one, where nothing is drawn under the frame
     * (x 0..16 and 304..320): two wrong columns in the picture kept for battles (T095). Everything is drawn instead. */
    if (gl_renderer_get_wide_fast()) gl_renderer_set_wide_fast(0);
    if (done) return;
    done = 1;
    psx_mod_set_fixed_display_aspect(16, 9);
}

/* Savestates made before this task: the runtime signs them with a hash of its sources (gpu.c among them), and
 * patch_widescreen.py changed only how pictures are laid out. Used with 16:9 on or off. */
#define STATE_LAYOUT_BEFORE_T083 0xE8DA1652u
static int accept_state(uint32_t cookie) { return cookie == STATE_LAYOUT_BEFORE_T083; }

__attribute__((constructor)) static void taizo_widescreen_register(void) {
    psx_state_layout_hook = accept_state;
    const char *on = getenv("TAIZO_WIDE");
    if (!on || strcmp(on, "1") != 0) return;
    psx_wide_prim_hook = on_prim;
    psx_state_done_hook = on_state;
    mod_register_frame_hook(on_vblank);
    func_override_add("taizo.wide.hud", HUD_DRAW, on_hud, 0);
    func_override_add("taizo.wide.dialog", DIALOG_DRAW, on_dialog, 0);
    func_override_add("taizo.wide.party", PARTY_DRAW, on_party, 0);
    func_override_add("taizo.wide.place", PLACE_DRAW, on_place, 0);
    func_override_add("taizo.wide.effect", EFFECT_DRAW, on_effect, 0);
    func_override_add("taizo.wide.event", EVENT_DRAW, on_event, 0);
    func_override_add("taizo.wide.keypad", KEYPAD_DRAW, on_keypad, 0);
}
