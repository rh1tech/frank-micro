/*
 * frank-micro — BBC Micro for RP2350 (b-em port)
 * micro_mem.c — the emulator's SRAM lent to the menus' screen (micro_mem.h).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * https://github.com/rh1tech/frank-micro
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "micro_mem.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "frank/platform.h"
#include "frank/video.h"
#include "frank_loader.h"
#include "hardware/sync.h"

#define ROW 640
#define ROWS 480
#define SPARE (28u * 1024u)
#define MAX_REG 12

extern uint8_t *SCREEN[2];                   /* micro_video.c: the two frames, one stretch */
extern uint8_t *frank_mode7_pixels(size_t *n);   /* b-em's MODE 7 renderer (pico/video/display.c) */
extern void *frank_sram_malloc(size_t n);    /* frank-sdk's heap */

static struct {
    uint8_t *p;
    size_t n;
    size_t rows_n;   /* of it, for rows: less than n where its tail is PIO HDMI's tables, which has to be put aside too */
} reg[MAX_REG];
static int nreg;
static uint8_t *rows[ROWS];                  /* read by the line interrupt */
static uint8_t *aside, *temp;
static size_t aside_n;
static bool is_out;
static uint8_t *spare;

void micro_mem_add(void *p, size_t n) {
    if (!p || n < ROW || nreg >= MAX_REG) return;
    for (int i = 0; i < nreg; i++)
        if (reg[i].p == p) return;
    reg[nreg].p = p;
    reg[nreg].n = reg[nreg].rows_n = n;
    nreg++;
}

void micro_mem_init(void) {
    size_t frames = 2u * 320u * 256u;
    if (!strcmp(frank_video_backend(), "pio")) {
        spare = SCREEN[0] + frames - SPARE;
    }
    micro_mem_add(SCREEN[0], frames);
    if (spare) reg[nreg - 1].rows_n -= SPARE;
    size_t m7;
    uint8_t *p7 = frank_mode7_pixels(&m7);
    micro_mem_add(p7, m7);
    micro_mem_add(g_frank_disk_entries, sizeof g_frank_disk_entries);   /* the console's listing only */
}

uint8_t *__not_in_flash_func(micro_mem_row)(int y) { return rows[y]; }

void *micro_mem_spare(size_t *n) {
    if (n) *n = spare ? SPARE : 0;
    return spare;
}

/* the rows over the stretches in turn; the rest from a block of the heap */
static bool build_rows(void) {
    int y = 0;
    for (int i = 0; i < nreg && y < ROWS; i++)
        for (size_t o = 0; o + ROW <= reg[i].rows_n && y < ROWS; o += ROW) rows[y++] = reg[i].p + o;
    if (y < ROWS) {
        temp = frank_sram_malloc((size_t)(ROWS - y) * ROW);
        if (!temp) {
            printf("menus: %d rows of the screen, no SRAM for the other %d\n", y, ROWS - y);
            return false;
        }
        for (int k = 0; y < ROWS; k++) rows[y++] = temp + k * ROW;
    }
    return true;
}

bool micro_mem_out(void) {
    if (is_out) return true;
    size_t need = 0;
    for (int i = 0; i < nreg; i++) need += reg[i].n;
    if (need > aside_n) {
        free(aside);
        aside = frank_psram_malloc(need);
        aside_n = aside ? need : 0;
    }
    if (!aside) {
        printf("menus: no PSRAM to put the emulator aside\n");
        return false;
    }
    if (!build_rows()) return false;
    size_t o = 0;
    for (int i = 0; i < nreg; i++, o += reg[i - 1].n) memcpy(aside + o, reg[i].p, reg[i].n);
    is_out = true;
    return true;
}

void micro_mem_in(void) {
    if (!is_out) return;
    size_t o = 0;
    for (int i = 0; i < nreg; i++, o += reg[i - 1].n) memcpy(reg[i].p, aside + o, reg[i].n);
    free(temp);
    temp = NULL;
    __dsb();
    is_out = false;
}

bool micro_mem_is_out(void) { return is_out; }

const void *micro_mem_aside(const void *p) {
    const uint8_t *b = p;
    if (!is_out) return p;
    size_t o = 0;
    for (int i = 0; i < nreg; o += reg[i].n, i++)
        if (b >= reg[i].p && b < reg[i].p + reg[i].n) return aside + o + (b - reg[i].p);
    return p;
}
