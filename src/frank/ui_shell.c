/*
 * frank-micro — BBC Micro for RP2350 (b-em port)
 * ui_shell.c — the welcome screen and the shared requests.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * https://github.com/rh1tech/frank-micro
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The welcome is a teletext page, page 100 of the BBC's own service: the
 * name in separated mosaic, the owl of the BBC Computer Literacy Project in
 * mosaic dots, the board's facts in the teletext colours, the machine's
 * power-on banner typed out with a flashing cursor, and the Fastext keys.
 * Eight seconds, or any key.
 */
#include "ui.h"

#include <stdio.h>
#include <string.h>

#include "micro_audio.h"
#include "frank/platform.h"
#include "frank_disc.h"
#include "frank_settings.h"
#include "hardware/clocks.h"
#include "micro_input.h"
#include "pico/stdlib.h"
#include "micro_video.h"

#define WELCOME_MS 8000u

extern bool sd_card_ok;   /* main.c */

/* ---- the name, in separated mosaic: each pixel of the BBC's font a block ---- */

static void mosaic_text(int x, int y, const char *s, int bw, int bh, const uint8_t *colours, uint32_t t) {
    for (int i = 0; *s; s++, i++, x += 8 * bw) {
        const uint8_t *g = ui_font_glyph(*s);
        for (int r = 0; r < 8; r++)
            for (int k = 0; k < 8; k++) {
                if (!(g[r] & (0x80 >> k))) continue;
                uint8_t c = colours[i];
                /* a glint runs across the letters, a diagonal of white */
                const int d = (int)((t / 30) % 160) - (i * 8 + k + r);
                if (d >= 0 && d < 3) c = U_WHITE;
                ui_sep_block(x + k * bw, y + r * bh, bw, bh, c);
            }
    }
}

/* ---- the owl, in mosaic dots ---- */

/* '#' outline, 'o' the pupils, 'v' the beak, 'f' the breast feathers */
static const char *const owl[] = {
    "#.............#",
    "##...........##",
    ".#############.",
    "#..###...###..#",
    "#.#...#.#...#.#",
    "#.#.o.#.#.o.#.#",
    "#.#...#v#...#.#",
    "#..###.v.###..#",
    ".#...........#.",
    "#..f.f.f.f.f..#",
    "#.f.f.f.f.f.f.#",
    "#..f.f.f.f.f..#",
    ".#..f.f.f.f..#.",
    "..#.........#..",
    "...#########...",
    "....##...##....",
};

static void draw_owl(int x, int y, uint32_t t) {
    const bool blink = (t % 3200) < 160;
    for (int r = 0; r < (int)(sizeof(owl) / sizeof(owl[0])); r++)
        for (int k = 0; owl[r][k]; k++) {
            const char ch = owl[r][k];
            uint8_t c;
            if (ch == '#') c = U_WHITE;
            else if (ch == 'o') c = blink ? U_WHITE : U_YELLOW;
            else if (ch == 'v') c = U_YELLOW;
            else if (ch == 'f') c = U_CYAN;
            else continue;
            ui_sep_block(x + k * 4, y + r * 4, 4, 4, c);
        }
}

/* ---- the page ---- */

static void info_row(int y, const char *label, const char *value, uint8_t vc) {
    ui_text(8, y, label, U_CYAN);
    ui_text_n(88, y, value, 18, vc);
}

static void upper(char *d, const char *s, size_t n) {
    size_t i = 0;
    for (; s[i] && i + 1 < n; i++) d[i] = (char)(s[i] >= 'a' && s[i] <= 'z' ? s[i] - 32 : s[i]);
    d[i] = 0;
}

static void screen(const char *notice, uint32_t t) {
    char line[64];
    ui_fill(0, 0, UI_W, UI_H, U_BLACK);

    /* the header row, a teletext page's: page, service, clock */
    const uint32_t s = to_ms_since_boot(get_absolute_time()) / 1000;
    ui_text(8, 0, "P100", U_WHITE);
    ui_text(48, 0, "FRANK MICRO", U_YELLOW);
    ui_text(144, 0, "100", U_WHITE);
    snprintf(line, sizeof(line), "%02lu:%02lu/%02lu", (unsigned long)(s / 3600 % 24), (unsigned long)(s / 60 % 60),
             (unsigned long)(s % 60));
    ui_text_right(UI_W - 8, 0, line, U_YELLOW);

    /* the name: FRANK in the teletext colours, MICRO in white-hot yellow */
    static const uint8_t name_col[11] = {U_RED, U_YELLOW, U_GREEN, U_CYAN, U_MAGENTA, U_BLACK,
                                         U_YELLOW, U_YELLOW, U_YELLOW, U_YELLOW, U_YELLOW};
    ui_band(10, 40, U_BLUE);
    mosaic_text(28, 14, "FRANK MICRO", 3, 4, name_col, t);
    ui_text_center(0, UI_W, 52, "BBC MICRO AND MASTER 128 FOR THE RP2350", U_CYAN);

    /* the facts */
    const bool master = g_frank_settings.model == FRANK_MODEL_MASTER;
    info_row(68, "Machine", master ? "BBC Master 128" : "BBC Micro Model B", U_WHITE);
    const unsigned mhz = (unsigned)(clock_get_hz(clk_sys) / 1000000);
    snprintf(line, sizeof(line), "FRANK %s, %u MHz", MICRO_BOARD_ID, mhz);
    info_row(79, "Board", line, U_WHITE);
    char snd[12];
    upper(snd, audio_name(), sizeof(snd));
    snprintf(line, sizeof(line), "%s / sound %s", mv_output_name(), snd);
    info_row(90, "Output", line, U_WHITE);
    char d0[24], d1[24];
    ui_short_name(d0, sizeof(d0), g_frank_settings.disk_a, 18);
    ui_short_name(d1, sizeof(d1), g_frank_settings.disk_b, 18);
    info_row(101, "Drive 0", d0[0] ? d0 : "empty", d0[0] ? U_YELLOW : U_GREY);
    info_row(112, "Drive 1", d1[0] ? d1 : "empty", d1[0] ? U_YELLOW : U_GREY);
    info_row(123, "Card", sd_card_ok ? MICRO_DISK_DIR : "no SD card", sd_card_ok ? U_GREEN : U_RED);
    draw_owl(252, 66, t);

    /* the machine's own power-on banner, typed out */
    ui_fill(0, 140, UI_W, 1, U_DKGREY);
    static const char *const banner_b[] = {"BBC Computer 32K", "Acorn DFS", "BASIC", ">"};
    static const char *const banner_m[] = {"Acorn MOS", "", "BASIC", ">"};
    const char *const *banner = master ? banner_m : banner_b;
    const int typed = (int)(t / 45);   /* characters so far */
    int done = 0, y = 148;
    for (int i = 0; i < 4; i++, y += 10) {
        const int len = (int)strlen(banner[i]);
        const int show = typed - done < len ? (typed - done < 0 ? 0 : typed - done) : len;
        ui_text_n(8, y, banner[i], show, U_WHITE);
        if (i == 3 && show == len && (t / 320) % 2) ui_fill(16, y + 7, 8, 1, U_WHITE);   /* the cursor */
        done += len + 4;
        if (typed < done) break;
    }

    /* what happens next */
    if (notice) {
        ui_text_center(144, UI_W, 158, notice, U_RED);
    } else if (!sd_card_ok) {
        ui_text_center(144, UI_W, 158, "Put disc images in", U_YELLOW);
        ui_text_center(144, UI_W, 168, "/micro/disk", U_YELLOW);
    }
    const unsigned left = t < WELCOME_MS ? (WELCOME_MS - t + 999) / 1000 : 0;
    snprintf(line, sizeof(line), "Starting in %u", left);
    ui_text_center(144, UI_W, 184, line, U_WHITE);
    /* the countdown: a row of separated blocks, lit as time goes */
    const int lit = (int)(38 * (t < WELCOME_MS ? t : WELCOME_MS) / WELCOME_MS);
    for (int i = 0; i < 38; i++) ui_sep_block(8 + i * 8, 200, 8, 6, i < lit ? U_GREEN : U_DKGREY);

    ui_fastext("F11 Discs", "F12 Setup", "Pause BRK", "Any key");
    ui_footer("(C) 2026 MIKHAIL MATVEEV  b-em core", U_GREY);
}

void ui_shell_welcome(const char *notice) {
    input_set_ui_mode(true);
    ui_begin();
    ui_key_flush();
    const uint32_t t0 = to_ms_since_boot(get_absolute_time());
    for (;;) {
        const uint32_t t = to_ms_since_boot(get_absolute_time()) - t0;
        screen(notice, t);
        if (t >= 1500) frank_settings_boot_ok();   /* 1.5 s up: the clock works */
        ui_present();
        if (t >= WELCOME_MS) break;
        if (ui_key(20) >= 0) break;
    }
    frank_settings_boot_ok();
    ui_end();
    input_set_ui_mode(false);
}

/* ---- the shared requests: a box over the page, teletext style ---- */

static void box(int x0, int y0, int x1, int y1, const char *title, uint8_t band) {
    ui_fill(x0 - 2, y0 - 2, x1 - x0 + 4, y1 - y0 + 4, U_WHITE);
    ui_fill(x0, y0, x1 - x0, y1 - y0, U_BLACK);
    ui_fill(x0, y0, x1 - x0, 18, band);
    ui_text_dh(x0 + 8, y0 + 1, title, U_YELLOW);
}

static void button(int cx, int y, const char *label, uint8_t colour, bool selected) {
    const int w = ui_text_w(label) + 24;
    const int x = cx - w / 2;
    if (selected) ui_fill(x - 2, y - 2, w + 4, 16, U_WHITE);
    ui_fill(x, y, w, 12, colour);
    ui_text_center(x, x + w, y + 2, label, U_BLACK);
}

void ui_notice(const char *title, const char *line1, const char *line2) {
    const int w = 256, h = 76;
    const int x0 = (UI_W - w) / 2, y0 = (UI_H - h) / 2;
    ui_key_flush();
    box(x0, y0, x0 + w, y0 + h, title, U_BLUE);
    ui_text_center(x0, x0 + w, y0 + 26, line1, U_WHITE);
    if (line2) ui_text_center(x0, x0 + w, y0 + 37, line2, U_WHITE);
    button(x0 + w / 2, y0 + h - 18, "OK", U_GREEN, true);
    ui_present();
    ui_key(-1);
}

bool ui_confirm(const char *title, const char *text) {
    const int w = 256, h = 66;
    const int x0 = (UI_W - w) / 2, y0 = (UI_H - h) / 2;
    bool yes = false;
    for (;;) {
        box(x0, y0, x0 + w, y0 + h, title, U_RED);
        ui_text_center(x0, x0 + w, y0 + 26, text, U_WHITE);
        button(x0 + 64, y0 + h - 18, "Yes", U_GREEN, yes);
        button(x0 + w - 64, y0 + h - 18, "No", U_RED, !yes);
        ui_present();
        const int k = ui_key(-1);
        if (k == UIK_LEFT || k == UIK_RIGHT || k == UIK_TAB) yes = !yes;
        else if (ui_key_char(k) == 'y') return true;
        else if (ui_key_char(k) == 'n' || k == UIK_ESCAPE) break;
        else if (k == UIK_ENTER || k == UIK_KP_ENTER) return yes;
    }
    return false;
}
