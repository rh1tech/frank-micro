/*
 * frank-micro — BBC Micro for RP2350 (b-em port)
 * video.h — the BBC's framebuffers on frank-sdk's video output.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * https://github.com/rh1tech/frank-micro
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * b-em rasterises 256 lines a frame into one of two 320x256 8-bit buffers
 * (frank_gui.c); the output shows 240 of them (from mv_voffset()), 2x2 at
 * 640x480, straight from the buffer: frank-sdk's row callback hands it a row
 * pointer and nothing is copied. A finished frame is shown from the next
 * vertical blank.
 *
 * Palette entries 0..7 are the BBC's eight colours (the monitor setting
 * tints them), 16..31 the firmware UI's (ui.h), 32..63 the welcome screen's.
 */
#ifndef FRANK_VIDEO_H_
#define FRANK_VIDEO_H_

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FB_W 320
#define FB_H 256
#define VIS_H 240

extern uint8_t *SCREEN[2];

/* After frank_init() and any clock change: the output on core 1. */
void mv_init(void);

/* b-em finished a frame in SCREEN[buf]: show it from the next vblank. */
void mv_present(int buf);
/* The buffer shown (or about to be). */
int mv_front(void);

/* Row y (0..239) of the UI's picture on screen, and of the other buffer. */
uint8_t *mv_row(int y);
uint8_t *mv_back_row(int y);

/* Which of the 256 lines are shown. Auto (the default): the lines the CRTC
 * displays, 1:1 and centred when they fit in 240, else all of them spread
 * over the 240 rows (a line in every 16 left out). Manual: 240 lines 1:1
 * from mv_set_voffset()'s (0..16). */
void mv_set_fit(bool automatic);
void mv_set_voffset(int y);
int mv_voffset(void);
/* frank_gui.c, once a frame: the first and last line displayed, or -1 */
void mv_frame_extent(int first, int last);
/* A window is open: rows 8..247 shown 1:1, as the UI draws them. */
void mv_set_ui(bool ui);
/* The menus' 640x480 (on) or the BBC's picture (off), from a vertical blank
 * through a black palette; their rows are micro_mem.c's. false: no menus. */
bool mv_set_menus(bool on);
/* the menus' 256 colours (RGB triplets), from the next vertical blank */
void mv_set_menus_rgb(const uint8_t *rgb);
/* The picture on screen (its first shown row; stride bytes a row), wherever
 * it is (micro_mem.c), and the 256 colours it is shown in */
const uint8_t *mv_shot(int *stride);
const uint8_t *mv_rgb(void);
/* The CRT look on the BBC's picture (frank-sdk's FRANK_CRT_*), HSTX HDMI */
bool mv_crt_available(void);
void mv_set_crt(int mode, int strength);

/* One palette entry, staged; mv_palette_commit() loads them all from the
 * next vertical blank. */
void mv_set_palette(uint8_t index, uint32_t rgb888);
uint32_t mv_get_palette(uint8_t index);
void mv_palette_commit(void);

/* The BBC's eight colours through a monitor: 0 colour, 1 green, 2 amber. */
void mv_set_monitor(int monitor);

uint32_t mv_frame_count(void);
/* Wait for the next vertical blank (at most 40 ms). */
void mv_wait_vsync(void);

/* "HDMI", "VGA", "TV" or "DVI": the output this build has. */
const char *mv_output_name(void);

#ifdef __cplusplus
}
#endif

#endif /* FRANK_VIDEO_H_ */
