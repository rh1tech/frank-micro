/*
 * frank-micro — the file browser's picture (see browser_view.h)
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "browser_view.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "ui_core.h"

/* ---- pixel icons: one character a pixel, '.' clear ---- */

typedef struct {
    int w, h;
    const char *const *rows;
} icon_t;

static const char *const folder_rows[] = {
    "DDDDD.........",
    "DGGGGD........",
    "DDDDDDDDDDDDDD",
    "DGGGGGGGGGGGGD",
    "DGGGGGGGGGGGGD",
    "DGGGGGGGGGGGGD",
    "DGGGGGGGGGGGGD",
    "DGGGGGGGGGGGGD",
    "DDDDDDDDDDDDDD",
};
/* a 5.25" floppy: the jacket, the hub, the head slot, the write-protect notch */
static const char *const disc_rows[] = {
    "KKKKKKKKKKKK",
    "KKKKKKKKKKK.",
    "KKKKKKKKKKKK",
    "KKKKMMMMKKKK",
    "KKKM....MKKK",
    "KKKM....MKKK",
    "KKKKMMMMKKKK",
    "KKKKKKKKKKKK",
    "KKKKKMMKKKKK",
    "KKKKKMMKKKKK",
    "KWWWWWKKKKKK",
    "KKKKKKKKKKKK",
};
static const char *const up_rows[] = {
    "...##...",
    "..####..",
    ".######.",
    "##.##.##",
    "...##...",
    "...##...",
    "...#####",
    "...#####",
};
static const icon_t icon_folder = {14, 9, folder_rows};
static const icon_t icon_disc = {12, 12, disc_rows};
static const icon_t icon_up = {8, 8, up_rows};

static uint8_t icon_colour(char c) {
    switch (c) {
    case 'W': return C_WHITE;
    case 'M': return C_GREY;
    case 'K': return C_GREY_DARK;
    case 'R': return C_STRIPE;
    case 'B': return C_STRIPE + 2;
    case 'G': return C_GOLD;
    case 'D': return C_GOLD_DARK;
    default: return C_GREY;
    }
}

static void draw_icon(const icon_t *ic, int x, int y) {
    for (int j = 0; j < ic->h; j++)
        for (int i = 0; i < ic->w; i++) {
            const char c = ic->rows[j][i];
            if (c == '.') continue;
            gfx_fill(x + i, y + j, 1, 1, icon_colour(c));
        }
}

void bv_clean_name(const char *file, char *out, int n) {
    snprintf(out, (size_t)n, "%s", file);
    char *dot = strrchr(out, '.');
    if (dot && dot != out) *dot = 0;
    for (;;) {
        int l = (int)strlen(out);
        while (l > 0 && out[l - 1] == ' ') out[--l] = 0;
        if (l < 3 || (out[l - 1] != ')' && out[l - 1] != ']')) break;
        const char open = out[l - 1] == ')' ? '(' : '[';
        char *o = strrchr(out, open);
        if (!o || o == out) break;
        *o = 0;
    }
    for (char *p = out; *p; p++)
        if (*p == '_') *p = ' ';
    if (!out[0]) snprintf(out, (size_t)n, "%s", file);
}

/* ---- the page ---- */

/* FRANK in white, MICRO in yellow, teletext's double height; Fastext's
 * four keys beside them */
void bv_draw_logo(void) {
    int x = pix_draw_xy(BV_LOGO_X, 6, "FRANK", 2, 4, C_WHITE, NULL, -1);
    x = pix_draw_xy(x + 8, 6, "MICRO", 2, 4, C_ACCENT, NULL, -1);
    for (int i = 0; i < 4; i++) gfx_fill(x + 16 + i * 14, 16, 10, 20, (uint8_t)(C_STRIPE + i));
}

void bv_draw_page(const char *board, const char *version) {
    gfx_fill(0, 0, GFX_W, BV_HEADER_H, C_BAR);
    theme_stripe_bar(0, BV_HEADER_H - 3, GFX_W, 3);   /* Fastext's colours */
    gfx_fill(0, BV_HEADER_H, GFX_W, BV_FOOTER_Y - BV_HEADER_H, C_BG);
    gfx_fill(0, BV_FOOTER_Y, GFX_W, GFX_H - BV_FOOTER_Y, C_BAR);
    bv_draw_logo();
    char right[48];
    snprintf(right, sizeof right, "%s  \xC2\xB7  v%s", board, version);
    text_level_max(12);
    text_draw(&font_small, GFX_W - 24 - text_width(&font_small, right, -1), 31, right, RAMP_CHROME);
    text_level_max(15);
}

/* ---- the list ---- */

static void size_text(char *buf, size_t n, uint32_t size) {
    if (size >= 1024 * 1024)
        snprintf(buf, n, "%lu.%lu MB", (unsigned long)(size >> 20), (unsigned long)((size >> 10) % 1024 * 10 / 1024));
    else
        snprintf(buf, n, "%lu KB", (unsigned long)((size + 1023) >> 10));
}

static const icon_t *file_icon(const char *name) {
    (void)name;
    return &icon_disc;
}

void bv_draw_row(const bv_t *v, int i, int y, bool chosen) {
    const bv_entry_t *e = v->entry(i, v->ctx);
    const int x = BV_LIST_X;
    uint8_t text_ramp = RAMP_TEXT, dim_ramp = RAMP_MUTED;
    if (chosen) {
        gfx_fill(x - 8, y, BV_LIST_W + 16, BV_ROW_H - 2, C_ACCENT);   /* a teletext band */
        text_ramp = dim_ramp = RAMP_ONSEL;
    }
    const icon_t *ic = e->kind == BV_DIR ? &icon_folder : e->kind == BV_UP ? &icon_up : file_icon(e->name);
    draw_icon(ic, x + (14 - ic->w) / 2, y + (BV_ROW_H - 2 - ic->h) / 2);
    const int name_x = x + 22;
    int name_w = BV_LIST_W - 22;
    if (e->kind == BV_FILE && !text_is_crisp()) {
        char s[16];
        size_text(s, sizeof s, e->size);
        const int sw = text_width(&font_small, s, -1);
        text_level_max(chosen ? 12 : 15);
        text_draw(&font_small, x + BV_LIST_W - sw, y + 16, s, dim_ramp);
        text_level_max(15);
        name_w -= sw + 10;
    }
    if (e->kind == BV_FILE) {
        char n[256];
        snprintf(n, sizeof n, "%s", e->name);
        char *dot = strrchr(n, '.');
        if (dot && dot != n) *dot = 0;
        text_draw_fit(&font_body, name_x, y + 17, name_w, n, text_ramp);
    } else {
        text_draw_fit(&font_bold, name_x, y + 17, name_w, e->kind == BV_UP ? ".." : e->name, text_ramp);
    }
}

void bv_draw_list(const bv_t *v) {
    char count[24];
    snprintf(count, sizeof count, "%d", v->count);
    const int cw = text_width(&font_small, count, -1);
    text_draw(&font_small, BV_LIST_X + BV_LIST_W - cw, 80, count, RAMP_MUTED);
    text_draw_fit(&font_small, BV_LIST_X, 80, BV_LIST_W - cw - 20, v->path, RAMP_ACCENT);
    for (int r = 0; r < BV_ROWS && v->top + r < v->count; r++) {
        const int i = v->top + r;
        bv_draw_row(v, i, BV_LIST_Y + r * BV_ROW_H, i == v->sel);
    }
    const int tx = BV_LIST_X + BV_LIST_W + 12;
    if (v->count <= BV_ROWS) {
        gfx_fill(tx, BV_HEADER_H + 16, 1, BV_FOOTER_Y - BV_HEADER_H - 32, C_DIVIDER);
    } else {
        const int ty = BV_LIST_Y, th = BV_ROWS * BV_ROW_H - 2;
        gfx_fill(tx, ty, 2, th, C_DIVIDER);
        int h = th * BV_ROWS / v->count;
        if (h < 16) h = 16;
        gfx_fill(tx, ty + (th - h) * v->top / (v->count - BV_ROWS), 2, h, C_GREY_MID);
    }
    if (v->count == 0)
        text_draw_wrap(&font_body, BV_LIST_X, BV_LIST_Y + 17, BV_LIST_W, 20, 3,
                       "No disc images here (.ssd .dsd .adf .adl .adm .img)", RAMP_MUTED, true);
}

/* ---- the detail ---- */

void bv_draw_ttx_text(int x, int y, const char (*rows)[BBCI_COLS + 1], int n, uint8_t ink) {
    for (int r = 0; r < n; r++)
        for (int c = 0; rows[r][c]; c++)
            if (rows[r][c] != ' ') pix_draw_code(x + c * 8 + 1, y + r * 10, (uint8_t)rows[r][c], 1, 1, ink);
}

/* the MODE 7 screen's white, faded in through the art entries
 * (ART_BASE + 0..15, browser.c's palette) */
#define C_TEXT_FADE(level) ((uint8_t)(ART_BASE + (level)))

static bool in_now(const char *what, const char *name) { return what && !strcmp(what, name); }

void bv_draw_detail(const bv_t *v, int level) {
    const bv_entry_t *e = v->count ? v->entry(v->sel, v->ctx) : NULL;
    const int sx = BV_DETAIL_X, sy = BV_SCREEN_Y;
    /* the screen in a monitor's grey bezel */
    gfx_fill(sx - BV_BORDER, sy - BV_BORDER, BV_DETAIL_W + 2 * BV_BORDER, BV_SCREEN_H + 2 * BV_BORDER, C_GREY_DARK);
    gfx_fill(sx, sy, BV_DETAIL_W, BV_SCREEN_H, C_SCREEN);
    if (!e || e->kind != BV_FILE || !v->info) {
        if (level > 0) {
            static const char ready[1][BBCI_COLS + 1] = {">"};
            bv_draw_ttx_text(sx, sy, ready, 1, C_TEXT_FADE(level));
            gfx_fill(sx + 9, sy + 8, 6, 2, C_TEXT_FADE(level));   /* the cursor */
        }
        return;
    }
    const bbcinfo_t *in = v->info;
    if (level > 0) bv_draw_ttx_text(sx, sy, in->scr, in->rows, C_TEXT_FADE(level));

    /* under it: the title, what it is, the facts */
    char clean[128];
    bv_clean_name(e->name, clean, sizeof clean);
    int y = sy + BV_SCREEN_H + BV_BORDER + 26;
    text_draw_fit(&font_head, sx - BV_BORDER, y, BV_DETAIL_W + 2 * BV_BORDER, clean, RAMP_TEXT);
    y += 22;
    if (in->what[0]) {
        char buf[96];
        size_t l = (size_t)snprintf(buf, sizeof buf, "%s", in->what);
        if (in->run[0]) snprintf(buf + l, sizeof buf - l, "  \xC2\xB7  %s", in->run);
        text_draw_fit(&font_bold, sx - BV_BORDER, y, BV_DETAIL_W + 2 * BV_BORDER, buf, RAMP_MUTED);
        y += 18;
    }
    const char *where = in_now(v->in_a, e->name) ? "  \xC2\xB7  IN DRIVE 0" : in_now(v->in_b, e->name) ? "  \xC2\xB7  IN DRIVE 1" : "";
    char facts[96];
    snprintf(facts, sizeof facts, "%s%s", in->detail, where);
    text_draw_fit(&font_small, sx - BV_BORDER, y, BV_DETAIL_W + 2 * BV_BORDER, facts, RAMP_MUTED);
}

/* ---- the footer ---- */

void bv_draw_footer(const bv_t *v) {
    const int y = BV_FOOTER_Y + 13;
    const bv_entry_t *e = v->count ? v->entry(v->sel, v->ctx) : NULL;
    int x = 24;
    if (e) x = ui_hint(x, y, UI_BTN_A, e->kind == BV_FILE ? "Boot" : "Open");
    if (e && e->kind == BV_FILE) x = ui_hint(x, y, UI_BTN_X, "Drive 1");
    x = ui_hint(x, y, UI_BTN_B, v->at_root ? "Back to the BBC" : "Up a folder");
    if (!v->at_root) x = ui_hint(x, y, UI_BTN_FILES, "Back to the BBC");
    if (v->note || v->count) {
        char pos[24];
        const char *t = v->note;
        if (!t) {
            snprintf(pos, sizeof pos, "%d / %d", v->sel + 1, v->count);
            t = pos;
        }
        text_level_max(12);
        text_draw(&font_small, GFX_W - 24 - text_width(&font_small, t, -1), y + 18, t, RAMP_CHROME);
        text_level_max(15);
    }
}
