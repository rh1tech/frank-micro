/*
 * frank-micro — BBC Micro for RP2350 (b-em port)
 * main.c — frank-micro on frank-sdk: the boot, the console, the frame hook.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * https://github.com/rh1tech/frank-micro
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Core 0: b-em (the 6502, the CRTC/ULA rasteriser, the VIAs, the 1770, the
 * sound chip), one 50 Hz frame at a time, paced by the sound output. Core 1:
 * the video output's interrupt (video.c).
 *
 * The clocks, the flash's Quad Enable, PSRAM and the heap are frank-sdk's
 * (its constructor, before main). Every software reboot goes through
 * frank_reboot*(): core 1 forced off and the PSRAM out of QPI mode first, or
 * the boot ROM cannot read the flash after the warm reset.
 *
 * b-em's own main() (main.c: _al_mangled_main) runs the machine; it calls
 * al_wait_for_event() once a frame, which calls frank_keyboard_poll() and
 * frank_perf_tick() here: the inputs, the console, the windows (F11, F12)
 * and the pacing.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "micro_audio.h"
#include "frank/platform.h"
#include "frank/storage.h"
#include "frank_disc.h"
#include "frank_loader.h"
#include "frank_screenshot.h"
#include "frank_settings.h"
#include "hardware/clocks.h"
#include "micro_input.h"
#include "micro_mem.h"
#include "micro_roms.h"
#include "pico/stdlib.h"
#include "ui.h"
#include "micro_video.h"

#ifndef MICRO_VERSION
#define MICRO_VERSION "?"
#endif

/* b-em's entry point (main.c: #define main _al_mangled_main) */
extern int _al_mangled_main(int argc, char **argv);
extern void main_reset(void);

bool sd_card_ok;

static uint32_t total_frames;
static uint32_t fps_frames, fps_t0, fps_last;
static uint64_t frame_start_us;            /* the end of the last pace */
static bool welcome_start = true;          /* no button on the welcome screen: what starts at power-on starts */
static uint32_t emu_us_sum, emu_us_max, emu_us_last_avg, emu_us_last_max;

/* ---- the console's commands (~C name args~) ---- */

/* The console is polled while the menus are shown, when the BBC's memory is
 * their screen (micro_mem.c): the commands that reach into the BBC wait */
static bool menus_up(void) {
    if (!micro_mem_is_out()) return false;
    printf("the menus are shown: close them first\n");
    return true;
}

static void cmd_load(const char *a) {
    if (menus_up()) return;
    if (!*a) {
        printf("load PATH: mount a disc image in drive 0 and SHIFT-BREAK it\n");
        return;
    }
    if (frank_disc_mount(0, a) == 0) {
        frank_disc_request_boot();
        printf("loading %s\n", a);
    } else {
        printf("load: cannot mount %s\n", a);
    }
}

static void cmd_mount(const char *a) {
    if (menus_up()) return;
    int d = 0;
    if ((a[0] == '0' || a[0] == '1') && a[1] == ' ') {
        d = a[0] - '0';
        a += 2;
    }
    if (!*a) {
        printf("mount [0|1] PATH: a disc image into a drive\n");
        return;
    }
    printf(frank_disc_mount(d, a) == 0 ? "drive %d: %s\n" : "drive %d: cannot mount %s\n", d, a);
}

static void cmd_eject(const char *a) {
    if (menus_up()) return;
    const int d = a[0] == '1' ? 1 : 0;
    frank_disc_eject(d);
    printf("drive %d empty\n", d);
}

static void cmd_reset(const char *a) {
    if (menus_up()) return;
    (void)a;
    input_release_all();
    main_reset();
    printf("reset\n");
}

static void cmd_stat(const char *a) {
    (void)a;
    printf("frames %lu, %lu fps, emulation %lu us a frame (max %lu), video frames %lu, clk_sys %lu MHz\n",
           (unsigned long)total_frames, (unsigned long)fps_last, (unsigned long)emu_us_last_avg,
           (unsigned long)emu_us_last_max, (unsigned long)mv_frame_count(),
           (unsigned long)(clock_get_hz(clk_sys) / 1000000));
    printf("model %s, drive 0 '%s', drive 1 '%s', speed %s\n",
           g_frank_settings.model == FRANK_MODEL_MASTER ? "Master 128" : "Model B",
           frank_disc_name(0) ? frank_disc_name(0) : "", frank_disc_name(1) ? frank_disc_name(1) : "",
           g_frank_settings.limit_speed ? "real" : "unlimited");
    audio_report();
}

static void cmd_files(const char *a) {
    if (menus_up()) return;
    const int n = frank_disk_scan(*a ? a : g_frank_settings.dir);
    printf("%s: %d entries\n", g_frank_disk_dir, n);
    for (int i = 0; i < n; i++) {
        const frank_disk_entry_t *e = &g_frank_disk_entries[i];
        printf("  %-4s %8lu %s\n", frank_disk_type_name(e), (unsigned long)e->size, e->name);
    }
}

static void cmd_shot(const char *a) {
    if (menus_up()) return;
    (void)a;
    g_frank_screenshot_pending = true;
    printf("screenshot on the next frame\n");
}

static void cmd_speed(const char *a) {
    if (!strcmp(a, "on") || !strcmp(a, "1")) g_frank_settings.limit_speed = 1;
    else if (!strcmp(a, "off") || !strcmp(a, "0")) g_frank_settings.limit_speed = 0;
    printf("speed: %s\n", g_frank_settings.limit_speed ? "real (limited)" : "unlimited");
}

/* ~C key TOKEN...~: keystrokes from the console, for the bench. A token is
 * a key's name, tapped (down, then up three polls later); +name holds it,
 * -name releases it, name*N taps it N times. Names: a-z, 0-9, enter esc
 * bksp tab space minus equals lbracket rbracket backslash semicolon quote
 * grave comma period slash caps f1-f12 prtsc pause ins home pgup del end
 * pgdn right left down up lctrl lshift lalt rctrl rshift ralt. */
static const struct { const char *name; uint8_t usage; } key_names[] = {
    {"enter", 0x28}, {"esc", 0x29}, {"bksp", 0x2A}, {"tab", 0x2B}, {"space", 0x2C}, {"minus", 0x2D},
    {"equals", 0x2E}, {"lbracket", 0x2F}, {"rbracket", 0x30}, {"backslash", 0x31}, {"semicolon", 0x33},
    {"quote", 0x34}, {"grave", 0x35}, {"comma", 0x36}, {"period", 0x37}, {"slash", 0x38}, {"caps", 0x39},
    {"prtsc", 0x46}, {"pause", 0x48},
    {"ins", 0x49}, {"home", 0x4A}, {"pgup", 0x4B}, {"del", 0x4C}, {"end", 0x4D}, {"pgdn", 0x4E},
    {"right", 0x4F}, {"left", 0x50}, {"down", 0x51}, {"up", 0x52},
    {"lctrl", 0xE0}, {"lshift", 0xE1}, {"lalt", 0xE2}, {"rctrl", 0xE4}, {"rshift", 0xE5}, {"ralt", 0xE6},
};

static int key_usage(const char *name) {
    if (name[1] == 0) {
        if (name[0] >= 'a' && name[0] <= 'z') return 0x04 + name[0] - 'a';
        if (name[0] >= '1' && name[0] <= '9') return 0x1E + name[0] - '1';
        if (name[0] == '0') return 0x27;
    }
    if (name[0] == 'f' && name[1] >= '1' && name[1] <= '9') {
        const int n = atoi(name + 1);
        if (n >= 1 && n <= 12) return 0x3A + n - 1;
    }
    for (unsigned i = 0; i < sizeof(key_names) / sizeof(key_names[0]); i++)
        if (!strcmp(name, key_names[i].name)) return key_names[i].usage;
    return -1;
}

static void cmd_key(const char *a) {
    char buf[200];
    snprintf(buf, sizeof(buf), "%s", a);
    int sent = 0;
    for (char *tok = strtok(buf, " "); tok; tok = strtok(NULL, " ")) {
        int mode = 0;   /* 0 tap, 1 hold, -1 release */
        if (*tok == '+') { mode = 1; tok++; }
        else if (*tok == '-') { mode = -1; tok++; }
        int times = 1;
        char *star = strchr(tok, '*');
        if (star) { *star = 0; times = atoi(star + 1); }
        const int u = key_usage(tok);
        if (u < 0) { printf("key: unknown key '%s'\n", tok); return; }
        for (int i = 0; i < times; i++) {
            if (mode >= 0 && !input_inject((uint8_t)u, true, 0)) break;
            if (mode <= 0 && !input_inject((uint8_t)u, false, 3)) break;
            sent++;
        }
    }
    printf("key: %d events queued\n", sent);
}

/* ~C type TEXT~: typed on the BBC's keyboard (\n is RETURN); letters as
 * they are, the shifted characters of a UK keyboard with SHIFT */
static void cmd_type(const char *a) {
    static const char shifted_digits[] = ")!\"#$%^&*(";   /* not exact: the BBC's own layout differs */
    int sent = 0;
    for (; *a; a++) {
        char c = *a;
        bool shift = false;
        int u = -1;
        if (c == '\\' && a[1] == 'n') { u = 0x28; a++; }
        else if (c >= 'a' && c <= 'z') u = 0x04 + c - 'a';
        else if (c >= 'A' && c <= 'Z') { u = 0x04 + c - 'A'; shift = true; }
        else if (c >= '1' && c <= '9') u = 0x1E + c - '1';
        else if (c == '0') u = 0x27;
        else if (c == ' ') u = 0x2C;
        else if (c == '.') u = 0x37;
        else if (c == ',') u = 0x36;
        else if (c == '/') u = 0x38;
        else if (c == '-') u = 0x2D;
        else if (c == ';') u = 0x33;
        else if (c == ':') u = 0x34;   /* the BBC's : is on PC ' */
        else if (c == '*') { u = 0x34; shift = true; }
        else if (c == '"') { u = 0x1F; shift = true; }
        else if (c == '=') { u = 0x2D; shift = true; }
        else if (c == '+') { u = 0x33; shift = true; }
        else {
            const char *p = strchr(shifted_digits, c);
            if (p) { u = p == shifted_digits ? 0x27 : 0x1E + (int)(p - shifted_digits) - 1; shift = true; }
        }
        if (u < 0) continue;
        if (shift) input_inject(0xE1, true, 0);
        input_inject((uint8_t)u, true, 1);
        input_inject((uint8_t)u, false, 3);
        if (shift) input_inject(0xE1, false, 1);
        sent++;
    }
    printf("type: %d keys queued\n", sent);
}

static void on_cmd(const char *line) {
    printf("unknown command: %s (try ~C help~)\n", line);
}

void main_console_poll(void) {
    frank_console_poll(NULL, on_cmd);
}

/* ---- the frame hook: al_wait_for_event() calls these once a frame ---- */

void frank_keyboard_poll(void) {
    input_poll();
}

void frank_perf_tick(void) {
    static bool started;
    const uint64_t now = time_us_64();
    if (started) {
        const uint32_t us = (uint32_t)(now - frame_start_us);
        emu_us_sum += us;
        if (us > emu_us_max) emu_us_max = us;
    }

    /* the first frame: b-em's disc system and config are up now */
    if (!started) {
        started = true;
        frank_settings_apply_live();
        micro_ui_emulator_up();   /* the BBC's RAM, lent to the menus too */
        mv_set_crt(g_frank_settings.crt, g_frank_settings.crt_strength);
        if (sd_card_ok) frank_disk_autoload();
        if (g_frank_settings.autostart && frank_disc_name(0) && welcome_start) frank_disc_request_boot();
        frank_watchdog_start(4000);
        frank_settings_boot_ok();
        audio_resume();
        printf("BBC running\n");
        fps_t0 = to_ms_since_boot(get_absolute_time());
    }
    frank_disc_autoboot_tick();

    frank_crumb(1, total_frames);
    frank_crumb_tick();
    frank_watchdog_feed();
    main_console_poll();
    frank_prof_dump_if_done();

    if (input_take_files_request()) micro_ui_menu(true), frame_start_us = time_us_64();
    if (input_take_settings_request()) micro_ui_menu(false), frame_start_us = time_us_64();

    audio_pace(g_frank_settings.limit_speed != 0);
    frame_start_us = time_us_64();

    total_frames++;
    fps_frames++;
    const uint32_t t = to_ms_since_boot(get_absolute_time());
    if (t - fps_t0 >= 1000) {
        fps_last = fps_frames * 1000 / (t - fps_t0);
        emu_us_last_avg = fps_frames ? emu_us_sum / fps_frames : 0;
        emu_us_last_max = emu_us_max;
        fps_frames = 0;
        emu_us_sum = emu_us_max = 0;
        fps_t0 = t;
    }
}

int main(void) {
    frank_init("frank-micro", MICRO_VERSION);
    frank_console_add("load", cmd_load, "PATH: mount a disc image in drive 0 and SHIFT-BREAK it");
    frank_console_add("mount", cmd_mount, "[0|1] PATH: a disc image into a drive");
    frank_console_add("eject", cmd_eject, "[0|1]: empty a drive");
    frank_console_add("reset", cmd_reset, "a hard reset of the BBC");
    frank_console_add("stat", cmd_stat, "frames, fps, emulation time, sound, discs");
    frank_console_add("files", cmd_files, "[DIR]: the disc images in a directory");
    frank_console_add("shot", cmd_shot, "a screenshot to /micro/screenshot");
    frank_console_add("speed", cmd_speed, "on|off: real speed, or as fast as it goes");
    frank_console_add("key", cmd_key, "KEY...: keystrokes (f11, down*3, enter, +lshift, -lshift; a-z 0-9 esc...)");
    frank_console_add("type", cmd_type, "TEXT: typed on the BBC's keyboard (\\n = RETURN)");

    /* The SD card first: micro.ini may change the CPU clock, which has to
     * happen before the picture and the sound start. */
    sd_card_ok = frank_sd_mount() == FR_OK;
    if (frank_settings_boot() && sd_card_ok) {
        f_unmount("");
        sd_card_ok = frank_sd_mount() == FR_OK;
    }
    if (!sd_card_ok) {
        /* the defaults, and nothing to mount */
        g_frank_settings.disk_a[0] = g_frank_settings.disk_b[0] = 0;
    } else {
        f_mkdir(MICRO_DIR);
        f_mkdir(MICRO_DISK_DIR);
        f_mkdir(MICRO_ROMS_DIR);
    }
    /* the model's ROMs; without them the other model, if its are there */
    bool roms_ok = sd_card_ok && micro_roms_load(g_frank_settings.model);
    const char *notice = NULL;
    if (sd_card_ok && !roms_ok && micro_roms_load(!g_frank_settings.model)) {
        notice = g_frank_settings.model == FRANK_MODEL_MASTER ? "NO MASTER 128 ROMS: THE MODEL B" : "NO MODEL B ROMS: THE MASTER 128";
        g_frank_settings.model = !g_frank_settings.model;
        roms_ok = true;
    }

    /* the picture (core 1), the UI's colours, the sound, the inputs */
    mv_init();
    mv_set_voffset(g_frank_settings.voffset);
    mv_set_fit(g_frank_settings.fit != 0);
    mv_set_monitor(g_frank_settings.monitor);
    micro_ui_init();
    audio_init(g_frank_settings.audio, g_frank_settings.volume);
    input_init();
    printf("video: %s, sound: %s, PSRAM %u KB, SRAM free %u KB\n", mv_output_name(), audio_name(),
           (unsigned)(frank_psram_size() / 1024), (unsigned)(frank_sram_free() / 1024));

    if (!roms_ok) micro_ui_need_roms();
    welcome_start = micro_ui_welcome(g_frank_clocks_reverted ? "CLOCK RESET: THE LAST START FAILED" : notice);
    frank_settings_boot_ok();   /* the menus were up: the clock works */

    printf("starting b-em\n");
    _al_mangled_main(0, NULL);
    frank_reboot_clean(false);
}
