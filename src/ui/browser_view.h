/*
 * frank-micro — the file browser's picture: the card's folder on the left, the
 * chosen disc on the right as a BBC would show it (bbcinfo.h) on a MODE 7
 * screen of its own, 40 teletext cells at one pixel to the dot, and its
 * facts under it. Drawing only; browser.c owns the files.
 *
 *   header   0..51     the logo and Fastext's colours, board and version
 *   list     16..271   the folder, its path above it
 *   detail   296..615  the MODE 7 screen 320x250 in its bezel, under it the
 *                      title and the facts
 *   footer   428..479  the buttons
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "bbcinfo.h"

#define BV_HEADER_H 52
#define BV_LOGO_X 24        /* the logo's left edge: the screens' titles start there too */
#define BV_FOOTER_Y 428
#define BV_LIST_X 24
#define BV_LIST_W 240
#define BV_LIST_Y 92        /* the first row */
#define BV_ROW_H 26
#define BV_ROWS 12
#define BV_DETAIL_X 296
#define BV_DETAIL_W 320     /* MODE 7's 40 cells of 8 */
#define BV_SCREEN_Y 72      /* the MODE 7 screen's top */
#define BV_SCREEN_H 250     /* its 25 rows of 10 */
#define BV_BORDER 6         /* its border, all round */

typedef enum { BV_UP, BV_DIR, BV_FILE } bv_kind_t;

typedef struct {
    const char *name;
    bv_kind_t kind;
    uint32_t size;
} bv_entry_t;

typedef struct {
    const char *path;               /* shown above the list */
    const bv_entry_t *(*entry)(int i, void *ctx);
    void *ctx;
    int count, sel, top;            /* top: the first row shown */
    const bbcinfo_t *info;          /* the chosen disc's, or NULL */
    const char *in_a, *in_b;        /* what is in drives 0 and 1 (file names), or NULL */
    const char *note;               /* the footer's line instead of the position */
    bool at_root;                   /* B leaves for the BBC here, else goes up a folder */
} bv_t;

/* A file name as a title: no extension, no trailing (...) or [...] tags */
void bv_clean_name(const char *file, char *out, int n);

/* The header, footer and empty panels, into the current target */
void bv_draw_page(const char *board, const char *version);
/* The logo, at its place in the header (the other screens' too) */
void bv_draw_logo(void);
/* The list (path, rows, scroll bar) */
void bv_draw_list(const bv_t *v);
/* The detail column; its text at the current text_level_max (a fade), the
 * MODE 7 screen's text at `level` (0..15) */
void bv_draw_detail(const bv_t *v, int level);
/* The footer's buttons for the chosen entry */
void bv_draw_footer(const bv_t *v);
/* One row of the list, at screen y, chosen or not */
void bv_draw_row(const bv_t *v, int i, int y, bool chosen);
/* The rectangles they own: for ui_back_restore / ui_present_rect */
#define BV_LIST_RECT BV_LIST_X - 8, BV_HEADER_H + 4, BV_LIST_W + 20, BV_FOOTER_Y - BV_HEADER_H - 8
#define BV_DETAIL_RECT BV_DETAIL_X - 24, BV_HEADER_H + 4, 640 - BV_DETAIL_X + 24, BV_FOOTER_Y - BV_HEADER_H - 8
#define BV_FOOTER_RECT 0, BV_FOOTER_Y + 1, 640, 480 - BV_FOOTER_Y - 1

/* A MODE 7 screen's text (a string a row) at x, y: cells of 8 x 10, in ink */
void bv_draw_ttx_text(int x, int y, const char (*rows)[BBCI_COLS + 1], int n, uint8_t ink);
