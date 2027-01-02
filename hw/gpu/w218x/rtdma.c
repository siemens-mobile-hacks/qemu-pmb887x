/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/atomic.h"

#include "regs.h"
#include "w218x.h"

/* The register blocks of the channels have the layout of channel 0. */
#define CHANNEL_STRIDE (W218X_RTDMA_VP_WR_BUF - W218X_RTDMA_VIP_BUF)
#define OWNERSHIP_STRIDE (W218X_RTDMA_VP_WR_BUF_STATUS - W218X_RTDMA_VIP_BUF_STATUS)
#define PLANE_POINTER_BYTES 4
#define INTERRUPT_COUNT_MASK 3
#define BUFFER_POINTERS_BYTES (W218X_RTDMA_VIP_BUF1_Y_PNTR - W218X_RTDMA_VIP_BUF0_Y_PNTR)
#define DONE_KIND_PREVIEW 0xB
#define DONE_KIND_STREAM 0x9
#define STATUS_ACKNOWLEDGED (W218X_RTDMA_VIP_STA_ACK_INT_STA | W218X_RTDMA_VIP_STA_ACK_BUF0_STA | \
    W218X_RTDMA_VIP_STA_ACK_BUF1_STA | W218X_RTDMA_VIP_STA_ACK_BUF2_STA | W218X_RTDMA_VIP_STA_ACK_BUF3_STA | \
    W218X_RTDMA_VIP_STA_ACK_BUF_DONE)

uint32_t w218x_rtdma_get_register(W218xState *s, enum W218xRtdmaChannel channel, uint32_t vip_offset) {
    return s->mm[(vip_offset + channel * CHANNEL_STRIDE) / 4];
}

static uint32_t *rtdma_get_status(W218xState *s, enum W218xRtdmaChannel channel) {
    return &s->mm[(W218X_RTDMA_VIP_STA_ACK + channel * CHANNEL_STRIDE) / 4];
}

uint32_t w218x_rtdma_get_first_buffer(W218xState *s, enum W218xRtdmaChannel channel) {
    uint32_t config = w218x_rtdma_get_register(s, channel, W218X_RTDMA_VIP_BUF);
    return (config & W218X_RTDMA_VIP_BUF_START_BUF) >> W218X_RTDMA_VIP_BUF_START_BUF_SHIFT;
}

uint32_t w218x_rtdma_get_next_buffer(W218xState *s, enum W218xRtdmaChannel channel, uint32_t buffer) {
    uint32_t last = w218x_rtdma_get_register(s, channel, W218X_RTDMA_VIP_BUF) & W218X_RTDMA_VIP_BUF_NUM_OF_BUF;
    return buffer < last ? buffer + 1 : 0;
}

uint32_t w218x_rtdma_get_last_filled_buffer(W218xState *s, enum W218xRtdmaChannel channel) {
    return (*rtdma_get_status(s, channel) & W218X_RTDMA_VIP_STA_ACK_INT_BUF) >> W218X_RTDMA_VIP_STA_ACK_INT_BUF_SHIFT;
}

uint32_t w218x_rtdma_get_frame_count(W218xState *s, enum W218xRtdmaChannel channel) {
    uint32_t status = *rtdma_get_status(s, channel);
    return (status & W218X_RTDMA_VIP_STA_ACK_FRAME_COUNT) >> W218X_RTDMA_VIP_STA_ACK_FRAME_COUNT_SHIFT;
}

/* Only the channels 0 and 1 own buffers. */
static uint32_t *rtdma_get_busy_buffers(W218xState *s, enum W218xRtdmaChannel channel) {
    return &s->mm[(W218X_RTDMA_VIP_BUF_STATUS + channel * OWNERSHIP_STRIDE) / 4];
}

W218xRtdmaConfig w218x_rtdma_read_config(W218xState *s, enum W218xRtdmaChannel channel) {
    uint32_t plane = w218x_rtdma_get_register(s, channel, W218X_RTDMA_VIP_PLANE_SIZE);
    uint32_t block = w218x_rtdma_get_register(s, channel, W218X_RTDMA_VIP_BLOCK_SIZE);
    uint32_t last_line =
        (plane & W218X_RTDMA_VIP_PLANE_SIZE_PLANE_VSIZE) >> W218X_RTDMA_VIP_PLANE_SIZE_PLANE_VSIZE_SHIFT;
    uint32_t last_block_line = block & W218X_RTDMA_VIP_BLOCK_SIZE_BLOCK_VSIZE;
    W218xRtdmaConfig config = {
        .control = w218x_rtdma_get_register(s, channel, W218X_RTDMA_VIP_BUF),
        .width = (plane & W218X_RTDMA_VIP_PLANE_SIZE_PLANE_HSIZE) + 1,
        .lines = last_line + 1,
        .block_width = (block & W218X_RTDMA_VIP_BLOCK_SIZE_BLOCK_HSIZE) + 1,
        .block_lines = (last_block_line >> W218X_RTDMA_VIP_BLOCK_SIZE_BLOCK_VSIZE_SHIFT) + 1,
    };

    for (uint32_t buffer = 0; buffer < W218X_RTDMA_BUFFERS; buffer++) {
        for (uint32_t plane_index = 0; plane_index < W218X_RTDMA_PLANES; plane_index++) {
            uint32_t offset = buffer * BUFFER_POINTERS_BYTES + plane_index * PLANE_POINTER_BYTES;
            uint32_t pointer = w218x_rtdma_get_register(s, channel, W218X_RTDMA_VIP_BUF0_Y_PNTR + offset);
            config.pointers[buffer][plane_index] = pointer & W218X_RTDMA_VIP_BUF0_Y_PNTR_PNTR;
        }
    }
    return config;
}

bool w218x_rtdma_is_busy(W218xState *s, enum W218xRtdmaChannel channel, uint32_t buffer) {
    return (*rtdma_get_busy_buffers(s, channel) & BIT(buffer)) != 0;
}

/* Measured on a W2182: with SKIP_BUSY channel 0 passes busy buffers over. */
bool w218x_rtdma_find_capture_buffer(W218xState *s, uint32_t *buffer) {
    uint32_t candidate = *buffer;

    if (!(s->mm[W218X_RTDMA_VIP_BUF / 4] & W218X_RTDMA_VIP_BUF_SKIP_BUSY))
        return true;
    for (uint32_t i = 0; i < W218X_RTDMA_BUFFERS; i++) {
        if (!w218x_rtdma_is_busy(s, W218X_RTDMA_VIP, candidate)) {
            *buffer = candidate;
            return true;
        }
        candidate = w218x_rtdma_get_next_buffer(s, W218X_RTDMA_VIP, candidate);
    }
    return false;
}

/* A free buffer besides @buffer. */
bool w218x_rtdma_has_free_buffer(W218xState *s, enum W218xRtdmaChannel channel, uint32_t buffer) {
    for (uint32_t i = 0; i < W218X_RTDMA_BUFFERS; i++) {
        if (i != buffer && !w218x_rtdma_is_busy(s, channel, i))
            return true;
    }
    return false;
}

/* Measured on a W2182: only channel 0 remembers the buffers that it has filled after their release. */
void w218x_rtdma_mark_unread(W218xState *s, uint32_t buffer) {
    s->mm[W218X_RTDMA_VIP_BUF_STATUS / 4] |= BIT(buffer) << W218X_RTDMA_VIP_BUF_STATUS_UNREAD_SHIFT;
}

void w218x_rtdma_mark_read(W218xState *s, uint32_t buffer) {
    s->mm[W218X_RTDMA_VIP_BUF_STATUS / 4] &= ~(BIT(buffer) << W218X_RTDMA_VIP_BUF_STATUS_UNREAD_SHIFT);
}

void w218x_rtdma_release_buffers(W218xState *s, enum W218xRtdmaChannel channel, uint32_t buffers) {
    *rtdma_get_busy_buffers(s, channel) &= ~(buffers & W218X_RTDMA_VIP_BUF_STATUS_BUSY);
}

void w218x_rtdma_release_all(W218xState *s, enum W218xRtdmaChannel channel) {
    *rtdma_get_busy_buffers(s, channel) = 0;
    s->rtdma_has_filled[channel] = false;
}

void w218x_rtdma_mark_busy(W218xState *s, enum W218xRtdmaChannel channel, uint32_t buffer) {
    uint32_t *busy = rtdma_get_busy_buffers(s, channel);
    uint32_t config = w218x_rtdma_get_register(s, channel, W218X_RTDMA_VIP_BUF);

    *busy |= BIT(buffer);
    if (channel == W218X_RTDMA_VIP)
        w218x_rtdma_mark_unread(s, buffer);
    if (!s->rtdma_has_filled[channel])
        *busy |= (config & W218X_RTDMA_VIP_BUF_BUSY_INIT) >> W218X_RTDMA_VIP_BUF_BUSY_INIT_SHIFT;
    s->rtdma_has_filled[channel] = true;
}

/* Measured on a W2182: only channel 1 reports its buffers here, and a full FIFO loses the new ones. */
static void rtdma_push_done(W218xState *s, uint32_t buffer) {
    W218xRtdmaFifo *fifo = &s->rtdma_done;
    uint32_t *count = &s->mm[W218X_RTDMA_VP_WR_DONE_COUNT / 4];
    uint32_t mode = s->image_path.config.control & W218X_JM_CONTROL_JM_CTL_MODE;
    uint32_t kind = mode == W218X_JM_CONTROL_JM_CTL_MODE_JPEG_PREVIEW ? DONE_KIND_PREVIEW : DONE_KIND_STREAM;

    if (*count == W218X_RTDMA_BUFFERS)
        return;
    fifo->entries[(fifo->read_index + *count) % W218X_RTDMA_BUFFERS] =
        (buffer << W218X_RTDMA_VP_WR_DONE_FIFO_BUF_SHIFT) | (kind << W218X_RTDMA_VP_WR_DONE_FIFO_UNK2_SHIFT);
    qatomic_set(count, *count + 1);
}

/* Measured on a W2182: an empty FIFO repeats the entry that was read last. */
uint32_t w218x_rtdma_pop_done(W218xState *s) {
    W218xRtdmaFifo *fifo = &s->rtdma_done;
    uint32_t *count = &s->mm[W218X_RTDMA_VP_WR_DONE_COUNT / 4];

    if (!*count)
        return fifo->entries[(fifo->read_index + W218X_RTDMA_BUFFERS - 1) % W218X_RTDMA_BUFFERS];

    uint32_t entry = fifo->entries[fifo->read_index];
    fifo->read_index = (fifo->read_index + 1) % W218X_RTDMA_BUFFERS;
    qatomic_set(count, *count - 1);
    return entry;
}

static void rtdma_raise_interrupt(W218xState *s, enum W218xRtdmaChannel channel, uint32_t enable) {
    if (!(w218x_rtdma_get_register(s, channel, W218X_RTDMA_VIP_INT_CNTRL) & enable))
        return;
    s->mm[W218X_GEN_INT_STATUS / 4] |= W218X_GEN_INT_STATUS_JPEG_STAT;
    w218x_irq_update(s);
}

void w218x_rtdma_set_idle(W218xState *s, enum W218xRtdmaChannel channel, bool is_idle) {
    uint32_t *status = rtdma_get_status(s, channel);
    bool was_idle = (*status & W218X_RTDMA_VIP_STA_ACK_IDLE) != 0;

    if (!is_idle) {
        *status &= ~W218X_RTDMA_VIP_STA_ACK_IDLE;
        s->rtdma_has_finished[channel] = false;
    } else if (!was_idle) {
        *status |= W218X_RTDMA_VIP_STA_ACK_IDLE;
        rtdma_raise_interrupt(s, channel, W218X_RTDMA_VIP_INT_CNTRL_INT_IDLE);
    }
}

/* Measured on a W2182: the 2-bit counter must hit INT_NUM_OF_BUF, a smaller value written later waits for its wrap. */
static bool rtdma_count_interrupt(W218xState *s, enum W218xRtdmaChannel channel) {
    uint32_t control = w218x_rtdma_get_register(s, channel, W218X_RTDMA_VIP_INT_CNTRL);
    uint32_t last_count = (control & W218X_RTDMA_VIP_INT_CNTRL_INT_NUM_OF_BUF) >>
        W218X_RTDMA_VIP_INT_CNTRL_INT_NUM_OF_BUF_SHIFT;
    uint8_t *count = &s->rtdma_interrupt_counts[channel];
    bool is_last = *count == last_count;

    *count = is_last ? 0 : (*count + 1) & INTERRUPT_COUNT_MASK;
    return is_last;
}

void w218x_rtdma_count_frame(W218xState *s, enum W218xRtdmaChannel channel) {
    uint32_t *status = rtdma_get_status(s, channel);
    uint32_t count = *status + (1 << W218X_RTDMA_VIP_STA_ACK_FRAME_COUNT_SHIFT);

    *status &= ~W218X_RTDMA_VIP_STA_ACK_FRAME_COUNT;
    *status |= count & W218X_RTDMA_VIP_STA_ACK_FRAME_COUNT;
}

/* Measured on a W2182: BUF_DONE comes only with the first buffer after the channel left the idle state. */
void w218x_rtdma_publish_buffer(W218xState *s, enum W218xRtdmaChannel channel, uint32_t buffer) {
    uint32_t *status = rtdma_get_status(s, channel);

    if (channel != W218X_RTDMA_VP_RD)
        w218x_rtdma_mark_busy(s, channel, buffer);
    *status &= ~W218X_RTDMA_VIP_STA_ACK_INT_BUF;
    *status |= buffer << W218X_RTDMA_VIP_STA_ACK_INT_BUF_SHIFT;
    *status |= W218X_RTDMA_VIP_STA_ACK_BUF0_STA << buffer;
    if (!s->rtdma_has_finished[channel])
        *status |= W218X_RTDMA_VIP_STA_ACK_BUF_DONE;
    s->rtdma_has_finished[channel] = true;
    w218x_overlay_update_buffer(s);
    if (channel == W218X_RTDMA_VP_WR)
        w218x_cli_handle_image(s, buffer);

    if (!rtdma_count_interrupt(s, channel))
        return;
    *status |= W218X_RTDMA_VIP_STA_ACK_INT_STA;
    if (channel == W218X_RTDMA_VP_WR)
        rtdma_push_done(s, buffer);
    rtdma_raise_interrupt(s, channel, W218X_RTDMA_VIP_INT_CNTRL_INT_EN);
}

void w218x_rtdma_acknowledge(W218xState *s, enum W218xRtdmaChannel channel, uint32_t value) {
    uint32_t acknowledged = STATUS_ACKNOWLEDGED;

    if (channel == W218X_RTDMA_VP_RD)
        acknowledged |= W218X_RTDMA_VP_RD_STA_ACK_QUEUE_OVERFLOW;
    *rtdma_get_status(s, channel) &= ~(value & acknowledged);
}

void w218x_rtdma_reset(W218xState *s, enum W218xRtdmaChannel channel) {
    *rtdma_get_status(s, channel) = W218X_RTDMA_VIP_STA_ACK_IDLE;
    s->rtdma_has_filled[channel] = false;
    s->rtdma_has_finished[channel] = false;
    if (channel == W218X_RTDMA_VP_WR) {
        s->rtdma_done = (W218xRtdmaFifo) { };
        qatomic_set(&s->mm[W218X_RTDMA_VP_WR_DONE_COUNT / 4], 0);
    }
    w218x_overlay_update_buffer(s);
}

void w218x_rtdma_reset_counters(W218xState *s) {
    memset(s->rtdma_interrupt_counts, 0, sizeof(s->rtdma_interrupt_counts));
}
