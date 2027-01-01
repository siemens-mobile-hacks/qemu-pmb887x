/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/gsm-channels.h"
#include "hw/gsm/gsm-coding.h"

/*
 * 45.002 table 3 and table 4: the first downlink frames of the SDCCH blocks in the 51-multiframe and of the SACCH
 * blocks in two of them. The uplink block of each starts 15 frames later.
 */
#define SDCCH_CYCLE_FRAMES (2 * GSM_CONTROL_MULTIFRAME_FRAMES)
#define SDCCH_UPLINK_SHIFT 15
static const uint8_t SDCCH4_STARTS[] = { 22, 26, 32, 36 };
static const uint8_t SACCH4_STARTS[] = { 42, 46, 93, 97 };
static const uint8_t SDCCH8_STARTS[] = { 0, 4, 8, 12, 16, 20, 24, 28 };
static const uint8_t SACCH8_STARTS[] = { 32, 36, 40, 44, 83, 87, 91, 95 };

static bool gsm_sdcch_find_block(const uint8_t *starts, size_t count, uint32_t position, GSMSdcchBurst *burst) {
    for (size_t i = 0; i < count; i++) {
        if (position < starts[i] || position >= starts[i] + GSM_XCCH_BLOCK_BURSTS)
            continue;
        burst->subchannel = i;
        burst->burst_index = position - starts[i];
        return true;
    }
    return false;
}

bool gsm_sdcch_find_burst(GSMSdcchType type, uint32_t frame_number, bool is_uplink, GSMSdcchBurst *burst) {
    size_t count = type == GSM_SDCCH_4 ? GSM_SDCCH4_SUBCHANNELS : GSM_SDCCH8_SUBCHANNELS;
    const uint8_t *sdcch = type == GSM_SDCCH_4 ? SDCCH4_STARTS : SDCCH8_STARTS;
    const uint8_t *sacch = type == GSM_SDCCH_4 ? SACCH4_STARTS : SACCH8_STARTS;
    uint32_t shift = is_uplink ? SDCCH_UPLINK_SHIFT : 0;
    uint32_t position = (frame_number + SDCCH_CYCLE_FRAMES - shift) % SDCCH_CYCLE_FRAMES;

    burst->is_sacch = gsm_sdcch_find_block(sacch, count, position, burst);
    return burst->is_sacch || gsm_sdcch_find_block(sdcch, count, position % GSM_CONTROL_MULTIFRAME_FRAMES, burst);
}
