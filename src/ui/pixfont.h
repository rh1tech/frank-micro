/*
 * frank-micro — the menus' pixel font: MODE 7's teletext characters (the
 * SAA5050's), 6 x 10 dots each drawn as a box of xs x ys, rounded as the
 * SAA5050 rounds them. For the logo, headings (double height: ys = 2 xs),
 * the discs' catalogues and the welcome screen; running text is Inter.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define PIX_W 6
#define PIX_H 10

/* Width of s at scale, in pixels (every character PIX_W) */
int pix_width(const char *s, int scale);
/* s with its top at y, each dot scale x scale; rows: PIX_H palette indices,
 * one per glyph row, or NULL for c everywhere; shadow: a palette index for
 * a drop shadow, or -1. Returns the x after it. */
int pix_draw(int x, int y, const char *s, int scale, uint8_t c, const uint8_t *rows, int shadow);
/* the same, each dot xs wide and ys high (double height: ys = 2 xs) */
int pix_draw_xy(int x, int y, const char *s, int xs, int ys, uint8_t c, const uint8_t *rows, int shadow);
/* Centred on cx */
void pix_draw_center(int cx, int y, const char *s, int scale, uint8_t c, const uint8_t *rows, int shadow);
/* One character (32..127) */
void pix_draw_code(int x, int y, uint8_t code, int xs, int ys, uint8_t c);
