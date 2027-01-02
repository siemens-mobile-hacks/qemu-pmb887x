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

/* Measured on a W2182: the fastest SSI receiver takes every bit of a 1.4112 MHz line 13 times. */
#define SSI_SAMPLES_PER_BIT 13
/* The bits that a receiver on the wrong clock edge takes before they change. */
#define EARLY_EDGE_BITS 0x55555555

#define SSI_FRAME_SLOTS_MAX 8
#define SSI_WORD_SLOTS 2

/* Measured on a W2182: the bits of AUDIO_PORT_FLAGS.PORT2_FLAGS act like these bits of the route on the own clock. */
#define PORT2_FLAG_FMT31 (1u << W218X_AUDIO_PORT_FLAGS_PORT2_FLAGS_SHIFT)
#define PORT2_FLAG_FMT30 (2u << W218X_AUDIO_PORT_FLAGS_PORT2_FLAGS_SHIFT)

typedef enum AudioSource AudioSource;

/* The SRC_SEL codes of the port routes. */
enum AudioSource {
    AUDIO_SOURCE_HOST = 0,
    AUDIO_SOURCE_CHIP = 1,
    AUDIO_SOURCE_TRANSMITTER = 2,
    /* Without its clock */
    AUDIO_SOURCE_TRANSMITTER_DATA = 3,
};

/* The SSI_CNTL.ROUTE codes; LOOP connects the receiver to the transmitter. */
enum SsiRoute {
    SSI_ROUTE_LOOP = 0,
    SSI_ROUTE_HOST = 1,
    SSI_ROUTE_NONE = 2,
    SSI_ROUTE_LOOP2 = 3,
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

static bool route_loops_ssi(W218xState *s) {
    uint32_t route = s->audio.routes.ssi;
    return route == SSI_ROUTE_LOOP || route == SSI_ROUTE_LOOP2;
}

/* A port that takes the words of the transmitter without its clock is the master of them. */
static bool route_clocks_transmitter(uint32_t route) {
    return route_get_source(route) == AUDIO_SOURCE_TRANSMITTER && !route_has_external_clock(route);
}

bool w218x_audio_route_has_receiver_clock(W218xState *s) {
    const W218xAudioRoutes *routes = &s->audio.routes;

    return !w218x_audio_is_ssi_enabled(s) && !route_clocks_transmitter(routes->to_host) &&
        route_clocks_transmitter(routes->to_receiver);
}

bool w218x_audio_route_is_transmitter_external(W218xState *s) {
    if (w218x_audio_is_ssi_enabled(s))
        return !route_loops_ssi(s);
    return route_clocks_transmitter(s->audio.routes.to_host) || route_clocks_transmitter(s->audio.routes.to_receiver);
}

bool w218x_audio_route_is_receiver_external(W218xState *s) {
    if (w218x_audio_is_ssi_enabled(s))
        return route_loops_ssi(s);
    return route_has_external_clock(s->audio.routes.to_receiver);
}

bool w218x_audio_route_samples_transmitter(W218xState *s) {
    uint32_t route = s->audio.routes.to_receiver;

    return !w218x_audio_is_ssi_enabled(s) && route_get_source(route) == AUDIO_SOURCE_TRANSMITTER_DATA &&
        !route_has_external_clock(route);
}

bool w218x_audio_route_feeds_receiver(W218xState *s) {
    uint32_t route = s->audio.routes.to_receiver;

    if (w218x_audio_is_ssi_enabled(s))
        return route_loops_ssi(s);
    return w218x_audio_route_samples_transmitter(s) ||
        (route_get_source(route) == AUDIO_SOURCE_TRANSMITTER && route_has_external_clock(route));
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
        case AUDIO_SOURCE_TRANSMITTER_DATA:
            return 0;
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

/* The bits of a receiver whose frame starts @delay bit clocks after the one of the line, up to whole frames. */
static uint64_t route_shift_frame(uint64_t *last, uint64_t frame, int frame_bits, int delay) {
    int lag = (frame_bits - delay % frame_bits) % frame_bits;
    uint64_t previous = *last;

    *last = frame;
    if (!lag)
        return frame;
    return extract64((previous << (frame_bits - lag)) | (frame >> lag), 0, frame_bits);
}

/* The top HALF_BITS bits of both slots. */
static uint32_t route_narrow_frame(uint64_t frame, uint32_t slot_bits) {
    uint32_t left = extract64(frame, 2 * slot_bits - HALF_BITS, HALF_BITS);
    uint32_t right = extract64(frame, slot_bits - HALF_BITS, HALF_BITS);

    return (left << HALF_BITS) | right;
}

static uint64_t route_widen_frame(uint32_t frame, uint32_t slot_bits) {
    uint64_t left = (uint64_t) (frame >> HALF_BITS) << (2 * slot_bits - HALF_BITS);
    uint64_t right = (uint64_t) (frame & 0xFFFF) << (slot_bits - HALF_BITS);

    return left | right;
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

void w218x_audio_route_send(
    W218xState *s,
    const uint64_t *frames,
    uint32_t count,
    uint64_t time,
    uint64_t frame_time,
    uint32_t slot_bits
) {
    uint32_t to_receiver = s->audio.routes.to_receiver;
    uint32_t narrow_frames[BURST_FRAMES];

    assert(count <= BURST_FRAMES);
    for (uint32_t i = 0; i < count; i++)
        narrow_frames[i] = route_narrow_frame(frames[i], slot_bits);
    if (w218x_audio_route_plays_transmitter(s))
        route_send_to_chip(s, narrow_frames, count);
    if (route_get_source(s->audio.routes.to_host) == AUDIO_SOURCE_TRANSMITTER)
        route_push_host_frames(&s->audio.lines, narrow_frames, count);
    if (route_get_source(to_receiver) == AUDIO_SOURCE_TRANSMITTER && route_has_external_clock(to_receiver))
        w218x_audio_receive(s, frames, count, time, frame_time, slot_bits);
}

/* Measured on a W2182: only code 1 delays the samples of a port. */
static uint32_t route_get_transmitter_delay(W218xState *s) {
    uint32_t mode = (s->mm[W218X_I2S_FORMAT / 4] & W218X_I2S_FORMAT_MODE) >> W218X_I2S_FORMAT_MODE_SHIFT;
    return mode == 1 ? 1 : 0;
}

static uint32_t route_get_receiver_delay(W218xState *s) {
    uint32_t mode = (s->mm[W218X_PORT2_FORMAT / 4] & W218X_PORT2_FORMAT_MODE) >> W218X_PORT2_FORMAT_MODE_SHIFT;
    return mode == 1 ? 1 : 0;
}

/* The bit clocks from the start of a sample on the line to the first bit that the receiver takes. */
static int route_get_received_delay(W218xState *s) {
    switch (route_get_source(s->audio.routes.to_receiver)) {
        case AUDIO_SOURCE_HOST:
            return (int) route_get_receiver_delay(s) - (int) s->audio.lines.host_in_format.data_delay;
        case AUDIO_SOURCE_CHIP:
            return 0;
        case AUDIO_SOURCE_TRANSMITTER:
        case AUDIO_SOURCE_TRANSMITTER_DATA:
            return (int) route_get_receiver_delay(s) - (int) route_get_transmitter_delay(s);
    }
    return 0;
}

uint64_t w218x_audio_route_align_received(W218xState *s, uint64_t frame, uint32_t slot_bits) {
    uint32_t route = s->audio.routes.to_receiver;
    uint32_t flags = route_has_external_clock(route) ? 0 : s->mm[W218X_AUDIO_PORT_FLAGS / 4];
    bool is_clock_inverted = !route_has_external_clock(route) && (route & W218X_AUDIO_PORT2_ROUTE_FMT31);
    int delay = route_get_received_delay(s);

    if (route & W218X_AUDIO_PORT2_ROUTE_FMT30)
        delay -= slot_bits;
    if (flags & PORT2_FLAG_FMT30)
        delay -= slot_bits;
    if (is_clock_inverted || (flags & PORT2_FLAG_FMT31))
        delay -= slot_bits + 1;

    frame = route_shift_frame(&s->audio.lines.receiver_shift_frame, frame, 2 * slot_bits, delay);
    return (route & W218X_AUDIO_PORT2_ROUTE_FMT29) ? extract64(~frame, 0, 2 * slot_bits) : frame;
}

static void route_configure_host_in(I2SSink *sink, const I2SFormat *format) {
    W218xState *s = W218X(OBJECT(sink));

    w218x_audio_sync(s);
    s->audio.lines.host_in_format = *format;
    w218x_audio_update(s);
}

static uint64_t route_get_frame_time(W218xState *s, uint32_t sample_rate_hz) {
    return ((uint64_t) w218x_clock_get_reference_hz(s) << W218X_AUDIO_TIME_BITS) / sample_rate_hz;
}

static uint64_t route_get_now(W218xState *s) {
    return w218x_clock_get_reference_ticks(s) << W218X_AUDIO_TIME_BITS;
}

static void route_receive_host_frames(W218xState *s, const uint32_t *frames, uint32_t count, uint32_t frames_left) {
    uint32_t route = s->audio.routes.to_receiver;

    if (route_get_source(route) != AUDIO_SOURCE_HOST || !route_has_external_clock(route) ||
        w218x_audio_is_ssi_enabled(s))
        return;

    uint64_t frame_time = route_get_frame_time(s, s->audio.lines.host_in_format.sample_rate_hz);
    uint64_t received[BURST_FRAMES];

    for (uint32_t i = 0; i < count; i++)
        received[i] = frames[i];
    w218x_audio_receive(s, received, count, route_get_now(s) - frames_left * frame_time, frame_time, HALF_BITS);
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

static int route_get_host_out_delay(W218xState *s) {
    const W218xAudioLines *lines = &s->audio.lines;
    uint32_t source_delay = route_get_source(s->audio.routes.to_host) == AUDIO_SOURCE_TRANSMITTER ?
        route_get_transmitter_delay(s) : lines->host_in_format.data_delay;

    return (int) lines->host_out_format.data_delay - (int) source_delay;
}

/* Measured on a W2182: FMT31 inverts the bit clock of the transmitter. */
static bool route_has_host_clock_edge(W218xState *s) {
    uint32_t route = s->audio.routes.to_host;
    bool is_clock_inverted = (route & W218X_AUDIO_PORT0_ROUTE_FMT31) != 0;

    if (route_get_source(route) != AUDIO_SOURCE_TRANSMITTER || !route_has_external_clock(route))
        return true;
    return is_clock_inverted == s->audio.lines.host_out_format.is_clock_inverted;
}

/* Measured on a W2182: on the wrong edge every bit is one of its two neighbours at random; here they take turns. */
static uint32_t route_take_wrong_edge(W218xAudioLines *lines, uint32_t frame) {
    uint32_t early = route_shift_frame(&lines->host_edge_frame, frame, FRAME_BITS, FRAME_BITS - 1);

    return (early & EARLY_EDGE_BITS) | (frame & ~EARLY_EDGE_BITS);
}

static void route_transmit_to_host(W218xState *s, uint32_t *frames, uint32_t count) {
    uint32_t to_receiver = s->audio.routes.to_receiver;
    uint64_t frame_time = route_get_frame_time(s, s->audio.lines.host_out_format.sample_rate_hz);
    uint64_t now = route_get_now(s);
    uint64_t transmitted[BURST_FRAMES];

    w218x_audio_transmit(s, transmitted, count, now - (count - 1) * frame_time, frame_time, HALF_BITS);
    if (route_get_source(to_receiver) == AUDIO_SOURCE_TRANSMITTER && route_has_external_clock(to_receiver))
        w218x_audio_receive(s, transmitted, count, now, frame_time, HALF_BITS);
    for (uint32_t i = 0; i < count; i++)
        frames[i] = route_mask_slots(s, transmitted[i]);
}

static void route_read_i2s(W218xState *s, int16_t *samples, uint32_t count) {
    W218xAudioLines *lines = &s->audio.lines;
    uint32_t channels = lines->host_out_format.channels;
    bool is_transmitter_clocked = route_clocks_transmitter(s->audio.routes.to_host);
    bool has_clock_edge = route_has_host_clock_edge(s);
    int delay = route_get_host_out_delay(s);
    uint32_t frames[BURST_FRAMES];

    if (is_transmitter_clocked)
        route_transmit_to_host(s, frames, count);
    for (uint32_t i = 0; i < count; i++) {
        uint32_t frame = is_transmitter_clocked ? frames[i] : route_pop_host_frame(lines);
        uint32_t received = route_shift_frame(&lines->host_shift_frame, frame, FRAME_BITS, delay);
        if (!has_clock_edge)
            received = route_take_wrong_edge(lines, received);
        route_unpack_frame(received, &samples[i * channels], channels);
    }
}

static uint32_t route_get_ssi_word_bits(W218xState *s) {
    static const uint8_t WORD_BITS[] = { 16, 8, 13, 14, 16, 16, 16, 16 };

    return WORD_BITS[(s->mm[W218X_SSI_CNTL / 4] & W218X_SSI_CNTL_WORD_LEN) >> W218X_SSI_CNTL_WORD_LEN_SHIFT];
}

/*
 * Measured on a W2182: a frame pulse of the host sends one word, its upper half with one slot and its lower half with
 * more, from the top bit of the slot.
 */
static void route_read_ssi(W218xState *s, int16_t *samples, uint32_t count) {
    uint32_t shift = HALF_BITS - route_get_ssi_word_bits(s) + s->audio.lines.host_out_format.data_delay;
    uint64_t frame_time = route_get_frame_time(s, s->audio.lines.host_out_format.sample_rate_hz);
    uint64_t time = route_get_now(s) - (count - 1) * frame_time;

    for (uint32_t i = 0; i < count; i++) {
        uint32_t word = w218x_audio_take_word(s, time + i * frame_time);
        uint32_t half = route_get_slots(s) == 1 ? word >> HALF_BITS : word;
        samples[i] = half << shift;
    }
}

/* Measured on a W2182: without a divider a frame of one or two slots takes the clocks of one and carries a word. */
static bool route_has_fast_ssi_frame(W218xState *s) {
    return !(s->mm[W218X_I2S_DAC_CNTL / 4] & W218X_I2S_DAC_CNTL_CLK0_DIV) && route_get_slots(s) <= SSI_WORD_SLOTS;
}

uint32_t w218x_audio_route_get_ssi_frame_bits(W218xState *s) {
    return route_has_fast_ssi_frame(s) ? HALF_BITS : route_get_slots(s) * HALF_BITS;
}

/*
 * Measured on a W2182: a word takes two slots in a row on both sides, and a receiver whose second slot is not in the
 * frame takes nothing.
 */
void w218x_audio_route_send_ssi(W218xState *s, uint32_t word, uint64_t time, uint64_t frame_time) {
    uint32_t control = s->mm[W218X_SSI_CNTL / 4];
    uint32_t tx_slot = (control & W218X_SSI_CNTL_TX_SLOT) >> W218X_SSI_CNTL_TX_SLOT_SHIFT;
    uint32_t rx_slot = (control & W218X_SSI_CNTL_RX_SLOT) >> W218X_SSI_CNTL_RX_SLOT_SHIFT;
    uint32_t word_bits = route_get_ssi_word_bits(s);
    uint32_t frame_slots = route_has_fast_ssi_frame(s) ? SSI_WORD_SLOTS : route_get_slots(s);
    uint16_t slots[SSI_FRAME_SLOTS_MAX + 1] = { };

    if (rx_slot + 1 >= frame_slots)
        return;
    slots[tx_slot] = extract32(word, HALF_BITS, word_bits);
    slots[tx_slot + 1] = extract32(word, 0, word_bits);
    w218x_audio_receive_ssi(s, ((uint32_t) slots[rx_slot] << HALF_BITS) | slots[rx_slot + 1], time, frame_time);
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
    size_t sample_count = frame_capacity * channels;

    w218x_audio_sync(s);
    memset(samples, 0, sample_count * sizeof(*samples));
    for (size_t done = 0; done < frame_capacity;) {
        uint32_t count = MIN(frame_capacity - done, BURST_FRAMES);
        route_read_frames(s, &samples[done * channels], count);
        done += count;
    }
    if (s->audio.routes.to_host & W218X_AUDIO_PORT0_ROUTE_FMT29) {
        for (size_t i = 0; i < sample_count; i++)
            samples[i] = ~samples[i];
    }
    if (!route_has_gates(s, GATES_TO_HOST))
        memset(samples, 0, sample_count * sizeof(*samples));
    return frame_capacity;
}

void w218x_audio_route_receive(
    W218xState *s,
    uint64_t *frames,
    uint32_t count,
    uint64_t time,
    uint64_t frame_time,
    uint32_t slot_bits
) {
    int16_t samples[BURST_FRAMES * FRAME_CHANNELS] = { };

    if (w218x_audio_route_has_receiver_clock(s)) {
        w218x_audio_transmit(s, frames, count, time, frame_time, slot_bits);
        return;
    }
    if (route_receiver_clocks_chip(s) && route_has_gates(s, GATE_FROM_CHIP))
        i2s_rx_read(s->audio.lines.chip_in, samples, count);
    for (uint32_t i = 0; i < count; i++)
        frames[i] = route_widen_frame(route_pack_samples(&samples[i * FRAME_CHANNELS], FRAME_CHANNELS), slot_bits);
}

void w218x_audio_route_receive_ssi(W218xState *s, uint32_t *words, uint32_t count) {
    W218xAudioLines *lines = &s->audio.lines;
    uint32_t frame = route_connects_ssi(s) ? lines->ssi_frame : 0;
    uint32_t divider = (s->mm[W218X_I2S_DAC_CNTL / 4] & W218X_I2S_DAC_CNTL_CLK0_DIV) + 1;
    uint32_t step = w218x_audio_route_get_ssi_frame_bits(s) / HALF_BITS * divider;

    for (uint32_t i = 0; i < count; i++) {
        words[i] = 0;
        for (int bit = 0; bit < FRAME_BITS; bit++) {
            uint32_t position = lines->ssi_phase / SSI_SAMPLES_PER_BIT;
            words[i] = (words[i] << 1) | extract32(frame, FRAME_BITS - 1 - position, 1);
            lines->ssi_phase = (lines->ssi_phase + step) % (FRAME_BITS * SSI_SAMPLES_PER_BIT);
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
    lines->host_edge_frame = 0;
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
