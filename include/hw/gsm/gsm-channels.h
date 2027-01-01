/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#define GSM_SDCCH4_SUBCHANNELS 4
#define GSM_SDCCH8_SUBCHANNELS 8

typedef enum GSMSdcchType GSMSdcchType;
typedef struct GSMSdcchBurst GSMSdcchBurst;

enum GSMSdcchType {
    GSM_SDCCH_4,
    GSM_SDCCH_8,
};

/**
 * GSMSdcchBurst: the place of a TDMA frame in a dedicated control channel.
 * @burst_index: the burst of the block, from 0 to 3.
 */
struct GSMSdcchBurst {
    uint8_t subchannel;
    bool is_sacch;
    uint8_t burst_index;
};

/**
 * gsm_sdcch_find_burst: find the SDCCH or SACCH subchannel that has frame @frame_number of a timeslot of @type
 * (45.002 table 3 and table 4); return false when the frame belongs to another channel.
 */
bool gsm_sdcch_find_burst(GSMSdcchType type, uint32_t frame_number, bool is_uplink, GSMSdcchBurst *burst);
