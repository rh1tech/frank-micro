/*
 * frank-micro — BBC Micro for RP2350 (b-em port)
 * ui_files.c — the file browser (F11): disc images on the SD card.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * https://github.com/rh1tech/frank-micro
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The siblings' browser (frank-c64's list, frank-apple's drives beside it)
 * as a teletext page: the directory's disc images and directories on the
 * left, the two drives on the right. Enter on a directory opens it; on a
 * disc it goes into the target drive, and drive 0's is booted (SHIFT-BREAK);
 * M mounts without booting; 0 and 1 choose the target drive, E empties it;
 * Backspace goes up; Delete deletes, after a request; Esc or F11 closes. The
 * directory and the discs are kept in micro.ini.
 */
#include "ui.h"

#include <stdio.h>
#include <string.h>

#include "frank/platform.h"
#include "frank_disc.h"
#include "frank_loader.h"
#include "frank_settings.h"
#include "micro_input.h"

/* ---- layout ---- */
#define PATH_Y 30
#define LX0 4
#define LX1 222
#define RX0 228
#define RX1 316
#define PY0 40
#define PY1 212
#define ROW_H 11
#define LIST_Y0 (PY0 + 13)
#define LIST_ROWS ((PY1 - LIST_Y0 - 2) / ROW_H)

static int sel, top;
static int target;   /* the drive Enter and M put a disc in */
static char status_msg[40];
static bool changed;

static bool has_parent(void) {
    return strcmp(g_frank_disk_dir, "/") != 0;
}

static int row_count(void) {
    return g_frank_disk_entry_count + (has_parent() ? 1 : 0);
}

/* the entry a row stands for, NULL for ".." */
static const frank_disk_entry_t *row_entry(int row) {
    const int base = has_parent() ? 1 : 0;
    return row < base ? NULL : &g_frank_disk_entries[row - base];
}

static int row_index(int row) {
    return row - (has_parent() ? 1 : 0);
}

static void rescan(const char *path) {
    if (frank_disk_scan(path) < 0 && frank_disk_scan(MICRO_DISK_DIR) < 0) frank_disk_scan("/");
    sel = top = 0;
    if (strcmp(g_frank_settings.dir, g_frank_disk_dir)) changed = true;
    snprintf(g_frank_settings.dir, sizeof(g_frank_settings.dir), "%s", g_frank_disk_dir);
}

static void enter_dir(const char *name) {
    char path[FRANK_DISK_PATH_LEN + FRANK_DISK_FILENAME_LEN];
    if (!strcmp(g_frank_disk_dir, "/")) snprintf(path, sizeof(path), "/%s", name);
    else snprintf(path, sizeof(path), "%s/%s", g_frank_disk_dir, name);
    rescan(path);
}

static void parent_dir(void) {
    char path[FRANK_DISK_PATH_LEN];
    snprintf(path, sizeof(path), "%s", g_frank_disk_dir);
    char *p = strrchr(path, '/');
    char leaf[FRANK_DISK_FILENAME_LEN];
    snprintf(leaf, sizeof(leaf), "%s", p ? p + 1 : path);
    if (p && p != path) *p = 0;
    else strcpy(path, "/");
    rescan(path);
    /* the cursor on the directory we came out of */
    for (int i = 0; i < row_count(); i++) {
        const frank_disk_entry_t *e = row_entry(i);
        if (e && e->is_dir && !strcmp(e->name, leaf)) { sel = i; break; }
    }
}

static void size_text(uint32_t size, char *buf, size_t len) {
    if (size >= 1024 * 1024) snprintf(buf, len, "%lu.%luM", (unsigned long)(size >> 20), (unsigned long)((size >> 10) % 1024 * 10 / 1024));
    else if (size >= 1024) snprintf(buf, len, "%luK", (unsigned long)(size >> 10));
    else snprintf(buf, len, "%luB", (unsigned long)size);
}

static void drive_box(int y, int d) {
    const bool t = d == target;
    char buf[16];
    snprintf(buf, sizeof(buf), "Drive %d", d);
    if (t) ui_fill(RX0 + 2, y - 1, RX1 - RX0 - 4, 10, U_YELLOW);
    ui_text(RX0 + 6, y, buf, t ? U_BLACK : U_WHITE);
    if (t) ui_text_right(RX1 - 6, y, "<", U_BLACK);
    const char *path = frank_disc_path(d);
    char name[24];
    ui_short_name(name, sizeof(name), path ? path : "", (RX1 - RX0 - 12) / UI_FONT_W);
    ui_text(RX0 + 6, y + 11, path ? name : "empty", path ? U_GREEN : U_GREY);
}

static void draw(void) {
    const int n = row_count();
    if (sel >= n) sel = n ? n - 1 : 0;
    if (sel < top) top = sel;
    if (sel >= top + LIST_ROWS) top = sel - LIST_ROWS + 1;

    ui_page("P150", "DISCS");

    /* the path, its left end cut when it does not fit */
    const int fit = (UI_W - 16) / UI_FONT_W;
    const int len = (int)strlen(g_frank_disk_dir);
    if (len > fit) {
        const int x = ui_text(8, PATH_Y, "...", U_GREY);
        ui_text(x, PATH_Y, g_frank_disk_dir + len - (fit - 3), U_WHITE);
    } else {
        ui_text(8, PATH_Y, g_frank_disk_dir, U_WHITE);
    }

    ui_panel(LX0, PY0, LX1, PY1, "Disc images", U_CYAN, true);
    const int name_chars = (LX1 - LX0 - 12) / UI_FONT_W - 5;
    if (!n) {
        ui_text(LX0 + 6, LIST_Y0 + 2, "No disc images here", U_GREY);
        ui_text(LX0 + 6, LIST_Y0 + 14, "(.ssd .dsd .adf .adl)", U_GREY);
    }
    for (int r = 0; r < LIST_ROWS && top + r < n; r++) {
        const int i = top + r;
        const int y = LIST_Y0 + r * ROW_H;
        const bool s = i == sel;
        if (s) ui_fill(LX0 + 2, y - 1, LX1 - LX0 - 4, ROW_H, U_CYAN);
        const frank_disk_entry_t *e = row_entry(i);
        if (!e) {
            ui_text(LX0 + 6, y + 1, "..", s ? U_BLACK : U_WHITE);
            ui_text_right(LX1 - 8, y + 1, "UP", s ? U_BLUE : U_GREY);
            continue;
        }
        char shown[FRANK_DISK_FILENAME_LEN];
        snprintf(shown, sizeof(shown), "%s", e->name);
        char *dot = e->is_dir ? NULL : strrchr(shown, '.');
        if (dot && dot != shown) *dot = 0;
        ui_text_n(LX0 + 6, y + 1, shown, name_chars, s ? U_BLACK : e->is_dir ? U_YELLOW : U_WHITE);
        ui_text_right(LX1 - 8, y + 1, frank_disk_type_name(e), s ? U_BLUE : e->is_dir ? U_YELLOW : U_GREY);
    }
    if (n > LIST_ROWS) {
        const int h = PY1 - LIST_Y0 - 2;
        const int th = h * LIST_ROWS / n, ty = LIST_Y0 + (h - th) * top / (n - LIST_ROWS);
        ui_fill(LX1 - 3, LIST_Y0, 1, h, U_DKGREY);
        ui_fill(LX1 - 3, ty, 1, th, U_CYAN);
    }

    /* the drives, and the chosen file */
    ui_panel(RX0, PY0, RX1, PY1, "Drives", U_YELLOW, true);
    drive_box(LIST_Y0 + 2, 0);
    drive_box(LIST_Y0 + 32, 1);
    ui_fill(RX0 + 4, LIST_Y0 + 62, RX1 - RX0 - 8, 1, U_DKGREY);
    char buf[40];
    snprintf(buf, sizeof(buf), "%d item%s", g_frank_disk_entry_count, g_frank_disk_entry_count == 1 ? "" : "s");
    ui_text(RX0 + 6, LIST_Y0 + 70, buf, U_GREY);
    const frank_disk_entry_t *e = n ? row_entry(sel) : NULL;
    if (e && !e->is_dir) {
        ui_text(RX0 + 6, LIST_Y0 + 84, frank_disk_type_name(e), U_CYAN);
        size_text(e->size, buf, sizeof(buf));
        ui_text_right(RX1 - 6, LIST_Y0 + 84, buf, U_WHITE);
    }
    ui_text(RX0 + 6, PY1 - 46, "0 1 target", U_GREY);
    ui_text(RX0 + 6, PY1 - 35, "E   eject", U_GREY);
    ui_text(RX0 + 6, PY1 - 24, "Del delete", U_GREY);
    ui_text(RX0 + 6, PY1 - 13, "Bksp up", U_GREY);

    const char *green = !e ? "Ret Up" : e->is_dir ? "Ret Open" : target == 0 ? "Ret Boot" : "Ret Load";
    ui_fastext("Esc Close", n ? green : NULL, e && !e->is_dir ? "M Mount" : NULL, "Tab Drive");
    if (status_msg[0]) ui_footer(status_msg, U_YELLOW);
    else ui_footer("A letter jumps to the name", U_GREY);
}

static void remember(int d) {
    char *dst = d ? g_frank_settings.disk_b : g_frank_settings.disk_a;
    const char *p = frank_disc_path(d);
    snprintf(dst, sizeof(g_frank_settings.disk_a), "%s", p ? p : "");
    changed = true;
}

/* returns false when the window should close */
static bool handle_key(int k) {
    const int n = row_count();
    status_msg[0] = 0;
    switch (k) {
    case UIK_ESCAPE:
    case UIK_F11:
        return false;
    case UIK_UP: if (n) sel = (sel + n - 1) % n; break;
    case UIK_DOWN: if (n) sel = (sel + 1) % n; break;
    case UIK_PGUP: sel = sel > LIST_ROWS ? sel - LIST_ROWS : 0; break;
    case UIK_PGDN: sel = sel + LIST_ROWS < n ? sel + LIST_ROWS : (n ? n - 1 : 0); break;
    case UIK_HOME: sel = 0; break;
    case UIK_END: sel = n ? n - 1 : 0; break;
    case UIK_TAB: target ^= 1; break;
    case UIK_BACKSPACE:
    case UIK_LEFT:
        if (has_parent()) parent_dir();
        break;
    case UIK_ENTER:
    case UIK_KP_ENTER:
    case UIK_RIGHT: {
        if (!n) break;
        const frank_disk_entry_t *e = row_entry(sel);
        if (!e) { parent_dir(); break; }
        if (e->is_dir) { enter_dir(e->name); break; }
        if (k == UIK_RIGHT) break;
        char path[FRANK_DISK_PATH_LEN + FRANK_DISK_FILENAME_LEN];
        frank_disk_entry_path(row_index(sel), path, sizeof(path));
        if (frank_disc_mount(target, path) != 0) {
            snprintf(status_msg, sizeof(status_msg), "Cannot read %.24s", e->name);
            break;
        }
        remember(target);
        if (target == 0) frank_disc_request_boot();
        return false;
    }
    case UIK_DELETE: {
        const frank_disk_entry_t *e = n ? row_entry(sel) : NULL;
        if (!e || e->is_dir) break;
        char q[40];
        snprintf(q, sizeof(q), "Delete %.22s?", e->name);
        if (ui_confirm("Delete", q)) {
            if (frank_disk_delete(row_index(sel)) == 0) {
                frank_disk_scan(NULL);
                snprintf(status_msg, sizeof(status_msg), "Deleted");
            } else {
                snprintf(status_msg, sizeof(status_msg), "Delete failed: card locked?");
            }
        }
        break;
    }
    default: {
        const char c = ui_key_char(k);
        if (c == '0' || c == '1') { target = c - '0'; break; }
        if (c == 'e') {
            frank_disc_eject(target);
            remember(target);
            snprintf(status_msg, sizeof(status_msg), "Drive %d is empty", target);
            break;
        }
        if (c == 'm') {   /* mount only */
            const frank_disk_entry_t *e = n ? row_entry(sel) : NULL;
            if (!e || e->is_dir) break;
            char path[FRANK_DISK_PATH_LEN + FRANK_DISK_FILENAME_LEN];
            frank_disk_entry_path(row_index(sel), path, sizeof(path));
            if (frank_disc_mount(target, path) == 0) {
                remember(target);
                snprintf(status_msg, sizeof(status_msg), "Drive %d: %.24s", target, e->name);
            } else {
                snprintf(status_msg, sizeof(status_msg), "Cannot read %.24s", e->name);
            }
            break;
        }
        /* a letter or digit jumps to the next name starting with it */
        if (c) {
            for (int i = 1; i <= n; i++) {
                const int j = (sel + i) % n;
                const frank_disk_entry_t *e = row_entry(j);
                if (!e) continue;
                char f = e->name[0];
                if (f >= 'A' && f <= 'Z') f = (char)(f - 'A' + 'a');
                if (f == c) { sel = j; break; }
            }
        }
        break;
    }
    }
    return true;
}

void ui_files_run(void) {
    input_set_ui_mode(true);
    status_msg[0] = 0;
    changed = false;
    if (frank_disk_scan(g_frank_settings.dir) < 0) rescan(MICRO_DISK_DIR);
    if (sel >= row_count()) sel = 0;
    ui_key_flush();
    ui_begin();
    for (;;) {
        frank_crumb(3, (uint32_t)sel);
        draw();
        ui_present();
        if (!handle_key(ui_key(-1))) break;
    }
    ui_end();
    input_set_ui_mode(false);
    if (changed) frank_settings_save();
}
