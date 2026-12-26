/*
 * frank-micro — BBC Micro for RP2350 (b-em port)
 * ui.h — the firmware's menus in the emulator's flow.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * https://github.com/rh1tech/frank-micro
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The menus are frank-build's, frank-idtech1's, frank-c64's and frank-cpc's
 * (src/ui/), at 640x480 in 256 colours, in MODE 7's look: a teletext page,
 * the SAA5050's letters in double height for the headings, the choice in a
 * yellow band, Fastext's four colours. The welcome screen (a BBC Micro and
 * its monitor turning in wireframe), the file browser (F11), the menu over
 * the paused BBC (F12, a pad's Select + Start or Home) and the settings
 * from it. Their screen is the emulator's SRAM, lent while they are shown
 * (micro_mem.c), so nothing of the emulator runs meanwhile; what they
 * change in it is put to work once it is back.
 */
#ifndef FRANK_UI_H
#define FRANK_UI_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* the menus' memory (after the video) */
void micro_ui_init(void);
/* b-em is up: its RAM and sideways RAM may be lent too */
void micro_ui_emulator_up(void);
/* The welcome screen (when set; notice: a line in red or NULL). True: what
 * starts at power-on may start (no button cut it short). */
bool micro_ui_welcome(const char *notice);
/* The model's ROMs are not on the card: says which, and restarts once they are */
void micro_ui_need_roms(void);
/* Over the running BBC, between frames: the menu (F12), or the file browser
 * straight away (F11). Returns with the BBC running again. */
void micro_ui_menu(bool files);

#ifdef __cplusplus
}
#endif

#endif /* FRANK_UI_H */
