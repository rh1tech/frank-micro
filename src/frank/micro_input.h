/*
 * frank-micro — BBC Micro for RP2350 (b-em port)
 * input.h — keyboards and pads, frank-sdk's, as the BBC and the UI see them.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * https://github.com/rh1tech/frank-micro
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef FRANK_INPUT_BRIDGE_H
#define FRANK_INPUT_BRIDGE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void input_init(void);

/* Pump frank-sdk's inputs and sort the key events: to b-em's key matrix,
 * or, while a window is open, to the UI's queue. The hotkeys (F11, F12,
 * PrintScreen, Pause = BREAK, Ctrl+Alt+Del) are acted on here. Called once a
 * frame by the emulation and by the UI. */
void input_poll(void);

/* A window is open: keys go to the UI (input_ui_key), the pad's buttons
 * become keys, nothing reaches the BBC. */
void input_set_ui_mode(bool ui);
bool input_ui_key(uint8_t *usage, bool *down);

/* The hotkeys' requests, read and cleared by the frame hook. */
bool input_take_files_request(void);
bool input_take_settings_request(void);

/* A key event from the console (~C key ...~, the bench): delivered through
 * the keyboards' path, one per poll, after `wait_polls` further polls.
 * False when the queue is full. */
bool input_inject(uint8_t usage, bool down, uint8_t wait_polls);

/* Release every BBC key (after a window, a reset). */
void input_release_all(void);

/* the gamepad's BBC keys: 0 off, 1 cursor keys, 2 Z X : / */
enum { MICRO_PAD_OFF = 0, MICRO_PAD_ARROWS, MICRO_PAD_ZX, MICRO_PAD_COUNT };
void input_set_pad_map(int map);
/* CAPS LOCK and CTRL on the A and S keys */
void input_set_caps_ctrl(bool on);

#ifdef __cplusplus
}
#endif

#endif /* FRANK_INPUT_BRIDGE_H */
