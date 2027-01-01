/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include <math.h>

#include "hw/audio/audio-input.h"
#include "hw/core/qdev.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/qdev-properties-system.h"
#include "qemu/audio.h"
#include "system/debug-channel.h"

#define TYPE_MICROPHONE "microphone"
OBJECT_DECLARE_SIMPLE_TYPE(Microphone, MICROPHONE)

#define MICROPHONE_BUFFER_MS 200
#define MICROPHONE_PREFILL_MS 40
#define MICROPHONE_CAPTURE_FRAMES 512
#define MICROPHONE_CAPTURE_CHANNELS 2
#define MICROPHONE_UNITY_GAIN_Q16 (1 << 16)

struct Microphone {
    DeviceState parent_obj;
    DebugChannel dbg;
    AudioInputSourcePort output;
    AudioBackend *audio_be;
    SWVoiceIn *voice;
    int32_t gain_mb;
    int64_t gain_q16;
    uint32_t sample_rate_hz;
    int16_t *fifo;
    size_t fifo_size;
    size_t fifo_head;
    size_t fifo_count;
    size_t prefill_frames;
    bool prefilling;
};

static void microphone_fifo_push(Microphone *s, const int16_t *frames, size_t frame_count) {
    for (size_t i = 0; i < frame_count; i++) {
        const int16_t *frame = &frames[i * MICROPHONE_CAPTURE_CHANNELS];

        if (s->fifo_count == s->fifo_size) {
            s->fifo_head = (s->fifo_head + 1) % s->fifo_size;
            s->fifo_count--;
        }
        s->fifo[(s->fifo_head + s->fifo_count) % s->fifo_size] = (frame[0] + frame[1]) / 2;
        s->fifo_count++;
    }
}

static void microphone_capture(void *opaque, int available_bytes) {
    Microphone *s = opaque;
    size_t remaining = available_bytes;

    while (remaining > 0) {
        int16_t frames[MICROPHONE_CAPTURE_FRAMES * MICROPHONE_CAPTURE_CHANNELS];
        size_t size = MIN(remaining, sizeof(frames));
        size_t bytes = audio_be_read(s->audio_be, s->voice, frames, size);

        if (bytes == 0) {
            break;
        }
        microphone_fifo_push(s, frames, bytes / (sizeof(frames[0]) * MICROPHONE_CAPTURE_CHANNELS));
        remaining -= bytes;
    }
}

static void microphone_start(AudioInputSourcePort *port, uint32_t sample_rate_hz) {
    Microphone *s = container_of(port, Microphone, output);
    struct audsettings settings = {
        .freq = sample_rate_hz,
        .nchannels = MICROPHONE_CAPTURE_CHANNELS,
        .fmt = AUDIO_FORMAT_S16,
    };

    if (!s->audio_be) {
        return;
    }
    if (s->sample_rate_hz != sample_rate_hz) {
        const char *name = DEVICE(s)->id ? DEVICE(s)->id : TYPE_MICROPHONE;

        s->voice = audio_be_open_in(s->audio_be, s->voice, name, s, microphone_capture, &settings);
        g_free(s->fifo);
        s->fifo_size = sample_rate_hz * MICROPHONE_BUFFER_MS / 1000;
        s->fifo = g_new(int16_t, s->fifo_size);
        s->prefill_frames = sample_rate_hz * MICROPHONE_PREFILL_MS / 1000;
        s->sample_rate_hz = sample_rate_hz;
    }
    s->fifo_head = 0;
    s->fifo_count = 0;
    s->prefilling = true;
    DEBUG_LOG(&s->dbg, "start: %u Hz\n", sample_rate_hz);
    audio_be_set_active_in(s->audio_be, s->voice, true);
}

static void microphone_stop(AudioInputSourcePort *port) {
    Microphone *s = container_of(port, Microphone, output);

    if (!s->voice) {
        return;
    }
    DEBUG_LOG(&s->dbg, "stop\n");
    audio_be_set_active_in(s->audio_be, s->voice, false);
}

static void microphone_read(AudioInputSourcePort *port, int16_t *frames, size_t frame_count) {
    Microphone *s = container_of(port, Microphone, output);
    size_t count = 0;

    if (!s->voice) {
        memset(frames, 0, frame_count * sizeof(frames[0]));
        return;
    }
    if (s->prefilling && s->fifo_count >= s->prefill_frames) {
        s->prefilling = false;
    }
    if (!s->prefilling) {
        count = MIN(frame_count, s->fifo_count);
    }
    for (size_t i = 0; i < count; i++) {
        int64_t sample = s->fifo[s->fifo_head] * s->gain_q16;

        frames[i] = MIN(MAX(sample >> 16, INT16_MIN), INT16_MAX);
        s->fifo_head = (s->fifo_head + 1) % s->fifo_size;
    }
    s->fifo_count -= count;
    if (count < frame_count && !s->prefilling) {
        DEBUG_LOG(&s->dbg, "underrun: %zu of %zu frames\n", count, frame_count);
        s->prefilling = true;
    }
    memset(frames + count, 0, (frame_count - count) * sizeof(frames[0]));
}

static void microphone_realize(DeviceState *dev, Error **_errp) {
    Microphone *s = MICROPHONE(dev);

    debug_channel_init_device(&s->dbg, dev);
    s->gain_q16 = lround(MICROPHONE_UNITY_GAIN_Q16 * pow(10.0, s->gain_mb / 2000.0));
    if (!audio_be_check(&s->audio_be, NULL)) {
        DEBUG_LOG(&s->dbg, "no audio backend, the microphone is silent\n");
    }
}

static void microphone_unrealize(DeviceState *dev) {
    Microphone *s = MICROPHONE(dev);

    if (s->voice) {
        audio_be_set_active_in(s->audio_be, s->voice, false);
        audio_be_close_in(s->audio_be, s->voice);
        s->voice = NULL;
    }
    g_free(s->fifo);
    s->fifo = NULL;
    debug_channel_cleanup(&s->dbg);
}

/*
 * The frames on the output line are the converter input at 0 dB gain: full
 * scale is the converter's full-scale input. The default gain is measured: a
 * phone microphone next to a laptop loudspeaker made its converter at 0 dB
 * read 31 dB less than the laptop microphone captured.
 */
static const Property microphone_properties[] = {
    DEFINE_AUDIO_PROPERTIES(Microphone, audio_be),
    DEFINE_PROP_INT32("gain", Microphone, gain_mb, -3100),
};

static void microphone_init(Object *obj) {
    Microphone *s = MICROPHONE(obj);

    audio_input_source_port_init(&s->output, DEVICE(obj), "OUT", AUDIO_INPUT_SOURCE(obj));
    audio_input_source_port_add_pins(&s->output, "A", "B");
}

static void microphone_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    AudioInputSourceClass *source_class = AUDIO_INPUT_SOURCE_CLASS(klass);

    device_class_set_props(dc, microphone_properties);
    dc->realize = microphone_realize;
    dc->unrealize = microphone_unrealize;
    source_class->start = microphone_start;
    source_class->stop = microphone_stop;
    source_class->read = microphone_read;
}

static const TypeInfo microphone_types[] = {
    {
        .name = TYPE_MICROPHONE,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(Microphone),
        .instance_init = microphone_init,
        .class_init = microphone_class_init,
        .interfaces = (const InterfaceInfo[]) {
            { TYPE_AUDIO_INPUT_SOURCE },
            { }
        },
    },
};

DEFINE_TYPES(microphone_types)
