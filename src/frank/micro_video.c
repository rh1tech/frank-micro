/*
 * frank-micro — BBC Micro for RP2350 (b-em port)
 * video.c — the BBC's framebuffers on frank-sdk's video output (video.h).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * https://github.com/rh1tech/frank-micro
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Rules (frank-sdk/docs/gotchas): the row callback runs in the output's
 * interrupt on core 1 and must be in SRAM, as must the rows it returns (the
 * framebuffers are static arrays in SRAM); core 1 never masks interrupts.
 */
#include "micro_video.h"

#include <string.h>

#include "frank/platform.h"
#include "frank/video.h"
#include "pico/stdlib.h"

static uint8_t __attribute__((aligned(4))) screen_mem[2][FB_W * FB_H];
uint8_t *SCREEN[2] = {screen_mem[0], screen_mem[1]};

static volatile int front;          /* the buffer the row callback reads */
static volatile int pending = -1;   /* shown from the next vblank */
static volatile int voffset = 8;

/* the line of the buffer each of the 240 rows shows; two maps, the row
 * callback reads the one `map_sel` names, core 0 builds the other */
static uint8_t rowmap[2][VIS_H];
static volatile int map_sel;
static bool fit_auto = true, ui_open;
static int map_first = -1, map_last = -1;      /* the extent the map is for */
static int cand_first = -1, cand_last = -1, cand_frames;

#define UI_OFFSET 8

static void set_map(int first, int last) {
    uint8_t *m = rowmap[map_sel ^ 1];
    if (ui_open || first < 0) {
        const int start = ui_open ? UI_OFFSET : voffset;
        for (int r = 0; r < VIS_H; r++) m[r] = (uint8_t)(start + r);
    } else {
        const int h = last - first + 1;
        if (h <= VIS_H) {
            int start = first - (VIS_H - h) / 2;
            if (start < 0) start = 0;
            if (start > FB_H - VIS_H) start = FB_H - VIS_H;
            for (int r = 0; r < VIS_H; r++) m[r] = (uint8_t)(start + r);
        } else {
            for (int r = 0; r < VIS_H; r++) m[r] = (uint8_t)(first + r * h / VIS_H);
        }
    }
    map_sel ^= 1;
}

static void rebuild(void) {
    set_map(fit_auto ? map_first : -1, map_last);
}

void mv_set_fit(bool automatic) {
    fit_auto = automatic;
    rebuild();
}

void mv_set_ui(bool ui) {
    ui_open = ui;
    rebuild();
}

void mv_frame_extent(int first, int last) {
    if (!fit_auto || first < 0) return;
    /* a new extent only once it held for 4 frames: no jumping about while
     * a program reprograms the CRTC */
    if (first != cand_first || last != cand_last) {
        cand_first = first;
        cand_last = last;
        cand_frames = 0;
        return;
    }
    if (++cand_frames != 4 || (first == map_first && last == map_last)) return;
    map_first = first;
    map_last = last;
    if (!ui_open) rebuild();
}

static uint8_t rgb[256 * 3];
static uint8_t monitor_kind;

/* the BBC's physical colours: bit 0 red, bit 1 green, bit 2 blue */
static const uint32_t bbc_rgb[8] = {
    0x000000, 0xFF0000, 0x00FF00, 0xFFFF00, 0x0000FF, 0xFF00FF, 0x00FFFF, 0xFFFFFF,
};

static const uint8_t *__not_in_flash_func(row_cb)(uint32_t row) {
    return screen_mem[front] + rowmap[map_sel][row] * FB_W;
}

static void __not_in_flash_func(on_vsync)(void) {
    const int p = pending;
    if (p >= 0) {
        front = p;
        pending = -1;
    }
}

static void core1_main(void) {
    frank_video_run(NULL);
}

void mv_present(int buf) {
    pending = buf & 1;
}

int mv_front(void) {
    const int p = pending;
    return p >= 0 ? p : front;
}

uint8_t *mv_row(int y) {
    return screen_mem[mv_front()] + (y + UI_OFFSET) * FB_W;
}

uint8_t *mv_back_row(int y) {
    return screen_mem[mv_front() ^ 1] + (y + UI_OFFSET) * FB_W;
}

void mv_set_voffset(int y) {
    if (y < 0) y = 0;
    if (y > FB_H - VIS_H) y = FB_H - VIS_H;
    voffset = y;
    rebuild();
}

int mv_voffset(void) {
    return voffset;
}

void mv_set_palette(uint8_t index, uint32_t rgb888) {
    rgb[index * 3 + 0] = (uint8_t)(rgb888 >> 16);
    rgb[index * 3 + 1] = (uint8_t)(rgb888 >> 8);
    rgb[index * 3 + 2] = (uint8_t)rgb888;
}

uint32_t mv_get_palette(uint8_t index) {
    return (uint32_t)rgb[index * 3] << 16 | (uint32_t)rgb[index * 3 + 1] << 8 | rgb[index * 3 + 2];
}

void mv_palette_commit(void) {
    frank_video_set_palette(rgb, 3);
}

static uint32_t through_monitor(uint32_t c, int monitor) {
    if (monitor == 0) return c;
    const uint32_t r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
    uint32_t lum = (r * 77 + g * 150 + b * 29) >> 8;
    /* the BBC's colours on a mono monitor: eight distinct shades */
    lum = 40 + lum * 215 / 255;
    if (c == 0) lum = 0;
    if (monitor == 1) return lum << 8;                           /* green */
    return lum << 16 | (lum * 3 / 4) << 8;                       /* amber */
}

void mv_set_monitor(int monitor) {
    monitor_kind = (uint8_t)monitor;
    for (int i = 0; i < 8; i++) mv_set_palette((uint8_t)i, through_monitor(bbc_rgb[i], monitor));
    mv_palette_commit();
}

uint32_t mv_frame_count(void) {
    return frank_video_frame_count();
}

void mv_wait_vsync(void) {
    const uint32_t f = frank_video_frame_count();
    const absolute_time_t until = make_timeout_time_ms(40);
    while (frank_video_frame_count() == f && !time_reached(until)) tight_loop_contents();
}

const char *mv_output_name(void) {
#if FRANK_VIDEO_OUT_VGA
    return "VGA";
#elif FRANK_VIDEO_OUT_COMPOSITE
    return "TV";
#elif FRANK_VIDEO_HDMI_MURM
    return "DVI";
#else
    return "HDMI";
#endif
}

void mv_init(void) {
    memset(screen_mem, 0, sizeof(screen_mem));
    rebuild();
    frank_video_init();
#if FRANK_VIDEO_OUT_COMPOSITE
    frank_video_set_composite_pal(true);   /* the BBC is a 50 Hz PAL machine */
#endif
    frank_video_set_row_callback(row_cb);
    frank_video_set_vsync_callback(on_vsync);
    mv_set_monitor(monitor_kind);
    frank_launch_core1(core1_main);
}
