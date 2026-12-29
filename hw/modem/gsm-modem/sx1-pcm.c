/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/core/irq.h"

#include "sx1-pcm.h"

#define SX1_PCM_RATE_HZ 8000
#define SX1_PCM_BLOCK_MS 20
#define SX1_PCM_BLOCK_NS (SX1_PCM_BLOCK_MS * SCALE_MS)
#define SX1_PCM_VOICE_BUFFER_MS 60
/* After PcmClose the modem firmware plays four silent blocks before it stops the DSP and replies. */
#define SX1_PCM_CLOSING_BLOCKS 4

/* The mixing gains that the modem firmware gives to the DSP, 0x8000 stands for 1. */
#define SX1_PCM_RECORD_GAIN 0x6000
#define SX1_PCM_PLAY_BOTH_GAIN 0x6000
#define SX1_PCM_PLAY_DOWNLINK_GAIN 0x7000

static int sx1_pcm_get_play_gain(enum Sx1PcmRoute route) {
    switch (route) {
        case SX1_PCM_ROUTE_BOTH:
            return SX1_PCM_PLAY_BOTH_GAIN;
        case SX1_PCM_ROUTE_DOWNLINK:
            return SX1_PCM_PLAY_DOWNLINK_GAIN;
        case SX1_PCM_ROUTE_UPLINK:
            return 0;
    }
    g_assert_not_reached();
}

static void sx1_pcm_scale(int16_t *frames, const int16_t *source, int gain) {
    for (size_t i = 0; i < SX1_PCM_BLOCK_FRAMES; i++)
        frames[i] = (source[i] * gain) >> 15;
}

static void sx1_pcm_request_block(Sx1Pcm *s) {
    s->position = 0;
    qemu_irq_raise(s->sync);
}

static void sx1_pcm_start_dsp(Sx1Pcm *s) {
    static const AudioLineFormat FORMAT = {
        .sample_rate_hz = SX1_PCM_RATE_HZ,
        .channels = 1,
        .packet_ms = SX1_PCM_BLOCK_MS,
        .buffer_ms = SX1_PCM_VOICE_BUFFER_MS,
    };

    if (s->state == SX1_PCM_STATE_RECORD) {
        audio_input_start(s->microphone, SX1_PCM_RATE_HZ);
    } else {
        audio_line_start(s->voice, 0, &FORMAT);
    }
    s->is_dsp_running = true;
    s->block_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + SX1_PCM_BLOCK_NS;
    timer_mod_ns(&s->block_timer, s->block_ns);
}

void sx1_pcm_reset(Sx1Pcm *s) {
    if (s->is_dsp_running) {
        timer_del(&s->block_timer);
        if (s->state == SX1_PCM_STATE_RECORD) {
            audio_input_stop(s->microphone);
        } else {
            audio_line_stop(s->voice, 0);
        }
    }
    s->state = SX1_PCM_STATE_IDLE;
    s->is_dsp_running = false;
    qemu_irq_lower(s->sync);
}

/* The DSP drops the samples of a block that the application processor has not taken yet. */
static void sx1_pcm_record_block(Sx1Pcm *s, bool is_block_done) {
    int16_t frames[SX1_PCM_BLOCK_FRAMES];

    audio_input_read(s->microphone, frames, SX1_PCM_BLOCK_FRAMES);
    if (!is_block_done)
        return;
    sx1_pcm_scale(s->block, frames, SX1_PCM_RECORD_GAIN);
    sx1_pcm_request_block(s);
}

static void sx1_pcm_play_silence(Sx1Pcm *s) {
    static const int16_t SILENCE[SX1_PCM_BLOCK_FRAMES];

    audio_line_write(s->voice, 0, SILENCE, SX1_PCM_BLOCK_FRAMES);
}

static void sx1_pcm_play_block(Sx1Pcm *s, bool is_block_done) {
    int16_t frames[SX1_PCM_BLOCK_FRAMES];

    if (!is_block_done) {
        sx1_pcm_play_silence(s);
        return;
    }
    sx1_pcm_scale(frames, s->block, sx1_pcm_get_play_gain(s->route));
    audio_line_write(s->voice, 0, frames, SX1_PCM_BLOCK_FRAMES);
    sx1_pcm_request_block(s);
}

static void sx1_pcm_handle_block(void *opaque) {
    Sx1Pcm *s = opaque;
    bool is_block_done = s->position == SX1_PCM_BLOCK_FRAMES;

    if (s->state == SX1_PCM_STATE_PLAY_CLOSING && s->closing_blocks == 0) {
        sx1_pcm_reset(s);
        s->handle_closed(s->opaque);
        return;
    }
    if (!is_block_done && s->state != SX1_PCM_STATE_PLAY_CLOSING)
        DEBUG_LOG(s->dbg, "PCM block is late: %u words\n", s->position);

    switch (s->state) {
        case SX1_PCM_STATE_IDLE:
            return;
        case SX1_PCM_STATE_RECORD:
            sx1_pcm_record_block(s, is_block_done);
            break;
        case SX1_PCM_STATE_PLAY:
            sx1_pcm_play_block(s, is_block_done);
            break;
        case SX1_PCM_STATE_PLAY_CLOSING:
            sx1_pcm_play_silence(s);
            s->closing_blocks--;
            break;
    }
    s->block_ns += SX1_PCM_BLOCK_NS;
    timer_mod_ns(&s->block_timer, s->block_ns);
}

/* The DSP starts after the first block, so that a silent block comes first in a recording and playback is one ahead. */
static void sx1_pcm_finish_block(Sx1Pcm *s) {
    qemu_irq_lower(s->sync);
    if (s->is_dsp_running)
        return;
    sx1_pcm_start_dsp(s);
    if (s->state == SX1_PCM_STATE_PLAY)
        sx1_pcm_play_block(s, true);
}

uint16_t sx1_pcm_transfer(Sx1Pcm *s, uint16_t value) {
    bool is_streaming = s->state == SX1_PCM_STATE_RECORD || s->state == SX1_PCM_STATE_PLAY;
    uint16_t reply = 0;

    if (!is_streaming || s->position == SX1_PCM_BLOCK_FRAMES)
        return 0;
    if (s->state == SX1_PCM_STATE_RECORD) {
        reply = s->block[s->position];
    } else {
        s->block[s->position] = value;
    }
    s->position++;
    if (s->position == SX1_PCM_BLOCK_FRAMES)
        sx1_pcm_finish_block(s);
    return reply;
}

static bool sx1_pcm_open(Sx1Pcm *s, enum Sx1PcmState state) {
    if (s->state != SX1_PCM_STATE_IDLE) {
        DEBUG_GUEST_ERROR(s->dbg, "The PCM stream is already open\n");
        return false;
    }
    s->state = state;
    memset(s->block, 0, sizeof(s->block));
    sx1_pcm_request_block(s);
    return true;
}

bool sx1_pcm_record(Sx1Pcm *s) {
    return sx1_pcm_open(s, SX1_PCM_STATE_RECORD);
}

/* The modem firmware takes an unknown route for the downlink. */
bool sx1_pcm_play(Sx1Pcm *s, uint8_t route) {
    if (!sx1_pcm_open(s, SX1_PCM_STATE_PLAY))
        return false;
    s->route = route <= SX1_PCM_ROUTE_UPLINK ? route : SX1_PCM_ROUTE_DOWNLINK;
    if (s->route != SX1_PCM_ROUTE_DOWNLINK)
        DEBUG_UNIMP(s->dbg, "PCM playback into the uplink\n");
    return true;
}

void sx1_pcm_close(Sx1Pcm *s) {
    if (s->state == SX1_PCM_STATE_PLAY_CLOSING)
        return;
    if (s->state == SX1_PCM_STATE_PLAY && s->is_dsp_running) {
        s->state = SX1_PCM_STATE_PLAY_CLOSING;
        s->closing_blocks = SX1_PCM_CLOSING_BLOCKS;
        qemu_irq_lower(s->sync);
        return;
    }
    sx1_pcm_reset(s);
    s->handle_closed(s->opaque);
}

void sx1_pcm_init(
    Sx1Pcm *s,
    DeviceState *dev,
    const DebugChannel *dbg,
    void (*handle_closed)(void *opaque),
    void *opaque
) {
    s->dbg = dbg;
    s->handle_closed = handle_closed;
    s->opaque = opaque;
    timer_init_ns(&s->block_timer, QEMU_CLOCK_VIRTUAL, sx1_pcm_handle_block, s);
    ssi_target_port_init(&s->ssc, dev, "SSC", SSI_TARGET(dev));
    ssi_target_port_add_serial_pins(&s->ssc, "SSCCLK", "MTSR", "MRST");
    qdev_init_gpio_out_named(dev, &s->sync, "PCM_SYNC", 1);
    s->microphone = audio_input_bus_init(dev, "MIC1");
    audio_input_bus_add_pins(s->microphone, "MICP1", "MICN1");
    s->voice = audio_line_bus_init(dev, "EP2");
    audio_line_bus_add_pins(s->voice, "EPP2", "EPN2");
}

void sx1_pcm_finalize(Sx1Pcm *s) {
    timer_deinit(&s->block_timer);
}
