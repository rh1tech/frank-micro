/*
 * frank-micro — BBC Micro for RP2350 (b-em port)
 * ui.h — the firmware UI: the welcome screen, the file browser (F11), the
 *        settings (F12), and what they are built from.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * https://github.com/rh1tech/frank-micro
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The look is the BBC's own MODE 7: a teletext page in the eight teletext
 * colours, the BBC's character set (the MOS 1.20 font, from the OS ROM in
 * flash), double-height headings, separated mosaic graphics, and a Fastext
 * bar of four coloured keys along the bottom. The shape is the siblings'
 * (frank-c64, frank-apple, frank-amiga): the settings a list on the left and
 * the chosen entry on the right, the file browser a list with a status line.
 *
 * Everything draws into the BBC framebuffer that is not on screen (video.h)
 * and ui_present() copies what changed onto the screen after vertical sync,
 * so a redraw never flickers. The emulation is stopped while a window is
 * open; on close b-em repaints from its next frame. Palette entries 0..7 are
 * the BBC's, 16..31 the UI's, so the colours the BBC set never change.
 */
#ifndef FRANK_UI_H
#define FRANK_UI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define UI_W 320
#define UI_H 240
#define UI_FONT_W 8
#define UI_FONT_H 8
#define UI_COLS (UI_W / UI_FONT_W)   /* 40, as MODE 7 */

/* ---- the UI's palette: 16..31 (ui_gfx.c sets them) ---- */
enum {
    U_BLACK = 16,   /* the eight teletext colours */
    U_RED,
    U_GREEN,
    U_YELLOW,
    U_BLUE,
    U_MAGENTA,
    U_CYAN,
    U_WHITE,
    U_DKBLUE,       /* a panel's ground, a step above black */
    U_DKCYAN,       /* the unfocused selection */
    U_GREY,         /* dim text, things not there */
    U_DKGREY,       /* rules, the empty part of a bar */
};

/* ---- ui_gfx.c: drawing ---- */

void ui_gfx_init(void);   /* the UI's palette entries */
/* A window's session: ui_begin() copies the picture to the buffer off
 * screen and sends the drawing there; ui_present() shows what changed,
 * after vertical sync; ui_end() shows the rest. */
void ui_begin(void);
void ui_present(void);
void ui_end(void);

void ui_fill(int x, int y, int w, int h, uint8_t c);
void ui_px(int x, int y, uint8_t c);
/* the BBC's characters, 8x8: transparent ground; returns the end x */
int ui_text(int x, int y, const char *s, uint8_t fg);
int ui_text_n(int x, int y, const char *s, int max_chars, uint8_t fg);
/* opaque: each character cell on `bg` */
int ui_text_bg(int x, int y, const char *s, uint8_t fg, uint8_t bg);
/* teletext double height: 8x16 */
int ui_text_dh(int x, int y, const char *s, uint8_t fg);
/* double width and height: 16x16 */
int ui_text_big(int x, int y, const char *s, uint8_t fg);
int ui_text_w(const char *s);
/* a disc's name to show: no directory, no extension, at most max_chars
 * (a '~' where it was cut) */
void ui_short_name(char *dst, size_t n, const char *path, int max_chars);
/* the BBC's character: eight rows, bit 7 the leftmost pixel */
const uint8_t *ui_font_glyph(char ch);
void ui_text_center(int x0, int x1, int y, const char *s, uint8_t fg);
void ui_text_right(int x1, int y, const char *s, uint8_t fg);

/* a separated mosaic block (teletext's separated graphics): a w x h cell
 * with its right and bottom pixel rows left as ground */
void ui_sep_block(int x, int y, int w, int h, uint8_t c);
/* the teletext page's furniture */
void ui_page(const char *page, const char *title);              /* header row + title band */
void ui_band(int y, int h, uint8_t bg);                          /* a full-width coloured band */
void ui_panel(int x0, int y0, int x1, int y1, const char *title, uint8_t accent, bool focused);
/* the Fastext bar on rows 216..231: four coloured keys and their meaning;
 * NULL leaves one out */
void ui_fastext(const char *red, const char *green, const char *yellow, const char *cyan);
/* a line on the footer row (232..239) */
void ui_footer(const char *s, uint8_t fg);

/* ---- ui_key.c: keys for the UI, with auto-repeat ---- */

/* HID usage codes, the ones the UI reads */
#define UIK_ENTER      0x28
#define UIK_ESCAPE     0x29
#define UIK_BACKSPACE  0x2A
#define UIK_TAB        0x2B
#define UIK_SPACE      0x2C
#define UIK_F11        0x44
#define UIK_F12        0x45
#define UIK_HOME       0x4A
#define UIK_PGUP       0x4B
#define UIK_DELETE     0x4C
#define UIK_END        0x4D
#define UIK_PGDN       0x4E
#define UIK_RIGHT      0x4F
#define UIK_LEFT       0x50
#define UIK_DOWN       0x51
#define UIK_UP         0x52
#define UIK_KP_ENTER   0x58

/* The next key press (a HID usage code, with auto-repeat on the navigation
 * keys), or -1 after timeout_ms (-1: wait). Polls the inputs, the console
 * and the watchdog meanwhile. */
int ui_key(int timeout_ms);
void ui_key_flush(void);
/* the letter or digit a usage code stands for (a-z, 0-9), or 0 */
char ui_key_char(int usage);

/* ---- ui_shell.c: the welcome screen and the requests ---- */

/* The welcome screen with the board's facts, about eight seconds (any key
 * cuts it short). `notice`: a line in red, or NULL. */
void ui_shell_welcome(const char *notice);
/* a message box that stays until any key */
void ui_notice(const char *title, const char *line1, const char *line2);
/* a Yes/No request; true on Yes */
bool ui_confirm(const char *title, const char *text);

/* ---- ui_files.c: the file browser (F11) ---- */
void ui_files_run(void);

/* ---- ui_menu.c: the settings (F12) ---- */
void ui_menu_run(void);

#ifdef __cplusplus
}
#endif

#endif /* FRANK_UI_H */
