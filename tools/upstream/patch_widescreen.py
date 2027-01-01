#!/usr/bin/env python3
"""[TAIZO] T083: 16:9 layout by the title. In native-wide frames the runtime asks psx_wide_prim_hook (set by
port/Taizo/src/taizo_widescreen.c, NULL = no change) about every GP0 drawing command before running it. The hook may
move the command's vertices, give a textured rectangle another size (psx_wide_rect_w/h), or ask for the command to be
run again, so that a border tile can repeat. Only the runtime's copy of the packet changes, never the game's memory.
Also: with the hook set, a draw area that starts inside the frame (the game's 3D view) is still mirrored to the wide
surface. A picture of the view that the game keeps elsewhere in VRAM and draws back every frame (battles) is also kept
as wide as shown (gr_wide_snapshot, OpenGL here and Direct3D 12 in port/Taizo/src/d3d12), and
gr_wide_rows moves rows of it, for the areas where the game copies the view onto itself line by line (T102). And psx_state_layout_hook (NULL = no change) lets the title accept savestates of an earlier build: the runtime
hashes gpu.c into every savestate, and this patch changes gpu.c without changing the console's state.
psx_state_done_hook (T105) tells it that a savestate was made or loaded. Idempotent; stops if an anchor moved (Constitution art. VI).

    python patch_widescreen.py <psxrecomp dir>
"""
import pathlib
import sys

GPU = "runtime/src/gpu.c"
STATE = "runtime/src/boot_state.c"
HEADER = "runtime/include/gpu_render.h"
FACADE = "runtime/src/gpu_render.c"
GL = "runtime/src/gpu_gl_renderer.c"
MAIN = "runtime/src/main.cpp"
GPU_EDITS = [
    ("static void gp0_dispatch_command(uint8_t opcode);\n\nstatic void gp0_execute_command(void) {\n",
     "static void gp0_dispatch_command(uint8_t opcode);\n\n"
     "/* [TAIZO] T083: moves a drawing command of a native-wide frame; nonzero = run it once more with pass + 1 */\n"
     "int (*psx_wide_prim_hook)(uint32_t source, uint32_t *words, int count, int pass) = 0;\n\n"
     "static void gp0_execute_command(void) {\n"),
    ("        ws_shared_ui_copy = -1;\n    } else {\n        gp0_dispatch_command(opcode);\n    }\n}\n",
     "        ws_shared_ui_copy = -1;\n"
     "    } else if (psx_wide_prim_hook && opcode >= 0x20 && opcode <= 0x7F && gp0_words_needed <= 16 &&\n"
     "               ws_native_wide_active()) {   /* [TAIZO] T083 */\n"
     "        uint32_t packet[16];\n"
     "        const size_t bytes = (size_t)gp0_words_needed * sizeof(uint32_t);\n"
     "        memcpy(packet, gp0_cmd_buf, bytes);\n"
     "        /* what is moved out of the frame belongs to the wide surface only, never to the VRAM beside the frame */\n"
     "        int clip = -1;\n"
     "        for (int i = 0; i < ws_fb_n && clip < 0; i++) {\n"
     "            const uint32_t end = ws_fb_base[i] + ws_disp_w();\n"
     "            if (draw_area_left >= ws_fb_base[i] && draw_area_left < end && draw_area_right >= end) clip = (int)end - 1;\n"
     "        }\n"
     "        if (clip >= 0) gr_set_draw_area((int)draw_area_left, (int)draw_area_top, clip, (int)draw_area_bottom);\n"
     "        for (int pass = 0, again = 1; again; pass++) {\n"
     "            memcpy(gp0_cmd_buf, packet, bytes);\n"
     "            again = psx_wide_prim_hook(gp0_cmd_source_addr, gp0_cmd_buf, gp0_words_needed, pass) && pass < 15;\n"
     "            gp0_dispatch_command(opcode);\n"
     "            psx_wide_rect_w = psx_wide_rect_h = 0;\n"
     "        }\n"
     "        memcpy(gp0_cmd_buf, packet, bytes);\n"
     "        if (clip >= 0)\n"
     "            gr_set_draw_area((int)draw_area_left, (int)draw_area_top, (int)draw_area_right, (int)draw_area_bottom);\n"
     "    } else {\n        gp0_dispatch_command(opcode);\n    }\n}\n"),
    ("/* Execute textured rectangle (GP0 0x64-0x67) */\n",
     "/* [TAIZO] T083: size on screen of the textured rectangle being run, set by psx_wide_prim_hook (0 = its own) */\n"
     "int psx_wide_rect_w, psx_wide_rect_h;\n"
     "extern int (*psx_wide_prim_hook)(uint32_t source, uint32_t *words, int count, int pass);\n\n"
     "/* Execute textured rectangle (GP0 0x64-0x67) */\n"),
    ("    x0 += ws_nw_hud_shift(x0, w);   /* native-wide HUD corner re-anchor (no-op else) */\n\n"
     "    x0 += draw_offset_x; y0 += draw_offset_y;\n    const int dw =",
     "    x0 += ws_nw_hud_shift(x0, w);   /* native-wide HUD corner re-anchor (no-op else) */\n"
     "    if (psx_wide_rect_w > 0 && psx_wide_rect_h > 0) {   /* [TAIZO] T083 */\n"
     "        ws_w = psx_wide_rect_w;\n        ws_h = psx_wide_rect_h;\n    }\n\n"
     "    x0 += draw_offset_x; y0 += draw_offset_y;\n    const int dw ="),
    ("    if (ws_is_fb_base(base)) gr_wide_set_target((int)base);\n",
     "    extern int (*psx_wide_prim_hook)(uint32_t source, uint32_t *words, int count, int pass);\n"
     "    if (psx_wide_prim_hook) {   /* [TAIZO] T083: the 3D view starts inside the frame */\n"
     "        for (int i = 0; i < ws_fb_n; i++)\n"
     "            if (base >= ws_fb_base[i] && base < ws_fb_base[i] + ws_disp_w()) { base = ws_fb_base[i]; break; }\n"
     "    }\n"
     "    if (ws_is_fb_base(base)) gr_wide_set_target((int)base);\n"),
    ("    if (ws_native_wide_active() &&\n        (ws_is_fb_base(dst_x) ||\n         (ws_local_viewport_draw_target(&local_base) &&\n",
     "    extern int (*psx_wide_prim_hook)(uint32_t source, uint32_t *words, int count, int pass);\n"
     "    if (psx_wide_prim_hook && width * 4u >= ws_disp_w() * 3u)   /* [TAIZO] T083: the view inside the frame */\n"
     "        for (int i = 0; i < ws_fb_n; i++)\n"
     "            if (dst_x >= ws_fb_base[i] && dst_x < ws_fb_base[i] + ws_disp_w()) { dst_x = ws_fb_base[i]; break; }\n"
     "    if (ws_native_wide_active() &&\n        (ws_is_fb_base(dst_x) ||\n         (ws_local_viewport_draw_target(&local_base) &&\n"),
    ("            gr_copy_rect(src_x, src_y, dst_x, dst_y, w, h);\n",
     "            gr_copy_rect(src_x, src_y, dst_x, dst_y, w, h);\n"
     "            if (psx_wide_prim_hook && ws_native_wide_active() && w * 4 >= (int)ws_disp_w() * 3) {\n"
     "                /* [TAIZO] T083: a picture of the view kept outside the frames, and drawn back */\n"
     "                static int kept_x = -1, kept_y, kept_h;\n"
     "                int from = -1, to = -1;\n"
     "                for (int i = 0; i < ws_fb_n; i++) {\n"
     "                    const int base = (int)ws_fb_base[i], end = base + (int)ws_disp_w();\n"
     "                    if (from < 0 && src_x >= base && src_x < end) from = base;\n"
     "                    if (to < 0 && dst_x >= base && dst_x < end) to = base;\n"
     "                }\n"
     "                if (from >= 0 && to < 0) {\n"
     "                    gr_wide_snapshot(1, from, src_y, h);\n"
     "                    kept_x = dst_x; kept_y = dst_y; kept_h = h;\n"
     "                } else if (to >= 0 && from < 0 && src_x == kept_x && src_y == kept_y && h == kept_h) {\n"
     "                    gr_wide_snapshot(0, to, dst_y, h);\n"
     "                }\n"
     "            }\n"),
]
HEADER_EDITS = [
    ("    /* Appended: gr_display_mode_changed. NULL = nothing to hand over. */\n",
     "    /* [TAIZO] T083: gr_wide_snapshot. NULL = the sides are not kept. */\n"
     "    void (*wide_snapshot)(int keep, int base_x, int y, int h);\n"
     "    /* Appended: gr_display_mode_changed. NULL = nothing to hand over. */\n"),
    ("int  gr_wide_dump_full(",
     "/* [TAIZO] T083: keep = 1 stores rows [y, y+h) of the wide surface of base_x, 0 draws them back (one picture). */\n"
     "void gr_wide_snapshot(int keep, int base_x, int y, int h);\n"
     "int  gr_wide_dump_full("),
    ("    /* Appended: gr_display_mode_changed. NULL = nothing to hand over. */\n",
     "    /* [TAIZO] T102: gr_wide_rows. NULL = rows are not moved. */\n"
     "    int (*wide_rows)(int keep, int base_x, int y, int h, int from_y);\n"
     "    /* Appended: gr_display_mode_changed. NULL = nothing to hand over. */\n"),
    ("int  gr_wide_dump_full(",
     "/* [TAIZO] T102: keep = 1 stores rows [y, y+h) of the wide surface of base_x, 0 draws the ones stored from from_y on\n"
     " * at [y, y+h). Returns 1 if it does the same to the 4:3 picture in VRAM, else that is left to the caller. */\n"
     "int  gr_wide_rows(int keep, int base_x, int y, int h, int from_y);\n"
     "int  gr_wide_dump_full("),
]
FACADE_EDITS = [
    ("int gr_render_wide_display(uint32_t *out, int pitch, int base_x,\n",
     "void gr_wide_snapshot(int keep, int base_x, int y, int h) {   /* [TAIZO] T083 */\n"
     "    if (g_b->wide_snapshot) g_b->wide_snapshot(keep, base_x, y, h);\n"
     "}\n"
     "int gr_render_wide_display(uint32_t *out, int pitch, int base_x,\n"),
    ("int gr_render_wide_display(uint32_t *out, int pitch, int base_x,\n",
     "int gr_wide_rows(int keep, int base_x, int y, int h, int from_y) {   /* [TAIZO] T102 */\n"
     "    return g_b->wide_rows ? g_b->wide_rows(keep, base_x, y, h, from_y) : 0;\n"
     "}\n"
     "int gr_render_wide_display(uint32_t *out, int pitch, int base_x,\n"),
]
GL_EDITS = [
    # T102: only the texels a command reads count, not their whole page. Areas with a heat haze copy the picture onto itself
    # line by line, 240 times a frame, from lines not written yet: each one split the batch and converted VRAM again.
    ("static void flush_pack_if_sampling(int tpage_x, int tpage_y, int depth,\n"
     "                                   int clut_x, int clut_y) {\n",
     "static void flush_pack_if_sampling(int tpage_x, int tpage_y, int depth,\n"
     "                                   int clut_x, int clut_y, const int *lim) {   /* [TAIZO] T102: lim */\n"),
    ("    if (tpage_x >= 0 && rect_intersects(&s_pack_dirty, tpage_x, tpage_y,\n"
     "                        tpage_x + page_w - 1, tpage_y + 255)) {\n",
     "    int rx0 = tpage_x, ry0 = tpage_y, rx1 = tpage_x + page_w - 1, ry1 = tpage_y + 255;\n"
     "    if (!s_tw_mask_x && !s_tw_mask_y && lim[0] >= 0 && lim[1] >= 0 && lim[2] <= 255 && lim[3] <= 255) {\n"
     "        const int shift = 2 - depth;\n"
     "        rx0 = tpage_x + (lim[0] >> shift); rx1 = tpage_x + (lim[2] >> shift);\n"
     "        ry0 = tpage_y + lim[1]; ry1 = tpage_y + lim[3];\n"
     "    }\n"
     "    if (tpage_x >= 0 && rect_intersects(&s_pack_dirty, rx0, ry0, rx1, ry1)) {\n"),
    ("        flush_pack_if_sampling(base_x, base_y, depth, clut_x, clut_y);\n",
     "        flush_pack_if_sampling(base_x, base_y, depth, clut_x, clut_y, lim);\n"),
    ("        flush_pack_if_sampling(-1, 0, depth, clut_x, clut_y);\n",
     "        flush_pack_if_sampling(-1, 0, depth, clut_x, clut_y, lim);\n"),
    ("    if (s_pc_valid) { x1 += 1; y1 += 1; }\n    s_bdg_prims++;",
     "    if (s_pc_valid) { x1 += 1; y1 += 1; }\n"
     "    else if (textured && s_prim_rect) { x1 -= 1; y1 -= 1; }   /* [TAIZO] T102: a rectangle ends before x + w, y + h */\n"
     "    s_bdg_prims++;"),
    ("RTH_DITHER, RTH_WIDE_FEEDBACK,\n", "RTH_DITHER, RTH_WIDE_FEEDBACK, RTH_WIDE_SNAPSHOT,\n"),
    ("static void glb_wide_feedback_rect(int src_base,",
     "/* [TAIZO] T083: gr_wide_snapshot. Rows of a wide surface kept in a texture of their own, at the scale they had. */\n"
     "static GLuint s_snap_tex = 0, s_snap_fbo = 0;\n"
     "static int s_snap_w = 0, s_snap_h = 0;\n"
     "static void wide_snapshot_free(void) {\n"
     "    if (s_snap_fbo) p_glDeleteFramebuffers(1, &s_snap_fbo);\n"
     "    if (s_snap_tex) glDeleteTextures(1, &s_snap_tex);\n"
     "    s_snap_tex = s_snap_fbo = 0;\n"
     "    s_snap_w = s_snap_h = 0;\n"
     "}\n"
     "static void glb_wide_snapshot(int keep, int base_x, int y, int h) {\n"
     "    if (!s_raster_ok || g_wide_w <= 0 || y < 0 || h <= 0 || y + h > VRAM_H) return;\n"
     "    flush_flat_batch();\n"
     "    flush_tex_batch();\n"
     "    hiw_flush_queue();\n"
     "    const int i = wide_index_existing(base_x), S = s_out_scale, W = g_wide_w * S, H = h * S;\n"
     "    if (i < 0) return;\n"
     "    if (keep) {\n"
     "        wide_blit_center(s_wide_fbo[i], base_x, y, h);\n"
     "        if (s_snap_w != W || s_snap_h != H) {\n"
     "            wide_snapshot_free();\n"
     "            s_snap_tex = make_tex(GL_RGBA8, W, H, GL_RGBA, GL_UNSIGNED_BYTE);\n"
     "            if (!make_fbo(&s_snap_fbo, s_snap_tex, 0)) { wide_snapshot_free(); return; }\n"
     "            s_snap_w = W; s_snap_h = H;\n"
     "        }\n"
     "    } else if (!s_snap_fbo) {\n"
     "        glb_wide_clear_margins(base_x, y, h, 0, 3);   /* a savestate made in a battle: no picture of the sides */\n"
     "        return;\n"
     "    }\n"
     "    glDisable(GL_SCISSOR_TEST);\n"
     "    p_glBindFramebuffer(PSXGL_READ_FRAMEBUFFER, keep ? s_wide_fbo[i] : s_snap_fbo);\n"
     "    p_glBindFramebuffer(PSXGL_DRAW_FRAMEBUFFER, keep ? s_snap_fbo : s_wide_fbo[i]);\n"
     "    if (keep) p_glBlitFramebuffer(0, y * S, W, y * S + H, 0, 0, W, H, GL_COLOR_BUFFER_BIT, GL_NEAREST);\n"
     "    else p_glBlitFramebuffer(0, 0, s_snap_w, s_snap_h, 0, y * S, W, y * S + H, GL_COLOR_BUFFER_BIT,\n"
     "                             s_snap_h == H ? GL_NEAREST : GL_LINEAR);\n"
     "    p_glBindFramebuffer(PSXGL_READ_FRAMEBUFFER, 0);\n"
     "    p_glBindFramebuffer(PSXGL_DRAW_FRAMEBUFFER, 0);\n"
     "    if (!keep) wst_add(i, 0, y, g_wide_w, y + h);\n"
     "}\n\n"
     "static void glb_wide_feedback_rect(int src_base,"),
    ("    if (s_scratch_fbo) { p_glDeleteFramebuffers(1, &s_scratch_fbo); s_scratch_fbo = 0; }\n",
     "    wide_snapshot_free();   /* [TAIZO] T083 */\n"
     "    if (s_scratch_fbo) { p_glDeleteFramebuffers(1, &s_scratch_fbo); s_scratch_fbo = 0; }\n"),
    ("static void hiw_mirror_copy(int sx, int sy, int dx, int dy, int w, int h);\n",
     "static void hiw_mirror_copy(int sx, int sy, int dx, int dy, int w, int h);\n"
     "static void wide_snapshot_free(void);   /* [TAIZO] T083 */\n"),
    ("    .wide_feedback_rect = glb_wide_feedback_rect,\n",
     "    .wide_feedback_rect = glb_wide_feedback_rect,\n    .wide_snapshot = glb_wide_snapshot,\n"),
    ("static void rtb_wide_feedback_rect(int src_base,",
     "static void rtb_wide_snapshot(int keep, int base_x, int y, int h) {   /* [TAIZO] T083 */\n"
     "    if (rth_record_mode()) { RTH_REC(RTH_WIDE_SNAPSHOT, 0, keep, base_x, y, h); return; }\n"
     "    glb_wide_snapshot(keep, base_x, y, h);\n"
     "}\n"
     "static void rtb_wide_feedback_rect(int src_base,"),
    ("    .wide_feedback_rect = rtb_wide_feedback_rect,\n",
     "    .wide_feedback_rect = rtb_wide_feedback_rect,\n    .wide_snapshot = rtb_wide_snapshot,\n"),
    ("    case RTH_WIDE_FEEDBACK:\n",
     "    case RTH_WIDE_SNAPSHOT: glb_wide_snapshot(v[0], v[1], v[2], v[3]); break;   /* [TAIZO] T083 */\n"
     "    case RTH_WIDE_FEEDBACK:\n"),
    ("RTH_WIDE_SNAPSHOT,\n", "RTH_WIDE_SNAPSHOT, RTH_WIDE_ROWS,\n"),
    ("static void glb_wide_feedback_rect(int src_base,",
     "/* [TAIZO] T102: gr_wide_rows. */\n"
     "static GLuint s_rows_tex = 0, s_rows_fbo = 0;\n"
     "static int s_rows_w = 0, s_rows_h = 0, s_rows_y = 0;\n"
     "static void wide_rows_free(void) {\n"
     "    if (s_rows_fbo) p_glDeleteFramebuffers(1, &s_rows_fbo);\n"
     "    if (s_rows_tex) glDeleteTextures(1, &s_rows_tex);\n"
     "    s_rows_tex = s_rows_fbo = 0;\n"
     "    s_rows_w = s_rows_h = 0;\n"
     "}\n"
     "static int glb_wide_rows(int keep, int base_x, int y, int h, int from_y) {\n"
     "    if (!s_raster_ok || g_wide_w <= 0 || y < 0 || h <= 0 || y + h > VRAM_H) return 0;\n"
     "    flush_flat_batch();\n"
     "    flush_tex_batch();\n"
     "    hiw_flush_queue();\n"
     "    const int i = wide_index_existing(base_x), S = s_out_scale, W = g_wide_w * S;\n"
     "    if (i < 0) return 0;\n"
     "    if (keep) {\n"
     "        wide_blit_center(s_wide_fbo[i], base_x, y, h);\n"
     "        if (s_rows_w != W || s_rows_h != h * S) {\n"
     "            wide_rows_free();\n"
     "            s_rows_tex = make_tex(GL_RGBA8, W, h * S, GL_RGBA, GL_UNSIGNED_BYTE);\n"
     "            if (!make_fbo(&s_rows_fbo, s_rows_tex, 0)) { wide_rows_free(); return 0; }\n"
     "            s_rows_w = W; s_rows_h = h * S;\n"
     "        }\n"
     "        s_rows_y = y;\n"
     "    } else if (!s_rows_fbo || s_rows_w != W || from_y < s_rows_y || (from_y - s_rows_y + h) * S > s_rows_h) return 0;\n"
     "    const int from = keep ? y * S : (from_y - s_rows_y) * S, into = keep ? 0 : y * S;\n"
     "    glDisable(GL_SCISSOR_TEST);\n"
     "    p_glBindFramebuffer(PSXGL_READ_FRAMEBUFFER, keep ? s_wide_fbo[i] : s_rows_fbo);\n"
     "    p_glBindFramebuffer(PSXGL_DRAW_FRAMEBUFFER, keep ? s_rows_fbo : s_wide_fbo[i]);\n"
     "    p_glBlitFramebuffer(0, from, W, from + h * S, 0, into, W, into + h * S, GL_COLOR_BUFFER_BIT, GL_NEAREST);\n"
     "    p_glBindFramebuffer(PSXGL_READ_FRAMEBUFFER, 0);\n"
     "    p_glBindFramebuffer(PSXGL_DRAW_FRAMEBUFFER, 0);\n"
     "    if (!keep) wst_add(i, 0, y, g_wide_w, y + h);\n"
     "    /* the 4:3 picture, in VRAM: always from rows below, not written yet */\n"
     "    if (!keep) glb_copy_rect(base_x, from_y, base_x, y, g_wide_w - 2 * g_wide_off, h);\n"
     "    return 1;\n"
     "}\n\n"
     "static void glb_wide_feedback_rect(int src_base,"),
    ("static void wide_snapshot_free(void);   /* [TAIZO] T083 */\n",
     "static void wide_snapshot_free(void);   /* [TAIZO] T083 */\n"
     "static void wide_rows_free(void);   /* [TAIZO] T102 */\n"),
    ("    wide_snapshot_free();   /* [TAIZO] T083 */\n",
     "    wide_snapshot_free();   /* [TAIZO] T083 */\n"
     "    wide_rows_free();   /* [TAIZO] T102 */\n"),
    ("static void rtb_wide_feedback_rect(int src_base,",
     "static int rtb_wide_rows(int keep, int base_x, int y, int h, int from_y) {   /* [TAIZO] T102 */\n"
     "    if (rth_record_mode()) { RTH_REC(RTH_WIDE_ROWS, 0, keep, base_x, y, h, from_y); return 1; }\n"
     "    return glb_wide_rows(keep, base_x, y, h, from_y);\n"
     "}\n"
     "static void rtb_wide_feedback_rect(int src_base,"),
    ("    .wide_snapshot = glb_wide_snapshot,\n",
     "    .wide_snapshot = glb_wide_snapshot,\n    .wide_rows = glb_wide_rows,\n"),
    ("    .wide_snapshot = rtb_wide_snapshot,\n",
     "    .wide_snapshot = rtb_wide_snapshot,\n    .wide_rows = rtb_wide_rows,\n"),
    ("    case RTH_WIDE_FEEDBACK:\n",
     "    case RTH_WIDE_ROWS: glb_wide_rows(v[0], v[1], v[2], v[3], v[4]); break;   /* [TAIZO] T102 */\n"
     "    case RTH_WIDE_FEEDBACK:\n"),
]
STATE_EDITS = [
    ("static uint32_t boot_state_layout_cookie(void) {\n",
     "/* [TAIZO] T083: nonzero = a savestate with this cookie is from an earlier build with the same state layout */\n"
     "int (*psx_state_layout_hook)(uint32_t cookie) = 0;\n\n"
     "static uint32_t boot_state_layout_cookie(void) {\n"),
    ("    if (!psx_mod_snapshot_layout_cookie_matches(h.reserved ^ non_provider_cookie)) {\n",
     "    if (!psx_mod_snapshot_layout_cookie_matches(h.reserved ^ non_provider_cookie) &&\n"
     "        !(psx_state_layout_hook && psx_state_layout_hook(h.reserved))) {   /* [TAIZO] T083 */\n"),
]


MAIN_EDITS = [
    ("extern \"C\" void psx_frontend_on_savestate_notify(int is_load, int slot, int ok) {\n",
     "/* [TAIZO] T105: told after a savestate was made (0) or loaded (1); NULL = nobody */\n"
     "extern \"C\" { void (*psx_state_done_hook)(int loaded) = nullptr; }\n\n"
     "extern \"C\" void psx_frontend_on_savestate_notify(int is_load, int slot, int ok) {\n"
     "    if (!is_load && ok && psx_state_done_hook) psx_state_done_hook(0);\n"),
    ("extern \"C\" void psx_frontend_on_savestate_loaded(void) {\n",
     "extern \"C\" void psx_frontend_on_savestate_loaded(void) {\n"
     "    if (psx_state_done_hook) psx_state_done_hook(1);   /* [TAIZO] T105 */\n"),
]


FILES = ((GPU, GPU_EDITS, "psx_wide_prim_hook"), (STATE, STATE_EDITS, "psx_state_layout_hook"),
         (HEADER, HEADER_EDITS, "gr_wide_snapshot"), (FACADE, FACADE_EDITS, "gr_wide_snapshot"),
         (GL, GL_EDITS, "glb_wide_snapshot"), (MAIN, MAIN_EDITS, "psx_state_done_hook"))


def patch(s, edits=GPU_EDITS, done="psx_wide_prim_hook"):
    """The patched text, or None if it already is; ValueError if an anchor is missing."""
    crlf = "\r\n" in s
    s = s.replace("\r\n", "\n")
    if done in s:
        return None
    for old, new in edits:
        if s.count(old) != 1:
            raise ValueError("anchor not found: " + old.strip().splitlines()[0])
        s = s.replace(old, new)
    return s.replace("\n", "\r\n") if crlf else s


def main(argv):
    out = {}
    try:
        for name, edits, done in FILES:
            f = pathlib.Path(argv[1]) / name
            with f.open(encoding="utf-8", newline="") as fh:
                s = patch(fh.read(), edits, done)
            if s is not None:
                out[f] = s
    except ValueError as e:
        print("patch_widescreen: %s (PSXRecomp changed?)" % e, file=sys.stderr)
        return 1
    for f, s in out.items():
        with f.open("w", encoding="utf-8", newline="") as fh:
            fh.write(s)
    print("patch_widescreen: applied" if out else "patch_widescreen: already applied")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
