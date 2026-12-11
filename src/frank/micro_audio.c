/*
 * frank-micro — BBC Micro for RP2350 (b-em port)
 * audio.c — the SN76489 to frank-sdk's sound output, and the frame pacing.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * https://github.com/rh1tech/frank-micro
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "micro_audio.h"

#include <stdio.h>
#include <string.h>

#include "frank/audio.h"
#include "frank/platform.h"
#include "frank/video.h"
#include "frank_settings.h"
#include "pico.h"
#include "pico/stdlib.h"
#include "pico/util/buffer.h"
#include "x_gui.h"

/* a frame of the output: 44100 / 50 */
#define FRAME_FRAMES (MICRO_AUDIO_RATE / 50)
/* two frames of silence ahead of the first sample: b-em hands its sound
 * over in 28 ms blocks, not once a frame */
#define LEAD_FRAMES (2 * FRAME_FRAMES)

static bool have_output;
static int out_asked;
static int volume = 8;          /* 0..10 */
static bool muted;
static uint32_t frames_written;
static uint32_t paced_consumed;
static uint64_t paced_time_us;
static uint32_t starved_exits, timeout_exits, dropped;

static frank_audio_out_t to_sdk(int out) {
    switch (out) {
    case MICRO_AUDIO_HDMI: return FRANK_AUDIO_HDMI;
    case MICRO_AUDIO_I2S: return FRANK_AUDIO_I2S;
    case MICRO_AUDIO_PWM: return FRANK_AUDIO_PWM;
    case MICRO_AUDIO_SPEAKER: return FRANK_AUDIO_SPEAKER;
    case MICRO_AUDIO_HEADPHONES: return FRANK_AUDIO_HEADPHONES;
    case MICRO_AUDIO_HAT: return FRANK_AUDIO_HAT;
    default: return FRANK_AUDIO_AUTO;
    }
}

bool audio_available(int out) {
    if (out == MICRO_AUDIO_AUTO) return true;
    if (out < 0 || out >= MICRO_AUDIO_COUNT) return false;
    return frank_audio_available(to_sdk(out));
}

void audio_init(int out, int vol) {
    out_asked = out;
    int got = frank_audio_init(to_sdk(out), MICRO_AUDIO_RATE);
    if (got < 0 && out != MICRO_AUDIO_AUTO) got = frank_audio_init(FRANK_AUDIO_AUTO, MICRO_AUDIO_RATE);
    have_output = got >= 0;
    frank_audio_set_volume(0);
    audio_set_volume(vol);
    audio_resume();
}

void audio_switch(int out) {
    out_asked = out;
    int got = frank_audio_switch(to_sdk(out), MICRO_AUDIO_RATE);
    if (got < 0 && out != MICRO_AUDIO_AUTO) got = frank_audio_switch(FRANK_AUDIO_AUTO, MICRO_AUDIO_RATE);
    have_output = got >= 0;
    audio_resume();
}

const char *audio_name(void) {
    return have_output ? frank_audio_name() : "none";
}

void audio_set_volume(int v) {
    volume = v < 0 ? 0 : v > 10 ? 10 : v;
}

void audio_set_mute(bool mute) {
    muted = mute;
}

/* ---- b-em's audio buffer pool (x_gui.h) ---- */

#define BEM_SAMPLES 882   /* mono samples b-em fills per buffer */

bool x_gui_audio_init_failed;

static int16_t s_mono[BEM_SAMPLES];
static mem_buffer_t s_mem = {.size = sizeof(s_mono), .bytes = (uint8_t *)s_mono, .flags = 0};
static struct audio_format s_fmt;
static struct audio_buffer_format s_bfmt = {.format = &s_fmt, .sample_stride = 2};
static struct audio_buffer s_buf = {.buffer = &s_mem, .format = &s_bfmt, .max_sample_count = BEM_SAMPLES};
static struct audio_buffer_pool s_pool;

struct audio_buffer_pool *x_gui_audio_init(uint freq) {
    s_fmt.sample_freq = freq;
    s_fmt.format = AUDIO_BUFFER_FORMAT_PCM_S16;
    s_fmt.channel_count = 1;
    x_gui_audio_init_failed = false;
    return &s_pool;
}

struct audio_buffer *take_audio_buffer(struct audio_buffer_pool *ac, bool block) {
    (void)ac;
    (void)block;
    s_buf.sample_count = 0;
    return &s_buf;
}

/* 31250 Hz in, 44100 Hz out: an exact rational step. `acc` counts in units
 * of 1/44100 s; each output sample advances it by 31250, and an input sample
 * is taken each time it passes 44100. Linear between the two inputs. */
#define IN_RATE 31250

static uint32_t acc;
static int32_t prev_s, cur_s;

static void put(uint32_t *out, unsigned n) {
    unsigned done = 0;
    while (done < n) {
        unsigned took = frank_audio_write(out + done, n - done);
        if (!took) {
            dropped += n - done;   /* the ring is full: running fast */
            break;
        }
        done += took;
    }
    frames_written += done;
}

void give_audio_buffer(struct audio_buffer_pool *ac, struct audio_buffer *buffer) {
    (void)ac;
    if (!have_output) return;
    const int16_t *src = (const int16_t *)buffer->buffer->bytes;
    const uint32_t n = buffer->sample_count;
    const int32_t gain = muted ? 0 : (volume * 256) / 10;   /* 8.8 */
    static uint32_t out[256];
    unsigned k = 0;
    for (uint32_t i = 0; i < n; i++) {
        prev_s = cur_s;
        cur_s = (src[i] * gain) >> 8;
        /* the output samples that fall between prev and cur */
        while (acc < MICRO_AUDIO_RATE) {
            const int32_t s = prev_s + (int32_t)(((int64_t)(cur_s - prev_s) * acc) / MICRO_AUDIO_RATE);
            const uint32_t u = (uint16_t)(int16_t)s;
            out[k++] = u | u << 16;
            if (k == 256) {
                put(out, k);
                k = 0;
            }
            acc += IN_RATE;
        }
        acc -= MICRO_AUDIO_RATE;
    }
    if (k) put(out, k);
}

/* ---- the pacing ---- */

void audio_pace(bool limit) {
    /* The output's clock paces the machine: a frame ends when the output has
     * taken a frame's worth since the last one (50 fps), unless it has
     * nothing left to take (an emulator slower than real time does not wait
     * on a ring it already starved). Without an output: the clock. */
    if (!limit) {
        paced_consumed = have_output ? frank_audio_consumed() : 0;
        paced_time_us = time_us_64();
        frank_watchdog_feed();
        return;
    }
    const uint64_t deadline = paced_time_us + 20000;
    if (have_output) {
        const absolute_time_t give_up = make_timeout_time_ms(40);
        for (;;) {
            const uint32_t c = frank_audio_consumed();
            if ((int32_t)(c - paced_consumed) >= FRAME_FRAMES) {
                paced_consumed += FRAME_FRAMES;
                if ((int32_t)(c - paced_consumed) > 2 * FRAME_FRAMES) paced_consumed = c;
                break;
            }
            if (frank_audio_free() >= FRANK_AUDIO_RING - 32) {
                /* starved: nothing drains, the clock paces this frame */
                while (time_us_64() < deadline) frank_watchdog_feed();
                paced_consumed = c;
                starved_exits++;
                break;
            }
            if (time_reached(give_up)) {
                paced_consumed = c;
                timeout_exits++;
                break;
            }
            frank_watchdog_feed();
            tight_loop_contents();
        }
        paced_time_us = time_us_64();
        return;
    }
    while (time_us_64() < deadline) {
        frank_watchdog_feed();
        tight_loop_contents();
    }
    paced_time_us = time_us_64() > deadline + 20000 ? time_us_64() : deadline;
}

void audio_resume(void) {
    if (have_output) {
        static const uint32_t silence[64];
        for (int n = LEAD_FRAMES; n > 0; n -= 64) frank_audio_write(silence, n > 64 ? 64 : (unsigned)n);
        paced_consumed = frank_audio_consumed();
    }
    paced_time_us = time_us_64();
}

uint32_t audio_frames_written(void) {
    return frames_written;
}

void audio_report(void) {
    printf("audio: %s, written %lu, ring %u of %u, starved exits %lu, timeouts %lu, dropped %lu\n",
           audio_name(), (unsigned long)frames_written,
           have_output ? (unsigned)(FRANK_AUDIO_RING - frank_audio_free()) : 0u, (unsigned)FRANK_AUDIO_RING,
           (unsigned long)starved_exits, (unsigned long)timeout_exits, (unsigned long)dropped);
}

/* ---- xip_stream stub ----
 * b-em's audio.c streams flash-resident PCM samples (disc noise) through the
 * sector_read xip_stream DMA helper; the drive noise is compiled out. */
#include "xip_stream.h"
struct xip_stream_dma *xip_stream_head;
void xip_stream_init(void) {}
void xip_stream_dma_start(struct xip_stream_dma *dma) { if (dma) dma->state = COMPLETE; }
void xip_stream_dma_cancel(struct xip_stream_dma *dma) { if (dma) dma->state = NONE; }
void xip_stream_dma_poll(void) {}

/* DEL held at power-on (frank-sdk: plain DVI this boot, no HDMI sound): a
 * saved HDMI sound back to Auto, now and saved, so the next boots start in
 * DVI too */
void audio_dvi_check(void) {
    static bool done;
    if (done || !frank_video_dvi_forced()) return;
    done = true;
    if (g_frank_settings.audio != MICRO_AUDIO_HDMI) return;
    g_frank_settings.audio = MICRO_AUDIO_AUTO;
    audio_switch(MICRO_AUDIO_AUTO);
    frank_settings_save();
    printf("audio: DEL at power-on: auto, saved\n");
}
