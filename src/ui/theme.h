/*
 * frank-micro — the menus' colours and palette layout, MODE 7's: a teletext
 * page's black, its white text and cyan, a blue band for the header and the
 * footer, what is chosen in a yellow band with black letters as a Ceefax
 * page lights its choice, and Fastext's red, green, yellow and cyan for a
 * stripe.
 *
 *   0..15    flat colours
 *   16..127  seven 16-step ramps for anti-aliased text and shapes, each from
 *            the colour it is drawn on to its own
 *   128..143 the header and footer ramp (bar -> white): never faded
 *   144..175 two more ramps for the bars: white -> page, bar -> page
 *   176..234 a picture (the paused BBC, the welcome's inks): 59 colours
 *   235..238 the stripe: Fastext's red, green, yellow, cyan
 *   239..255 spare
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once
#include <stdint.h>

#define C_BG        0
#define C_BAR       1
#define C_CARD      2
#define C_DIVIDER   3
#define C_ACCENT    4
#define C_ACCENT_DARK 5
#define C_WHITE     6
#define C_BLACK     7
#define C_GREY      8
#define C_GREY_MID  9
#define C_GREY_DARK 10
#define C_SEL       11  /* a chosen row */
#define C_GOLD      12  /* folders: teletext yellow */
#define C_SEL_DIM   13
#define C_GOLD_DARK 14
#define C_SCREEN    15  /* a MODE 7 screen inside a page (a disc's catalogue): black */
#define C_CYAN      C_GREY_MID

#define RAMP_TEXT   16  /* page -> text */
#define RAMP_MUTED  32  /* page -> secondary text: cyan */
#define RAMP_ACCENT 48  /* page -> yellow (the chosen row) */
#define RAMP_SHADOW 64  /* page -> black */
#define RAMP_CARD   80  /* page -> card */
#define RAMP_ONCARD 96  /* card -> text */
#define RAMP_ONSEL  112 /* chosen row -> its black letters */
#define RAMP_CHROME 128 /* bar -> white */
#define RAMP_ONWHITE 144 /* white -> the page's black: a label on a white button */
#define RAMP_BARDARK 160 /* bar -> the page's black: a dark pill on a bar */

#define ART_BASE    176
#define ART_COLORS  59
#define C_STRIPE    235 /* 4: red, green, yellow, cyan */

#define RGB_PAGE      0x05060CU   /* teletext's black, a hint of blue */
#define RGB_BAR       0x0A1AC8U   /* a blue band */
#define RGB_CARD      0x14182AU
#define RGB_DIVIDER   0x283048U
#define RGB_TEXT      0xFFFFFFU   /* white */
#define RGB_MUTED     0x40F0F0U   /* cyan */
#define RGB_ACCENT    0xFFF020U   /* yellow: the chosen row's band */
#define RGB_ACCENT_DARK 0x6A6410U
#define RGB_ONSEL     0x000000U   /* black letters on it */
#define RGB_GREY      0xB8B8C0U
#define RGB_GREY_MID  0x40F0F0U
#define RGB_GREY_DARK 0x404858U
#define RGB_SEL       RGB_ACCENT
#define RGB_SEL_DIM   0x303818U
#define RGB_GOLD      0xFFF020U
#define RGB_GOLD_DARK 0x807810U
#define RGB_SCREEN    0x000000U   /* MODE 7's black */
#define RGB_SHADOW    0x000000U
#define RGB_CHROME    0xFFFFFFU   /* the bars' text */

/* Fastext's red, green, yellow and cyan */
extern const uint32_t theme_stripe[4];

/* The menus' palette into pal_master (the art entries left alone) */
void theme_load_palette(void);
/* Fastext's four colours across w pixels at y, each a quarter, h high */
void theme_stripe_bar(int x, int y, int w, int h);
