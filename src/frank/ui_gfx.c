/*
 * frank-micro — BBC Micro for RP2350 (b-em port)
 * ui_gfx.c — drawing for the firmware UI: a MODE 7 teletext page.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * https://github.com/rh1tech/frank-micro
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "ui.h"

#include <stdio.h>
#include <string.h>

#include "pico/stdlib.h"
#include "micro_video.h"

/* the OS ROM in flash (embedded_roms.c): MOS 1.20's character set is its
 * first 768 bytes, characters 32..127, eight rows each */
typedef struct {
    const char *name;
    const uint8_t *data;
    unsigned int data_size;
} embedded_rom_t;   /* as roms.h has it */
extern const embedded_rom_t embedded_roms[];
extern const unsigned int embedded_rom_count;

static const uint8_t *font;

/* the teletext colours, and the four shades a page wants beside them */
static const uint32_t ui_rgb[12] = {
    0x000000, 0xFF0000, 0x00FF00, 0xFFFF00, 0x0000FF, 0xFF00FF, 0x00FFFF, 0xFFFFFF,
    0x00004C, 0x006A6A, 0x8A8A8A, 0x3A3A3A,
};

/* ---- drawing off screen ----
 * Between ui_begin() and ui_end() everything draws into the framebuffer
 * that is not on screen, and ui_present() moves the rows that changed onto
 * the screen right after vertical sync, from the top: the copy (a few
 * microseconds a row) stays ahead of the beam, so the screen goes from the
 * old picture to the new one and shows nothing in between. */
static bool drawing_back;
static int dirty_y0 = UI_H, dirty_y1 = -1;

static inline uint8_t *ui_row(int y) {
    return drawing_back ? mv_back_row(y) : mv_row(y);
}

static inline void dirty(int y0, int y1) {
    if (y0 < 0) y0 = 0;
    if (y1 >= UI_H) y1 = UI_H - 1;
    if (y0 < dirty_y0) dirty_y0 = y0;
    if (y1 > dirty_y1) dirty_y1 = y1;
}

void ui_gfx_init(void) {
    for (int i = 0; i < 12; i++) mv_set_palette((uint8_t)(U_BLACK + i), ui_rgb[i]);
    mv_palette_commit();
    font = embedded_roms[0].data;
    for (unsigned i = 0; i < embedded_rom_count; i++)
        if (!strcmp(embedded_roms[i].name, "os12")) font = embedded_roms[i].data;
}

void ui_begin(void) {
    mv_set_ui(true);
    for (int y = 0; y < UI_H; y++) memcpy(mv_back_row(y), mv_row(y), UI_W);
    drawing_back = true;
    dirty_y0 = UI_H;
    dirty_y1 = -1;
}

void ui_present(void) {
    if (!drawing_back || dirty_y1 < dirty_y0) return;
    mv_wait_vsync();
    for (int y = dirty_y0; y <= dirty_y1; y++) memcpy(mv_row(y), mv_back_row(y), UI_W);
    dirty_y0 = UI_H;
    dirty_y1 = -1;
}

void ui_end(void) {
    ui_present();
    drawing_back = false;
    mv_set_ui(false);
}

void ui_fill(int x, int y, int w, int h, uint8_t c) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > UI_W) w = UI_W - x;
    if (y + h > UI_H) h = UI_H - y;
    if (w <= 0 || h <= 0) return;
    for (int r = 0; r < h; r++) memset(ui_row(y + r) + x, c, (size_t)w);
    dirty(y, y + h - 1);
}

void ui_px(int x, int y, uint8_t c) {
    if ((unsigned)x >= UI_W || (unsigned)y >= UI_H) return;
    ui_row(y)[x] = c;
    dirty(y, y);
}

const uint8_t *ui_font_glyph(char ch) {
    unsigned u = (unsigned char)ch;
    if (u < 32 || u > 127) u = '?';
    return font + (u - 32) * 8;
}

/* one character, each font row `yscale` rows high and each column `xscale`
 * wide; bg < 0: transparent */
static void put_char(int x, int y, char ch, uint8_t fg, int bg, int xscale, int yscale) {
    const uint8_t *g = ui_font_glyph(ch);
    for (int r = 0; r < 8 * yscale; r++) {
        const int yy = y + r;
        if ((unsigned)yy >= UI_H) continue;
        const uint8_t bits = g[r / yscale];
        uint8_t *row = ui_row(yy);
        for (int k = 0; k < 8 * xscale; k++) {
            const int xx = x + k;
            if ((unsigned)xx >= UI_W) continue;
            if (bits & (0x80 >> (k / xscale))) row[xx] = fg;
            else if (bg >= 0) row[xx] = (uint8_t)bg;
        }
    }
    dirty(y, y + 8 * yscale - 1);
}

int ui_text_n(int x, int y, const char *s, int max_chars, uint8_t fg) {
    for (int n = 0; *s && n < max_chars; s++, n++, x += UI_FONT_W) put_char(x, y, *s, fg, -1, 1, 1);
    return x;
}

int ui_text(int x, int y, const char *s, uint8_t fg) {
    return ui_text_n(x, y, s, 1 << 30, fg);
}

int ui_text_bg(int x, int y, const char *s, uint8_t fg, uint8_t bg) {
    for (; *s; s++, x += UI_FONT_W) put_char(x, y, *s, fg, bg, 1, 1);
    return x;
}

int ui_text_dh(int x, int y, const char *s, uint8_t fg) {
    for (; *s; s++, x += UI_FONT_W) put_char(x, y, *s, fg, -1, 1, 2);
    return x;
}

int ui_text_big(int x, int y, const char *s, uint8_t fg) {
    for (; *s; s++, x += 2 * UI_FONT_W) put_char(x, y, *s, fg, -1, 2, 2);
    return x;
}

void ui_short_name(char *dst, size_t n, const char *path, int max_chars) {
    const char *base = strrchr(path, '/');
    snprintf(dst, n, "%s", base ? base + 1 : path);
    char *dot = strrchr(dst, '.');
    if (dot && dot != dst) *dot = 0;
    if ((int)strlen(dst) > max_chars && max_chars > 1 && (size_t)max_chars < n) {
        dst[max_chars - 1] = '~';
        dst[max_chars] = 0;
    }
}

int ui_text_w(const char *s) {
    return (int)strlen(s) * UI_FONT_W;
}

void ui_text_center(int x0, int x1, int y, const char *s, uint8_t fg) {
    ui_text(x0 + (x1 - x0 - ui_text_w(s)) / 2, y, s, fg);
}

void ui_text_right(int x1, int y, const char *s, uint8_t fg) {
    ui_text(x1 - ui_text_w(s), y, s, fg);
}

void ui_sep_block(int x, int y, int w, int h, uint8_t c) {
    ui_fill(x, y, w - 1, h - 1, c);
}

/* ---- the teletext page ---- */

void ui_band(int y, int h, uint8_t bg) {
    ui_fill(0, y, UI_W, h, bg);
}

/* row 0: the header line, as a teletext page's ("P100 CEEFAX 100 ..."),
 * rows 1-2: the title, double height, yellow on blue, with mosaic either side */
void ui_page(const char *page, const char *title) {
    ui_fill(0, 0, UI_W, UI_H, U_BLACK);
    int x = ui_text(8, 0, page, U_WHITE);
    x = ui_text(x + 8, 0, "FRANK MICRO", U_YELLOW);
    ui_text_right(UI_W - 8, 0, "v" MICRO_VERSION " " MICRO_BOARD_ID, U_CYAN);
    ui_band(9, 18, U_BLUE);
    /* the mosaic edge: a row of separated blocks in the teletext colours */
    static const uint8_t edge[6] = {U_RED, U_YELLOW, U_GREEN, U_CYAN, U_MAGENTA, U_WHITE};
    for (int i = 0; i < 6; i++) {
        ui_sep_block(4 + i * 6, 12, 5, 6, edge[i]);
        ui_sep_block(4 + i * 6, 19, 5, 6, edge[5 - i]);
        ui_sep_block(UI_W - 40 + i * 6, 12, 5, 6, edge[5 - i]);
        ui_sep_block(UI_W - 40 + i * 6, 19, 5, 6, edge[i]);
    }
    ui_text_dh(48, 10, title, U_YELLOW);
}

void ui_panel(int x0, int y0, int x1, int y1, const char *title, uint8_t accent, bool focused) {
    ui_fill(x0, y0, x1 - x0, y1 - y0, U_DKBLUE);
    /* the heading: black on the accent colour, a teletext "new background" */
    ui_fill(x0, y0, x1 - x0, 10, focused ? accent : U_DKGREY);
    if (title) ui_text(x0 + 4, y0 + 1, title, focused ? U_BLACK : U_GREY);
    /* the edges: a thin rule in the accent colour */
    ui_fill(x0, y1 - 1, x1 - x0, 1, focused ? accent : U_DKGREY);
    ui_fill(x0, y0, 1, y1 - y0, focused ? accent : U_DKGREY);
    ui_fill(x1 - 1, y0, 1, y1 - y0, focused ? accent : U_DKGREY);
}

void ui_fastext(const char *red, const char *green, const char *yellow, const char *cyan) {
    const char *keys[4] = {red, green, yellow, cyan};
    static const uint8_t col[4] = {U_RED, U_GREEN, U_YELLOW, U_CYAN};
    ui_fill(0, 216, UI_W, 16, U_BLACK);
    for (int i = 0; i < 4; i++) {
        if (!keys[i]) continue;
        const int x0 = i * 80;
        char label[10];
        snprintf(label, sizeof(label), "%s", keys[i]);   /* 9 characters fit a key */
        ui_fill(x0 + 2, 218, 76, 12, col[i]);
        ui_text_center(x0 + 2, x0 + 78, 220, label, U_BLACK);
    }
}

void ui_footer(const char *s, uint8_t fg) {
    ui_fill(0, 232, UI_W, 8, U_BLACK);
    ui_text_n(8, 232, s, UI_COLS - 2, fg);
}
