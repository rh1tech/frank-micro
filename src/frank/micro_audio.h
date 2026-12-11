/*
 * frank-micro — BBC Micro for RP2350 (b-em port)
 * audio.h — the SN76489 to frank-sdk's sound output, and the frame pacing.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * https://github.com/rh1tech/frank-micro
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * b-em renders the sound chip at 31250 Hz, mono, and hands over 882 samples
 * at a time (give_audio_buffer). They are resampled to 44.1 kHz stereo into
 * frank_audio's ring, which the output (HDMI, I2S DAC, PWM) drains; and
 * audio_pace() holds the emulator after each 50 Hz frame until the output
 * has taken a frame's worth, which keeps it at real speed and the sound
 * continuous. Without a sound output the pacing falls back to the clock.
 */
#ifndef FRANK_AUDIO_BRIDGE_H
#define FRANK_AUDIO_BRIDGE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MICRO_AUDIO_RATE 44100

/* the sound outputs the settings offer */
enum { MICRO_AUDIO_AUTO = 0, MICRO_AUDIO_HDMI, MICRO_AUDIO_I2S, MICRO_AUDIO_PWM,
       MICRO_AUDIO_SPEAKER, MICRO_AUDIO_HEADPHONES, MICRO_AUDIO_HAT, MICRO_AUDIO_COUNT };

void audio_init(int out, int volume);
void audio_switch(int out);
/* From the input poll: after DEL at power-on (DVI), the sound off HDMI */
void audio_dvi_check(void);
bool audio_available(int out);
const char *audio_name(void);      /* frank-sdk's name of the output in use */
void audio_set_volume(int volume); /* 0..10 */
void audio_set_mute(bool mute);

/* After each emulated frame: hold until the output has played it (or, with
 * `limit` false, not at all). Feeds the watchdog and polls the console. */
void audio_pace(bool limit);
/* The emulator was stopped (a window was open): start the pacing afresh. */
void audio_resume(void);

/* frames the emulator produced, frames the output took; for ~C stat~ */
uint32_t audio_frames_written(void);
void audio_report(void);

#ifdef __cplusplus
}
#endif

#endif /* FRANK_AUDIO_BRIDGE_H */
