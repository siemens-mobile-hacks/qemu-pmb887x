/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "regs.h"
#include "w218x.h"

/* The register blocks of the channels have the layout of channel 0. */
#define CHANNEL_STRIDE (W218X_RTDMA_VP_WR_BUF - W218X_RTDMA_VIP_BUF)
#define PLANE_POINTER_BYTES 4
#define BUFFER_POINTERS_BYTES (W218X_RTDMA_VIP_BUF1_Y_PNTR - W218X_RTDMA_VIP_BUF0_Y_PNTR)
#define STATUS_ACKNOWLEDGED (W218X_RTDMA_VIP_STA_ACK_INT_STA | W218X_RTDMA_VIP_STA_ACK_BUF0_STA | \
    W218X_RTDMA_VIP_STA_ACK_BUF1_STA | W218X_RTDMA_VIP_STA_ACK_BUF2_STA | W218X_RTDMA_VIP_STA_ACK_BUF3_STA | \
    W218X_RTDMA_VIP_STA_ACK_BUF_DONE)

uint32_t w218x_rtdma_get_register(W218xState *s, enum W218xRtdmaChannel channel, uint32_t vip_offset) {
    return s->mm[(vip_offset + channel * CHANNEL_STRIDE) / 4];
}

static uint32_t *rtdma_get_status(W218xState *s, enum W218xRtdmaChannel channel) {
    return &s->mm[(W218X_RTDMA_VIP_STA_ACK + channel * CHANNEL_STRIDE) / 4];
}

W218xRtdmaPlanes w218x_rtdma_get_planes(W218xState *s, enum W218xRtdmaChannel channel, uint32_t buffer) {
    uint32_t pointers = W218X_RTDMA_VIP_BUF0_Y_PNTR + buffer * BUFFER_POINTERS_BYTES;
    uint32_t size = w218x_rtdma_get_register(s, channel, W218X_RTDMA_VIP_PLANE_SIZE);
    uint32_t y = w218x_rtdma_get_register(s, channel, pointers);
    uint32_t u = w218x_rtdma_get_register(s, channel, pointers + PLANE_POINTER_BYTES);
    uint32_t v = w218x_rtdma_get_register(s, channel, pointers + 2 * PLANE_POINTER_BYTES);

    return (W218xRtdmaPlanes) {
        .y = y & W218X_RTDMA_VIP_BUF0_Y_PNTR_PNTR,
        .u = u & W218X_RTDMA_VIP_BUF0_U_PNTR_PNTR,
        .v = v & W218X_RTDMA_VIP_BUF0_V_PNTR_PNTR,
        .pitch = w218x_rtdma_get_register(s, channel, W218X_RTDMA_VIP_BUF_PITCH) & W218X_RTDMA_VIP_BUF_PITCH_PITCH,
        .width = (size & W218X_RTDMA_VIP_PLANE_SIZE_PLANE_HSIZE) + 1,
        .lines = ((size & W218X_RTDMA_VIP_PLANE_SIZE_PLANE_VSIZE) >> W218X_RTDMA_VIP_PLANE_SIZE_PLANE_VSIZE_SHIFT) + 1,
    };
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

void w218x_rtdma_set_idle(W218xState *s, enum W218xRtdmaChannel channel, bool is_idle) {
    uint32_t *status = rtdma_get_status(s, channel);

    if (is_idle) {
        *status |= W218X_RTDMA_VIP_STA_ACK_IDLE;
    } else {
        *status &= ~W218X_RTDMA_VIP_STA_ACK_IDLE;
    }
}

void w218x_rtdma_finish_buffer(W218xState *s, enum W218xRtdmaChannel channel, uint32_t buffer) {
    uint32_t *status = rtdma_get_status(s, channel);
    uint32_t count = *status & W218X_RTDMA_VIP_STA_ACK_FRAME_COUNT;

    /* Measured on a W2182: the read channel does not count its buffers. */
    if (channel != W218X_RTDMA_VP_RD)
        count = (count + (1 << W218X_RTDMA_VIP_STA_ACK_FRAME_COUNT_SHIFT)) & W218X_RTDMA_VIP_STA_ACK_FRAME_COUNT;
    *status &= ~(W218X_RTDMA_VIP_STA_ACK_FRAME_COUNT | W218X_RTDMA_VIP_STA_ACK_INT_BUF);
    *status |= count | (buffer << W218X_RTDMA_VIP_STA_ACK_INT_BUF_SHIFT);
    *status |= W218X_RTDMA_VIP_STA_ACK_BUF0_STA << buffer;
    *status |= W218X_RTDMA_VIP_STA_ACK_INT_STA | W218X_RTDMA_VIP_STA_ACK_BUF_DONE;

    if (w218x_rtdma_get_register(s, channel, W218X_RTDMA_VIP_INT_CNTRL) & W218X_RTDMA_VIP_INT_CNTRL_INT_EN) {
        s->mm[W218X_GEN_INT_STATUS / 4] |= W218X_GEN_INT_STATUS_JPEG_STAT;
        w218x_irq_update(s);
    }
}

void w218x_rtdma_acknowledge(W218xState *s, enum W218xRtdmaChannel channel, uint32_t value) {
    *rtdma_get_status(s, channel) &= ~(value & STATUS_ACKNOWLEDGED);
}

void w218x_rtdma_reset(W218xState *s, enum W218xRtdmaChannel channel) {
    *rtdma_get_status(s, channel) = W218X_RTDMA_VIP_STA_ACK_IDLE;
}
