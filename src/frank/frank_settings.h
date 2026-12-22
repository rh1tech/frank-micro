/*
 * frank-micro — BBC Micro for RP2350 (b-em port)
 * frank_settings.h — the settings, /micro/micro.ini, and applying them.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * https://github.com/rh1tech/frank-micro
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The model needs a restart of the board (b-em allocates its sideways RAM
 * once); the startup MODE a reset of the BBC; the CPU clock the next start.
 * Everything else takes effect at once.
 */
#ifndef FRANK_SETTINGS_H
#define FRANK_SETTINGS_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Model indices: the model_NN sections in al_stub.cpp. */
enum { FRANK_MODEL_B = 0, FRANK_MODEL_MASTER, FRANK_MODEL_COUNT };

#define MICRO_DIR "/micro"
#define MICRO_DISK_DIR "/micro/disk"

typedef struct {
    int model;          /* FRANK_MODEL_*                       (restart) */
    int start_mode;     /* 0..7 power-on MODE (keyboard links) (reset)   */
    int monitor;        /* 0 colour, 1 green, 2 amber                    */
    int fit;            /* 1: the displayed lines fitted (auto), 0: voffset */
    int voffset;        /* 0..16: the first of the 256 lines shown, manual */
    int sound;          /* 0 off, 1 on                                   */
    int volume;         /* 0..10                                         */
    int audio;          /* MICRO_AUDIO_* (audio.h)                       */
    int dac;            /* the printer-port DAC                          */
    int gamepad;        /* MICRO_PAD_* (input.h)                         */
    int caps_ctrl;      /* CAPS LOCK / CTRL on A / S                     */
    int limit_speed;    /* 1: real speed, 0: as fast as it goes          */
    int autostart;      /* SHIFT-BREAK drive 0's disc at power-on (opt-in) */
    int cpu_mhz;        /* 0: the build's                     (next start) */
    int crt;            /* the CRT look: 0 off, 1 scanlines, 2 the grille   */
    int crt_strength;   /* how dark its lines, 0..10                       */
    int welcome;        /* the welcome screen at power-on                  */
    char disk_a[128];   /* the discs mounted at power-on                 */
    char disk_b[128];
    char dir[160];      /* the file browser's directory                  */
} frank_settings_t;

extern frank_settings_t g_frank_settings;
extern bool g_frank_clocks_reverted;   /* the last start with a custom clock failed */

/* Read micro.ini and apply the clock (true: the SD card's clock moved, mount
 * it again). Before the picture and the sound start. */
bool frank_settings_boot(void);
/* The welcome screen is up: the clock is proven. */
void frank_settings_boot_ok(void);
bool frank_settings_save(void);

/* Everything that takes effect at once: the monitor, the sound, the keys. */
void frank_settings_apply_live(void);

/* al_stub.cpp's config: the model and the keyboard links at b-em's start */
int frank_boot_model(void);
int frank_boot_kbdips(void);

#ifdef __cplusplus
}
#endif

#endif /* FRANK_SETTINGS_H */
