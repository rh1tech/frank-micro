/*
 * frank-micro — the BBC's ROMs, read from the SD card (none is in the firmware)
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef MICRO_ROMS_H
#define MICRO_ROMS_H

#include <stdbool.h>
#include <stdint.h>

#define MICRO_ROMS_DIR "/micro/roms"

/* Reads the model's ROMs (FRANK_MODEL_*) from the mounted card. False: one
 * is missing, or there is no memory for them. */
bool micro_roms_load(int model);
/* b-em's name of a ROM (os12, basic2, dfs226, mos320) -> its bytes or NULL */
const uint8_t *micro_rom(const char *name);
/* the model's files, for the screen that asks for them: "name - what", NULL last */
const char *const *micro_roms_files(int model);

#endif
