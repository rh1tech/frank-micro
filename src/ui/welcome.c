/*
 * frank-micro — the welcome screen (see welcome.h)
 *
 * The model: the BBC Micro Model B (its keyboard sloping down to the front,
 * the keys in rows, the red function keys along the top, the cursor keys,
 * the flat top behind) and a Microvitec Cub monitor standing on it, its
 * screen inset; a few hundred edges, turned about the vertical and seen
 * from a little above, in perspective. frank-cpc's wireframe renderer.
 *
 * The page round it is composed in ui_back and put on screen once: a
 * teletext page, FRANK MICRO in double height. The edges are then drawn
 * there too, anti-aliased (Wu's lines through three 16-step ramps from the
 * black: the case white, the keys yellow, the function keys red, the far
 * edges dimmer), each frame's first erased by drawing them again as paper.
 * The box that changed is then copied to the screen in the vertical blank:
 * lines drawn straight on the screen's rows flicker.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "welcome.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ui_core.h"

#define FRAMES 450
#define AX0 24          /* the model's area: nothing else is drawn there */
#define AY0 92
#define AX1 616
#define AY1 384
#define CX 320          /* the model's centre on screen */
#define CY 246
#define FOCAL 1000.0f
#define DIST 240.0f

#define R_CASE ART_BASE           /* black -> white */
#define R_KEYS (ART_BASE + 16)    /* black -> yellow */
#define R_FKEY (ART_BASE + 32)    /* black -> red: the function keys */
#define C_PAPER R_CASE            /* teletext's black */

/* ---- the model ---- */

#define MAX_V 900
#define MAX_E 520
/* the model and its projections: the menus' own, in PSRAM (ui_hal.h) */
static float vx[MAX_V] UI_PSRAM_BSS, vy[MAX_V] UI_PSRAM_BSS, vz[MAX_V] UI_PSRAM_BSS;
static uint16_t ea[MAX_E] UI_PSRAM_BSS, eb[MAX_E] UI_PSRAM_BSS;
static uint8_t eramp[MAX_E] UI_PSRAM_BSS;
static int nv, ne;

static int vert(float x, float y, float z) {
    vx[nv] = x, vy[nv] = y, vz[nv] = z;
    return nv++;
}
static void edge(int a, int b, uint8_t ramp) {
    if (ne >= MAX_E) return;
    ea[ne] = (uint16_t)a, eb[ne] = (uint16_t)b, eramp[ne] = ramp;
    ne++;
}
/* a box: x0..x1, y0..y1, z0..z1 */
static void box(float x0, float x1, float y0, float y1, float z0, float z1, uint8_t r) {
    const int b = nv;
    for (int i = 0; i < 8; i++) vert(i & 1 ? x1 : x0, i & 2 ? y1 : y0, i & 4 ? z1 : z0);
    static const uint8_t e[12][2] = {{0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3}, {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    for (int i = 0; i < 12; i++) edge(b + e[i][0], b + e[i][1], r);
}
/* a quad from four points */
static void quad(int a, int b, int c, int d, uint8_t r) {
    edge(a, b, r), edge(b, c, r), edge(c, d, r), edge(d, a, r);
}

/* the keyboard's slope: y and z at v (0 the front, 1 its back edge) */
#define KW 20.5f    /* half the width */
#define KD 17.5f    /* half the depth */
#define KF 3.0f     /* the height at the front */
#define KB 7.0f     /* at the top of the keyboard's slope, and of the flat top behind */
#define KV 0.62f    /* the slope's share of the depth */
static float top_y(float v) { return KF + (KB - KF) * v + 0.3f; }
static float top_z(float v) { return KD - 2.0f * KD * KV * v; }

/* a key on the slope: x0..x1, v0..v1 */
static void key(float x0, float x1, float v0, float v1, uint8_t r) {
    const int a = vert(x0, top_y(v0), top_z(v0)), b = vert(x1, top_y(v0), top_z(v0));
    const int c = vert(x1, top_y(v1), top_z(v1)), d = vert(x0, top_y(v1), top_z(v1));
    quad(a, b, c, d, r);
}

static void build(void) {
    nv = ne = 0;
    /* the case: the front, the keyboard's slope, the flat top behind */
    const float zk = KD - 2.0f * KD * KV;   /* where the slope meets the flat top */
    const float xs[2] = {-KW, KW};
    int p[2][5];
    for (int s = 0; s < 2; s++) {
        p[s][0] = vert(xs[s], 0, KD);
        p[s][1] = vert(xs[s], KF, KD);
        p[s][2] = vert(xs[s], KB, zk);
        p[s][3] = vert(xs[s], KB, -KD);
        p[s][4] = vert(xs[s], 0, -KD);
        for (int i = 0; i < 5; i++) edge(p[s][i], p[s][(i + 1) % 5], R_CASE);
    }
    for (int i = 0; i < 5; i++) edge(p[0][i], p[1][i], R_CASE);
    /* the keys: four rows of fourteen, the space bar; the ten red function
     * keys and BREAK along the top; the cursor keys at the right */
    const float x0 = -18.6f, kw = 1.85f, gap = 0.35f;
    for (int r = 0; r < 4; r++) {
        const float v0 = 0.24f + r * 0.15f, v1 = v0 + 0.12f;
        const float off = r == 1 ? 0.5f : r == 2 ? 0.9f : r == 3 ? 1.3f : 0.0f;
        for (int k = 0; k < 14; k++) {
            const float kx = x0 + off + k * (kw + gap);
            if (kx + kw > 13.0f) break;
            key(kx, kx + kw, v0, v1, R_KEYS);
        }
    }
    key(-11.0f, 5.0f, 0.08f, 0.20f, R_KEYS);   /* the space bar */
    for (int k = 0; k < 10; k++) {              /* f0..f9 */
        const float kx = x0 + 2.4f + k * (kw + gap);
        key(kx, kx + kw, 0.84f, 0.96f, R_FKEY);
    }
    key(x0 + 2.4f + 10 * (kw + gap), x0 + 2.4f + 10 * (kw + gap) + kw, 0.84f, 0.96f, R_KEYS);   /* BREAK */
    /* the cursor keys: an arrow's cross, COPY under it */
    key(15.4f, 17.2f, 0.54f, 0.66f, R_KEYS);
    key(13.6f, 15.4f, 0.39f, 0.51f, R_KEYS);
    key(17.2f, 19.0f, 0.39f, 0.51f, R_KEYS);
    key(15.4f, 17.2f, 0.39f, 0.51f, R_KEYS);
    key(15.4f, 17.2f, 0.24f, 0.36f, R_KEYS);
    /* the Cub on the flat top: a box, its bezel and screen */
    const float my0 = KB, my1 = KB + 30.0f, mz0 = zk - 0.5f, mz1 = mz0 - 33.0f;
    box(-17.0f, 17.0f, my0, my1, mz1, mz0, R_CASE);
    {
        const float z = mz0 + 0.02f;
        const int a = vert(-15.0f, my0 + 3.0f, z), bb = vert(15.0f, my0 + 3.0f, z), c = vert(15.0f, my1 - 2.0f, z),
                  d = vert(-15.0f, my1 - 2.0f, z);
        quad(a, bb, c, d, R_CASE);
        const int s0 = vert(-12.5f, my0 + 5.0f, z + 0.6f), s1 = vert(12.5f, my0 + 5.0f, z + 0.6f),
                  s2 = vert(12.5f, my1 - 4.0f, z + 0.6f), s3 = vert(-12.5f, my1 - 4.0f, z + 0.6f);
        quad(s0, s1, s2, s3, R_KEYS);
        /* the BBC's prompt on its screen: the > and the cursor */
        edge(vert(-11.0f, my1 - 6.0f, z + 0.6f), vert(-10.2f, my1 - 6.6f, z + 0.6f), R_KEYS);
        edge(vert(-10.2f, my1 - 6.6f, z + 0.6f), vert(-11.0f, my1 - 7.2f, z + 0.6f), R_KEYS);
        edge(vert(-9.6f, my1 - 7.3f, z + 0.6f), vert(-8.6f, my1 - 7.3f, z + 0.6f), R_KEYS);
        /* the power and the brightness knobs under it */
        const int k0 = vert(10.0f, my0 + 1.0f, z), k1 = vert(11.2f, my0 + 1.0f, z), k2 = vert(11.2f, my0 + 2.0f, z),
                  k3 = vert(10.0f, my0 + 2.0f, z);
        quad(k0, k1, k2, k3, R_FKEY);
    }
    /* the whole thing about its middle */
    float minx = 1e9f, maxx = -1e9f, miny = 1e9f, maxy = -1e9f, minz = 1e9f, maxz = -1e9f;
    for (int i = 0; i < nv; i++) {
        minx = fminf(minx, vx[i]), maxx = fmaxf(maxx, vx[i]);
        miny = fminf(miny, vy[i]), maxy = fmaxf(maxy, vy[i]);
        minz = fminf(minz, vz[i]), maxz = fmaxf(maxz, vz[i]);
    }
    for (int i = 0; i < nv; i++) {
        vx[i] -= (minx + maxx) / 2;
        vy[i] -= (miny + maxy) / 2;
        vz[i] -= (minz + maxz) / 2;
    }
}

/* ---- drawing in ui_back ---- */

static float px[MAX_V] UI_PSRAM_BSS, py[MAX_V] UI_PSRAM_BSS, pz[MAX_V] UI_PSRAM_BSS;   /* this frame's projection */
static float ox0[MAX_E] UI_PSRAM_BSS, oy0[MAX_E] UI_PSRAM_BSS, ox1[MAX_E] UI_PSRAM_BSS,
    oy1[MAX_E] UI_PSRAM_BSS;   /* the last frame's edges */
static bool drawn;

static void project(float yaw, float pitch) {
    const float cy = cosf(yaw), sy = sinf(yaw), cp = cosf(pitch), sp = sinf(pitch);
    for (int i = 0; i < nv; i++) {
        const float x = vx[i] * cy + vz[i] * sy, z = -vx[i] * sy + vz[i] * cy;
        const float y = vy[i] * cp - z * sp, d = vy[i] * sp + z * cp;   /* d: towards the viewer */
        const float k = FOCAL / (DIST - d);
        px[i] = CX + x * k;
        py[i] = CY - y * k;
        pz[i] = d;
    }
}

/* coverage a (0..15) of ramp at x, y: a pixel keeps the most it has of
 * either ramp; erasing (a < 0) puts the paper back */
static void plot(int x, int y, uint8_t ramp, int a) {
    if (x < AX0 || x >= AX1 || y < AY0 || y >= AY1) return;
    uint8_t *p = ui_back + y * GFX_W + x;
    if (a < 0) {
        *p = C_PAPER;
        return;
    }
    const int cur = *p >= R_CASE && *p < R_CASE + 48 ? (*p - R_CASE) & 15 : 0;
    if (a > cur) *p = (uint8_t)(ramp + a);
}

/* Wu's line, at most `level` (1..15); level < 0 erases */
static void line(float x0, float y0, float x1, float y1, uint8_t ramp, int level) {
    const bool steep = fabsf(y1 - y0) > fabsf(x1 - x0);
    if (steep) {
        float t = x0; x0 = y0; y0 = t;
        t = x1; x1 = y1; y1 = t;
    }
    if (x0 > x1) {
        float t = x0; x0 = x1; x1 = t;
        t = y0; y0 = y1; y1 = t;
    }
    const float dx = x1 - x0, g = dx > 0.001f ? (y1 - y0) / dx : 0;
    const int xs = (int)floorf(x0 + 0.5f), xe = (int)floorf(x1 + 0.5f);
    float y = y0 + g * ((float)xs - x0);
    for (int x = xs; x <= xe; x++, y += g) {
        const int iy = (int)floorf(y);
        const float f = y - (float)iy;
        const int a1 = level < 0 ? -1 : (int)((1.0f - f) * (float)level + 0.5f), a2 = level < 0 ? -1 : (int)(f * (float)level + 0.5f);
        if (steep) {
            plot(iy, x, ramp, a1);
            plot(iy + 1, x, ramp, a2);
        } else {
            plot(x, iy, ramp, a1);
            plot(x, iy + 1, ramp, a2);
        }
    }
}

/* the box round the model as projected */
typedef struct {
    int x0, y0, x1, y1;
} box_t;

static box_t bounds(void) {
    float x0 = AX1, y0 = AY1, x1 = AX0, y1 = AY0;
    for (int i = 0; i < nv; i++) {
        x0 = fminf(x0, px[i]), x1 = fmaxf(x1, px[i]);
        y0 = fminf(y0, py[i]), y1 = fmaxf(y1, py[i]);
    }
    const box_t b = {(int)fmaxf(x0 - 2, AX0), (int)fmaxf(y0 - 2, AY0), (int)fminf(x1 + 3, AX1), (int)fminf(y1 + 3, AY1)};
    return b;
}

/* the model turned, in ui_back; the box that changed there */
static box_t frame_draw(float yaw, float pitch) {
    static box_t last;
    if (drawn)
        for (int e = 0; e < ne; e++) line(ox0[e], oy0[e], ox1[e], oy1[e], 0, -1);
    project(yaw, pitch);
    for (int e = 0; e < ne; e++) {
        const int a = ea[e], b = eb[e];
        /* nearer edges brighter: 15 at the front, 7 at the back */
        const float d = (pz[a] + pz[b]) * 0.5f;
        int lv = 12 + (int)(d * 0.12f);
        lv = lv < 7 ? 7 : lv > 15 ? 15 : lv;
        line(px[a], py[a], px[b], py[b], eramp[e], lv);
        ox0[e] = px[a], oy0[e] = py[a], ox1[e] = px[b], oy1[e] = py[b];
    }
    const box_t now = bounds(), was = drawn ? last : now;
    last = now;
    drawn = true;
    const box_t b = {now.x0 < was.x0 ? now.x0 : was.x0, now.y0 < was.y0 ? now.y0 : was.y0,
                     now.x1 > was.x1 ? now.x1 : was.x1, now.y1 > was.y1 ? now.y1 : was.y1};
    return b;
}

/* ---- the page ---- */

static void page(const welcome_ctx_t *c) {
    gfx_target(ui_back);
    gfx_fill(0, 0, GFX_W, GFX_H, C_PAPER);
    /* a teletext page's header: FRANK MICRO in double height, its letters
     * in teletext's colours, Fastext's four under it */
    gfx_fill(0, 0, GFX_W, 72, C_BAR);
    static const uint8_t cols[] = {C_STRIPE + 0, C_STRIPE + 1, C_STRIPE + 2, C_STRIPE + 3, C_WHITE};
    const char *t = "FRANK MICRO";
    const int w = pix_width(t, 4), x = GFX_W / 2 - w / 2;
    for (int i = 0; t[i]; i++) {
        const char ch[2] = {t[i], 0};
        const uint8_t col = i < 5 ? C_WHITE : cols[(i - 6) % 4];
        pix_draw_xy(x + i * 6 * 4 + 3, 14 + 3, ch, 4, 6, C_BLACK, NULL, -1);
        pix_draw_xy(x + i * 6 * 4, 14, ch, 4, 6, col, NULL, -1);
    }
    theme_stripe_bar(0, 72, GFX_W, 4);
    pix_draw_xy(GFX_W / 2 - pix_width("BBC MICROCOMPUTER ON THE RP2350", 2) / 2, 388,
                "BBC MICROCOMPUTER ON THE RP2350", 2, 3, C_STRIPE + 3, NULL, -1);
    if (c->notice) pix_draw_center(GFX_W / 2, 420, c->notice, 2, C_STRIPE, NULL, -1);
    char f[96];
    snprintf(f, sizeof f, "v%s  \xC2\xB7  %s  \xC2\xB7  %s", c->version, c->board, c->clocks);
    text_draw_center(&font_small, GFX_W / 2, 446, f, RAMP_CHROME);
    text_level_max(11);
    text_draw_center(&font_small, GFX_W / 2, 466, "\xC2\xA9 2024-2026 Mikhail Matveev, https://rh1.tech", RAMP_CHROME);
    text_level_max(15);
}

bool welcome_run(const welcome_ctx_t *c) {
    theme_load_palette();
    pal_ramp(R_CASE, 0x000000U, 0xFFFFFFU);   /* teletext: white, yellow, red on black */
    pal_ramp(R_KEYS, 0x000000U, 0xFFF020U);
    pal_ramp(R_FKEY, 0x000000U, 0xFF3020U);
    pal_ramp(RAMP_CHROME, 0x000000U, 0xFFFFFFU);   /* the foot's text on the black */
    build();
    page(c);
    ui_show(0);
    ui_present();
    ui_input_flush();
    drawn = false;
    bool done = false;
    uint32_t t = ui_hal_ms();
    for (int f = 0; f < FRAMES && !done;) {
        if (ui_input(NULL)) done = true;
        /* a turn in about six seconds, from the front left; a slow nod */
        const float yaw = -0.6f + (float)f * 0.0175f, pitch = 0.40f + 0.08f * sinf((float)f * 0.02f);
        ui_show(f < 16 ? ui_ease_io(f + 1, 16) : 256);
        const box_t b = frame_draw(yaw, pitch);
        ui_hal_wait_vblank();
        ui_copy_rect(b.x0, b.y0, b.x1 - b.x0, b.y1 - b.y0);
        /* f in 60ths of a second: a slow frame does not slow the turn */
        const uint32_t now = ui_hal_ms(), n = (now - t + 8) * 60 / 1000;
        f += n ? (int)n : 1;
        t = now;
    }
    ui_fade_out(16);
    return done;
}
