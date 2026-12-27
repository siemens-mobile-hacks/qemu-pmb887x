/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/ms/ms.h"

/*
 * 45.002 7 Table 3: the first downlink frames of SDCCH/4 and SDCCH/8 subchannels and of their SACCH in the
 * 102-frame cycle of two 51-multiframes; the uplink block of each starts GSM_MS_UPLINK_SHIFT frames later.
 */
#define GSM_MS_DEDICATED_CYCLE (2 * GSM_CONTROL_MULTIFRAME_FRAMES)
#define GSM_MS_UPLINK_SHIFT 15
#define GSM_MS_SDCCH8_START 0
#define GSM_MS_SDCCH8_SACCH_START 32
#define GSM_MS_SACCH8_PER_MULTIFRAME 4
static const uint8_t GSM_MS_SDCCH4_STARTS[] = { 22, 26, 32, 36 };
static const uint8_t GSM_MS_SACCH4_STARTS[] = { 42, 46, 93, 97 };

/* 45.002 3.3.2.2: the 114 coded bits of a normal burst around its two stealing flags. */
#define GSM_MS_STEALING_FLAG 57
#define GSM_MS_STEALING_FLAGS 2

/* 44.004 7.2 and 7.3: the SACCH L1 header carries the ordered MS power level and timing advance. */
#define GSM_MS_SACCH_POWER_MASK 0x1F
#define GSM_MS_SACCH_TIMING_ADVANCE_MASK 0x3F

typedef struct GSMMsL1DedicatedStarts GSMMsL1DedicatedStarts;

struct GSMMsL1DedicatedStarts {
    uint32_t sdcch[2];
    uint32_t sacch;
};

static GSMMsL1DedicatedStarts gsm_ms_l1_dedicated_starts(const GSMMsL1ChannelDescription *description) {
    uint32_t subchannel = description->subchannel;

    if (description->channel == GSM_MS_L1_SDCCH4) {
        uint32_t sdcch = GSM_MS_SDCCH4_STARTS[subchannel];
        return (GSMMsL1DedicatedStarts) {
            { sdcch, sdcch + GSM_CONTROL_MULTIFRAME_FRAMES }, GSM_MS_SACCH4_STARTS[subchannel]
        };
    }

    uint32_t sdcch = GSM_MS_SDCCH8_START + GSM_XCCH_BLOCK_BURSTS * subchannel;
    uint32_t sacch_multiframe = subchannel / GSM_MS_SACCH8_PER_MULTIFRAME;
    uint32_t sacch = sacch_multiframe * GSM_CONTROL_MULTIFRAME_FRAMES + GSM_MS_SDCCH8_SACCH_START +
        GSM_XCCH_BLOCK_BURSTS * (subchannel % GSM_MS_SACCH8_PER_MULTIFRAME);
    return (GSMMsL1DedicatedStarts) { { sdcch, sdcch + GSM_CONTROL_MULTIFRAME_FRAMES }, sacch };
}

/* The dedicated block in @network_frame, @shift frames after the downlink one, and the position of the frame in it. */
static bool gsm_ms_l1_dedicated_block(
    GSMMs *ms,
    uint32_t network_frame,
    uint32_t shift,
    bool *is_sacch,
    uint32_t *burst_index
) {
    GSMMsL1DedicatedStarts starts = gsm_ms_l1_dedicated_starts(&ms->l1.dedicated);
    uint32_t position = (network_frame + GSM_MS_DEDICATED_CYCLE - shift) % GSM_MS_DEDICATED_CYCLE;

    *is_sacch = gsm_ms_l1_in_block(position, starts.sacch, burst_index);
    return *is_sacch || gsm_ms_l1_in_block(position, starts.sdcch[0], burst_index) ||
        gsm_ms_l1_in_block(position, starts.sdcch[1], burst_index);
}

bool gsm_ms_l1_dedicated_frame(GSMMs *ms, uint64_t frame) {
    uint32_t network_frame = gsm_ms_l1_network_frame(ms, frame);
    uint32_t burst_index;
    bool is_sacch;

    return gsm_ms_l1_dedicated_block(ms, network_frame, 0, &is_sacch, &burst_index) ||
        gsm_ms_l1_dedicated_block(ms, network_frame, GSM_MS_UPLINK_SHIFT, &is_sacch, &burst_index);
}

/* 43.020 3.3: A5 adds its keystream of the burst's frame to the 114 coded bits. */
static void gsm_ms_l1_cipher(GSMMs *ms, uint32_t network_frame, bool is_uplink, uint8_t data[GSM_BURST_DATA_BITS]) {
    GSMMsL1 *l1 = &ms->l1;
    uint8_t downlink[GSM_A5_BURST_BITS];
    uint8_t uplink[GSM_A5_BURST_BITS];

    if (!l1->is_ciphering)
        return;
    gsm_a5_keystream(l1->cipher, l1->kc, gsm_frame_number_to_count(network_frame), downlink, uplink);
    const uint8_t *keystream = is_uplink ? uplink : downlink;
    for (size_t i = 0; i < GSM_A5_BURST_BITS; i++) {
        size_t bit = i < GSM_MS_STEALING_FLAG ? i : i + GSM_MS_STEALING_FLAGS;
        if (!keystream[i])
            continue;
        data[bit] = is_uplink ? data[bit] ^ 1 : GSM_SOFT_BIT_ONE - data[bit];
    }
}

static void gsm_ms_l1_receive_dedicated(GSMMs *ms, uint64_t frame, uint32_t burst_index, bool is_sacch) {
    GSMMsL1 *l1 = &ms->l1;
    uint32_t network_frame = gsm_ms_l1_network_frame(ms, frame);
    GSMBurst burst;

    bool is_burst = gsm_ms_l1_read_burst(ms, frame, l1->dedicated.timeslot, &burst);
    gsm_ms_l1_collect(&l1->rx, network_frame - burst_index, burst_index, is_burst ? &burst : NULL);
    if (is_burst)
        gsm_ms_l1_cipher(ms, network_frame, false, l1->rx.data[burst_index]);
    if (burst_index != GSM_XCCH_BLOCK_BURSTS - 1)
        return;

    uint8_t block[GSM_XCCH_BLOCK_BYTES];
    bool is_decoded = gsm_xcch_decode(l1->rx.data, block);
    if (is_sacch)
        gsm_ms_rr_handle_sacch_result(ms, is_decoded);
    if (!is_decoded)
        return;
    if (!is_sacch) {
        gsm_ms_lapdm_receive(ms, false, block, sizeof(block));
        return;
    }
    l1->ms_power_level = block[0] & GSM_MS_SACCH_POWER_MASK;
    l1->timing_advance = block[1] & GSM_MS_SACCH_TIMING_ADVANCE_MASK;
    gsm_ms_lapdm_receive(ms, true, &block[GSM_MS_L1_SACCH_HEADER_BYTES], GSM_MS_L1_SACCH_L2_BYTES);
}

static void gsm_ms_l1_transmit_dedicated(GSMMs *ms, uint64_t frame, uint32_t burst_index, bool is_sacch) {
    GSMMsL1 *l1 = &ms->l1;
    uint32_t network_frame = gsm_ms_l1_network_frame(ms, frame);

    if (burst_index == 0) {
        uint8_t block[GSM_XCCH_BLOCK_BYTES];
        if (is_sacch) {
            block[0] = l1->ms_power_level;
            block[1] = l1->timing_advance;
            gsm_ms_lapdm_transmit(ms, true, &block[GSM_MS_L1_SACCH_HEADER_BYTES], GSM_MS_L1_SACCH_L2_BYTES);
        } else {
            gsm_ms_lapdm_transmit(ms, false, block, sizeof(block));
        }
        if (l1->dedicated.channel == GSM_MS_L1_NO_CHANNEL)
            return;
        gsm_xcch_encode(block, l1->tx.data);
        l1->tx.has_start = true;
        l1->tx.start = network_frame;
    } else if (!l1->tx.has_start || l1->tx.start != network_frame - burst_index) {
        return;
    }

    uint8_t data[GSM_BURST_DATA_BITS];
    GSMBurst normal;
    GSMUplinkBurst burst;
    memcpy(data, l1->tx.data[burst_index], sizeof(data));
    gsm_ms_l1_cipher(ms, network_frame, true, data);
    gsm_normal_burst(&normal, l1->dedicated.tsc, data);
    gsm_uplink_normal_burst(&burst, &normal, l1->timing_advance);
    gsm_ms_l1_send_burst(ms, frame, l1->dedicated.timeslot, &burst);
}

void gsm_ms_l1_handle_dedicated(GSMMs *ms, uint64_t frame) {
    uint32_t network_frame = gsm_ms_l1_network_frame(ms, frame);
    uint32_t burst_index;
    bool is_sacch;

    if (gsm_ms_l1_dedicated_block(ms, network_frame, 0, &is_sacch, &burst_index))
        gsm_ms_l1_receive_dedicated(ms, frame, burst_index, is_sacch);
    if (gsm_ms_l1_dedicated_block(ms, network_frame, GSM_MS_UPLINK_SHIFT, &is_sacch, &burst_index))
        gsm_ms_l1_transmit_dedicated(ms, frame, burst_index, is_sacch);
}

/* 44.018 3.3.1.1.3.1: the mobile goes to the assigned channel with the timing advance of the assignment. */
void gsm_ms_l1_establish(GSMMs *ms, const GSMMsL1ChannelDescription *description, uint8_t timing_advance) {
    GSMMsL1 *l1 = &ms->l1;

    l1->dedicated = *description;
    l1->bcch_arfcn = l1->arfcn;
    l1->arfcn = description->arfcn;
    l1->timing_advance = timing_advance;
    l1->is_ciphering = false;
    l1->is_rach_pending = false;
    l1->rx.has_start = false;
    l1->tx.has_start = false;
    gsm_ms_l1_schedule(ms);
}

void gsm_ms_l1_release(GSMMs *ms) {
    ms->l1.dedicated.channel = GSM_MS_L1_NO_CHANNEL;
    ms->l1.arfcn = ms->l1.bcch_arfcn;
    ms->l1.is_ciphering = false;
    ms->l1.rx.has_start = false;
    ms->l1.tx.has_start = false;
    gsm_ms_l1_schedule(ms);
}

void gsm_ms_l1_start_ciphering(GSMMs *ms, GSMA5Algorithm cipher, const uint8_t kc[GSM_KC_BYTES]) {
    GSMMsL1 *l1 = &ms->l1;

    l1->cipher = cipher;
    memcpy(l1->kc, kc, GSM_KC_BYTES);
    l1->is_ciphering = true;
}
