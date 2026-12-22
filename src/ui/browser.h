/*
 * frank-micro — the file browser: the card's folders and disc images; the
 * chosen one as a BBC would show it beside the list.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>

typedef enum { BROWSER_LOAD, BROWSER_MOUNT, BROWSER_BACK, BROWSER_MENU } browser_result_t;   /* MOUNT: a disc into drive 1, not started */

typedef struct {
    const char *board, *version;
    char *dir;                 /* the folder shown first, and the one left in */
    size_t dir_size;
    const char *in_a, *in_b;   /* what is in drives 0 and 1 (paths), or NULL */
} browser_ctx_t;

/* Faded in, until a disc is chosen (BROWSER_LOAD: into drive 0 and
 * SHIFT-BREAK; BROWSER_MOUNT: into drive 1, not started), B (back to the
 * BBC) or the menu is asked for; faded out. The disc's path in path. */
browser_result_t browser_run(const browser_ctx_t *c, char *path, size_t n);
