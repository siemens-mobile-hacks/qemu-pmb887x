/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "regs.h"
#include "w218x.h"

#define FRAME_BITS 32
#define FRAME_CHANNELS 2
#define HALF_BITS 16
#define BURST_FRAMES 64

/* The bits of AUDIO_ROUTE_CNTL.ROUTE0, ROUTE4 and ROUTE6; data passes only through open gates. */
#define GATES_FROM_HOST (BIT(0) | BIT(4))
#define GATES_TO_HOST (BIT(1) | BIT(5))
#define GATE_FROM_CHIP BIT(6)
#define GATE_TO_CHIP BIT(7)

/* Measured on a W2182: the SSI receiver takes every bit of a 1.4112 MHz line 13 times. */
#define SSI_SAMPLES_PER_BIT 13

/* The SSI port has the lines of the host only with this code of SSI_CNTL.ROUTE. */
#define SSI_ROUTE_HOST 1

typedef enum AudioSource AudioSource;

/* The SRC_SEL codes of the port routes. */
enum AudioSource {
    AUDIO_SOURCE_HOST = 0,
    AUDIO_SOURCE_CHIP = 1,
    AUDIO_SOURCE_TRANSMITTER = 2,
};

/* The three port routes share the field layout. */
static AudioSource route_get_source(uint32_t route) {
    return (route & W218X_AUDIO_PORT0_ROUTE_SRC_SEL) >> W218X_AUDIO_PORT0_ROUTE_SRC_SEL_SHIFT;
}

static bool route_has_external_clock(uint32_t route) {
    return route & W218X_AUDIO_PORT0_ROUTE_EXT_CLOCK;
}

static bool route_has_gates(W218xState *s, uint32_t gates) {
    return (s->audio.routes.gates & gates) == gates;
}

static bool route_connects_ssi(W218xState *s) {
    const W218xAudioRoutes *routes = &s->audio.routes;
    return routes->ssi == SSI_ROUTE_HOST && route_get_source(routes->to_host) != AUDIO_SOURCE_TRANSMITTER;
}

/* The transmitter runs on the clock of the host while the host is the master of its words. */
bool w218x_audio_route_has_host_clock(W218xState *s) {
    uint32_t route = s->audio.routes.to_host;

    if (w218x_audio_is_ssi_enabled(s))
        return true;
    return route_get_source(route) == AUDIO_SOURCE_TRANSMITTER && !route_has_external_clock(route);
}

bool w218x_audio_route_is_receiver_external(W218xState *s) {
    return route_has_external_clock(s->audio.routes.to_receiver);
}

/* Measured on a W2182: another port that takes the same source without its clock silences the audio chip. */
static bool route_plays_source(W218xState *s, AudioSource source) {
    const W218xAudioRoutes *routes = &s->audio.routes;
    bool is_blocked_by_host = route_get_source(routes->to_host) == source && !route_has_external_clock(routes->to_host);
    bool is_blocked_by_receiver =
        route_get_source(routes->to_receiver) == source && !route_has_external_clock(routes->to_receiver);

    if (route_get_source(routes->to_chip) != source || !route_has_external_clock(routes->to_chip))
        return false;
    return route_has_gates(s, GATE_TO_CHIP) && !is_blocked_by_host && !is_blocked_by_receiver;
}

static bool route_plays_host(W218xState *s) {
    return route_plays_source(s, AUDIO_SOURCE_HOST) && route_has_gates(s, GATES_FROM_HOST);
}

bool w218x_audio_route_plays_transmitter(W218xState *s) {
    return route_plays_source(s, AUDIO_SOURCE_TRANSMITTER);
}

/* The receiver clocks the audio chip itself. */
static bool route_receiver_clocks_chip(W218xState *s) {
    uint32_t route = s->audio.routes.to_receiver;
    return route_get_source(route) == AUDIO_SOURCE_CHIP && !route_has_external_clock(route);
}

static I2SFormat route_get_chip_out_format(W218xState *s) {
    if (route_plays_host(s))
        return s->audio.lines.host_in_format;
    if (w218x_audio_route_plays_transmitter(s) && s->audio.tx.is_enabled) {
        return (I2SFormat) {
            .sample_rate_hz = w218x_audio_get_transmit_hz(s),
            .channels = FRAME_CHANNELS,
        };
    }
    return (I2SFormat) { };
}

static I2SFormat route_get_chip_in_format(W218xState *s) {
    if (route_receiver_clocks_chip(s) && s->audio.rx.is_enabled) {
        return (I2SFormat) {
            .sample_rate_hz = w218x_audio_get_receive_hz(s),
            .channels = FRAME_CHANNELS,
        };
    }
    if (route_get_source(s->audio.routes.to_host) == AUDIO_SOURCE_CHIP)
        return s->audio.lines.host_out_format;
    return (I2SFormat) { };
}

/* The sample rate of the clock that the host takes from its source, 0 while the host is the master. */
static uint32_t route_get_host_clock_hz(W218xState *s) {
    const W218xAudioLines *lines = &s->audio.lines;
    uint32_t route = s->audio.routes.to_host;

    if (!route_has_external_clock(route))
        return 0;
    switch (route_get_source(route)) {
        case AUDIO_SOURCE_HOST:
            return lines->host_in_format.sample_rate_hz;
        case AUDIO_SOURCE_CHIP:
            /* Measured on a W2182: a receiver that clocks the audio chip stops the clock of the chip. */
            return route_receiver_clocks_chip(s) ? 0 : i2s_rx_get_clock(lines->chip_in);
        case AUDIO_SOURCE_TRANSMITTER:
            return s->audio.tx.is_enabled ? w218x_audio_get_transmit_hz(s) : 0;
    }
    return 0;
}

void w218x_audio_route_update(W218xState *s) {
    W218xAudioLines *lines = &s->audio.lines;
    I2SFormat chip_out_format = route_get_chip_out_format(s);
    I2SFormat chip_in_format = route_get_chip_in_format(s);

    if (!i2s_format_is_equal(&lines->chip_out_format, &chip_out_format)) {
        lines->chip_out_format = chip_out_format;
        i2s_tx_configure(lines->chip_out, &chip_out_format);
    }
    if (!i2s_format_is_equal(&lines->chip_in_format, &chip_in_format)) {
        lines->chip_in_format = chip_in_format;
        i2s_rx_configure(lines->chip_in, &chip_in_format);
    }
    i2s_source_port_set_clock(&lines->host_out, route_get_host_clock_hz(s));
}

void w218x_audio_route_apply(W218xState *s) {
    s->audio.routes = (W218xAudioRoutes) {
        .gates = s->mm[W218X_AUDIO_ROUTE_CNTL / 4],
        .to_host = s->mm[W218X_AUDIO_PORT0_ROUTE / 4],
        .to_chip = s->mm[W218X_AUDIO_PORT1_ROUTE / 4],
        .to_receiver = s->mm[W218X_AUDIO_PORT2_ROUTE / 4],
        .ssi = (s->mm[W218X_SSI_CNTL / 4] & W218X_SSI_CNTL_ROUTE) >> W218X_SSI_CNTL_ROUTE_SHIFT,
    };
    s->audio.lines.host_frames_count = 0;
    s->audio.lines.slot = 0;
}

/* The bits that a receiver takes from a line when it starts @delay bit clocks after the first bit of the sample. */
static uint32_t route_shift_frame(uint32_t *last, uint32_t frame, int delay) {
    uint64_t bits = ((uint64_t) *last << FRAME_BITS) | frame;

    *last = frame;
    return bits >> (delay > 0 ? FRAME_BITS - delay : -delay);
}

static uint32_t route_pack_samples(const int16_t *samples, uint32_t channels) {
    uint32_t left = (uint16_t) samples[0];
    uint32_t right = channels == FRAME_CHANNELS ? (uint16_t) samples[1] : 0;

    return (left << HALF_BITS) | right;
}

static void route_unpack_frame(uint32_t frame, int16_t *samples, uint32_t channels) {
    samples[0] = frame >> HALF_BITS;
    if (channels == FRAME_CHANNELS)
        samples[1] = frame;
}

static void route_push_host_frames(W218xAudioLines *lines, const uint32_t *frames, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        if (lines->host_frames_count == W218X_AUDIO_LINE_FRAMES) {
            lines->host_frames_start = (lines->host_frames_start + 1) % W218X_AUDIO_LINE_FRAMES;
            lines->host_frames_count--;
        }
        lines->host_frames[(lines->host_frames_start + lines->host_frames_count) % W218X_AUDIO_LINE_FRAMES] = frames[i];
        lines->host_frames_count++;
    }
}

static uint32_t route_pop_host_frame(W218xAudioLines *lines) {
    if (!lines->host_frames_count)
        return 0;

    uint32_t frame = lines->host_frames[lines->host_frames_start];
    lines->host_frames_start = (lines->host_frames_start + 1) % W218X_AUDIO_LINE_FRAMES;
    lines->host_frames_count--;
    return frame;
}

static void route_send_to_chip(W218xState *s, const uint32_t *frames, uint32_t count) {
    int16_t samples[BURST_FRAMES * FRAME_CHANNELS];

    for (uint32_t i = 0; i < count; i++)
        route_unpack_frame(frames[i], &samples[i * FRAME_CHANNELS], FRAME_CHANNELS);
    i2s_tx_write(s->audio.lines.chip_out, samples, count);
}

void w218x_audio_route_send(W218xState *s, const uint32_t *frames, uint32_t count) {
    if (w218x_audio_route_plays_transmitter(s))
        route_send_to_chip(s, frames, count);
    if (route_get_source(s->audio.routes.to_host) == AUDIO_SOURCE_TRANSMITTER)
        route_push_host_frames(&s->audio.lines, frames, count);
}

static void route_configure_host_in(I2SSink *sink, const I2SFormat *format) {
    W218xState *s = W218X(OBJECT(sink));

    w218x_audio_sync(s);
    s->audio.lines.host_in_format = *format;
    w218x_audio_update(s);
}

static void route_receive_host_frames(W218xState *s, const uint32_t *frames, uint32_t count, uint32_t frames_left) {
    W218xAudioLines *lines = &s->audio.lines;
    uint32_t route = s->audio.routes.to_receiver;

    if (route_get_source(route) != AUDIO_SOURCE_HOST || !route_has_external_clock(route) ||
        w218x_audio_is_ssi_enabled(s))
        return;

    uint32_t frame_ticks = w218x_clock_get_reference_hz(s) / lines->host_in_format.sample_rate_hz;
    uint64_t tick = w218x_clock_get_reference_ticks(s) - (uint64_t) frames_left * frame_ticks;
    uint32_t mode = (s->mm[W218X_PORT2_FORMAT / 4] & W218X_PORT2_FORMAT_MODE) >> W218X_PORT2_FORMAT_MODE_SHIFT;
    /* Measured on a W2182: only the lower bit of MODE matters. */
    int delay = (int) (mode & 1) - (int) lines->host_in_format.data_delay;
    uint32_t received[BURST_FRAMES];

    for (uint32_t i = 0; i < count; i++)
        received[i] = route_shift_frame(&lines->receiver_shift_frame, frames[i], delay);
    w218x_audio_receive(s, received, count, tick, frame_ticks);
}

static void route_write_host_in(I2SSink *sink, const int16_t *samples, size_t frame_count) {
    W218xState *s = W218X(OBJECT(sink));
    W218xAudioLines *lines = &s->audio.lines;
    uint32_t channels = lines->host_in_format.channels;
    bool is_open = route_has_gates(s, GATES_FROM_HOST);

    if (route_plays_host(s))
        i2s_tx_write(lines->chip_out, samples, frame_count);

    w218x_audio_sync(s);
    while (frame_count) {
        uint32_t frames[BURST_FRAMES] = { };
        uint32_t count = MIN(frame_count, BURST_FRAMES);

        for (uint32_t i = 0; i < count && is_open; i++)
            frames[i] = route_pack_samples(&samples[i * channels], channels);
        samples += count * channels;
        frame_count -= count;

        lines->ssi_frame = frames[count - 1];
        if (route_get_source(s->audio.routes.to_host) == AUDIO_SOURCE_HOST)
            route_push_host_frames(lines, frames, count);
        route_receive_host_frames(s, frames, count, frame_count);
    }
}

static void route_configure_host_out(I2SSource *source, const I2SFormat *format) {
    W218xState *s = W218X(OBJECT(source));

    w218x_audio_sync(s);
    s->audio.lines.host_out_format = *format;
    s->audio.lines.host_frames_count = 0;
    w218x_audio_update(s);
}

static uint32_t route_get_slots(W218xState *s) {
    return ((s->mm[W218X_SSI_CNTL / 4] & W218X_SSI_CNTL_SLOTS) >> W218X_SSI_CNTL_SLOTS_SHIFT) + 1;
}

/* Measured on a W2182: on the clock of the host the transmitter sends in one slot of a frame of SSI_CNTL.SLOTS. */
static uint32_t route_mask_slots(W218xState *s, uint32_t frame) {
    static const uint32_t HALF_MASKS[FRAME_CHANNELS] = { 0xFFFF0000, 0x0000FFFF };
    W218xAudioLines *lines = &s->audio.lines;
    uint32_t slots = route_get_slots(s);

    for (int i = 0; i < FRAME_CHANNELS; i++) {
        if (lines->slot)
            frame &= ~HALF_MASKS[i];
        lines->slot = (lines->slot + 1) % slots;
    }
    return frame;
}

static void route_transmit_to_host(W218xState *s, uint32_t *frames, uint32_t count) {
    const W218xAudioLines *lines = &s->audio.lines;
    uint32_t frame_ticks = w218x_clock_get_reference_hz(s) / lines->host_out_format.sample_rate_hz;
    uint64_t tick = w218x_clock_get_reference_ticks(s) - (uint64_t) (count - 1) * frame_ticks;

    w218x_audio_transmit(s, frames, count, tick, frame_ticks);
}

static int route_get_host_out_delay(W218xState *s) {
    const W218xAudioLines *lines = &s->audio.lines;
    uint32_t mode = (s->mm[W218X_I2S_FORMAT / 4] & W218X_I2S_FORMAT_MODE) >> W218X_I2S_FORMAT_MODE_SHIFT;
    uint32_t source_delay = route_get_source(s->audio.routes.to_host) == AUDIO_SOURCE_TRANSMITTER ?
        mode & 1 : lines->host_in_format.data_delay;

    return (int) lines->host_out_format.data_delay - (int) source_delay;
}

static void route_read_i2s(W218xState *s, int16_t *samples, uint32_t count) {
    W218xAudioLines *lines = &s->audio.lines;
    uint32_t channels = lines->host_out_format.channels;
    bool is_transmitter = route_get_source(s->audio.routes.to_host) == AUDIO_SOURCE_TRANSMITTER;
    bool is_host_clocked = is_transmitter && w218x_audio_route_has_host_clock(s);
    int delay = route_get_host_out_delay(s);
    uint32_t frames[BURST_FRAMES];

    if (is_host_clocked)
        route_transmit_to_host(s, frames, count);
    for (uint32_t i = 0; i < count; i++) {
        uint32_t frame = is_host_clocked ? route_mask_slots(s, frames[i]) : route_pop_host_frame(lines);
        route_unpack_frame(route_shift_frame(&lines->host_shift_frame, frame, delay), &samples[i * channels], channels);
    }
}

/*
 * Measured on a W2182: a frame pulse of the host sends one word, its upper half with one slot and its lower half with
 * more, from the top bit of the slot.
 */
static void route_read_ssi(W218xState *s, int16_t *samples, uint32_t count) {
    static const uint8_t WORD_BITS[] = { 16, 8, 13, 14, 16, 16, 16, 16 };
    uint32_t control = s->mm[W218X_SSI_CNTL / 4];
    uint32_t word_bits = WORD_BITS[(control & W218X_SSI_CNTL_WORD_LEN) >> W218X_SSI_CNTL_WORD_LEN_SHIFT];
    uint32_t shift = HALF_BITS - word_bits + s->audio.lines.host_out_format.data_delay;
    uint32_t words[BURST_FRAMES];

    route_transmit_to_host(s, words, count);
    for (uint32_t i = 0; i < count; i++) {
        uint32_t half = route_get_slots(s) == 1 ? words[i] >> HALF_BITS : words[i];
        samples[i] = half << shift;
    }
}

static void route_read_frames(W218xState *s, int16_t *samples, uint32_t count) {
    uint32_t channels = s->audio.lines.host_out_format.channels;

    if (w218x_audio_is_ssi_enabled(s)) {
        if (channels == 1 && route_connects_ssi(s))
            route_read_ssi(s, samples, count);
        return;
    }
    if (route_get_source(s->audio.routes.to_host) != AUDIO_SOURCE_CHIP) {
        route_read_i2s(s, samples, count);
        return;
    }
    if (route_has_gates(s, GATE_FROM_CHIP) && !route_receiver_clocks_chip(s))
        i2s_rx_read(s->audio.lines.chip_in, samples, count);
}

static size_t route_read_host_out(I2SSource *source, int16_t *samples, size_t frame_capacity) {
    W218xState *s = W218X(OBJECT(source));
    uint32_t channels = s->audio.lines.host_out_format.channels;

    w218x_audio_sync(s);
    memset(samples, 0, frame_capacity * channels * sizeof(*samples));
    for (size_t done = 0; done < frame_capacity;) {
        uint32_t count = MIN(frame_capacity - done, BURST_FRAMES);
        route_read_frames(s, &samples[done * channels], count);
        done += count;
    }
    if (!route_has_gates(s, GATES_TO_HOST))
        memset(samples, 0, frame_capacity * channels * sizeof(*samples));
    return frame_capacity;
}

void w218x_audio_route_receive(W218xState *s, uint32_t *frames, uint32_t count) {
    int16_t samples[BURST_FRAMES * FRAME_CHANNELS] = { };

    if (route_receiver_clocks_chip(s) && route_has_gates(s, GATE_FROM_CHIP))
        i2s_rx_read(s->audio.lines.chip_in, samples, count);
    for (uint32_t i = 0; i < count; i++)
        frames[i] = route_pack_samples(&samples[i * FRAME_CHANNELS], FRAME_CHANNELS);
}

void w218x_audio_route_receive_ssi(W218xState *s, uint32_t *words, uint32_t count) {
    W218xAudioLines *lines = &s->audio.lines;
    uint32_t frame = route_connects_ssi(s) ? lines->ssi_frame : 0;

    for (uint32_t i = 0; i < count; i++) {
        words[i] = 0;
        for (int bit = 0; bit < FRAME_BITS; bit++) {
            uint32_t position = lines->ssi_phase / SSI_SAMPLES_PER_BIT;
            words[i] = (words[i] << 1) | extract32(frame, FRAME_BITS - 1 - position, 1);
            lines->ssi_phase = (lines->ssi_phase + 1) % (FRAME_BITS * SSI_SAMPLES_PER_BIT);
        }
    }
}

static void route_handle_chip_clock(void *opaque) {
    W218xState *s = opaque;

    w218x_audio_sync(s);
    w218x_audio_update(s);
}

void w218x_audio_route_reset(W218xState *s) {
    W218xAudioLines *lines = &s->audio.lines;

    w218x_audio_route_apply(s);
    lines->host_shift_frame = 0;
    lines->receiver_shift_frame = 0;
    lines->ssi_frame = 0;
    lines->ssi_phase = 0;
}

void w218x_audio_route_class_init(ObjectClass *klass) {
    I2SSinkClass *sink_class = I2S_SINK_CLASS(klass);
    I2SSourceClass *source_class = I2S_SOURCE_CLASS(klass);

    sink_class->configure = route_configure_host_in;
    sink_class->write = route_write_host_in;
    source_class->configure = route_configure_host_out;
    source_class->read = route_read_host_out;
}

static void route_handle_data_line(void *_opaque, int _n, int _level) {
}

/* The host has the audio lines GPIOC2-7, the audio chip GPIOD0-2 and GPIOD4-6. */
void w218x_audio_route_init(W218xState *s) {
    static const char *const HOST_IN_LINES[I2S_PINS] = { [I2S_PIN_DATA_IN] = "GPIOC4" };
    static const char *const HOST_OUT_LINES[I2S_PINS] = { [I2S_PIN_DATA_OUT] = "GPIOC7" };
    static const char *const CHIP_OUT_LINES[I2S_PINS] = { [I2S_PIN_DATA_OUT] = "GPIOD2" };
    static const char *const CHIP_IN_LINES[I2S_PINS] = { [I2S_PIN_DATA_IN] = "GPIOD6" };
    W218xAudioLines *lines = &s->audio.lines;
    DeviceState *dev = DEVICE(s);

    i2s_sink_port_init(&lines->host_in, dev, "HOST_I2S_IN", I2S_SINK(s));
    pin_group_add_port(dev, "HOST_I2S_IN", &i2s_pin_protocol, HOST_IN_LINES, "HOST_I2S_IN");
    i2s_source_port_init(&lines->host_out, dev, "HOST_I2S_OUT", I2S_SOURCE(s));
    pin_group_add_port(dev, "HOST_I2S_OUT", &i2s_pin_protocol, HOST_OUT_LINES, "HOST_I2S_OUT");

    qdev_init_gpio_out_named(dev, &lines->chip_data_out, "GPIOD2", 1);
    lines->chip_out = i2s_tx_bus_init(dev, "CHIP_I2S_OUT");
    pin_group_add_bus(dev, "CHIP_I2S_OUT", &i2s_pin_protocol, CHIP_OUT_LINES, BUS(lines->chip_out));
    qdev_init_gpio_in_named(dev, route_handle_data_line, "GPIOD6", 1);
    lines->chip_in = i2s_rx_bus_init(dev, "CHIP_I2S_IN");
    pin_group_add_bus(dev, "CHIP_I2S_IN", &i2s_pin_protocol, CHIP_IN_LINES, BUS(lines->chip_in));
    i2s_rx_set_clock_notify(lines->chip_in, route_handle_chip_clock, s);
}
