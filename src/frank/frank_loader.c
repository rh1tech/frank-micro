/*
 * frank-micro — BBC Micro for RP2350 (b-em port)
 * frank_loader.c — the SD card's directories, as the file browser lists them.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * https://github.com/rh1tech/frank-micro
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "frank_loader.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ff.h"
#include "frank_disc.h"
#include "frank_settings.h"

frank_disk_entry_t g_frank_disk_entries[FRANK_DISK_MAX_ENTRIES];
int g_frank_disk_entry_count = 0;
char g_frank_disk_dir[FRANK_DISK_PATH_LEN] = MICRO_DISK_DIR;

static const char *ext_of(const char *name) {
    const char *dot = strrchr(name, '.');
    return dot && dot != name ? dot + 1 : "";
}

static bool ext_is(const char *name, const char *ext) {
    return strcasecmp(ext_of(name), ext) == 0;
}

bool frank_is_disk_file(const char *name) {
    return ext_is(name, "ssd") || ext_is(name, "dsd") || ext_is(name, "adf") || ext_is(name, "adl") ||
           ext_is(name, "adm") || ext_is(name, "img");
}

const char *frank_disk_type_name(const frank_disk_entry_t *e) {
    if (e->is_dir) return "DIR";
    const char *x = ext_of(e->name);
    if (!strcasecmp(x, "ssd")) return "SSD";
    if (!strcasecmp(x, "dsd")) return "DSD";
    if (!strcasecmp(x, "img")) return "IMG";
    return "ADFS";
}

static int cmp_entry(const void *pa, const void *pb) {
    const frank_disk_entry_t *a = pa, *b = pb;
    if (a->is_dir != b->is_dir) return a->is_dir ? -1 : 1;
    return strcasecmp(a->name, b->name);
}

int frank_disk_scan(const char *path) {
    char want[FRANK_DISK_PATH_LEN];
    snprintf(want, sizeof(want), "%s", path ? path : g_frank_disk_dir);
    FFDIR dir;
    if (f_opendir(&dir, want) != FR_OK) return -1;
    snprintf(g_frank_disk_dir, sizeof(g_frank_disk_dir), "%s", want);
    g_frank_disk_entry_count = 0;
    FILINFO fi;
    while (g_frank_disk_entry_count < FRANK_DISK_MAX_ENTRIES) {
        if (f_readdir(&dir, &fi) != FR_OK || fi.fname[0] == 0) break;
        if (fi.fname[0] == '.') continue;
        if (fi.fattrib & (AM_HID | AM_SYS)) continue;
        const bool is_dir = (fi.fattrib & AM_DIR) != 0;
        if (!is_dir && !frank_is_disk_file(fi.fname)) continue;
        const size_t n = strlen(fi.fname);
        if (n >= FRANK_DISK_FILENAME_LEN) continue;
        frank_disk_entry_t *e = &g_frank_disk_entries[g_frank_disk_entry_count++];
        memcpy(e->name, fi.fname, n + 1);
        e->size = (uint32_t)fi.fsize;
        e->is_dir = is_dir;
    }
    f_closedir(&dir);
    qsort(g_frank_disk_entries, (size_t)g_frank_disk_entry_count, sizeof(g_frank_disk_entries[0]), cmp_entry);
    return g_frank_disk_entry_count;
}

void frank_disk_entry_path(int idx, char *buf, size_t sz) {
    if (idx < 0 || idx >= g_frank_disk_entry_count) {
        if (sz) buf[0] = 0;
        return;
    }
    const char *name = g_frank_disk_entries[idx].name;
    if (!strcmp(g_frank_disk_dir, "/")) snprintf(buf, sz, "/%s", name);
    else snprintf(buf, sz, "%s/%s", g_frank_disk_dir, name);
}

int frank_disk_delete(int idx) {
    char path[FRANK_DISK_PATH_LEN + FRANK_DISK_FILENAME_LEN];
    frank_disk_entry_path(idx, path, sizeof(path));
    if (!path[0] || g_frank_disk_entries[idx].is_dir) return -1;
    /* a mounted disc first out of its drive */
    for (int d = 0; d < 2; d++) {
        const char *p = frank_disc_path(d);
        if (p && !strcmp(p, path)) frank_disc_eject(d);
    }
    return f_unlink(path) == FR_OK ? 0 : -1;
}

void frank_disk_autoload(void) {
    FILINFO fi;
    if (g_frank_settings.disk_a[0]) frank_disc_mount(0, g_frank_settings.disk_a);
    if (g_frank_settings.disk_b[0]) frank_disc_mount(1, g_frank_settings.disk_b);
    /* the well-known names */
    static const char *const paths[2] = {MICRO_DISK_DIR "/drivea.ssd", MICRO_DISK_DIR "/driveb.ssd"};
    for (int d = 0; d < 2; ++d) {
        if (frank_disc_name(d)) continue;
        if (f_stat(paths[d], &fi) == FR_OK) frank_disc_mount(d, paths[d]);
    }
}
