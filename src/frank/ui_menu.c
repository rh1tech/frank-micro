/*
 * frank-micro — BBC Micro for RP2350 (b-em port)
 * ui_menu.c — the settings (F12).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * https://github.com/rh1tech/frank-micro
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The siblings' settings (frank-c64's, after frank-amiga's prefs editor): a
 * list of the settings on the left, the chosen one on the right with its
 * choices and what it does, the keys along the bottom, a request before
 * anything that cannot be undone. Drawn as a teletext page (ui_gfx.c).
 */
#include "ui.h"

#include <stdio.h>
#include <string.h>

#include "micro_audio.h"
#include "frank/platform.h"
#include "frank_disc.h"
#include "frank_settings.h"
#include "micro_input.h"
#include "micro_video.h"
#include "pico/stdlib.h"

extern void main_reset(void);
extern void m6502_reset(void);
extern void video_reset(void);
extern void wd1770_reset(void);

/* ---- layout ---- */
#define CRUMB_Y 30
#define LX0 4
#define LX1 166
#define RX0 172
#define RX1 316
#define PY0 40
#define PY1 212
#define ROW_H 11
#define LIST_Y0 (PY0 + 13)
#define LIST_ROWS ((PY1 - LIST_Y0 - 2) / ROW_H)

/* ---- the settings model ---- */

enum { K_SUB, K_INT, K_BOOL, K_RADIO, K_ACTION, K_INFO };

typedef struct node {
    const char *label;
    uint8_t kind;
    int lo, hi;
    const char *const *opts;     /* K_RADIO: one per value lo..hi */
    const struct node *kids;     /* K_SUB */
    int nkids;
    bool (*visible)(void);
    bool (*opt_ok)(int v);       /* K_RADIO: the values this board has, or all */
    int *var;                    /* the setting itself, or get/set */
    int (*get)(void);
    void (*set)(int v);
    void (*run)(void);           /* K_ACTION */
    const char *(*text)(void);   /* K_INFO: the value shown */
    const char *help;
} node_t;

static char status_msg[40];
static bool quit_now;

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static int node_get(const node_t *n) {
    const int v = n->get ? n->get() : n->var ? *n->var : 0;
    return n->kind == K_BOOL ? v != 0 : clampi(v, n->lo, n->hi);
}

static void node_set(const node_t *n, int v) {
    if (n->set) n->set(v);
    else if (n->var) *n->var = v;
}

#define S g_frank_settings

/* ---- the settings ---- */

static int running_model = -1;   /* the model b-em started as */

static void set_model(int v) {
    if (v == S.model) return;
    const int old = S.model;
    S.model = v;
    char q[40];
    snprintf(q, sizeof(q), "Restart as %s?", v == FRANK_MODEL_MASTER ? "Master 128" : "Model B");
    if (ui_confirm("Model", q)) {
        frank_settings_save();
        frank_reboot_clean(false);
    }
    S.model = old;
}
static void set_start_mode(int v) {
    S.start_mode = v;
    frank_settings_apply_live();
    snprintf(status_msg, sizeof(status_msg), "From the next BREAK");
}
static void do_break(void) {
    m6502_reset();
    video_reset();
    wd1770_reset();
    quit_now = true;
}
static void do_hard_reset(void) {
    if (ui_confirm("Reset", "Hard reset the BBC?")) {
        main_reset();
        quit_now = true;
    }
}

static bool has_d0(void) { return frank_disc_name(0) != NULL; }
static bool has_d1(void) { return frank_disc_name(1) != NULL; }
static const char *d_text(int d) {
    static char buf[2][24];
    if (!frank_disc_path(d)) return "empty";
    ui_short_name(buf[d], sizeof(buf[d]), frank_disc_path(d), (RX1 - RX0 - 16) / UI_FONT_W);
    return buf[d];
}
static const char *d0_text(void) { return d_text(0); }
static const char *d1_text(void) { return d_text(1); }
static void do_eject0(void) {
    frank_disc_eject(0);
    S.disk_a[0] = 0;
    snprintf(status_msg, sizeof(status_msg), "Drive 0 is empty");
}
static void do_eject1(void) {
    frank_disc_eject(1);
    S.disk_b[0] = 0;
    snprintf(status_msg, sizeof(status_msg), "Drive 1 is empty");
}
static void do_boot(void) {
    frank_disc_request_boot();
    quit_now = true;
}

static void set_audio(int v) {
    S.audio = v;
    audio_switch(v);
    snprintf(status_msg, sizeof(status_msg), "Now playing: %s", audio_name());
}
static bool audio_ok(int v) { return audio_available(v); }
static void set_volume(int v) { S.volume = v; audio_set_volume(v); }
static void set_sound(int v) { S.sound = v; frank_settings_apply_live(); }
static void set_dac(int v) { S.dac = v; frank_settings_apply_live(); }
static void set_monitor(int v) { S.monitor = v; mv_set_monitor(v); }
static void set_voffset(int v) { S.voffset = v; mv_set_voffset(v); }
static void set_fit(int v) { S.fit = v; mv_set_fit(v != 0); }
static bool manual_fit(void) { return !S.fit; }
static void set_gamepad(int v) { S.gamepad = v; input_set_pad_map(v); }
static void set_caps(int v) { S.caps_ctrl = v; input_set_caps_ctrl(v != 0); }

static const int cpu_mhz[] = {0, 252, 378, 504};
static int index_of(const int *a, int n, int v) {
    for (int i = 0; i < n; i++) if (a[i] == v) return i;
    return 0;
}
static int get_cpu(void) { return index_of(cpu_mhz, 4, S.cpu_mhz); }
static void set_cpu(int v) {
    S.cpu_mhz = cpu_mhz[v];
    snprintf(status_msg, sizeof(status_msg), "Save, then restart");
}
static bool cpu_ok(int v) {
#if FRANK_VIDEO_OUT_COMPOSITE
    return v == 0;
#else
    return cpu_mhz[v] <= FRANK_BOARD_CPU_MHZ;
#endif
}

static void do_save(void) {
    S.disk_a[0] = S.disk_b[0] = 0;
    if (frank_disc_path(0)) snprintf(S.disk_a, sizeof(S.disk_a), "%s", frank_disc_path(0));
    if (frank_disc_path(1)) snprintf(S.disk_b, sizeof(S.disk_b), "%s", frank_disc_path(1));
    const bool ok = frank_settings_save();
    snprintf(status_msg, sizeof(status_msg), ok ? "Saved to the card" : "Card write failed");
    if (ok) ui_notice("Saved", "Settings and discs are in", "/micro/micro.ini");
    else ui_notice("Not saved", "The SD card write failed:", "is the card in, not locked?");
}

static void do_restart(void) {
    if (ui_confirm("Restart", "Restart the board?")) frank_reboot_clean(false);
}

static const char *const model_opts[] = {"BBC Model B", "Master 128"};
static const char *const mode_opts[] = {"MODE 0", "MODE 1", "MODE 2", "MODE 3", "MODE 4", "MODE 5", "MODE 6", "MODE 7"};
static const char *const audio_opts[] = {"Auto", "HDMI", "I2S DAC", "PWM", "Speaker", "Headphones", "DAC HAT"};
static const char *const monitor_opts[] = {"Colour", "Green screen", "Amber"};
static const char *const fit_opts[] = {"Manual", "Auto"};
static const char *const pad_opts[] = {"Off", "Cursors", "Z X : /"};
static const char *const cpu_opts[] = {"Build", "252 MHz", "378 MHz", "504 MHz"};
static const char *const speed_opts[] = {"Unlimited", "Real BBC"};

#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

static const node_t machine_kids[] = {
    {"Model", K_RADIO, 0, 1, .opts = model_opts, .var = &S.model, .set = set_model,
     .help = "Model B: 32K, OS 1.20, Acorn DFS. Master 128: 128K, MOS 3.20. The board restarts."},
    {"Start MODE", K_RADIO, 0, 7, .opts = mode_opts, .var = &S.start_mode, .set = set_start_mode,
     .help = "The screen MODE at power-on and BREAK: the keyboard links on the Model B."},
    {"BREAK", K_ACTION, .run = do_break,
     .help = "The BREAK key: the 6502 restarts, the memory stays. Pause does it too."},
    {"Hard reset", K_ACTION, .run = do_hard_reset,
     .help = "Power off and on: CTRL-BREAK and more. Ctrl+Alt+Del does it too."},
};

static const node_t drive_kids[] = {
    {"Drive 0", K_INFO, .text = d0_text, .help = "The disc in drive 0. F11 chooses one."},
    {"Drive 1", K_INFO, .text = d1_text, .help = "The disc in drive 1. F11 chooses one."},
    {"Boot drive 0", K_ACTION, .visible = has_d0, .run = do_boot,
     .help = "SHIFT-BREAK: run the disc's !BOOT."},
    {"Eject drive 0", K_ACTION, .visible = has_d0, .run = do_eject0, .help = "Take the disc out."},
    {"Eject drive 1", K_ACTION, .visible = has_d1, .run = do_eject1, .help = "Take the disc out."},
    {"Autostart", K_BOOL, .var = &S.autostart,
     .help = "Off: power-on gives BASIC, the discs in the drives. On: drive 0's disc is booted (SHIFT-BREAK)."},
};

static const node_t sound_kids[] = {
    {"Output", K_RADIO, 0, MICRO_AUDIO_COUNT - 1, .opts = audio_opts, .opt_ok = audio_ok, .var = &S.audio,
     .set = set_audio,
     .help = "Where the sound goes. Auto: the board's DAC or PWM. Changes at once."},
    {"Volume", K_INT, 0, 10, .var = &S.volume, .set = set_volume,
     .help = "Everything the BBC plays. Left and Right to adjust."},
    {"Sound chip", K_BOOL, .var = &S.sound, .set = set_sound,
     .help = "The SN76489: the BBC's three tones and noise."},
    {"Printer DAC", K_BOOL, .var = &S.dac, .set = set_dac,
     .help = "Sampled sound some games play through a DAC on the user port."},
};

static const node_t display_kids[] = {
    {"Monitor", K_RADIO, 0, 2, .opts = monitor_opts, .var = &S.monitor, .set = set_monitor,
     .help = "A colour TV, or the green or amber monitors schools had."},
    {"Fit", K_RADIO, 0, 1, .opts = fit_opts, .var = &S.fit, .set = set_fit,
     .help = "Auto: the lines the BBC displays, centred, all of them shown. Manual: 240 of the 256 lines, as Position says."},
    {"Position", K_INT, 0, 16, .visible = manual_fit, .var = &S.voffset, .set = set_voffset,
     .help = "Manual fit: which 240 of the 256 lines. 8 centres the picture."},
};

static const node_t input_kids[] = {
    {"Gamepad", K_RADIO, 0, MICRO_PAD_COUNT - 1, .opts = pad_opts, .var = &S.gamepad, .set = set_gamepad,
     .help = "The pad's keys. Z X : / are what most BBC games use; fire is RETURN and SPACE."},
    {"A/S as CAPS", K_BOOL, .var = &S.caps_ctrl, .set = set_caps,
     .help = "A is CAPS LOCK and S is CTRL, where the BBC had them."},
};

static const node_t system_kids[] = {
    {"CPU clock", K_RADIO, 0, 3, .opts = cpu_opts, .opt_ok = cpu_ok, .get = get_cpu, .set = set_cpu,
     .help = "From the next start. If it fails to start, the build's comes back by itself."},
    {"Speed", K_RADIO, 0, 1, .opts = speed_opts, .var = &S.limit_speed,
     .help = "Real: a 2 MHz BBC. Unlimited: as fast as the RP2350 goes, without sound."},
    {"Restart board", K_ACTION, .run = do_restart,
     .help = "Reboot the RP2350 (a clean restart)."},
};

static const node_t root_kids[] = {
    {"Machine", K_SUB, .kids = machine_kids, .nkids = COUNT(machine_kids)},
    {"Drives", K_SUB, .kids = drive_kids, .nkids = COUNT(drive_kids)},
    {"Sound", K_SUB, .kids = sound_kids, .nkids = COUNT(sound_kids)},
    {"Display", K_SUB, .kids = display_kids, .nkids = COUNT(display_kids)},
    {"Input", K_SUB, .kids = input_kids, .nkids = COUNT(input_kids)},
    {"System", K_SUB, .kids = system_kids, .nkids = COUNT(system_kids)},
    {"Save settings", K_ACTION, .run = do_save,
     .help = "Write the settings and the discs in the drives to /micro/micro.ini."},
    {"Reset BBC", K_ACTION, .run = do_hard_reset,
     .help = "A hard reset of the emulated machine."},
};

static const node_t root = {"Settings", K_SUB, .kids = root_kids, .nkids = COUNT(root_kids)};

#define MAX_ROWS 16

static int rows_of(const node_t *n, const node_t **out) {
    int c = 0;
    for (int i = 0; i < n->nkids && c < MAX_ROWS; i++)
        if (!n->kids[i].visible || n->kids[i].visible()) out[c++] = &n->kids[i];
    return c;
}

static void value_text(const node_t *n, char *buf, size_t len) {
    buf[0] = 0;
    switch (n->kind) {
    case K_INT: snprintf(buf, len, "%d", node_get(n)); break;
    case K_BOOL: snprintf(buf, len, "%s", node_get(n) ? "On" : "Off"); break;
    case K_RADIO: snprintf(buf, len, "%s", n->opts[node_get(n) - n->lo]); break;
    case K_SUB: snprintf(buf, len, ">"); break;
    case K_INFO: snprintf(buf, len, "%s", n->text()); break;
    default: break;
    }
}

/* ---- navigation state ---- */

#define MAX_DEPTH 4
static const node_t *stack[MAX_DEPTH];
static int sel_stack[MAX_DEPTH], top_stack[MAX_DEPTH];
static int depth;

/* ---- drawing ---- */

/* words, wrapped to the width; returns the next y */
static int wrap_text(int x, int y, int x1, int y1, const char *s, uint8_t c) {
    const int cols = (x1 - x) / UI_FONT_W;
    char line[48];
    while (s && *s && y + UI_FONT_H <= y1) {
        while (*s == ' ') s++;
        int n = (int)strlen(s), cut = n;
        if (n > cols) {
            cut = cols;
            while (cut > 0 && s[cut] != ' ') cut--;
            if (cut == 0) cut = cols;
        }
        snprintf(line, sizeof(line), "%.*s", cut, s);
        ui_text(x, y, line, c);
        s += cut;
        y += 10;
    }
    return y;
}

static void draw_right(const node_t *n) {
    char buf[40];
    ui_panel(RX0, PY0, RX1, PY1, n->label, U_YELLOW, true);
    const int ix = RX0 + 8, ix1 = RX1 - 8;
    int y = PY0 + 18;

    switch (n->kind) {
    case K_INT: {
        /* the value, double height, and a row of separated blocks */
        const int v = node_get(n);
        snprintf(buf, sizeof(buf), "%d", v);
        ui_text_big((RX0 + RX1) / 2 - ui_text_w(buf), y, buf, U_YELLOW);
        y += 22;
        const int count = n->hi - n->lo + 1;
        const int bw = (ix1 - ix) / count;
        const int x0 = ix + ((ix1 - ix) - bw * count) / 2;
        for (int i = 0; i < count; i++)
            ui_sep_block(x0 + i * bw, y, bw, 10, n->lo + i <= v ? (i == count - 1 ? U_RED : U_GREEN) : U_DKGREY);
        y += 14;
        snprintf(buf, sizeof(buf), "%d", n->lo);
        ui_text(x0, y, buf, U_GREY);
        snprintf(buf, sizeof(buf), "%d", n->hi);
        ui_text_right(x0 + bw * count, y, buf, U_GREY);
        y += 16;
        break;
    }
    case K_BOOL:
    case K_RADIO: {
        static const char *const bool_opts[] = {"Off", "On"};
        const char *const *opts = n->kind == K_BOOL ? bool_opts : n->opts;
        const int lo = n->kind == K_BOOL ? 0 : n->lo;
        const int count = n->kind == K_BOOL ? 2 : n->hi - n->lo + 1;
        const int v = node_get(n);
        for (int i = 0; i < count; i++) {
            if (n->kind == K_RADIO && n->opt_ok && !n->opt_ok(lo + i)) continue;
            const bool on = v == lo + i;
            if (on) {
                ui_fill(ix - 2, y - 1, ix1 - ix + 4, 10, U_YELLOW);
                ui_text(ix, y, ">", U_BLACK);
                ui_text(ix + 12, y, opts[i], U_BLACK);
            } else {
                ui_text(ix + 12, y, opts[i], U_WHITE);
            }
            y += 11;
        }
        y += 6;
        break;
    }
    case K_SUB: {
        const node_t *rows[MAX_ROWS];
        const int c = rows_of(n, rows);
        const int cols = (ix1 - ix) / UI_FONT_W;
        for (int i = 0; i < c && y + 8 < PY1 - 4; i++, y += 11) {
            value_text(rows[i], buf, sizeof(buf));
            const bool has_value = rows[i]->kind != K_ACTION && rows[i]->kind != K_SUB;
            int llen = (int)strlen(rows[i]->label);
            int vlen = has_value ? (int)strlen(buf) : 0;
            /* the value keeps what it can, the label the rest */
            if (has_value && vlen > cols - 6) vlen = cols - 6;
            if (llen > cols - (vlen ? vlen + 1 : 0)) llen = cols - (vlen ? vlen + 1 : 0);
            ui_text_n(ix, y, rows[i]->label, llen, U_WHITE);
            if (vlen) {
                buf[vlen] = 0;
                ui_text_right(ix1, y, buf, U_YELLOW);
            }
        }
        y += 6;
        break;
    }
    case K_INFO:
        ui_text_n(ix, y, n->text(), (ix1 - ix) / UI_FONT_W, U_YELLOW);
        y += 16;
        break;
    case K_ACTION: {
        const int w = ui_text_w(n->label) + 24;
        const int x = (RX0 + RX1 - w) / 2;
        ui_fill(x, y, w, 14, U_GREEN);
        ui_text_center(x, x + w, y + 3, n->label, U_BLACK);
        y += 24;
        break;
    }
    }
    wrap_text(ix, y, ix1, PY1 - 4, n->help, U_CYAN);
}

static void draw(void) {
    const node_t *cur = stack[depth];
    const node_t *rows[MAX_ROWS];
    const int c = rows_of(cur, rows);
    int *sel = &sel_stack[depth], *top = &top_stack[depth];
    if (*sel >= c) *sel = c - 1;
    if (*sel < 0) *sel = 0;
    if (*sel < *top) *top = *sel;
    if (*sel >= *top + LIST_ROWS) *top = *sel - LIST_ROWS + 1;

    ui_page("P112", "SETTINGS");

    /* the breadcrumb: the levels above dim */
    int x = LX0 + 4;
    for (int i = 0; i <= depth; i++) {
        if (i) x = ui_text(x, CRUMB_Y, " > ", U_GREY);
        x = ui_text(x, CRUMB_Y, stack[i]->label, i == depth ? U_WHITE : U_GREY);
    }

    ui_panel(LX0, PY0, LX1, PY1, depth ? cur->label : "Menu", U_CYAN, true);
    char buf[24];
    for (int r = 0; r < LIST_ROWS && *top + r < c; r++) {
        const int i = *top + r;
        const int y = LIST_Y0 + r * ROW_H;
        const bool s = i == *sel;
        if (s) ui_fill(LX0 + 2, y - 1, LX1 - LX0 - 4, ROW_H, U_CYAN);
        const node_t *n = rows[i];
        /* the value keeps its room, the label takes the rest */
        const int cols = (LX1 - 6 - (LX0 + 6)) / UI_FONT_W;
        value_text(n, buf, sizeof(buf));
        if (n->kind == K_SUB) strcpy(buf, ">");
        if (n->kind == K_INFO) buf[0] = 0;   /* shown on the right */
        int vlen = (int)strlen(buf);
        if (vlen > cols - 4) vlen = cols - 4;
        buf[vlen] = 0;
        ui_text_n(LX0 + 6, y + 1, n->label, vlen ? cols - vlen - 1 : cols, s ? U_BLACK : U_WHITE);
        if (vlen) ui_text_right(LX1 - 6, y + 1, buf, n->kind == K_SUB ? (s ? U_BLACK : U_CYAN) : s ? U_BLUE : U_YELLOW);
    }
    if (c > LIST_ROWS) {
        const int h = PY1 - LIST_Y0 - 2;
        const int th = h * LIST_ROWS / c, ty = LIST_Y0 + (h - th) * *top / (c - LIST_ROWS);
        ui_fill(LX1 - 3, LIST_Y0, 1, h, U_DKGREY);
        ui_fill(LX1 - 3, ty, 1, th, U_CYAN);
    }
    if (!c) return;
    const node_t *n = rows[*sel];
    draw_right(n);

    const char *green = n->kind == K_SUB ? "Ret Open" : n->kind == K_ACTION ? "Ret Run" : NULL;
    const char *yellow = (n->kind == K_INT || n->kind == K_BOOL || n->kind == K_RADIO) ? "<> Change" : NULL;
    ui_fastext(depth ? "Esc Back" : "Esc Close", green, yellow, "F12 Close");
    if (status_msg[0]) ui_footer(status_msg, U_YELLOW);
    else ui_footer("Up/Down move, a letter jumps to it", U_GREY);
}

/* ---- the session ---- */

static void adjust(const node_t *n, int dir) {
    const int v = node_get(n);
    if (n->kind == K_INT) {
        const int nv = clampi(v + dir, n->lo, n->hi);
        if (nv != v) node_set(n, nv);
    } else if (n->kind == K_BOOL) {
        node_set(n, !v);
    } else if (n->kind == K_RADIO) {
        const int span = n->hi - n->lo + 1;
        if (span <= 1) return;
        int nv = v;
        for (int k = 0; k < span; k++) {   /* the next value the board has */
            nv = n->lo + ((nv - n->lo + dir) % span + span) % span;
            if (!n->opt_ok || n->opt_ok(nv)) break;
        }
        if (nv != v) node_set(n, nv);
    }
}

/* returns false when the window should close */
static bool handle_key(int k) {
    const node_t *cur = stack[depth];
    const node_t *rows[MAX_ROWS];
    const int c = rows_of(cur, rows);
    int *sel = &sel_stack[depth];
    status_msg[0] = 0;
    if (!c) {
        if (k == UIK_ESCAPE || k == UIK_F12) return false;
        if (depth) depth--;
        return true;
    }
    const node_t *n = rows[*sel];

    switch (k) {
    case UIK_F12:
        return false;
    case UIK_ESCAPE:
    case UIK_BACKSPACE:
        if (depth == 0) return false;
        depth--;
        break;
    case UIK_UP: *sel = (*sel + c - 1) % c; break;
    case UIK_DOWN: *sel = (*sel + 1) % c; break;
    case UIK_PGUP: *sel = *sel > LIST_ROWS ? *sel - LIST_ROWS : 0; break;
    case UIK_PGDN: *sel = *sel + LIST_ROWS < c ? *sel + LIST_ROWS : c - 1; break;
    case UIK_HOME: *sel = 0; break;
    case UIK_END: *sel = c - 1; break;
    case UIK_LEFT:
        if (n->kind == K_INT || n->kind == K_BOOL || n->kind == K_RADIO) adjust(n, -1);
        else if (depth > 0) depth--;
        break;
    case UIK_RIGHT:
    case UIK_ENTER:
    case UIK_KP_ENTER:
        if (n->kind == K_SUB && depth + 1 < MAX_DEPTH) {
            stack[++depth] = n;
            sel_stack[depth] = top_stack[depth] = 0;
        } else if (n->kind == K_ACTION) {
            if (k != UIK_RIGHT) n->run();
        } else if (n->kind == K_INT || n->kind == K_BOOL || n->kind == K_RADIO) {
            if (n->kind != K_INT || k == UIK_RIGHT) adjust(n, +1);
        }
        break;
    default: {
        /* a letter jumps to the next row starting with it */
        const char ch = ui_key_char(k);
        if (ch >= 'a' && ch <= 'z') {
            for (int i = 1; i <= c; i++) {
                const int j = (*sel + i) % c;
                char f = rows[j]->label[0];
                if (f >= 'A' && f <= 'Z') f = (char)(f - 'A' + 'a');
                if (f == ch) { *sel = j; break; }
            }
        }
        break;
    }
    }
    return !quit_now;
}

void ui_menu_run(void) {
    if (running_model < 0) running_model = S.model;
    input_set_ui_mode(true);
    quit_now = false;
    status_msg[0] = 0;
    depth = 0;
    stack[0] = &root;
    sel_stack[0] = top_stack[0] = 0;
    ui_key_flush();
    ui_begin();
    for (;;) {
        frank_crumb(4, (uint32_t)depth);
        draw();
        ui_present();
        if (!handle_key(ui_key(-1))) break;
    }
    ui_end();
    input_set_ui_mode(false);
}
