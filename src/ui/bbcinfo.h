/*
 * frank-micro — what a disc on the card would show on a BBC, for the
 * browser's detail: a DFS disc's *CAT, an ADFS disc's root, and what starts
 * it. Read with FatFs (on the desktop, tools/host_render.c's stand-in).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define BBCI_COLS 40
#define BBCI_ROWS 25

typedef enum { BBCF_SSD, BBCF_DSD, BBCF_ADFS, BBCF_IMG, BBCF_OTHER } bbcf_kind_t;

typedef struct {
    bbcf_kind_t kind;
    char scr[BBCI_ROWS][BBCI_COLS + 1];   /* the MODE 7 screen, a row's text */
    int rows;
    char title[16];        /* the disc's title */
    char what[48];         /* "DFS disc, 80 tracks, one side" */
    char detail[64];       /* "12 files, 120 sectors free" */
    char run[24];          /* what starts it: SHIFT-BREAK (*EXEC !BOOT), or "" */
    bool ok;
} bbcinfo_t;

/* The file's kind by its name (.ssd .dsd .adf .adl .adm .img, any case) */
bbcf_kind_t bbcinfo_kind(const char *name);
void bbcinfo_read(const char *path, const char *name, bbcinfo_t *out);
