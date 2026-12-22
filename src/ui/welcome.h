/*
 * frank-micro — the welcome screen: a BBC Micro with a Cub monitor on it in
 * wireframe, turning, on a teletext page under FRANK MICRO in MODE 7's
 * double-height letters.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once
#include <stdbool.h>

typedef struct {
    const char *board, *version;
    const char *clocks;     /* "504 / 168 / 126 MHz" (CPU, PSRAM, flash) */
    const char *machine;    /* what the BBC is: "MASTER 128" (unused on the page) */
    const char *notice;     /* a line in the CPC's error style, or NULL */
} welcome_ctx_t;

/* Until a button or about seven seconds; faded out. True: a button ended it */
bool welcome_run(const welcome_ctx_t *c);
