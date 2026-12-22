/*
 * frank-micro — the menus' palette (see theme.h)
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "theme.h"

#include "gfx.h"
#include "palette.h"

const uint32_t theme_stripe[4] = {0xFF2020U, 0x20E020U, 0xFFF020U, 0x20F0F0U};

void theme_load_palette(void) {
    pal_set(C_BG, RGB_PAGE);
    pal_set(C_BAR, RGB_BAR);
    pal_set(C_CARD, RGB_CARD);
    pal_set(C_DIVIDER, RGB_DIVIDER);
    pal_set(C_ACCENT, RGB_ACCENT);
    pal_set(C_ACCENT_DARK, RGB_ACCENT_DARK);
    pal_set(C_WHITE, RGB_TEXT);
    pal_set(C_BLACK, 0);
    pal_set(C_GREY, RGB_GREY);
    pal_set(C_GREY_MID, RGB_GREY_MID);
    pal_set(C_GREY_DARK, RGB_GREY_DARK);
    pal_set(C_SEL, RGB_SEL);
    pal_set(C_GOLD, RGB_GOLD);
    pal_set(C_SEL_DIM, RGB_SEL_DIM);
    pal_set(C_GOLD_DARK, RGB_GOLD_DARK);
    pal_set(C_SCREEN, RGB_SCREEN);
    pal_ramp(RAMP_TEXT, RGB_PAGE, RGB_TEXT);
    pal_ramp(RAMP_MUTED, RGB_PAGE, RGB_MUTED);
    pal_ramp(RAMP_ACCENT, RGB_PAGE, RGB_ACCENT);
    pal_ramp(RAMP_SHADOW, RGB_PAGE, RGB_SHADOW);
    pal_ramp(RAMP_CARD, RGB_PAGE, RGB_CARD);
    pal_ramp(RAMP_ONCARD, RGB_CARD, RGB_TEXT);
    pal_ramp(RAMP_ONSEL, RGB_SEL, RGB_ONSEL);
    pal_ramp(RAMP_CHROME, RGB_BAR, RGB_CHROME);
    pal_ramp(RAMP_ONWHITE, RGB_CHROME, RGB_PAGE);
    pal_ramp(RAMP_BARDARK, RGB_BAR, RGB_PAGE);
    for (int i = 0; i < 4; i++) pal_set(C_STRIPE + i, theme_stripe[i]);
}

void theme_stripe_bar(int x, int y, int w, int h) {
    const int sw = w / 4;
    for (int i = 0; i < 4; i++) gfx_fill(x + i * sw, y, i == 3 ? w - 3 * sw : sw, h, (uint8_t)(C_STRIPE + i));
}
