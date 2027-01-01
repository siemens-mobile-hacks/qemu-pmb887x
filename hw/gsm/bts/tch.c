/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/bts/bts.h"

/* 45.002 6.4.1: the SACCH block of a TCH/F takes one burst of every 26-multiframe. */
static uint32_t gsm_bts_tch_get_sacch_start(uint32_t frame_number, uint32_t burst_index) {
    return gsm_bts_frame_number_add(frame_number, GSM_HYPERFRAME_FRAMES - burst_index * GSM_TRAFFIC_MULTIFRAME_FRAMES);
}

static bool gsm_bts_tch_is_ciphered(const GSMBtsTch *tch) {
    return tch->connection->cipher_state == GSM_BTS_CIPHERED;
}

/* 46.011 5.1 replaces the first lost frame by the one before it; the cell is silent from the second one on. */
static void gsm_bts_tch_take_speech(GSMBtsTch *tch, GSMFrFrame *speech) {
    GSMBtsSpeech *next = &tch->speech[tch->speech_head];
    bool is_ready = !tch->is_buffering && tch->speech_count > 0;

    if (is_ready) {
        tch->speech_head = (tch->speech_head + 1) % GSM_BTS_SPEECH_QUEUE;
        tch->speech_count--;
    } else {
        tch->is_buffering = true;
    }
    if (is_ready && !next->is_lost) {
        *speech = next->frame;
        tch->last_speech = next->frame;
    } else {
        *speech = tch->last_speech;
        tch->last_speech = tch->silence;
    }
}

void gsm_bts_tch_put_speech(GSMBtsTch *tch, const GSMFrFrame *speech) {
    if (tch->speech_count == GSM_BTS_SPEECH_QUEUE) {
        tch->speech_head = (tch->speech_head + 1) % GSM_BTS_SPEECH_QUEUE;
        tch->speech_count--;
    }

    GSMBtsSpeech *last = &tch->speech[(tch->speech_head + tch->speech_count) % GSM_BTS_SPEECH_QUEUE];
    last->is_lost = !speech;
    if (speech)
        last->frame = *speech;
    tch->speech_count++;
    if (tch->speech_count >= GSM_BTS_SPEECH_PREFILL)
        tch->is_buffering = false;
}

static void gsm_bts_tch_prepare_block(GSMBtsTch *tch, uint32_t frame_number, uint32_t burst_number) {
    uint8_t block[GSM_XCCH_BLOCK_BYTES];
    GSMFrFrame speech;

    gsm_tch_start_block(&tch->tx, QEMU_ALIGN_DOWN(burst_number, GSM_TCH_BLOCK_PERIOD));
    gsm_bts_tch_take_speech(tch, &speech);
    gsm_bts_rr_continue_release(tch->connection);
    if (gsm_lapdm_transmit_dcch(&tch->lapdm, frame_number, block, sizeof(block))) {
        gsm_tch_put_facch(&tch->tx, block);
        gsm_bts_gsmtap(tch->connection->bts, false, GSM_BTS_TCH_TIMESLOT, 0, frame_number, GSMTAP_CHANNEL_TCH_F, block,
            sizeof(block));
    } else {
        gsm_tch_put_speech(&tch->tx, &speech);
    }
}

static const uint8_t *gsm_bts_tch_get_sacch_burst(GSMBtsTch *tch, uint32_t frame_number, uint32_t burst_index) {
    GSMBts *bts = tch->connection->bts;
    GSMBtsDownlinkBlock *cache = &bts->downlink_blocks[GSM_BTS_TCH_TIMESLOT];
    uint32_t block_start = gsm_bts_tch_get_sacch_start(frame_number, burst_index);

    if (!cache->valid || cache->frame_number != block_start) {
        uint8_t block[GSM_XCCH_BLOCK_BYTES];

        cache->has_data = gsm_bts_l1_transmit_sacch(tch->connection, &tch->lapdm, block_start, block);
        cache->frame_number = block_start;
        cache->valid = true;
        if (cache->has_data) {
            gsm_xcch_encode(block, cache->data);
            gsm_bts_gsmtap(bts, false, GSM_BTS_TCH_TIMESLOT, 0, block_start,
                GSMTAP_CHANNEL_TCH_F | GSMTAP_CHANNEL_ACCH, block, sizeof(block));
        }
    }
    return cache->has_data ? cache->data[burst_index] : NULL;
}

void gsm_bts_tch_downlink_burst(GSMBtsTch *tch, uint32_t frame_number, GSMBurst *burst) {
    const uint8_t *data = NULL;
    uint32_t burst_number;

    if (tch->connection && gsm_tch_find_burst(frame_number, &burst_number)) {
        if (!gsm_tch_get_burst(&tch->tx, burst_number))
            gsm_bts_tch_prepare_block(tch, frame_number, burst_number);
        data = gsm_tch_get_burst(&tch->tx, burst_number);
    } else if (tch->connection && gsm_tch_find_sacch_burst(frame_number, GSM_BTS_TCH_TIMESLOT, &burst_number)) {
        data = gsm_bts_tch_get_sacch_burst(tch, frame_number, burst_number);
    }
    if (data) {
        gsm_bts_l1_put_burst(burst, data, gsm_bts_tch_is_ciphered(tch) ? tch->connection : NULL, frame_number);
    } else {
        gsm_dummy_burst(burst);
    }
}

/* The mobile may not use DTX (44.018 10.5.2.3), so every block is speech, FACCH or lost. */
static void gsm_bts_tch_handle_block(GSMBtsTch *tch, uint32_t frame_number) {
    GSMBts *bts = tch->connection->bts;
    uint8_t block[GSM_XCCH_BLOCK_BYTES];
    GSMFrFrame speech;
    GSMTchBlock type = gsm_tch_receive_block(&tch->rx, &speech, block);

    gsm_bts_cc_handle_speech(tch->connection, type == GSM_TCH_BLOCK_SPEECH ? &speech : NULL);
    if (type == GSM_TCH_BLOCK_FACCH) {
        gsm_bts_gsmtap(bts, true, GSM_BTS_TCH_TIMESLOT, 0, frame_number, GSMTAP_CHANNEL_TCH_F, block, sizeof(block));
        gsm_lapdm_receive(&tch->lapdm, block, sizeof(block));
    }
}

static void gsm_bts_tch_receive_sacch(
    GSMBtsTch *tch,
    uint32_t frame_number,
    uint32_t burst_index,
    const uint8_t soft_bits[GSM_BURST_DATA_BITS]
) {
    GSMBts *bts = tch->connection->bts;
    GSMBtsUplinkBlock *uplink = &bts->uplink_blocks[GSM_BTS_TCH_TIMESLOT];
    uint32_t block_start = gsm_bts_tch_get_sacch_start(frame_number, burst_index);
    uint8_t block[GSM_XCCH_BLOCK_BYTES];

    if (uplink->frame_number != block_start) {
        uplink->frame_number = block_start;
        memset(uplink->soft_bits, GSM_SOFT_BIT_UNKNOWN, sizeof(uplink->soft_bits));
    }
    memcpy(uplink->soft_bits[burst_index], soft_bits, GSM_BURST_DATA_BITS);
    if (burst_index != GSM_XCCH_BLOCK_BURSTS - 1 || !gsm_xcch_decode(uplink->soft_bits, block))
        return;
    gsm_bts_gsmtap(bts, true, GSM_BTS_TCH_TIMESLOT, 0, block_start, GSMTAP_CHANNEL_TCH_F | GSMTAP_CHANNEL_ACCH, block,
        sizeof(block));
    gsm_bts_l1_receive_sacch(tch->connection, &tch->lapdm, block);
}

void gsm_bts_tch_uplink_burst(GSMBtsTch *tch, uint32_t frame_number, const GSMUplinkBurst *burst) {
    uint8_t soft_bits[GSM_BURST_DATA_BITS];
    uint32_t burst_number;

    if (!tch->connection)
        return;
    if (!gsm_bts_l1_read_burst(burst, soft_bits, gsm_bts_tch_is_ciphered(tch) ? tch->connection : NULL, frame_number))
        return;
    if (gsm_tch_find_burst(frame_number, &burst_number)) {
        memcpy(gsm_tch_receive_burst(&tch->rx, burst_number), soft_bits, sizeof(soft_bits));
        if (gsm_tch_is_block_received(&tch->rx))
            gsm_bts_tch_handle_block(tch, frame_number);
    } else if (gsm_tch_find_sacch_burst(frame_number, GSM_BTS_TCH_TIMESLOT, &burst_number)) {
        gsm_bts_tch_receive_sacch(tch, frame_number, burst_number, soft_bits);
    }
}

void gsm_bts_tch_start(GSMBtsTch *tch, GSMBtsConnection *connection) {
    static const int16_t silence[GSM_FR_FRAME_SAMPLES];
    GSMFrEncoder encoder;

    gsm_fr_encoder_init(&encoder);
    gsm_fr_encode(&encoder, silence, &tch->silence);
    gsm_lapdm_reset(&tch->lapdm, GSM_LAPDM_FACCH_F);
    memset(&tch->rx, 0, sizeof(tch->rx));
    memset(&tch->tx, 0, sizeof(tch->tx));
    tch->speech_count = 0;
    tch->is_buffering = true;
    tch->last_speech = tch->silence;
    tch->connection = connection;
    connection->bts->downlink_blocks[GSM_BTS_TCH_TIMESLOT].valid = false;
}

void gsm_bts_tch_stop(GSMBtsTch *tch) {
    tch->connection = NULL;
    timer_del(tch->assignment_timer);
}
