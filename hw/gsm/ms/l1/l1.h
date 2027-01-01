/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/timer.h"
#include "hw/gsm/a5.h"
#include "hw/gsm/gsm-coding.h"

typedef struct GSMMs GSMMs;
typedef struct GSMMsL1 GSMMsL1;
typedef struct GSMMsL1Block GSMMsL1Block;
typedef struct GSMMsL1ChannelDescription GSMMsL1ChannelDescription;
typedef struct GSMMsL1Paging GSMMsL1Paging;
typedef struct GSMMsL1Tch GSMMsL1Tch;
typedef enum GSMMsL1Mode GSMMsL1Mode;
typedef enum GSMMsL1Channel GSMMsL1Channel;

#define GSM_MS_L1_CARRIERS_MAX GSM_MS_PLMNS_MAX
#define GSM_MS_L1_SACCH_HEADER_BYTES 2
#define GSM_MS_L1_SACCH_L2_BYTES (GSM_XCCH_BLOCK_BYTES - GSM_MS_L1_SACCH_HEADER_BYTES)

enum GSMMsL1Mode {
    GSM_MS_L1_OFF,
    GSM_MS_L1_SCAN,
    GSM_MS_L1_SYNC,
    GSM_MS_L1_CAMPED,
};

/* 44.018 10.5.2.5: the dedicated channels of a Channel Description. */
enum GSMMsL1Channel {
    GSM_MS_L1_NO_CHANNEL,
    GSM_MS_L1_SDCCH4,
    GSM_MS_L1_SDCCH8,
    GSM_MS_L1_TCH_F,
};

/*
 * GSMMsL1ChannelDescription: a decoded Channel Description without frequency hopping.
 */
struct GSMMsL1ChannelDescription {
    GSMMsL1Channel channel;
    uint8_t subchannel;
    uint8_t timeslot;
    uint8_t tsc;
    uint16_t arfcn;
};

/*
 * GSMMsL1Paging: where the mobile listens in idle mode, the CCCH timeslot of its CCCH group and its paging group
 * on it (45.002 6.5.2).
 */
struct GSMMsL1Paging {
    uint8_t timeslot;
    uint16_t group;
};

/*
 * GSMMsL1Block: the bursts of one radio block, collected or to send.
 * @start: the network frame of its first burst, when @has_start.
 */
struct GSMMsL1Block {
    bool has_start;
    uint32_t start;
    uint8_t data[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];
};

/*
 * GSMMsL1Tch: the traffic bursts of a TCH/F, numbered over the hyperframe without the SACCH and idle frames.
 * @is_speech: the channel mode is speech full rate version 1, otherwise signalling only.
 * @rx: the last bursts received, each at its number modulo GSM_TCH_BLOCK_BURSTS; @next_rx is the next one due.
 * @tx: the bursts to send, in the same places, once a block was started (@has_tx) at burst @tx_start.
 */
struct GSMMsL1Tch {
    bool is_speech;
    uint32_t next_rx;
    uint8_t rx[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];
    bool has_tx;
    uint32_t tx_start;
    uint8_t tx[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];
};

/*
 * GSMMsL1:
 * @next_frame: the first absolute air frame (gsm_air_frame_count()) not handled yet; steps may move it ahead.
 * @timer_frame: the frame the timer handles next.
 * @carriers: the channels with a carrier found by the last scan; @carrier_index is the one being synchronized.
 * @bcch_arfcn: the BCCH carrier of the serving cell, kept while a dedicated channel uses @arfcn.
 * @fn_offset: network frame number minus air frame number, learnt from SCH.
 * @paging_multiframe, @paging_block: the 51-multiframe (modulo @pa_multiframes) and CCCH block of the paging group.
 * @rach_slots: RACH slots to let pass before the pending access burst.
 * @is_packet: the packet transfer mode runs on the PDCHs of the @packet_timeslots bitmap (TN 0 in bit 0) with
 * @packet_tsc; @packet_rx collects the downlink blocks of each, @tx the uplink block sent in @packet_tx_timeslot.
 */
struct GSMMsL1 {
    QEMUTimer *timer;
    GSMMsL1Mode mode;
    uint64_t next_frame;
    uint64_t timer_frame;

    uint16_t carriers[GSM_MS_L1_CARRIERS_MAX];
    size_t carrier_count;
    size_t carrier_index;
    uint32_t sync_frames;
    bool was_fcch;

    uint16_t arfcn;
    uint16_t bcch_arfcn;
    uint8_t bsic;
    uint32_t fn_offset;

    bool is_combined;
    uint8_t ccch_timeslot;
    uint8_t pa_multiframes;
    uint8_t paging_multiframe;
    uint8_t paging_block;
    bool reads_bcch;
    bool reads_all_ccch;
    bool is_non_drx;
    GSMMsL1Block rx;

    bool is_rach_pending;
    uint8_t rach_ra;
    uint32_t rach_slots;

    GSMMsL1ChannelDescription dedicated;
    uint8_t timing_advance;
    uint8_t ms_power_level;
    bool is_ciphering;
    GSMA5Algorithm cipher;
    uint8_t kc[GSM_KC_BYTES];
    GSMMsL1Block tx;
    GSMMsL1Tch tch;

    bool is_packet;
    uint8_t packet_timeslots;
    uint8_t packet_tsc;
    uint8_t packet_tx_timeslot;
    GSMMsL1Block packet_rx[GSM_TIMESLOTS];
};

void gsm_ms_l1_init(GSMMs *ms);
void gsm_ms_l1_finalize(GSMMs *ms);
void gsm_ms_l1_start(GSMMs *ms);
void gsm_ms_l1_stop(GSMMs *ms);

void gsm_ms_l1_scan(GSMMs *ms);
void gsm_ms_l1_sync_next(GSMMs *ms);
void gsm_ms_l1_sync_carrier(GSMMs *ms, uint16_t arfcn);
void gsm_ms_l1_configure_ccch(
    GSMMs *ms,
    bool is_combined,
    uint8_t ag_blocks_reserved,
    uint8_t pa_multiframes,
    GSMMsL1Paging paging
);
void gsm_ms_l1_read_bcch(GSMMs *ms, bool reads_bcch);
void gsm_ms_l1_read_all_ccch(GSMMs *ms, bool reads_all_ccch);
void gsm_ms_l1_set_non_drx(GSMMs *ms, bool is_non_drx);
void gsm_ms_l1_send_rach(GSMMs *ms, uint8_t ra, uint32_t slots);
void gsm_ms_l1_establish(GSMMs *ms, const GSMMsL1ChannelDescription *description, uint8_t timing_advance);
void gsm_ms_l1_change_channel(GSMMs *ms, const GSMMsL1ChannelDescription *description);
void gsm_ms_l1_release(GSMMs *ms);
void gsm_ms_l1_start_ciphering(GSMMs *ms, GSMA5Algorithm cipher, const uint8_t kc[GSM_KC_BYTES]);
void gsm_ms_l1_start_packet(GSMMs *ms, uint8_t timeslots, uint8_t tsc, uint8_t timing_advance);
void gsm_ms_l1_stop_packet(GSMMs *ms);
uint32_t gsm_ms_l1_network_frame(GSMMs *ms, uint64_t frame);

void gsm_ms_l1_schedule(GSMMs *ms);
bool gsm_ms_l1_read_burst(GSMMs *ms, uint64_t frame, uint8_t timeslot, GSMBurst *burst);
void gsm_ms_l1_send_burst(GSMMs *ms, uint64_t frame, uint8_t timeslot, const GSMUplinkBurst *burst);
void gsm_ms_l1_collect(GSMMsL1Block *block, uint32_t start, uint32_t burst_index, const GSMBurst *burst);
bool gsm_ms_l1_in_block(uint32_t position, uint32_t start, uint32_t *burst_index);
void gsm_ms_l1_handle_scan(GSMMs *ms, uint64_t frame);
void gsm_ms_l1_handle_sync(GSMMs *ms, uint64_t frame);
bool gsm_ms_l1_ccch_frame(GSMMs *ms, uint64_t frame);
void gsm_ms_l1_handle_ccch(GSMMs *ms, uint64_t frame);
bool gsm_ms_l1_rach_frame(GSMMs *ms, uint64_t frame);
void gsm_ms_l1_handle_rach(GSMMs *ms, uint64_t frame);
bool gsm_ms_l1_dedicated_frame(GSMMs *ms, uint64_t frame);
void gsm_ms_l1_handle_dedicated(GSMMs *ms, uint64_t frame);
void gsm_ms_l1_read_dedicated(GSMMs *ms, uint64_t frame, uint8_t data[GSM_BURST_DATA_BITS]);
void gsm_ms_l1_send_dedicated(GSMMs *ms, uint64_t frame, const uint8_t coded[GSM_BURST_DATA_BITS]);
void gsm_ms_l1_handle_dedicated_block(GSMMs *ms, bool is_sacch);
bool gsm_ms_l1_prepare_dedicated_block(GSMMs *ms, uint32_t start, uint32_t burst_index, bool is_sacch);
bool gsm_ms_l1_tch_frame(GSMMs *ms, uint64_t frame);
void gsm_ms_l1_handle_tch(GSMMs *ms, uint64_t frame);
bool gsm_ms_l1_pdch_frame(GSMMs *ms, uint64_t frame);
void gsm_ms_l1_handle_pdch(GSMMs *ms, uint64_t frame);
