/*
 * frank-micro — BBC Micro for RP2350 (b-em port)
 * micro_ui.c — the menus in the emulator's flow (ui.h), and the settings
 *              they show: the old F12 window's, item for item, with the CRT
 *              look and the welcome screen besides.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * https://github.com/rh1tech/frank-micro
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * While the menus are shown their screen is the emulator's SRAM, the BBC's
 * RAM among it (micro_mem.c): nothing of the emulator may run. So the
 * settings are g_frank_settings's fields, changed there, and put to work
 * after the emulator is back, as are the disc chosen, the BREAK and the
 * reset. A disc out of a drive touches no lent memory and goes at once.
 * Saved when anything changed; a new model or clock restarts the board.
 */
#include <stdio.h>
#include <string.h>

#include "ff.h"
#include "frank/platform.h"
#include "frank/storage.h"
#include "frank/video.h"
#include "frank_disc.h"
#include "frank_settings.h"
#include "hardware/clocks.h"
#include "hardware/structs/qmi.h"
#include "pico/time.h"
#include "mem.h"
#include "micro_audio.h"
#include "micro_input.h"
#include "micro_mem.h"
#include "micro_roms.h"
#include "micro_video.h"
#include "ui.h"
#include "ui/browser.h"
#include "ui/browser_view.h"
#include "ui/ingame.h"
#include "ui/need_roms.h"
#include "ui/settings_ui.h"
#include "ui/ui_core.h"
#include "ui/welcome.h"

#ifndef MICRO_VERSION
#define MICRO_VERSION "?"
#endif
#define BOARD MICRO_BOARD_ID
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define S g_frank_settings

extern void main_reset(void);
extern void m6502_reset(void);
extern void video_reset(void);
extern void wd1770_reset(void);

/* ---- texts ---- */

static const char *clocks_text(void) {
    static char buf[48];
    const unsigned sys = (unsigned)(clock_get_hz(clk_sys) / 1000000);
    const unsigned m1 = (qmi_hw->m[1].timing & QMI_M1_TIMING_CLKDIV_BITS) >> QMI_M1_TIMING_CLKDIV_LSB;
    const unsigned m0 = (qmi_hw->m[0].timing & QMI_M0_TIMING_CLKDIV_BITS) >> QMI_M0_TIMING_CLKDIV_LSB;
    snprintf(buf, sizeof buf, "%u / %u / %u MHz", sys, m1 && frank_psram_size() ? sys / m1 : 0, m0 ? sys / m0 : 0);
    return buf;
}

static const char *version_text(void) {
    static char buf[48];
    snprintf(buf, sizeof buf, "v%s  \xC2\xB7  %s", MICRO_VERSION, BOARD);
    return buf;
}

static const char *name_of(const char *path) {
    if (!path) return NULL;
    const char *s = strrchr(path, '/');
    return s ? s + 1 : path;
}
static const char *d0_text(void) { return frank_disc_path(0) ? name_of(frank_disc_path(0)) : "empty"; }
static const char *d1_text(void) { return frank_disc_path(1) ? name_of(frank_disc_path(1)) : "empty"; }
static bool has_d0(void) { return frank_disc_path(0) != NULL; }
static bool has_d1(void) { return frank_disc_path(1) != NULL; }
static void do_eject0(void) { frank_disc_eject(0), S.disk_a[0] = 0; }
static void do_eject1(void) { frank_disc_eject(1), S.disk_b[0] = 0; }

/* ---- the settings ---- */

static const int cpu_mhz[] = {0, 252, 378, 504};
static int index_of(const int *a, int n, int v) {
    for (int i = 0; i < n; i++)
        if (a[i] == v) return i;
    return 0;
}
static int get_cpu(void) { return index_of(cpu_mhz, 4, S.cpu_mhz); }
static void set_cpu(int v) { S.cpu_mhz = cpu_mhz[v]; }
static bool cpu_ok(int v) {
#if FRANK_VIDEO_OUT_COMPOSITE || FRANK_VIDEO_OUT_CVBS
    return v == 0;
#else
    return cpu_mhz[v] <= FRANK_BOARD_CPU_MHZ;
#endif
}
static bool audio_ok(int v) { return audio_available(v); }
static int get_audio(void) { return audio_available(S.audio) ? S.audio : MICRO_AUDIO_AUTO; }
static void set_audio(int v) { S.audio = v; }
static bool manual_fit(void) { return !S.fit; }
static bool crt_offered(void) { return mv_crt_available(); }
static bool crt_on(void) { return crt_offered() && S.crt != 0; }

static const char *const model_opts[] = {"BBC Model B", "Master 128"};
static const char *const mode_opts[] = {"MODE 0", "MODE 1", "MODE 2", "MODE 3", "MODE 4", "MODE 5", "MODE 6", "MODE 7"};
static const char *const audio_opts[] = {"Board", "HDMI", "I2S DAC", "PWM", "Speaker", "Headphones", "DAC HAT"};
static const char *const monitor_opts[] = {"Colour", "Green screen", "Amber"};
static const char *const fit_opts[] = {"Manual", "Auto"};
static const char *const crt_opts[] = {"Off", "Scanlines", "Aperture grille"};
static const char *const pad_opts[] = {"Off", "Cursors", "Z X : /"};
static const char *const cpu_opts[] = {"Build's", "252 MHz", "378 MHz", "504 MHz"};
static const char *const speed_opts[] = {"Unlimited", "Real BBC"};

static const si_item_t machine[] = {
    {"Model", SI_RADIO, 0, 1, model_opts, .var = &S.model,
     .help = "The BBC Model B (BASIC II, DFS) or the Master 128. The board restarts on leaving."},
    {"Start MODE", SI_RADIO, 0, 7, mode_opts, .var = &S.start_mode,
     .help = "The screen MODE after BREAK (the keyboard links). From the next BREAK."},
};

static const si_item_t drives[] = {
    {"Drive 0", SI_INFO, .text = d0_text, .help = "The disc in drive 0. F11 chooses one."},
    {"Drive 1", SI_INFO, .text = d1_text, .help = "The disc in drive 1. F11 chooses one (X or Insert puts it there)."},
    {"Eject drive 0", SI_ACTION, .visible = has_d0, .run = do_eject0, .help = "The disc out."},
    {"Eject drive 1", SI_ACTION, .visible = has_d1, .run = do_eject1, .help = "The disc out."},
    {"Autostart", SI_BOOL, .var = &S.autostart, .help = "At power-on drive 0's disc is booted (SHIFT-BREAK)."},
};

static const si_item_t picture[] = {
    {"Monitor", SI_RADIO, 0, 2, monitor_opts, .var = &S.monitor, .help = "Colour, a green screen or amber."},
    {"Fit", SI_RADIO, 0, 1, fit_opts, .var = &S.fit,
     .help = "Auto: the picture's lines found and centred. Manual: the position below."},
    {"Position", SI_INT, 0, 16, .visible = manual_fit, .var = &S.voffset, .help = "The first of the BBC's lines shown."},
    {"CRT effect", SI_RADIO, 0, 2, crt_opts, crt_offered, .var = &S.crt,
     .help = "A tube's look on the BBC's picture: dark lines between its lines, and with the grille its red, green "
             "and blue stripes. HDMI on the HSTX boards."},
    {"Scanlines", SI_INT, 0, 10, .visible = crt_on, .var = &S.crt_strength,
     .help = "How dark the lines between the picture's lines are."},
};

static const si_item_t sound[] = {
    {"Output", SI_RADIO, 0, MICRO_AUDIO_COUNT - 1, audio_opts, NULL, audio_ok, .get = get_audio, .set = set_audio,
     .help = "Board: its DAC or PWM (the picture plain DVI). HDMI: in the cable. Speaker, Headphones: the codec. "
             "DEL at power-on: Board."},
    {"Volume", SI_INT, 0, 10, .var = &S.volume, .help = "The SN76489's level."},
    {"Sound chip", SI_BOOL, .var = &S.sound, .help = "The SN76489's four channels."},
    {"Printer DAC", SI_BOOL, .var = &S.dac, .help = "A DAC on the printer port, as some games and demos play."},
};

static const si_item_t controls[] = {
    {"Gamepad", SI_RADIO, 0, MICRO_PAD_COUNT - 1, pad_opts, .var = &S.gamepad,
     .help = "The pad as the cursor keys, or as the BBC games' Z X : / with RETURN and SPACE."},
    {"A/S as CAPS", SI_BOOL, .var = &S.caps_ctrl, .help = "CAPS LOCK and CTRL where the BBC has them, on A and S."},
};

static const si_item_t system_items[] = {
    {"CPU clock", SI_RADIO, 0, 3, cpu_opts, NULL, cpu_ok, .get = get_cpu, .set = set_cpu,
     .help = "From the next start (the board restarts on leaving). If it fails to start, the build's comes back."},
    {"Speed", SI_RADIO, 0, 1, speed_opts, .var = &S.limit_speed,
     .help = "Real: paced by the sound, 50 frames a second. Unlimited: as fast as it goes."},
    {"Welcome screen", SI_BOOL, .var = &S.welcome, .help = "The turning BBC Micro when the board starts."},
    {"Clocks now", SI_INFO, .text = clocks_text, .help = "CPU, PSRAM and flash, as they run."},
    {"Version", SI_INFO, .text = version_text, .help = "FRANK MICRO: the BBC Micro for the FRANK boards. rh1.tech"},
};

static const si_cat_t cats[] = {
    {"Machine", machine, COUNT(machine), NULL}, {"Drives", drives, COUNT(drives), NULL},
    {"Picture", picture, COUNT(picture), NULL}, {"Sound", sound, COUNT(sound), NULL},
    {"Controls", controls, COUNT(controls), NULL}, {"System", system_items, COUNT(system_items), NULL},
};

static void run_settings(void) {
    static const settings_ui_ctx_t ctx = {.board = BOARD, .version = MICRO_VERSION, .cats = cats, .ncats = COUNT(cats)};
    settings_ui_run(&ctx);
}

/* ---- the screen ---- */

void micro_ui_init(void) {
    micro_mem_init();
    ui_init();
}

/* the BBC's RAM and sideways RAM, once b-em has them: lent too */
void micro_ui_emulator_up(void) {
    extern uint8_t *ram;
    micro_mem_add(ram, RAM_SIZE);
    for (int i = 0; i < ROM_NSLOT; i++) {
        const uintptr_t a = (uintptr_t)rom_slots[i].data;
        if (rom_slots[i].swram && a >= 0x20000000u && a < 0x20080000u) micro_mem_add((void *)a, ROM_SIZE);
    }
}

static bool screen_on(void) {
    input_set_ui_mode(true);
    ui_hal_reset_keys();
    if (!micro_mem_out()) {
        input_set_ui_mode(false);
        return false;
    }
    if (!mv_set_menus(true)) {
        printf("menus: no 640x480 on this output\n");
        micro_mem_in();
        input_set_ui_mode(false);
        return false;
    }
    return true;
}

static void screen_off(void) {
    mv_set_menus(false);
    micro_mem_in();
    input_set_ui_mode(false);
}

bool micro_ui_welcome(const char *notice) {
    if (!S.welcome || !screen_on()) return true;
    const welcome_ctx_t c = {.board = BOARD, .version = MICRO_VERSION, .clocks = clocks_text(),
                             .machine = S.model ? "MASTER 128" : "MODEL B", .notice = notice};
    const bool cut = welcome_run(&c);
    screen_off();
    return !cut;
}

void micro_ui_need_roms(void) {
    if (screen_on()) need_roms_draw(S.model ? "BBC Master 128" : "BBC Model B", MICRO_ROMS_DIR, micro_roms_files(S.model));
    frank_settings_boot_ok();   /* not the clocks' fault */
    printf("roms: waiting for them in " MICRO_ROMS_DIR "\n");
    for (uint32_t t = 0;; t++) {
        frank_watchdog_feed();
        frank_console_poll(NULL, NULL);
        sleep_ms(20);
        if (t % 100 != 99) continue;
        f_unmount("");
        if (frank_sd_mount() == FR_OK && (micro_roms_load(S.model) || micro_roms_load(!S.model))) frank_reboot_clean(false);
    }
}

/* ---- over the BBC ---- */

void micro_ui_menu(bool files) {
    const frank_settings_t before = S;
    char title[96], path[256];
    if (frank_disc_path(0)) bv_clean_name(name_of(frank_disc_path(0)), title, sizeof title);
    else snprintf(title, sizeof title, "%s", S.model ? "BBC Master 128" : "BBC Model B");
    if (!screen_on()) return;
    static uint8_t rgb[256][3] UI_PSRAM_BSS;
    memcpy(rgb, mv_rgb(), sizeof rgb);
    int stride;
    const uint8_t *shot = mv_shot(&stride);

    int load = 0, pending = -1;   /* load 1: into drive 0 and booted, 2: into drive 1 */
    bool from_menu = false;
    for (;;) {
        if (files) {
            const browser_ctx_t bc = {.board = BOARD, .version = MICRO_VERSION, .dir = S.dir, .dir_size = sizeof S.dir,
                                      .in_a = frank_disc_path(0), .in_b = frank_disc_path(1)};
            const browser_result_t r = browser_run(&bc, path, sizeof path);
            if (r == BROWSER_LOAD || r == BROWSER_MOUNT) {
                load = r == BROWSER_LOAD ? 1 : 2;
                break;
            }
            if (r == BROWSER_BACK && !from_menu) break;
            files = false;
            continue;
        }
        const ingame_ctx_t ic = {.shot = shot, .shot_stride = stride, .rgb = (const uint8_t (*)[3])rgb, .title = title,
                                 .disc = frank_disc_path(0) != NULL};
        const ig_result_t r = ingame_menu(&ic);
        if (r == IG_FILES) {
            files = from_menu = true;
            continue;
        }
        if (r == IG_SETTINGS) {
            run_settings();
            continue;
        }
        if (r != IG_RESUME) pending = r;
        break;
    }
    screen_off();

    /* the emulator is back: what changed, to work */
    if (S.audio != before.audio) audio_switch(S.audio);
    audio_set_volume(S.volume);
    mv_set_monitor(S.monitor);
    mv_set_fit(S.fit != 0);
    mv_set_voffset(S.voffset);
    mv_set_crt(S.crt, S.crt_strength);
    input_set_pad_map(S.gamepad);
    input_set_caps_ctrl(S.caps_ctrl != 0);
    frank_settings_apply_live();
    if (load) {
        const int drive = load == 1 ? 0 : 1;
        if (frank_disc_mount(drive, path) == 0) {
            snprintf(drive ? S.disk_b : S.disk_a, sizeof S.disk_a, "%s", path);
            if (load == 1) frank_disc_request_boot();
            printf("drive %d: %s\n", drive, path);
        } else {
            printf("cannot mount %s\n", path);
        }
    }
    switch (pending) {
    case IG_BOOT: frank_disc_request_boot(); break;
    case IG_BREAK:
        m6502_reset();
        video_reset();
        wd1770_reset();
        break;
    case IG_RESET: main_reset(); break;
    default: break;
    }
    if (memcmp(&S, &before, sizeof S)) frank_settings_save();
    if (S.model != before.model || S.cpu_mhz != before.cpu_mhz) {
        printf("settings: a new model or clock: restarting\n");
        frank_reboot_clean(false);
    }
    input_release_all();
    audio_resume();
}
