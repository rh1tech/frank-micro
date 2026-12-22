/*
 * frank-micro — what a disc on the card would show on a BBC (see bbcinfo.h)
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "bbcinfo.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "ff.h"
#include "ui_hal.h"

bbcf_kind_t bbcinfo_kind(const char *name) {
    const char *e = strrchr(name, '.');
    if (!e) return BBCF_OTHER;
    if (!strcasecmp(e, ".ssd")) return BBCF_SSD;
    if (!strcasecmp(e, ".dsd")) return BBCF_DSD;
    if (!strcasecmp(e, ".adf") || !strcasecmp(e, ".adl") || !strcasecmp(e, ".adm")) return BBCF_ADFS;
    if (!strcasecmp(e, ".img")) return BBCF_IMG;
    return BBCF_OTHER;
}

static bbcinfo_t *S;

static void line(const char *s) {
    if (S->rows >= BBCI_ROWS) return;
    snprintf(S->scr[S->rows++], BBCI_COLS + 1, "%s", s);
}

static bool read_at(FIL *f, uint32_t off, void *buf, unsigned n) {
    UINT got = 0;
    return f_lseek(f, off) == FR_OK && f_read(f, buf, n, &got) == FR_OK && got == n;
}

static char clean(uint8_t c) {
    c &= 0x7F;
    return c >= 32 && c < 127 ? (char)c : ' ';
}

/* ---- DFS: the catalogue in sectors 0 and 1 ---- */

typedef struct {
    char dir;
    char name[8];
    bool locked;
} dfs_t;

static int cmp_dfs(const void *a, const void *b) {
    const dfs_t *x = a, *y = b;
    if (x->dir != y->dir) return x->dir == '$' ? -1 : y->dir == '$' ? 1 : x->dir - y->dir;
    return strcmp(x->name, y->name);
}

static void read_dfs(FIL *f, uint32_t size, bool dsd) {
    uint8_t s0[256], s1[256];
    if (!read_at(f, 0, s0, 256) || !read_at(f, 256, s1, 256)) {
        line("Disc fault");
        return;
    }
    char title[13];
    for (int i = 0; i < 8; i++) title[i] = clean(s0[i]);
    for (int i = 0; i < 4; i++) title[8 + i] = clean(s1[i]);
    title[12] = 0;
    for (int i = 11; i >= 0 && title[i] == ' '; i--) title[i] = 0;
    snprintf(S->title, sizeof S->title, "%s", title);
    const int n = s1[5] / 8 > 31 ? 31 : s1[5] / 8;
    const int opt = (s1[6] >> 4) & 3;
    const int sectors = ((s1[6] & 3) << 8) | s1[7];
    static const char *const opts[] = {"off", "LOAD", "RUN", "EXEC"};
    char ln[48];
    snprintf(ln, sizeof ln, "%s (%02X)", title, s1[4]);
    line(ln);
    snprintf(ln, sizeof ln, "Drive 0             Option %d (%s)", opt, opts[opt]);
    line(ln);
    line("Dir. :0.$           Lib. :0.$");
    line("");
    static dfs_t files[31] UI_PSRAM_BSS;
    int used = 2;
    for (int i = 0; i < n; i++) {
        const uint8_t *e = s0 + 8 + i * 8, *m = s1 + 8 + i * 8;
        for (int k = 0; k < 7; k++) files[i].name[k] = clean(e[k]);
        files[i].name[7] = 0;
        for (int k = 6; k >= 0 && files[i].name[k] == ' '; k--) files[i].name[k] = 0;
        files[i].dir = clean(e[7]);
        files[i].locked = (e[7] & 0x80) != 0;
        const uint32_t len = m[4] | m[5] << 8 | ((m[6] >> 4) & 3) << 16;
        used += (int)((len + 255) / 256);
    }
    qsort(files, (size_t)n, sizeof *files, cmp_dfs);
    char row[48] = "";
    for (int i = 0; i < n && S->rows < BBCI_ROWS - 2; i++) {
        char ent[24];
        if (files[i].dir == '$') snprintf(ent, sizeof ent, "    %-7s%s", files[i].name, files[i].locked ? "  L" : "");
        else snprintf(ent, sizeof ent, "  %c.%-7s%s", files[i].dir, files[i].name, files[i].locked ? "  L" : "");
        if (i & 1) {
            snprintf(row + strlen(row), sizeof row - strlen(row), "%-*s%s", 20 - (int)strlen(row), "", ent);
            line(row);
            row[0] = 0;
        } else {
            snprintf(row, sizeof row, "%s", ent);
        }
    }
    if (row[0]) line(row);
    line("");
    line(">");
    for (int i = 0; i < n; i++)
        if (!strcmp(files[i].name, "!BOOT") && opt) snprintf(S->run, sizeof S->run, "%s !BOOT", opts[opt]);
    const int tracks = sectors >= 800 ? 80 : 40;
    snprintf(S->what, sizeof S->what, "DFS disc, %d tracks, %s", tracks, dsd ? "both sides" : "one side");
    snprintf(S->detail, sizeof S->detail, "%d file%s, %d of %d sectors free", n, n == 1 ? "" : "s",
             sectors - used > 0 ? sectors - used : 0, sectors);
    (void)size;
    S->ok = true;
}

/* ---- ADFS: the root directory, at 0x200 ---- */

static void read_adfs(FIL *f, uint32_t size) {
    static uint8_t d[1280] UI_PSRAM_BSS;
    if (!read_at(f, 0x200, d, sizeof d) || (memcmp(d + 1, "Hugo", 4) && memcmp(d + 1, "Nick", 4))) {
        line("Bad FS map");
        return;
    }
    char title[20];
    for (int i = 0; i < 19; i++) title[i] = clean(d[0x4D9 - 0x200 + i < (int)sizeof d ? 0x4D9 - 0x200 + i : 0]);
    title[19] = 0;
    line("*CAT");
    line("$            (00)");
    line("Drive:0             Option 00 (Off)");
    line("Dir. $              Lib. $");
    line("");
    int n = 0;
    char row[48] = "";
    for (int e = 0; e < 47 && S->rows < BBCI_ROWS - 2; e++) {
        const uint8_t *p = d + 5 + e * 26;
        if (!p[0]) break;
        char nm[11];
        for (int k = 0; k < 10; k++) nm[k] = clean(p[k] & 0x7F) == ' ' || (p[k] & 0x7F) < 32 ? 0 : clean(p[k]);
        nm[10] = 0;
        for (int k = 0; k < 10; k++)
            if (!nm[k]) { nm[k] = 0; break; }
        const bool dir = p[3] & 0x80;
        char ent[24];
        snprintf(ent, sizeof ent, "%-10s %s", nm, dir ? "DLR" : "LR");
        if (n & 1) {
            snprintf(row + strlen(row), sizeof row - strlen(row), "%-*s%s", 20 - (int)strlen(row), "", ent);
            line(row);
            row[0] = 0;
        } else {
            snprintf(row, sizeof row, "%s", ent);
        }
        n++;
    }
    if (row[0]) line(row);
    line("");
    line(">");
    snprintf(S->what, sizeof S->what, "ADFS disc, %luK", (unsigned long)(size / 1024));
    snprintf(S->detail, sizeof S->detail, "%d entr%s in its root", n, n == 1 ? "y" : "ies");
    S->ok = true;
}

void bbcinfo_read(const char *path, const char *name, bbcinfo_t *out) {
    memset(out, 0, sizeof *out);
    S = out;
    out->kind = bbcinfo_kind(name);
    FIL f;
    if (f_open(&f, path, FA_READ) != FR_OK) {
        line("File not found");
        return;
    }
    FILINFO fi;
    const uint32_t size = f_stat(path, &fi) == FR_OK ? (uint32_t)fi.fsize : 0;
    switch (out->kind) {
    case BBCF_SSD: read_dfs(&f, size, false); break;
    case BBCF_DSD: read_dfs(&f, size, true); break;
    case BBCF_ADFS: read_adfs(&f, size); break;
    default:
        line("*CAT");
        snprintf(out->what, sizeof out->what, "Disc image, %luK", (unsigned long)(size / 1024));
        out->ok = true;
        break;
    }
    f_close(&f);
}
