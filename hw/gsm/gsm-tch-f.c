/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/gsm-tch-f.h"

/*
 * 45.002 7 table 1: in both halves of the 26-multiframe a TCH/F has 12 frames of traffic, up and down alike, and the
 * thirteenth is SACCH in one half and idle in the other. The SACCH block takes one burst of each of four multiframes
 * and starts 13 frames later on each next timeslot.
 */
#define HALF_MULTIFRAME_FRAMES 13
#define HALF_MULTIFRAME_BURSTS 12
#define SACCH_START 12
#define SACCH_CYCLE_FRAMES (GSM_XCCH_BLOCK_BURSTS * GSM_TRAFFIC_MULTIFRAME_FRAMES)

bool gsm_tch_find_burst(uint32_t frame_number, uint32_t *burst_number) {
    uint32_t position = frame_number % HALF_MULTIFRAME_FRAMES;

    *burst_number = frame_number / HALF_MULTIFRAME_FRAMES * HALF_MULTIFRAME_BURSTS + position;
    return position < HALF_MULTIFRAME_BURSTS;
}

bool gsm_tch_find_sacch_burst(uint32_t frame_number, uint8_t timeslot, uint32_t *burst_index) {
    uint32_t start = SACCH_START + HALF_MULTIFRAME_FRAMES * timeslot;
    uint32_t position = (frame_number + SACCH_CYCLE_FRAMES - start) % SACCH_CYCLE_FRAMES;

    *burst_index = position / GSM_TRAFFIC_MULTIFRAME_FRAMES;
    return position % GSM_TRAFFIC_MULTIFRAME_FRAMES == 0;
}

uint8_t *gsm_tch_receive_burst(GSMTchReceiver *receiver, uint32_t burst_number) {
    uint32_t missed = MIN(burst_number - receiver->next, GSM_TCH_BLOCK_BURSTS);

    for (uint32_t i = 0; i <= missed; i++)
        memset(receiver->bursts[(burst_number - i) % GSM_TCH_BLOCK_BURSTS], GSM_SOFT_BIT_UNKNOWN, GSM_BURST_DATA_BITS);
    receiver->next = burst_number + 1;
    return receiver->bursts[burst_number % GSM_TCH_BLOCK_BURSTS];
}

bool gsm_tch_is_block_received(const GSMTchReceiver *receiver) {
    return receiver->next % GSM_TCH_BLOCK_PERIOD == 0;
}

GSMTchBlock gsm_tch_receive_block(
    const GSMTchReceiver *receiver,
    GSMFrFrame *speech,
    uint8_t block[GSM_XCCH_BLOCK_BYTES]
) {
    const uint8_t *bursts[GSM_TCH_BLOCK_BURSTS];

    for (uint32_t i = 0; i < GSM_TCH_BLOCK_BURSTS; i++)
        bursts[i] = receiver->bursts[(receiver->next + i) % GSM_TCH_BLOCK_BURSTS];
    return gsm_tch_decode(bursts, speech, block);
}

void gsm_tch_start_block(GSMTchTransmitter *transmitter, uint32_t burst_number) {
    if (!transmitter->is_active || transmitter->start + GSM_TCH_BLOCK_PERIOD != burst_number)
        memset(transmitter->bursts, 0, sizeof(transmitter->bursts));
    transmitter->is_active = true;
    transmitter->start = burst_number;
}

/* Adds the bits of the block next to those of the block before it. */
static void gsm_tch_put_block(
    GSMTchTransmitter *transmitter,
    const uint8_t data[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS]
) {
    for (uint32_t i = 0; i < GSM_TCH_BLOCK_BURSTS; i++) {
        uint8_t *burst = transmitter->bursts[(transmitter->start + i) % GSM_TCH_BLOCK_BURSTS];
        if (i >= GSM_TCH_BLOCK_PERIOD)
            memset(burst, 0, GSM_BURST_DATA_BITS);
        for (size_t bit = 0; bit < GSM_BURST_DATA_BITS; bit++)
            burst[bit] |= data[i][bit];
    }
}

void gsm_tch_put_speech(GSMTchTransmitter *transmitter, const GSMFrFrame *speech) {
    uint8_t data[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS] = { 0 };

    gsm_tch_fs_encode(speech, data);
    gsm_tch_put_block(transmitter, data);
}

void gsm_tch_put_facch(GSMTchTransmitter *transmitter, const uint8_t block[GSM_XCCH_BLOCK_BYTES]) {
    uint8_t data[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS] = { 0 };

    gsm_facch_encode(block, data);
    gsm_tch_put_block(transmitter, data);
}

const uint8_t *gsm_tch_get_burst(const GSMTchTransmitter *transmitter, uint32_t burst_number) {
    if (!transmitter->is_active || burst_number - transmitter->start >= GSM_TCH_BLOCK_PERIOD)
        return NULL;
    return transmitter->bursts[burst_number % GSM_TCH_BLOCK_BURSTS];
}
