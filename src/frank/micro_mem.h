/*
 * frank-micro — BBC Micro for RP2350 (b-em port)
 * micro_mem.h — the emulator's SRAM lent to the menus' 640x480 screen.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * https://github.com/rh1tech/frank-micro
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The menus' screen is 300 KB, more than the SRAM has free while the BBC
 * runs. Its rows are the emulator's own SRAM instead (frank-build's,
 * frank-c64's and frank-cpc's way), here several stretches in a table: the
 * two frames, MODE 7's buffer, the loader's list, and once b-em is up the BBC's RAM and its sideways RAM (blocks of
 * the SRAM heap). What they do not cover is a block of the SRAM heap for
 * as long as the menus are shown (all of it before b-em has allocated).
 * micro_mem_out() puts the stretches aside in PSRAM and micro_mem_in()
 * brings them back: nothing of the emulator may run meanwhile.
 *
 * On PIO HDMI the 640x480 mode's tables (27 KB, frank_video_hires_memory)
 * are the frames' last 28 KB, kept out of the rows: the driver keeps their
 * address from the first time.
 */
#ifndef MICRO_MEM_H
#define MICRO_MEM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* the static stretches (after the video's init) */
void micro_mem_init(void);
/* a stretch of the emulator's SRAM it may lend (the BBC's RAM, a bank) */
void micro_mem_add(void *p, size_t n);
/* row y (0..479) of the screen while it is out; in SRAM */
uint8_t *micro_mem_row(int y);
/* PIO HDMI's tables: the frames' tail */
void *micro_mem_spare(size_t *n);

/* The emulator out of the way (the stretches to PSRAM) and back */
bool micro_mem_out(void);
void micro_mem_in(void);
bool micro_mem_is_out(void);
/* where a lent stretch is meanwhile (its copy in PSRAM), or p itself */
const void *micro_mem_aside(const void *p);

#ifdef __cplusplus
}
#endif

#endif /* MICRO_MEM_H */
