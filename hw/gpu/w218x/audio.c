/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"

#include "regs.h"
#include "w218x.h"

#define WORD_BYTES 4
#define SLOTS_PER_FRAME 2
#define COUNTER_MASK (W218X_AUDIO_QUEUE_ENTRIES - 1)

static uint32_t audio_get_slot_bits(uint32_t format) {
    static const uint8_t SLOT_BITS[] = { 16, 32, 24, 16 };

    return SLOT_BITS[(format & W218X_I2S_FORMAT_SLOT_WIDTH) >> W218X_I2S_FORMAT_SLOT_WIDTH_SHIFT];
}

/* Measured on a W2182: a frame of two slots carries one word, both ports share the bit clock. */
static uint64_t audio_get_buffer_ticks(W218xState *s, uint32_t words, uint32_t format) {
    uint32_t bit_ticks = (s->mm[W218X_I2S_DAC_CNTL / 4] & W218X_I2S_DAC_CNTL_CLK0_DIV) + 1;

    return (uint64_t) words * SLOTS_PER_FRAME * audio_get_slot_bits(format) * bit_ticks;
}

static uint32_t audio_rx_get_words(W218xState *s) {
    return (s->mm[W218X_AUDIO_RX_BUF_SIZE / 4] & W218X_AUDIO_RX_BUF_SIZE_SIZE) + 1;
}

static uint32_t audio_rx_get_buffers(W218xState *s) {
    uint32_t size = s->mm[W218X_AUDIO_RX_BUF_SIZE / 4];
    return ((size & W218X_AUDIO_RX_BUF_SIZE_COUNT) >> W218X_AUDIO_RX_BUF_SIZE_COUNT_SHIFT) + 1;
}

/* Starts to fill the next buffer at @tick, unless a buffer is being filled already. */
static void audio_rx_continue(W218xState *s, uint64_t tick) {
    W218xAudioRx *rx = &s->audio.rx;

    if (!(s->mm[W218X_AUDIO_ENABLE / 4] & W218X_AUDIO_ENABLE_PORT2_EN) || rx->busy == audio_rx_get_buffers(s)) {
        rx->is_filling = false;
        return;
    }
    if (rx->is_filling)
        return;
    rx->is_filling = true;
    rx->end_tick = tick + audio_get_buffer_ticks(s, audio_rx_get_words(s), s->mm[W218X_PORT2_FORMAT / 4]);
}

/* Measured on a W2182: without a connected transmitter the port receives zeros. */
static void audio_rx_write_buffer(W218xState *s) {
    uint32_t size = audio_rx_get_words(s) * WORD_BYTES;
    uint32_t base = s->mm[W218X_AUDIO_RX_BUF_ADDR / 4] & W218X_AUDIO_RX_BUF_ADDR_ADDR;
    uint8_t *memory = w218x_get_memory(s, base + s->audio.rx.buffer * size, size);

    if (memory) {
        memset(memory, 0, size);
        w218x_memory_written(s, memory, size);
    }
}

static void audio_rx_finish_buffer(W218xState *s) {
    W218xAudioRx *rx = &s->audio.rx;
    uint32_t buffers = audio_rx_get_buffers(s);
    uint32_t entry = (rx->read_index + rx->done) & COUNTER_MASK;
    uint32_t size = s->mm[W218X_AUDIO_RX_BUF_SIZE / 4] & W218X_AUDIO_RX_BUF_SIZE_SIZE;

    audio_rx_write_buffer(s);
    rx->entries[entry] = rx->buffer | (size << W218X_AUDIO_RX_DONE_FIFO_SIZE_SHIFT);
    if (rx->was_full)
        rx->entries[entry] |= W218X_AUDIO_RX_DONE_FIFO_OVERRUN;
    rx->times[entry] = w218x_timer_get_count(s, rx->end_tick);
    rx->done = (rx->done + 1) & COUNTER_MASK;
    rx->busy = (rx->busy + 1) & COUNTER_MASK;
    rx->was_full = rx->busy == buffers;
    rx->buffer = rx->buffer + 1 < buffers ? rx->buffer + 1 : 0;
    rx->is_filling = false;
}

static void audio_tx_load_buffer(W218xAudioTx *tx) {
    tx->has_buffer = true;
    tx->is_buffer_timed = tx->is_timed[tx->read_index];
    tx->waiting = (tx->waiting - 1) & COUNTER_MASK;
    tx->read_index = (tx->read_index + 1) & COUNTER_MASK;
}

static void audio_tx_finish_buffer(W218xAudioTx *tx) {
    tx->has_buffer = false;
    tx->is_playing = false;
    tx->busy = (tx->busy - 1) & COUNTER_MASK;
}

/*
 * Loads the next queued buffer and plans its start, which is at @tick or later. Measured on a W2182: a timed buffer is
 * loaded before its start time.
 */
static void audio_tx_continue(W218xState *s, uint64_t tick) {
    W218xAudioTx *tx = &s->audio.tx;

    if (!(s->mm[W218X_AUDIO_ENABLE / 4] & W218X_AUDIO_ENABLE_I2S_EN)) {
        if (tx->has_buffer)
            audio_tx_finish_buffer(tx);
        tx->has_event = false;
        return;
    }
    if (tx->is_playing)
        return;
    if (!tx->has_buffer && tx->waiting)
        audio_tx_load_buffer(tx);

    tx->has_event = tx->has_buffer;
    tx->event_tick = tick;
    if (!tx->has_buffer || !tx->is_buffer_timed)
        return;

    int32_t ticks_left = tx->start_time - w218x_timer_get_count(s, tick);
    if (ticks_left > 0) {
        tx->has_event = (s->mm[W218X_TIMER_CNTL / 4] & W218X_TIMER_CNTL_TIMER_EN) != 0;
        tx->event_tick += ticks_left;
    }
}

static void audio_tx_start_buffer(W218xState *s) {
    W218xAudioTx *tx = &s->audio.tx;
    uint32_t words = (s->mm[W218X_AUDIO_TX_BUF_SIZE / 4] & W218X_AUDIO_TX_BUF_SIZE_SIZE) + 1;

    tx->is_playing = true;
    tx->start_delay = w218x_timer_get_count(s, tx->event_tick) - tx->start_time;
    tx->event_tick += audio_get_buffer_ticks(s, words, s->mm[W218X_I2S_FORMAT / 4]);
}

static void audio_tx_handle_event(W218xState *s) {
    W218xAudioTx *tx = &s->audio.tx;

    if (tx->is_playing) {
        audio_tx_finish_buffer(tx);
        audio_tx_continue(s, tx->event_tick);
    } else {
        audio_tx_start_buffer(s);
    }
}

void w218x_audio_sync(W218xState *s) {
    W218xAudioRx *rx = &s->audio.rx;
    W218xAudioTx *tx = &s->audio.tx;
    uint64_t now = w218x_clock_get_reference_ticks(s);

    while (rx->is_filling && rx->end_tick <= now) {
        audio_rx_finish_buffer(s);
        audio_rx_continue(s, rx->end_tick);
    }
    while (tx->has_event && tx->event_tick <= now)
        audio_tx_handle_event(s);
}

static void audio_schedule(W218xState *s) {
    const W218xAudioRx *rx = &s->audio.rx;
    const W218xAudioTx *tx = &s->audio.tx;

    if (!rx->is_filling && !tx->has_event) {
        timer_del(&s->audio.timer);
        return;
    }

    uint64_t tick = tx->has_event ? tx->event_tick : rx->end_tick;
    if (rx->is_filling)
        tick = MIN(tick, rx->end_tick);
    timer_mod(&s->audio.timer, w218x_clock_get_tick_ns(s, tick));
}

void w218x_audio_update(W218xState *s) {
    uint64_t now = w218x_clock_get_reference_ticks(s);

    audio_rx_continue(s, now);
    audio_tx_continue(s, now);
    w218x_audio_sync(s);
    audio_schedule(s);
}

static uint32_t audio_rx_pop(W218xAudioRx *rx) {
    uint32_t entry = rx->entries[rx->read_index];

    rx->read_index = (rx->read_index + 1) & COUNTER_MASK;
    rx->done = (rx->done - 1) & COUNTER_MASK;
    return entry;
}

uint32_t w218x_audio_read(W218xState *s, uint32_t offset) {
    W218xAudioRx *rx = &s->audio.rx;
    W218xAudioTx *tx = &s->audio.tx;

    w218x_audio_sync(s);
    switch (offset) {
        case W218X_AUDIO_RX_DONE_FIFO:
            return audio_rx_pop(rx);
        case W218X_AUDIO_RX_DONE_TIME:
            return rx->times[rx->read_index];
        case W218X_AUDIO_RX_LEVEL:
            return rx->done | (rx->busy << W218X_AUDIO_RX_LEVEL_BUSY_SHIFT);
        case W218X_AUDIO_TX_LEVEL:
            return tx->waiting | (tx->busy << W218X_AUDIO_TX_LEVEL_BUSY_SHIFT);
        case W218X_AUDIO_TX_TIME:
            return tx->start_delay;
    }
    return 0;
}

static void audio_rx_write_control(W218xAudioRx *rx, uint32_t value) {
    if (value & W218X_AUDIO_RX_CNTL_RELEASE)
        rx->busy = (rx->busy - 1) & COUNTER_MASK;
    if (value & W218X_AUDIO_RX_CNTL_RESET) {
        rx->busy = 0;
        rx->done = 0;
    }
}

static void audio_tx_queue_buffer(W218xAudioTx *tx, bool is_timed) {
    tx->is_timed[(tx->read_index + tx->waiting) & COUNTER_MASK] = is_timed;
    tx->waiting = (tx->waiting + 1) & COUNTER_MASK;
    tx->busy = (tx->busy + 1) & COUNTER_MASK;
}

static void audio_tx_reset(W218xAudioTx *tx) {
    tx->waiting = 0;
    tx->busy = 0;
    tx->has_buffer = false;
    tx->is_playing = false;
    tx->has_event = false;
}

void w218x_audio_write(W218xState *s, uint32_t offset, uint32_t value) {
    W218xAudioTx *tx = &s->audio.tx;

    w218x_audio_sync(s);
    switch (offset) {
        case W218X_AUDIO_RX_CNTL:
            audio_rx_write_control(&s->audio.rx, value);
            break;
        case W218X_AUDIO_TX_BUF_ADDR:
            audio_tx_queue_buffer(tx, (value & W218X_AUDIO_TX_BUF_ADDR_TIMED) != 0);
            break;
        case W218X_AUDIO_TX_START_TIME:
            tx->start_time = value;
            break;
        case W218X_AUDIO_TX_CNTL:
            if (value & W218X_AUDIO_TX_CNTL_RESET)
                audio_tx_reset(tx);
            break;
    }
    w218x_audio_update(s);
}

void w218x_audio_reset(W218xState *s) {
    s->audio.rx = (W218xAudioRx) { };
    s->audio.tx = (W218xAudioTx) { };
    timer_del(&s->audio.timer);
}

static void audio_handle_timer(void *opaque) {
    W218xState *s = opaque;

    w218x_audio_sync(s);
    audio_schedule(s);
}

void w218x_audio_init(W218xState *s) {
    timer_init_ns(&s->audio.timer, QEMU_CLOCK_VIRTUAL, audio_handle_timer, s);
}
