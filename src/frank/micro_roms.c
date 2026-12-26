/*
 * frank-micro — the BBC's ROMs from the SD card (micro_roms.h)
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "micro_roms.h"

#include <stdio.h>
#include <string.h>

#include "ff.h"
#include "frank/platform.h"
#include "frank_settings.h"

#define BANK 0x4000u

static struct {
    const char *name;      /* b-em's */
    const char *files;     /* in MICRO_ROMS_DIR, the first there is */
    unsigned size;
    uint8_t *data;
    bool ok;
} roms[] = {
    {"os12", "os12.rom|os12|os-1.2.rom|os12.bin", BANK, NULL, false},
    {"basic2", "basic2.rom|basic.rom|basic2|basic2.bin", BANK, NULL, false},
    {"dfs226", "dfs226.rom|DFS226|dfs.rom|dfs226.bin", BANK, NULL, false},
    {"mos320", "mos320.rom|mos320|mos320.bin", 8 * BANK, NULL, false},
};
enum { OS12, BASIC2, DFS226, MOS320 };

/* the first of the names (separated by '|') that is n bytes long, in dir */
static bool read_rom(const char *dir, const char *names, uint8_t *to, unsigned n) {
    char path[96];
    while (*names) {
        const char *end = strchr(names, '|');
        const int len = end ? (int)(end - names) : (int)strlen(names);
        snprintf(path, sizeof path, "%s/%.*s", dir, len, names);
        names += end ? len + 1 : len;
        FIL f;
        if (f_open(&f, path, FA_READ) != FR_OK) continue;
        UINT got = 0;
        const bool ok = f_size(&f) == n && f_read(&f, to, n, &got) == FR_OK && got == n;
        if (!ok) printf("roms: %s: %lu bytes, not %u: left alone\n", path, (unsigned long)f_size(&f), n);
        f_close(&f);
        if (ok) {
            printf("roms: %s\n", path);
            return true;
        }
    }
    return false;
}

/* The Master's 128 KB in its eight 16 KB parts: the MOS, then banks 9 to 15 */
static bool read_mos320_parts(uint8_t *to) {
    static const char *const part[8] = {"mos.rom", "dfs.rom", "viewsht.rom", "edit.rom", "basic4.rom", "adfs.rom", "view.rom", "terminal.rom"};
    for (int i = 0; i < 8; i++)
        if (!read_rom(MICRO_ROMS_DIR "/mos3.20", part[i], to + i * BANK, BANK)) return false;
    return true;
}

static bool load(int i) {
    if (roms[i].ok) return true;
    if (!roms[i].data) {
        /* PSRAM behind the cache, as the flash was; a board without it: SRAM */
        roms[i].data = frank_psram_malloc(roms[i].size);
        if (!roms[i].data) roms[i].data = frank_sram_malloc(roms[i].size);
        if (!roms[i].data) {
            printf("roms: no memory for %s\n", roms[i].name);
            return false;
        }
    }
    roms[i].ok = read_rom(MICRO_ROMS_DIR, roms[i].files, roms[i].data, roms[i].size) ||
                 (i == MOS320 && read_mos320_parts(roms[i].data));
    if (!roms[i].ok) printf("roms: %s is missing\n", roms[i].name);
    return roms[i].ok;
}

bool micro_roms_load(int model) {
    if (model == FRANK_MODEL_MASTER) return load(MOS320);
    const bool os = load(OS12), basic = load(BASIC2), dfs = load(DFS226);
    return os && basic && dfs;
}

const uint8_t *micro_rom(const char *name) {
    for (unsigned i = 0; i < sizeof roms / sizeof *roms; i++)
        if (roms[i].ok && !strcmp(name, roms[i].name)) return roms[i].data;
    return NULL;
}

const char *const *micro_roms_files(int model) {
    static const char *const b[] = {"os12.rom - the OS 1.20, 16 KB", "basic2.rom - BASIC II, 16 KB", "dfs226.rom - Acorn 1770 DFS 2.26, 16 KB", NULL};
    static const char *const master[] = {"mos320.rom - MOS 3.20 with its ROMs, 128 KB", "or its eight 16 KB parts in mos3.20/ (see the README)", NULL};
    return model == FRANK_MODEL_MASTER ? master : b;
}
