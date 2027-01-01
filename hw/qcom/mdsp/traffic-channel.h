/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/gsm/gsm-amr.h"

#define TRAFFIC_TX_WORDS 32
/* The longest block, of 14.4 kbit/s. */
#define TRAFFIC_RX_WORDS 19

typedef struct TrafficChannel TrafficChannel;

/*
 * The traffic channel of a call.
 * @rx: the last received bursts as soft bits, the latest one at the end.
 * @tx: the bursts to send, the next one first. Some of them already have the first bits of a block.
 * @tx_count: how many of them have bits of a block.
 * @amr_modes: the active codec set.
 * @amr_rx, @amr_tx: the last frames of an adaptive multi rate channel.
 * @is_burst_loopback: loop C of 44.014 5.1.4, the received bursts are sent back.
 */
struct TrafficChannel {
    uint8_t rx[GSM_TCH_DATA_BLOCK_BURSTS][GSM_BURST_DATA_BITS];
    uint8_t tx[GSM_TCH_DATA_BLOCK_BURSTS][GSM_BURST_DATA_BITS];
    int tx_count;
    uint8_t amr_modes[GSM_AMR_SET_MODES];
    GSMAmrFrame amr_rx;
    GSMAmrFrame amr_tx;
    bool is_burst_loopback;
};

typedef struct TrafficBlock TrafficBlock;

/* A received block in the format of the answer to the ARM. */
struct TrafficBlock {
    uint16_t status;
    uint16_t quality;
    uint16_t data[TRAFFIC_RX_WORDS];
};

void traffic_channel_reset(TrafficChannel *traffic);

void traffic_channel_add_burst(TrafficChannel *traffic, const uint8_t soft_bits[GSM_BURST_DATA_BITS]);

/*
 * Decodes the block that ends with the last burst.
 * @is_facch_end: a FACCH block may end there too. Only the half rate and data channels need to know it.
 * @is_mode_indication: the phase of the in-band data of an adaptive multi rate channel.
 */
void traffic_channel_decode(
    TrafficChannel *traffic,
    uint8_t channel,
    bool is_facch_end,
    bool is_mode_indication,
    TrafficBlock *block
);

/*
 * Codes a block of the ARM into the next bursts. The first word of @data is the header of the adaptive multi rate, the
 * other channels do not use it. Returns false if the ARM gave a frame that the channel cannot have.
 */
bool traffic_channel_encode(TrafficChannel *traffic, uint8_t channel, const uint16_t data[TRAFFIC_TX_WORDS]);

/* Takes the data bits of the next burst to send. Returns false if there are none. */
bool traffic_channel_take_burst(TrafficChannel *traffic, uint8_t data[GSM_BURST_DATA_BITS]);
