/*
 * QEMU audio backend for the browser (emscripten)
 *
 * SPDX-License-Identifier: MIT
 *
 * The mixeng output goes into a single-producer/single-consumer ring in
 * the wasm heap.  The heap is a SharedArrayBuffer under -pthread, so the
 * web page's AudioWorklet reads the ring on the audio render thread: no
 * message per buffer, and nothing copied on the browser's main thread.
 *
 * The ring is static: its address never changes, so the page can map it once
 * before qemu has opened a voice.  Writes are paced on the host clock: a guest
 * that renders faster than real time would otherwise bank its lead in the
 * ring as latency.  A short write stops audio_generic_run_buffer_out(), the
 * mixeng buffer fills, and the device's callback stops being asked for
 * samples.
 *
 * Devices write nothing while the guest is quiet, so the page cannot tell a
 * stream that ended from one that renders slowly by the write cursor alone.
 * @streaming tells it: it drops when the mixeng turns the voice off, and no
 * frames follow until the voice is turned on again.
 */

#include "qemu/osdep.h"
#include "qemu/module.h"
#include "qemu/audio.h"
#include "qemu/atomic.h"
#include "qemu/host-utils.h"
#include "qemu/timer.h"
#include "qom/object.h"

#include <emscripten.h>

#include "audio_int.h"

#define TYPE_AUDIO_WASM "audio-wasm"
OBJECT_DECLARE_SIMPLE_TYPE(AudioWasm, AUDIO_WASM)

struct AudioWasm {
    AudioMixengBackend parent_obj;
};

#define WASM_AUDIO_MAGIC        0x57534e44  /* "WSND" */
#define WASM_AUDIO_MAX_CHANNELS 2
/*
 * Power of two, 5.5 s at 48 kHz: room for the cushion the player banks
 * while the guest renders slower than real time.
 */
#define WASM_AUDIO_RING_FRAMES  262144

/*
 * Header fields are int32 so the page can view them as one Int32Array and use
 * Atomics on the two cursors.  The consumer writes @read, @underruns and the
 * playback stats, which qemu never reads.  The producer writes @write and
 * @streaming, and zeroes both cursors when it opens a voice.  The page
 * writes @active.  Both cursors are free-running frame counters, so their
 * difference is the fill level even after they wrap.
 */
typedef struct WasmAudioRing {
    int32_t magic;
    int32_t capacity;                   /* frames, power of two */
    int32_t channels;
    int32_t freq;
    int32_t read;
    int32_t write;
    int32_t active;
    int32_t generation;                 /* bumped whenever the format changes */
    int32_t underruns;
    int32_t gap_frames;                 /* output frames silenced by dropouts */
    int32_t prime_ms;                   /* current cushion */
    int32_t rate_milli;                 /* producer speed, 1000 = real time */
    int32_t streaming;                  /* a stream has frames still to come */
    int32_t drained_frames;             /* skipped by playing faster */
    int32_t cut_frames;                 /* skipped by the delay cap */
    int32_t stretched_frames;           /* replayed by playing slower */
    int16_t data[WASM_AUDIO_RING_FRAMES * WASM_AUDIO_MAX_CHANNELS];
} WasmAudioRing;

static WasmAudioRing wasm_audio_ring = {
    .magic = WASM_AUDIO_MAGIC,
    .capacity = WASM_AUDIO_RING_FRAMES,
};

/* Exported to JS: the ring's wasm heap offset, valid from startup. */
EMSCRIPTEN_KEEPALIVE
void *wasm_audio_ring_ptr(void)
{
    return &wasm_audio_ring;
}

/* How far the paced writes may catch up after the device fell behind. */
#define WASM_AUDIO_PACE_SLACK_NS (100 * SCALE_MS)

typedef struct WasmVoiceOut {
    HWVoiceOut hw;
    RateCtl rate;
    bool listening;
    bool unpaced;       /* wasm_enable_out() writes the end of a stream */
    int64_t pace_start;
    uint64_t pace_frames;
} WasmVoiceOut;

static void wasm_pace_start(WasmVoiceOut *w)
{
    w->pace_start = qemu_clock_get_ns(QEMU_CLOCK_REALTIME);
    w->pace_frames = 0;
}

/* Frames that may be written now to keep pace with the host clock. */
static size_t wasm_pace_room(WasmVoiceOut *w, uint32_t freq)
{
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_REALTIME);
    int64_t due = w->pace_start +
        muldiv64(w->pace_frames, NANOSECONDS_PER_SECOND, freq);

    if (now - due > WASM_AUDIO_PACE_SLACK_NS) {
        w->pace_start = now - WASM_AUDIO_PACE_SLACK_NS;
        w->pace_frames = 0;
        due = w->pace_start;
    }
    return now > due ? muldiv64(now - due, freq, NANOSECONDS_PER_SECOND) : 0;
}

static size_t wasm_write(HWVoiceOut *hw, void *buf, size_t len)
{
    WasmVoiceOut *w = (WasmVoiceOut *) hw;
    WasmAudioRing *ring = &wasm_audio_ring;
    size_t bpf = hw->info.bytes_per_frame;
    const int16_t *src = buf;
    bool listening = qatomic_read(&ring->active);
    int32_t rd, wr, used;
    size_t frames, room, n;

    if (listening != w->listening) {
        /*
         * The rate control only counts what the silent path consumed, so its
         * debt grows for as long as the ring was carrying the audio instead.
         * Restart it on the edge: otherwise the first silent buffer is asked
         * to make up every second spent playing, swallows whatever it is
         * offered, and only then resets itself.
         */
        w->listening = listening;
        audio_rate_start(&w->rate);
        wasm_pace_start(w);
    }

    if (!listening) {
        /*
         * Nobody is listening: consume at the nominal rate so the guest's
         * audio pipeline keeps draining instead of wedging.
         */
        return w->unpaced ? len
                          : audio_rate_get_bytes(&w->rate, &hw->info, len);
    }

    frames = len / bpf;
    if (!w->unpaced) {
        frames = MIN(frames, wasm_pace_room(w, hw->info.freq));
    }
    rd = qatomic_load_acquire(&ring->read);
    wr = ring->write;
    used = wr - rd;
    room = (used >= 0 && used < ring->capacity) ? ring->capacity - used : 0;
    if (frames > room) {
        frames = room;
    }

    n = 0;
    while (n < frames) {
        size_t pos =
            (size_t) ((uint32_t) (wr + n) & (WASM_AUDIO_RING_FRAMES - 1));
        size_t run = MIN(frames - n, WASM_AUDIO_RING_FRAMES - pos);

        memcpy(&ring->data[pos * ring->channels],
               &src[n * ring->channels],
               run * ring->channels * sizeof(int16_t));
        n += run;
    }

    qatomic_store_release(&ring->write, wr + (int32_t) n);
    w->pace_frames += n;
    return n * bpf;
}

static int wasm_init_out(HWVoiceOut *hw, struct audsettings *as)
{
    WasmVoiceOut *w = (WasmVoiceOut *) hw;
    WasmAudioRing *ring = &wasm_audio_ring;

    if (as->nchannels > WASM_AUDIO_MAX_CHANNELS) {
        return -1;
    }

    /* The ring carries native-endian S16 frames; mixeng converts for us. */
    as->fmt = AUDIO_FORMAT_S16;
    as->big_endian = false;

    audio_pcm_init_info(&hw->info, as);
    hw->samples = 4096;

    qatomic_set(&ring->read, 0);
    qatomic_set(&ring->write, 0);
    ring->channels = as->nchannels;
    ring->freq = as->freq;
    qatomic_store_release(&ring->generation, ring->generation + 1);

    w->listening = qatomic_read(&ring->active);
    audio_rate_start(&w->rate);
    wasm_pace_start(w);
    return 0;
}

static void wasm_fini_out(HWVoiceOut *hw)
{
    WasmAudioRing *ring = &wasm_audio_ring;

    ring->freq = 0;
    qatomic_set(&ring->streaming, 0);
    qatomic_store_release(&ring->generation, ring->generation + 1);
}

/*
 * The mixeng turns the voice off once its last device has stopped and the
 * mix has gone to the backend, and while the VM is stopped.  Either way no
 * frames follow until it is turned on again, which is what @streaming says.
 */
static void wasm_enable_out(HWVoiceOut *hw, bool enable)
{
    WasmVoiceOut *w = (WasmVoiceOut *) hw;

    if (enable) {
        audio_rate_start(&w->rate);
        wasm_pace_start(w);
    } else if (!hw->enabled) {
        /*
         * The end of a stream.  The mixeng does not run the buffer again,
         * and the pacing may have left the stream's last frames in it:
         * they go into the ring now, or they would open the next stream.
         * A VM stop comes here with hw->enabled set and keeps them for the
         * resume.
         */
        w->unpaced = true;
        audio_generic_run_buffer_out(hw);
        w->unpaced = false;
        hw->pending_emul = 0;
    }
    qatomic_store_release(&wasm_audio_ring.streaming, enable);
}

static void audio_wasm_class_init(ObjectClass *klass, const void *data)
{
    AudioMixengBackendClass *k = AUDIO_MIXENG_BACKEND_CLASS(klass);

    k->max_voices_out = 1;
    k->max_voices_in = 0;
    k->voice_size_out = sizeof(WasmVoiceOut);

    k->init_out = wasm_init_out;
    k->fini_out = wasm_fini_out;
    k->write = wasm_write;
    k->buffer_get_free = audio_generic_buffer_get_free;
    k->run_buffer_out = audio_generic_run_buffer_out;
    k->enable_out = wasm_enable_out;
}

static const TypeInfo audio_types[] = {
    {
        .name = TYPE_AUDIO_WASM,
        .parent = TYPE_AUDIO_MIXENG_BACKEND,
        .instance_size = sizeof(AudioWasm),
        .class_init = audio_wasm_class_init,
    },
};

DEFINE_TYPES(audio_types)
module_obj(TYPE_AUDIO_WASM);
