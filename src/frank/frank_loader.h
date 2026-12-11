/*
 * frank-micro — BBC Micro for RP2350 (b-em port)
 * frank_loader.h — the SD card's directories, as the file browser lists them.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * https://github.com/rh1tech/frank-micro
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef FRANK_LOADER_H
#define FRANK_LOADER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FRANK_DISK_MAX_ENTRIES 256
#define FRANK_DISK_FILENAME_LEN 64
#define FRANK_DISK_PATH_LEN 160

typedef struct {
    char name[FRANK_DISK_FILENAME_LEN];
    uint32_t size;
    bool is_dir;
} frank_disk_entry_t;

extern frank_disk_entry_t g_frank_disk_entries[FRANK_DISK_MAX_ENTRIES];
extern int g_frank_disk_entry_count;
extern char g_frank_disk_dir[FRANK_DISK_PATH_LEN];

/* Scan `path` (NULL: the current directory again) for disc images and
 * directories, directories first. Returns the count, -1 if unreadable. */
int frank_disk_scan(const char *path);

/* The full path of entry idx into buf. */
void frank_disk_entry_path(int idx, char *buf, size_t sz);

/* "SSD", "DSD", "ADFS"..., "DIR" */
const char *frank_disk_type_name(const frank_disk_entry_t *e);

/* Delete entry idx's file. 0 on success. */
int frank_disk_delete(int idx);

/* true if name has a BBC disc image's extension */
bool frank_is_disk_file(const char *name);

/* Mount the discs of the settings (or /micro/disk/drivea.ssd, driveb.ssd). */
void frank_disk_autoload(void);

#ifdef __cplusplus
}
#endif

#endif /* FRANK_LOADER_H */
