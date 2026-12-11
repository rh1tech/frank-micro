/*
 * frank-micro — BBC Micro for RP2350 (b-em port)
 * frank_gui.c — b-em's X_GUI raw-row video path onto the 8-bit framebuffer.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * https://github.com/rh1tech/frank-micro
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * b-em (built with -DX_GUI -DSINGLE_CORE) rasterises each displayed scanline
 * synchronously on core 0 into a flat 640-pixel row of 16-bit pixels. Built
 * with FRANK_INDEX_PIXELS (display.c) those pixels are the BBC's colour
 * numbers 0..7, not RGB555, so a row becomes an 8-bit framebuffer row by
 * taking every other pixel, and no colour arithmetic is done per pixel.
 * The framebuffer is the one frank-sdk's video output is not showing
 * (micro_video.c); a finished frame is shown from the next vertical blank.
 *
 * MODE 7 is 40 cells of 16 sub-pixels: b-em's interpolation of the SAA5050's
 * 6-column glyphs (doubled to 12, resampled to 16). The six original columns
 * reappear at sub-pixels 0, 2, 5, 8, 11 and 14, so those are taken and placed
 * in the 8-pixel cell: text with a column of its background either side,
 * mosaic graphics with their edge columns repeated so contiguous blocks join.
 */
#include <stdint.h>
#include <string.h>

#include "frank_screenshot.h"
#include "micro_video.h"
#include "pico.h"
#include "x_gui.h"

/* display.c: the teletext line's cells, their background and kind */
extern uint8_t frank_tt_bg[40];
extern uint8_t frank_tt_gfx[40];

/* the buffer b-em draws into; the other one is on screen */
static uint32_t current_buffer = 0;

/* one 640-wide working row; MODE 7 draws its shown field only */
static uint16_t row_work0[640];
static struct scanvideo_scanline_buffer s_buffer;

/*
 * Frame/scanline bookkeeping, as the upstream x_gui does it:
 *   - scanline_number counts begin_scanline() calls 1..256 within a frame;
 *   - frame_number_part increments by 0x10000 at the start of each frame;
 *   - scanline_id = frame_number_part | scanline_number.
 * display.c's per-line catch-up uses scanvideo_frame_number(scanline_id) to
 * see a new frame and scanvideo_scanline_number() for the line, padding each
 * frame to exactly 256 lines. Without the frame number a program that
 * reprograms the CRTC mid-frame (Prince of Persia's cut scenes) desyncs the
 * count and the frame never completes.
 */
static int s_scanline_number;
static uint32_t s_frame_number_part;

/* the lines the CRTC displayed this frame (display.c marks the others) */
bool frank_line_blank;
static int s_first_line = -1, s_last_line = -1;

static void __not_in_flash_func(blit_row_teletext)(const uint16_t *src, uint8_t *dst) {
    for (int c = 0; c < FB_W / 8; c++) {
        const uint16_t *s = src + c * 16;
        uint8_t *o = dst + c * 8;
        const uint8_t c0 = (uint8_t)s[0], c5 = (uint8_t)s[14];
        if (frank_tt_gfx[c]) {
            o[0] = c0;
            o[7] = c5;
        } else {
            o[0] = o[7] = frank_tt_bg[c];
        }
        o[1] = c0;
        o[2] = (uint8_t)s[2];
        o[3] = (uint8_t)s[5];
        o[4] = (uint8_t)s[8];
        o[5] = (uint8_t)s[11];
        o[6] = c5;
    }
}

static void __not_in_flash_func(blit_row)(const uint16_t *src, int y, bool teletext) {
    if (y < 0 || y >= FB_H) return;
    uint8_t *dst = SCREEN[current_buffer] + y * FB_W;
    if (teletext) {
        blit_row_teletext(src, dst);
        return;
    }
    /* every other pixel, the low byte of each: four at a time */
    const uint32_t *s32 = (const uint32_t *)src;
    uint32_t *d32 = (uint32_t *)dst;
    for (int x = 0; x < FB_W / 4; x++, s32 += 4)
        d32[x] = (s32[0] & 0xFF) | (s32[1] & 0xFF) << 8 | (s32[2] & 0xFF) << 16 | (s32[3] & 0xFF) << 24;
}

/* ── x_gui video hooks called from b-em display.c ────────────────────────── */

int x_gui_init(void) {
    return 0;
}

struct scanvideo_scanline_buffer *__not_in_flash_func(x_gui_begin_scanline)(void) {
    if (s_scanline_number++ == 0) {
        /* a new frame: draw into the other buffer, bump the frame number */
        current_buffer = (uint32_t)(mv_front() ^ 1);
        s_frame_number_part += 0x10000u;
    }
    s_buffer.row0 = row_work0;
    s_buffer.row1 = NULL;
    s_buffer.scanline_id = s_frame_number_part | (uint32_t)s_scanline_number;
    frank_line_blank = false;
    /* undriven pixels are black, undriven teletext cells too */
    memset(row_work0, 0, sizeof(row_work0));
    if (s_buffer.double_height) {
        memset(frank_tt_bg, 0, sizeof(frank_tt_bg));
        memset(frank_tt_gfx, 0, sizeof(frank_tt_gfx));
    }
    return &s_buffer;
}

void __not_in_flash_func(x_gui_end_scanline)(struct scanvideo_scanline_buffer *buffer) {
    /* scanline_number is 1-based here; display.c sets double_height for the
     * MODE 7 lines only */
    const int y = s_scanline_number - 1;
    blit_row(buffer->row0, y, buffer->double_height);
    if (!frank_line_blank && y >= 0 && y < FB_H) {
        if (s_first_line < 0) s_first_line = y;
        s_last_line = y;
    }
    if (s_scanline_number >= FB_H) {
        s_scanline_number = 0;
        mv_frame_extent(s_first_line, s_last_line);
        s_first_line = s_last_line = -1;
        /* the PrintScreen key, the console */
        if (g_frank_screenshot_pending) {
            g_frank_screenshot_pending = false;
            frank_screenshot_save(SCREEN[current_buffer]);
        }
        /* a finished frame: shown from the next vertical blank */
        mv_present((int)current_buffer);
    }
}

void x_gui_refresh_menu_display(void) {
}
