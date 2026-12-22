/*
 * frank-micro — BBC Micro for RP2350 (b-em port)
 * frank_settings.c — the settings, /micro/micro.ini, and applying them.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * https://github.com/rh1tech/frank-micro
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Plain key=value lines in /micro/micro.ini (the keys of the earlier
 * firmware keep their meaning). A clock that does not work must not lock
 * the board out (frank-c64's rule): before booting with a clock other than
 * the build's, the file is marked "clock_try=1" and the watchdog is set
 * short; the welcome screen clears both once it has been up a while. A boot
 * that crashes or hangs before then comes back with the mark still set, and
 * the clock goes back to the build's.
 */
#include "frank_settings.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "micro_audio.h"
#include "ff.h"
#include "frank/platform.h"
#include "hardware/clocks.h"
#include "hardware/vreg.h"
#include "micro_input.h"
#include "pico/stdlib.h"
#include "micro_video.h"

#define INI_PATH MICRO_DIR "/micro.ini"

/* b-em's globals the settings drive */
extern bool sound_internal;
extern bool sound_dac;
extern int kbdips;

frank_settings_t g_frank_settings;
bool g_frank_clocks_reverted;

static bool clock_try;
static bool guard_armed;

static void defaults(void) {
    memset(&g_frank_settings, 0, sizeof(g_frank_settings));
    g_frank_settings.model = FRANK_MODEL_MASTER;
    g_frank_settings.start_mode = 7;
    g_frank_settings.fit = 1;
    g_frank_settings.voffset = 8;
    g_frank_settings.sound = 1;
    g_frank_settings.volume = 8;
    g_frank_settings.audio = MICRO_AUDIO_AUTO;   /* the board's DAC: the picture plain DVI, which every monitor shows */
    g_frank_settings.gamepad = MICRO_PAD_ZX;
    g_frank_settings.limit_speed = 1;
    g_frank_settings.crt_strength = 5;
    g_frank_settings.welcome = 1;
    snprintf(g_frank_settings.dir, sizeof(g_frank_settings.dir), MICRO_DISK_DIR);
}

static void trim(char *s) {
    char *p = s;
    while (*p && isspace((unsigned char)*p)) ++p;
    if (p != s) memmove(s, p, strlen(p) + 1);
    size_t n = strlen(s);
    while (n && isspace((unsigned char)s[n - 1])) s[--n] = 0;
}

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

/* the earlier firmware's audio_driver: 0 HDMI, 1 I2S, 2 PWM */
static const char *const audio_names[MICRO_AUDIO_COUNT] = {
    "auto", "hdmi", "i2s", "pwm", "speaker", "headphones", "hat",
};

static void load(void) {
    defaults();
    clock_try = false;
    FIL f;
    if (f_open(&f, INI_PATH, FA_READ) != FR_OK) {
        printf("settings: no %s, the defaults\n", INI_PATH);
        return;
    }
    frank_settings_t *s = &g_frank_settings;
    char line[200];
    while (f_gets(line, sizeof(line), &f)) {
        trim(line);
        if (!line[0] || line[0] == '#' || line[0] == ';') continue;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        char *key = line, *v = eq + 1;
        trim(key);
        trim(v);
        const int n = atoi(v);
        if (!strcmp(key, "model")) s->model = clampi(n, 0, FRANK_MODEL_COUNT - 1);
        else if (!strcmp(key, "start_mode")) s->start_mode = n & 7;
        else if (!strcmp(key, "monitor")) s->monitor = clampi(n, 0, 2);
        else if (!strcmp(key, "fit")) s->fit = n != 0;
        else if (!strcmp(key, "voffset")) s->voffset = clampi(n, 0, FB_H - VIS_H);
        else if (!strcmp(key, "sound")) s->sound = n != 0;
        else if (!strcmp(key, "volume")) s->volume = clampi(n, 0, 10);
        else if (!strcmp(key, "dac")) s->dac = n != 0;
        else if (!strcmp(key, "gamepad")) s->gamepad = clampi(n, 0, MICRO_PAD_COUNT - 1);
        else if (!strcmp(key, "caps_ctrl")) s->caps_ctrl = n != 0;
        else if (!strcmp(key, "limit_speed")) s->limit_speed = n != 0;
        /* "autostart", opt-in; the development builds' "autoboot" (on by
         * default there) is not read: a disc never boots unless asked */
        else if (!strcmp(key, "autostart")) s->autostart = n != 0;
        else if (!strcmp(key, "cpu_mhz")) s->cpu_mhz = n;
        else if (!strcmp(key, "crt")) s->crt = clampi(n, 0, 2);
        else if (!strcmp(key, "crt_strength")) s->crt_strength = clampi(n, 0, 10);
        else if (!strcmp(key, "welcome")) s->welcome = n != 0;
        else if (!strcmp(key, "clock_try")) clock_try = n != 0;
        else if (!strcmp(key, "audio")) {
            for (int k = 0; k < MICRO_AUDIO_COUNT; k++)
                if (!strcmp(v, audio_names[k])) s->audio = k;
        } else if (!strcmp(key, "audio_driver")) {   /* the earlier firmware's */
            s->audio = n == 1 ? MICRO_AUDIO_I2S : n == 2 ? MICRO_AUDIO_PWM : MICRO_AUDIO_HDMI;
        } else if (!strcmp(key, "disk_a") || !strcmp(key, "disk_b")) {
            char *dst = key[5] == 'a' ? s->disk_a : s->disk_b;
            if (v[0] == '/') snprintf(dst, sizeof(s->disk_a), "%s", v);
            else if (v[0]) snprintf(dst, sizeof(s->disk_a), MICRO_DISK_DIR "/%s", v);
        } else if (!strcmp(key, "dir")) {
            if (v[0] == '/') snprintf(s->dir, sizeof(s->dir), "%s", v);
        }
    }
    f_close(&f);
    printf("settings: %s\n", INI_PATH);
}

static bool write(bool try_mark) {
    f_mkdir(MICRO_DIR);
    FIL f;
    if (f_open(&f, INI_PATH, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) return false;
    const frank_settings_t *s = &g_frank_settings;
    f_printf(&f, "# frank-micro settings\n");
    f_printf(&f, "model=%d\nstart_mode=%d\nmonitor=%d\nvoffset=%d\nsound=%d\nvolume=%d\naudio=%s\n",
             s->model, s->start_mode, s->monitor, s->voffset, s->sound, s->volume,
             audio_names[clampi(s->audio, 0, MICRO_AUDIO_COUNT - 1)]);
    f_printf(&f, "fit=%d\n", s->fit);
    f_printf(&f, "dac=%d\ngamepad=%d\ncaps_ctrl=%d\nlimit_speed=%d\nautostart=%d\ncpu_mhz=%d\n",
             s->dac, s->gamepad, s->caps_ctrl, s->limit_speed, s->autostart, s->cpu_mhz);
    f_printf(&f, "crt=%d\ncrt_strength=%d\nwelcome=%d\n", s->crt, s->crt_strength, s->welcome);
    f_printf(&f, "disk_a=%s\ndisk_b=%s\ndir=%s\nclock_try=%d\n", s->disk_a, s->disk_b, s->dir, try_mark ? 1 : 0);
    return f_close(&f) == FR_OK;
}

bool frank_settings_save(void) {
    return write(false);
}

void frank_settings_apply_live(void) {
    const frank_settings_t *s = &g_frank_settings;
    mv_set_monitor(s->monitor);
    mv_set_voffset(s->voffset);
    mv_set_fit(s->fit != 0);
    sound_internal = s->sound != 0;
    sound_dac = s->dac != 0;
    audio_set_volume(s->volume);
    audio_set_mute(!s->sound);
    input_set_pad_map(s->gamepad);
    input_set_caps_ctrl(s->caps_ctrl != 0);
    kbdips = s->start_mode & 7;
}

int frank_boot_model(void) {
    return g_frank_settings.model % FRANK_MODEL_COUNT;
}

int frank_boot_kbdips(void) {
    return g_frank_settings.start_mode & 7;
}

/* ---- the clock ---- */

/* frank-sdk sets voltage, flash timing and the clock in a safe order; the
 * board file's flash values are for its own clock, 66 MHz at any other */
static void set_cpu(int mhz) {
    const unsigned v = mhz >= 504 ? VREG_VOLTAGE_1_65 : mhz >= 378 ? VREG_VOLTAGE_1_50 : VREG_VOLTAGE_1_10;
#ifdef FRANK_FLASH_RXDELAY
    const int rx = mhz == FRANK_BOARD_CPU_MHZ ? FRANK_FLASH_RXDELAY : -1;
#else
    const int rx = -1;
#endif
    frank_clocks_apply((unsigned)mhz, v, mhz == FRANK_BOARD_CPU_MHZ ? FRANK_FLASH_MHZ : 66, rx);
    frank_console_reclock();
}

/* The clocks this build's picture can take: 640x480 wants a multiple of 126
 * MHz, PIO HDMI and DVI (murm) a multiple of 252, composite 504 only */
static int fit_cpu(int mhz) {
    if (mhz != 252 && mhz != 378 && mhz != 504) return 0;
#if FRANK_VIDEO_OUT_COMPOSITE
    return 0;
#endif
#if (FRANK_VIDEO_HDMI_BACKEND_PIO || FRANK_VIDEO_USE_PIO || FRANK_VIDEO_HDMI_MURM) && !FRANK_VIDEO_OUT_VGA
    if (mhz == 378) return FRANK_BOARD_CPU_MHZ >= 504 ? 504 : 252;
#endif
    if (mhz > FRANK_BOARD_CPU_MHZ) return FRANK_BOARD_CPU_MHZ;
    return mhz;
}

bool frank_settings_boot(void) {
    load();
    frank_settings_t *s = &g_frank_settings;
    s->cpu_mhz = s->cpu_mhz ? fit_cpu(s->cpu_mhz) : 0;

    const bool custom = s->cpu_mhz && s->cpu_mhz != FRANK_CPU_MHZ;
    if (custom && clock_try) {
        /* the last boot with this clock did not reach the welcome screen */
        s->cpu_mhz = 0;
        g_frank_clocks_reverted = true;
        write(false);
        return false;
    }
    if (!custom) {
        if (clock_try) write(false);
        return false;
    }
    write(true);
    frank_watchdog_start(8000);
    guard_armed = true;
    if (s->cpu_mhz == (int)(clock_get_hz(clk_sys) / 1000000)) return false;
    set_cpu(s->cpu_mhz);
    /* the PSRAM's divider follows clk_sys */
    if (frank_psram_size())
        frank_psram_retime(s->cpu_mhz == FRANK_BOARD_CPU_MHZ ? FRANK_PSRAM_MHZ : 133);
    return true;   /* the SD card's SPI clock moved: mount it again */
}

void frank_settings_boot_ok(void) {
    frank_boot_ok();   /* frank-sdk's boot guard: this boot counts as good */
    if (!guard_armed) return;
    guard_armed = false;
    frank_watchdog_start(16000);
    write(false);
}
