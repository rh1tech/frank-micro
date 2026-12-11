/*
 * frank-micro — BBC Micro for RP2350 (b-em port)
 * input.c — keyboards and pads, frank-sdk's, as the BBC and the UI see them.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * https://github.com/rh1tech/frank-micro
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * frank-sdk merges the USB, PS/2 and NES inputs the board has and hands out
 * keys as HID usage codes and pads as FRANK_PAD_* bits. b-em's keyboard
 * takes ALLEGRO_KEY_* codes and places them on the BBC's matrix by position
 * (keyboard.c allegro2bbc): F1..F10 are f0..f9, Tab TAB, Caps Lock CAPS LOCK,
 * Ctrl CTRL, End COPY, the arrows the cursor keys, ` the _/£ key.
 *
 * Hotkeys: F11 the file browser, F12 the settings, PrintScreen a
 * screenshot, Pause BREAK (SHIFT/CTRL-BREAK with them held), Ctrl+Alt+Del
 * a hard reset of the BBC. Select+Start on a pad opens the file browser.
 */
#include "micro_input.h"

#include <string.h>

#include "allegro5/allegro.h"
#include "frank/input.h"
#include "frank_screenshot.h"
#include "pico/stdlib.h"

extern void key_down(int code);
extern void key_up(int code);
extern void key_clear(void);
extern void main_reset(void);
extern void m6502_reset(void);
extern void video_reset(void);
extern void wd1770_reset(void);

#define HID_CAPS_LOCK 0x39
#define HID_F11 0x44
#define HID_F12 0x45
#define HID_PRTSC 0x46
#define HID_PAUSE 0x48
#define HID_DELETE 0x4C
#define MOD_CTRL 0x11
#define MOD_ALT 0x44

/* HID usage -> ALLEGRO_KEY_*, 0 = nothing on the BBC */
static const uint8_t hid_to_allegro[256] = {
    [0x04] = ALLEGRO_KEY_A, [0x05] = ALLEGRO_KEY_B, [0x06] = ALLEGRO_KEY_C, [0x07] = ALLEGRO_KEY_D,
    [0x08] = ALLEGRO_KEY_E, [0x09] = ALLEGRO_KEY_F, [0x0A] = ALLEGRO_KEY_G, [0x0B] = ALLEGRO_KEY_H,
    [0x0C] = ALLEGRO_KEY_I, [0x0D] = ALLEGRO_KEY_J, [0x0E] = ALLEGRO_KEY_K, [0x0F] = ALLEGRO_KEY_L,
    [0x10] = ALLEGRO_KEY_M, [0x11] = ALLEGRO_KEY_N, [0x12] = ALLEGRO_KEY_O, [0x13] = ALLEGRO_KEY_P,
    [0x14] = ALLEGRO_KEY_Q, [0x15] = ALLEGRO_KEY_R, [0x16] = ALLEGRO_KEY_S, [0x17] = ALLEGRO_KEY_T,
    [0x18] = ALLEGRO_KEY_U, [0x19] = ALLEGRO_KEY_V, [0x1A] = ALLEGRO_KEY_W, [0x1B] = ALLEGRO_KEY_X,
    [0x1C] = ALLEGRO_KEY_Y, [0x1D] = ALLEGRO_KEY_Z,
    [0x1E] = ALLEGRO_KEY_1, [0x1F] = ALLEGRO_KEY_2, [0x20] = ALLEGRO_KEY_3, [0x21] = ALLEGRO_KEY_4,
    [0x22] = ALLEGRO_KEY_5, [0x23] = ALLEGRO_KEY_6, [0x24] = ALLEGRO_KEY_7, [0x25] = ALLEGRO_KEY_8,
    [0x26] = ALLEGRO_KEY_9, [0x27] = ALLEGRO_KEY_0,
    [0x28] = ALLEGRO_KEY_ENTER, [0x29] = ALLEGRO_KEY_ESCAPE, [0x2A] = ALLEGRO_KEY_BACKSPACE,
    [0x2B] = ALLEGRO_KEY_TAB, [0x2C] = ALLEGRO_KEY_SPACE, [0x2D] = ALLEGRO_KEY_MINUS,
    [0x2E] = ALLEGRO_KEY_EQUALS, [0x2F] = ALLEGRO_KEY_OPENBRACE, [0x30] = ALLEGRO_KEY_CLOSEBRACE,
    [0x31] = ALLEGRO_KEY_BACKSLASH, [0x32] = ALLEGRO_KEY_BACKSLASH, [0x33] = ALLEGRO_KEY_SEMICOLON,
    [0x34] = ALLEGRO_KEY_QUOTE, [0x35] = ALLEGRO_KEY_TILDE, [0x36] = ALLEGRO_KEY_COMMA,
    [0x37] = ALLEGRO_KEY_FULLSTOP, [0x38] = ALLEGRO_KEY_SLASH, [0x39] = ALLEGRO_KEY_CAPSLOCK,
    [0x3A] = ALLEGRO_KEY_F1, [0x3B] = ALLEGRO_KEY_F2, [0x3C] = ALLEGRO_KEY_F3, [0x3D] = ALLEGRO_KEY_F4,
    [0x3E] = ALLEGRO_KEY_F5, [0x3F] = ALLEGRO_KEY_F6, [0x40] = ALLEGRO_KEY_F7, [0x41] = ALLEGRO_KEY_F8,
    [0x42] = ALLEGRO_KEY_F9, [0x43] = ALLEGRO_KEY_F10,
    [0x49] = ALLEGRO_KEY_INSERT, [0x4A] = ALLEGRO_KEY_HOME, [0x4B] = ALLEGRO_KEY_PGUP,
    [0x4C] = ALLEGRO_KEY_DELETE, [0x4D] = ALLEGRO_KEY_END, [0x4E] = ALLEGRO_KEY_PGDN,
    [0x4F] = ALLEGRO_KEY_RIGHT, [0x50] = ALLEGRO_KEY_LEFT, [0x51] = ALLEGRO_KEY_DOWN, [0x52] = ALLEGRO_KEY_UP,
    [0x53] = ALLEGRO_KEY_NUMLOCK, [0x54] = ALLEGRO_KEY_PAD_SLASH, [0x55] = ALLEGRO_KEY_PAD_ASTERISK,
    [0x56] = ALLEGRO_KEY_PAD_MINUS, [0x57] = ALLEGRO_KEY_PAD_PLUS, [0x58] = ALLEGRO_KEY_PAD_ENTER,
    [0x59] = ALLEGRO_KEY_PAD_1, [0x5A] = ALLEGRO_KEY_PAD_2, [0x5B] = ALLEGRO_KEY_PAD_3,
    [0x5C] = ALLEGRO_KEY_PAD_4, [0x5D] = ALLEGRO_KEY_PAD_5, [0x5E] = ALLEGRO_KEY_PAD_6,
    [0x5F] = ALLEGRO_KEY_PAD_7, [0x60] = ALLEGRO_KEY_PAD_8, [0x61] = ALLEGRO_KEY_PAD_9,
    [0x62] = ALLEGRO_KEY_PAD_0, [0x63] = ALLEGRO_KEY_PAD_DELETE, [0x64] = ALLEGRO_KEY_BACKSLASH2,
    [0xE0] = ALLEGRO_KEY_LCTRL, [0xE1] = ALLEGRO_KEY_LSHIFT, [0xE2] = ALLEGRO_KEY_ALT,
    [0xE4] = ALLEGRO_KEY_RCTRL, [0xE5] = ALLEGRO_KEY_RSHIFT, [0xE6] = ALLEGRO_KEY_ALTGR,
};

static struct {
    bool ui_mode;
    bool files_request, settings_request;
    bool reset_combo_was;
    bool caps_ctrl;
    int pad_map;
    uint8_t mods;
    uint8_t down[32];   /* the Allegro codes held on the BBC, a bit each */
} S;

/* ---- the UI's key queue ---- */
#define UQ 32
static struct { uint8_t usage; bool down; } uq[UQ];
static unsigned uq_head, uq_tail;

static void uq_put(uint8_t usage, bool down) {
    if (uq_head - uq_tail >= UQ) return;
    uq[uq_head % UQ].usage = usage;
    uq[uq_head % UQ].down = down;
    uq_head++;
}

bool input_ui_key(uint8_t *usage, bool *down) {
    if (uq_tail == uq_head) return false;
    *usage = uq[uq_tail % UQ].usage;
    *down = uq[uq_tail % UQ].down;
    uq_tail++;
    return true;
}

/* ---- the BBC's keys ---- */

static void bbc_key(int code, bool down) {
    if (code <= 0 || code >= 256) return;
    const bool was = (S.down[code >> 3] >> (code & 7)) & 1;
    if (down == was) return;
    if (down) {
        S.down[code >> 3] |= (uint8_t)(1u << (code & 7));
        key_down(code);
    } else {
        S.down[code >> 3] &= (uint8_t)~(1u << (code & 7));
        key_up(code);
    }
}

void input_release_all(void) {
    for (int c = 1; c < 256; c++) bbc_key(c, false);
    memset(S.down, 0, sizeof(S.down));
    key_clear();
}

/* BREAK: the 6502 and the chips reset, the RAM kept (b-em's F12) */
static void bbc_break(void) {
    m6502_reset();
    video_reset();
    wd1770_reset();
}

/* ---- keys from the console ---- */
#define IQ 128
static struct { uint8_t usage; bool down; uint8_t wait; } iq[IQ];
static unsigned iq_head, iq_tail;
static uint8_t inj_mods;

bool input_inject(uint8_t usage, bool down, uint8_t wait_polls) {
    if (iq_head - iq_tail >= IQ) return false;
    iq[iq_head % IQ].usage = usage;
    iq[iq_head % IQ].down = down;
    iq[iq_head % IQ].wait = wait_polls;
    iq_head++;
    return true;
}

static void on_key(uint8_t key, bool down, uint8_t mods) {
    S.mods = mods;
    switch (key) {
    case HID_F11:
        if (down && !S.ui_mode) S.files_request = true;
        else if (S.ui_mode) uq_put(key, down);
        return;
    case HID_F12:
        if (down && !S.ui_mode) S.settings_request = true;
        else if (S.ui_mode) uq_put(key, down);
        return;
    case HID_PRTSC:
        if (down && !S.ui_mode) g_frank_screenshot_pending = true;
        return;
    case HID_PAUSE:
        if (down && !S.ui_mode) bbc_break();
        return;
    default:
        break;
    }
    /* Ctrl+Alt+Del: a hard reset (any Ctrl, any Alt) */
    if (key == HID_DELETE && (mods & MOD_CTRL) && (mods & MOD_ALT)) {
        if (down && !S.reset_combo_was && !S.ui_mode) {
            input_release_all();
            main_reset();
        }
        S.reset_combo_was = down;
        return;
    }
    if (S.ui_mode) {
        if (key < 0xE0) uq_put(key, down);
        return;
    }
    int code = hid_to_allegro[key];
    if (S.caps_ctrl) {
        if (code == ALLEGRO_KEY_A) code = ALLEGRO_KEY_CAPSLOCK;
        else if (code == ALLEGRO_KEY_S) code = ALLEGRO_KEY_LCTRL;
    }
    bbc_key(code, down);
}

/* ---- pads ---- */

/* the pad as keys while a window is open (frank-c64's map) */
static const struct { uint32_t bit; uint8_t usage; } pad_ui_keys[] = {
    {FRANK_PAD_UP, 0x52}, {FRANK_PAD_DOWN, 0x51}, {FRANK_PAD_LEFT, 0x50}, {FRANK_PAD_RIGHT, 0x4F},
    {FRANK_PAD_SOUTH, 0x28}, {FRANK_PAD_START, 0x28}, {FRANK_PAD_EAST, 0x29}, {FRANK_PAD_WEST, 0x2A},
    {FRANK_PAD_L1, 0x4B}, {FRANK_PAD_R1, 0x4E}, {FRANK_PAD_SELECT, 0x45},
};
static uint32_t pad_ui_held, pad_bbc_held;
static bool pad_combo_was;

/* the pad's BBC keys, per preset: up down left right fire1 fire2 start select */
static const uint8_t pad_keys[MICRO_PAD_COUNT][8] = {
    {0},
    {ALLEGRO_KEY_UP, ALLEGRO_KEY_DOWN, ALLEGRO_KEY_LEFT, ALLEGRO_KEY_RIGHT,
     ALLEGRO_KEY_ENTER, ALLEGRO_KEY_SPACE, ALLEGRO_KEY_ENTER, ALLEGRO_KEY_ESCAPE},
    /* the usual BBC game keys: Z left, X right, : up, / down (: is ') */
    {ALLEGRO_KEY_QUOTE, ALLEGRO_KEY_SLASH, ALLEGRO_KEY_Z, ALLEGRO_KEY_X,
     ALLEGRO_KEY_ENTER, ALLEGRO_KEY_SPACE, ALLEGRO_KEY_ENTER, ALLEGRO_KEY_ESCAPE},
};

static uint32_t pad_actions(uint32_t p) {
    uint32_t a = 0;
    if (p & FRANK_PAD_UP) a |= 1u << 0;
    if (p & FRANK_PAD_DOWN) a |= 1u << 1;
    if (p & FRANK_PAD_LEFT) a |= 1u << 2;
    if (p & FRANK_PAD_RIGHT) a |= 1u << 3;
    if (p & (FRANK_PAD_SOUTH | FRANK_PAD_NORTH)) a |= 1u << 4;
    if (p & (FRANK_PAD_EAST | FRANK_PAD_WEST)) a |= 1u << 5;
    if (p & FRANK_PAD_START) a |= 1u << 6;
    if (p & FRANK_PAD_SELECT) a |= 1u << 7;
    return a;
}

static void pads_poll(void) {
    const uint32_t pad = frank_input_pad(0) | frank_input_pad(1);
    if (S.ui_mode) {
        for (unsigned i = 0; i < sizeof(pad_ui_keys) / sizeof(pad_ui_keys[0]); i++) {
            const bool down = (pad & pad_ui_keys[i].bit) != 0, was = (pad_ui_held & pad_ui_keys[i].bit) != 0;
            if (down != was) uq_put(pad_ui_keys[i].usage, down);
        }
        pad_ui_held = pad;
        return;
    }
    const bool combo = (pad & FRANK_PAD_SELECT) && (pad & FRANK_PAD_START);
    if (combo && !pad_combo_was) S.files_request = true;
    pad_combo_was = combo;

    const uint32_t a = combo ? 0 : pad_actions(pad);
    const int map = S.pad_map;
    for (int i = 0; i < 8; i++) {
        const uint32_t bit = 1u << i;
        if ((a ^ pad_bbc_held) & bit) {
            const int code = map > 0 && map < MICRO_PAD_COUNT ? pad_keys[map][i] : 0;
            if (code) {
                if (a & bit) key_down(code);
                else key_up(code);
            }
        }
    }
    pad_bbc_held = a;
}

void audio_dvi_check(void);   /* the audio module */

void input_poll(void) {
    frank_input_poll();
    audio_dvi_check();   /* DEL at power-on: the sound off HDMI */
    frank_key_t ev;
    while (frank_input_key(&ev)) on_key(ev.key, ev.down, ev.modifiers);

    if (iq_tail != iq_head) {
        if (iq[iq_tail % IQ].wait) {
            iq[iq_tail % IQ].wait--;
        } else {
            const uint8_t u = iq[iq_tail % IQ].usage;
            const bool d = iq[iq_tail % IQ].down;
            iq_tail++;
            if (u >= 0xE0 && u <= 0xE7) {
                const uint8_t m = (uint8_t)(1u << (u - 0xE0));
                inj_mods = d ? (uint8_t)(inj_mods | m) : (uint8_t)(inj_mods & ~m);
            }
            on_key(u, d, inj_mods);
        }
    }
    pads_poll();
}

void input_init(void) {
    memset(&S, 0, sizeof(S));
    S.pad_map = MICRO_PAD_ZX;
    frank_input_init();
}

void input_set_ui_mode(bool ui) {
    if (ui == S.ui_mode) return;
    S.ui_mode = ui;
    /* keys held across the switch must not stay pressed on the other side */
    input_release_all();
    pad_bbc_held = 0;
    uq_head = uq_tail = 0;
    pad_ui_held = frank_input_pad(0) | frank_input_pad(1);
}

bool input_take_files_request(void) {
    const bool r = S.files_request;
    S.files_request = false;
    return r;
}

bool input_take_settings_request(void) {
    const bool r = S.settings_request;
    S.settings_request = false;
    return r;
}

void input_set_pad_map(int map) {
    if (map < 0 || map >= MICRO_PAD_COUNT) map = MICRO_PAD_OFF;
    input_release_all();
    pad_bbc_held = 0;
    S.pad_map = map;
}

void input_set_caps_ctrl(bool on) {
    input_release_all();
    S.caps_ctrl = on;
}
