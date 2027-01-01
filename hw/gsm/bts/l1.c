/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "qemu/error-report.h"
#include "qemu/sockets.h"
#include "qapi/error.h"
#include "hw/gsm/bts/bts.h"

#define GSM_STARTING_TIME_T1_MODULUS 32
#define GSM_STARTING_TIME_T1_SHIFT 11
#define GSM_STARTING_TIME_T3_SHIFT 5

#define GSM_TS0_FIRST_BLOCK 2U
#define GSM_TS0_BCCH_START 2U
#define GSM_BLOCKS_PER_FCCH_PERIOD 2
#define GSM_TS0_CCCH_COMBINED_END 20U

#define GSM_SACCH_HEADER_BYTES 2

/* 44.006 6.4: bit 1 of the control field is 0 in an I frame. */
#define LAPDM_CONTROL_OFFSET 1
#define LAPDM_NOT_INFORMATION 0x01

#define GSMTAP_PORT 4729
#define GSMTAP_VERSION 2
#define GSMTAP_TYPE_UM 0x01
#define GSMTAP_ARFCN_UPLINK 0x4000
#define GSMTAP_HEADER_WORD_BYTES 4

typedef enum GSMBtsControlChannel GSMBtsControlChannel;
typedef struct GSMBtsControlBurst GSMBtsControlBurst;
typedef struct GSMTapHeader GSMTapHeader;

enum GSMBtsControlChannel {
    GSM_BTS_CONTROL_FCCH,
    GSM_BTS_CONTROL_SCH,
    GSM_BTS_CONTROL_BCCH,
    GSM_BTS_CONTROL_CCCH,
    GSM_BTS_CONTROL_SDCCH,
    GSM_BTS_CONTROL_SACCH,
    GSM_BTS_CONTROL_IDLE,
};

/*
 * GSMBtsControlBurst: what a downlink frame of a control timeslot carries; @subchannel of SDCCH and SACCH,
 * @ccch_block of the 51-multiframe (45.002 table 5).
 */
struct GSMBtsControlBurst {
    GSMBtsControlChannel channel;
    uint8_t subchannel;
    uint8_t ccch_block;
    uint8_t burst_index;
};

struct QEMU_PACKED GSMTapHeader {
    uint8_t version;
    uint8_t header_words;
    uint8_t type;
    uint8_t timeslot;
    uint16_t arfcn;
    int8_t signal_dbm;
    int8_t snr_db;
    uint32_t frame_number;
    uint8_t channel;
    uint8_t antenna;
    uint8_t subslot;
    uint8_t reserved;
};

_Static_assert(sizeof(GSMTapHeader) == 16, "GSMTAP header layout");

uint32_t gsm_bts_frame_number_add(uint32_t frame_number, uint32_t frames) {
    return (frame_number + frames) % GSM_HYPERFRAME_FRAMES;
}

uint16_t gsm_starting_time(uint32_t frame_number) {
    uint32_t t1 = (frame_number / (GSM_TRAFFIC_MULTIFRAME_FRAMES * GSM_CONTROL_MULTIFRAME_FRAMES)) %
        GSM_STARTING_TIME_T1_MODULUS;
    uint32_t t3 = frame_number % GSM_CONTROL_MULTIFRAME_FRAMES;
    uint32_t t2 = frame_number % GSM_TRAFFIC_MULTIFRAME_FRAMES;

    return (t1 << GSM_STARTING_TIME_T1_SHIFT) | (t3 << GSM_STARTING_TIME_T3_SHIFT) | t2;
}

bool gsm_bts_open_gsmtap(GSMBts *bts, Error **errp) {
    g_autofree char *address = g_strdup_printf("%s:%d", bts->gsmtap, GSMTAP_PORT);
    SocketAddress *remote = socket_parse(address, errp);

    if (!remote)
        return false;

    bts->gsmtap_fd = socket_dgram(remote, NULL, errp);
    qapi_free_SocketAddress(remote);
    return bts->gsmtap_fd >= 0;
}

void gsm_bts_gsmtap(
    GSMBts *bts,
    bool uplink,
    uint8_t timeslot,
    uint8_t subslot,
    uint32_t frame_number,
    uint8_t channel,
    const uint8_t *data,
    size_t length
) {
    uint8_t packet[sizeof(GSMTapHeader) + GSM_PDTCH_BLOCK_BYTES_MAX];
    GSMTapHeader *header = (GSMTapHeader *) packet;

    if (bts->gsmtap_fd < 0)
        return;

    memset(header, 0, sizeof(*header));
    header->version = GSMTAP_VERSION;
    header->header_words = sizeof(*header) / GSMTAP_HEADER_WORD_BYTES;
    header->type = GSMTAP_TYPE_UM;
    header->timeslot = timeslot;
    stw_be_p(&header->arfcn, bts->channel | (uplink ? GSMTAP_ARFCN_UPLINK : 0));
    stl_be_p(&header->frame_number, frame_number);
    header->channel = channel;
    header->subslot = subslot;
    memcpy(&packet[sizeof(*header)], data, length);
    if (send(bts->gsmtap_fd, packet, sizeof(*header) + length, 0) < 0)
        warn_report("gsm-bts: GSMTAP send failed: %s", strerror(errno));
}

static uint8_t gsm_bts_get_sdcch_gsmtap_channel(const GSMBts *bts, bool is_sacch) {
    uint8_t channel = gsm_bts_is_combined(bts) ? GSMTAP_CHANNEL_SDCCH4 : GSMTAP_CHANNEL_SDCCH8;

    return channel | (is_sacch ? GSMTAP_CHANNEL_ACCH : 0);
}

static bool gsm_bts_is_ccch_timeslot(const GSMBts *bts, uint8_t timeslot) {
    return timeslot % GSM_CCCH_TIMESLOT_SPACING == 0 && timeslot / GSM_CCCH_TIMESLOT_SPACING < bts->ccch_timeslots;
}

static bool gsm_bts_is_sdcch_timeslot(const GSMBts *bts, uint8_t timeslot) {
    return timeslot == (gsm_bts_is_combined(bts) ? 0 : GSM_BTS_SDCCH8_TIMESLOT);
}

static bool gsm_bts_find_sdcch_burst(const GSMBts *bts, uint32_t frame_number, bool is_uplink, GSMSdcchBurst *burst) {
    return gsm_sdcch_find_burst(gsm_bts_is_combined(bts) ? GSM_SDCCH_4 : GSM_SDCCH_8, frame_number, is_uplink, burst);
}

/*
 * 45.002 7 table 3 and 6.4.1: only TS0 carries FCCH and SCH; in a combined cell the blocks after CCCH 2 belong to
 * SDCCH/4, otherwise every block after BCCH is CCCH.
 */
static GSMBtsControlBurst gsm_bts_get_downlink_burst(const GSMBts *bts, uint8_t timeslot, uint32_t frame_number) {
    uint32_t position = frame_number % GSM_CONTROL_MULTIFRAME_FRAMES;
    uint32_t group_position = position % GSM_SCH_FCCH_PERIOD;
    GSMBtsControlBurst burst = { .channel = GSM_BTS_CONTROL_IDLE };
    GSMSdcchBurst sdcch;

    if (gsm_bts_is_sdcch_timeslot(bts, timeslot) && gsm_bts_find_sdcch_burst(bts, frame_number, false, &sdcch)) {
        burst.channel = sdcch.is_sacch ? GSM_BTS_CONTROL_SACCH : GSM_BTS_CONTROL_SDCCH;
        burst.subchannel = sdcch.subchannel;
        burst.burst_index = sdcch.burst_index;
        return burst;
    }
    if (!gsm_bts_is_ccch_timeslot(bts, timeslot) || position == GSM_CONTROL_MULTIFRAME_FRAMES - 1)
        return burst;
    if (group_position < GSM_TS0_FIRST_BLOCK) {
        if (timeslot == 0)
            burst.channel = group_position == 0 ? GSM_BTS_CONTROL_FCCH : GSM_BTS_CONTROL_SCH;
        return burst;
    }

    burst.burst_index = (group_position - GSM_TS0_FIRST_BLOCK) % GSM_XCCH_BLOCK_BURSTS;
    if (position - burst.burst_index == GSM_TS0_BCCH_START) {
        burst.channel = GSM_BTS_CONTROL_BCCH;
    } else if (!gsm_bts_is_combined(bts) || position < GSM_TS0_CCCH_COMBINED_END) {
        burst.channel = GSM_BTS_CONTROL_CCCH;
        burst.ccch_block = GSM_BLOCKS_PER_FCCH_PERIOD * (position / GSM_SCH_FCCH_PERIOD) +
            (group_position - GSM_TS0_FIRST_BLOCK) / GSM_XCCH_BLOCK_BURSTS - 1;
    }
    return burst;
}

static bool gsm_bts_is_ciphering_command(const uint8_t block[GSM_XCCH_BLOCK_BYTES]) {
    const uint8_t *message = &block[GSM_LAPDM_HEADER_BYTES];

    return !(block[LAPDM_CONTROL_OFFSET] & LAPDM_NOT_INFORMATION) && message[0] == GSM48_PD_RR &&
        message[GSM48_MESSAGE_TYPE_OFFSET] == GSM48_MT_RR_CIPHERING_MODE_COMMAND;
}

/*
 * 44.018 3.4.13.1.1: the release deactivates SACCH before the main DCCH. Next to a TCH/F, SAPI 3 shares SACCH with the
 * system information; both are UI frames or I frames after the same L1 header.
 */
bool gsm_bts_l1_transmit_sacch(
    GSMBtsConnection *connection,
    GSMLapdm *lapdm,
    uint32_t block_start,
    uint8_t block[GSM_XCCH_BLOCK_BYTES]
) {
    if (connection->state == GSM_BTS_CONNECTION_RELEASING || connection->state == GSM_BTS_CONNECTION_DISCONNECTED)
        return false;
    if (connection->sends_si6) {
        gsm_bts_encode_si6(connection->bts, block);
    } else {
        gsm_bts_encode_si5(block);
    }
    connection->sends_si6 = !connection->sends_si6;
    gsm_lapdm_transmit_sacch(lapdm, block_start, &block[GSM_SACCH_HEADER_BYTES],
        GSM_XCCH_BLOCK_BYTES - GSM_SACCH_HEADER_BYTES);
    return true;
}

void gsm_bts_l1_receive_sacch(
    GSMBtsConnection *connection,
    GSMLapdm *lapdm,
    const uint8_t block[GSM_XCCH_BLOCK_BYTES]
) {
    gsm_bts_rr_handle_sacch_received(connection);
    gsm_lapdm_receive(lapdm, &block[GSM_SACCH_HEADER_BYTES], GSM_XCCH_BLOCK_BYTES - GSM_SACCH_HEADER_BYTES);
}

static bool gsm_bts_is_sdcch_active(const GSMBtsConnection *connection) {
    return connection->state != GSM_BTS_CONNECTION_FREE && connection->lapdm == &connection->sdcch;
}

static bool gsm_bts_transmit_dedicated(
    GSMBtsConnection *connection,
    bool is_sacch,
    uint32_t block_start,
    uint8_t block[GSM_XCCH_BLOCK_BYTES]
) {
    if (!gsm_bts_is_sdcch_active(connection))
        return false;
    if (is_sacch)
        return gsm_bts_l1_transmit_sacch(connection, &connection->sdcch, block_start, block);
    gsm_bts_rr_continue_release(connection);
    gsm_lapdm_transmit_dcch(&connection->sdcch, block_start, block, GSM_XCCH_BLOCK_BYTES);
    if (connection->cipher_state == GSM_BTS_CIPHER_COMMANDED && gsm_bts_is_ciphering_command(block))
        connection->cipher_state = GSM_BTS_CIPHER_RECEIVING;
    return true;
}

static bool gsm_bts_transmit_block(
    GSMBts *bts,
    uint8_t timeslot,
    const GSMBtsControlBurst *burst,
    uint32_t block_start,
    uint8_t block[GSM_XCCH_BLOCK_BYTES]
) {
    bool is_sacch = burst->channel == GSM_BTS_CONTROL_SACCH;
    uint8_t gsmtap_channel;

    switch (burst->channel) {
        case GSM_BTS_CONTROL_BCCH:
            gsm_bts_encode_bcch(bts, block_start, block);
            gsmtap_channel = GSMTAP_CHANNEL_BCCH;
            break;
        case GSM_BTS_CONTROL_CCCH:
            gsm_bts_rr_transmit_ccch(bts, timeslot, burst->ccch_block, block_start, block);
            gsmtap_channel = GSMTAP_CHANNEL_CCCH;
            break;
        default:
            if (!gsm_bts_transmit_dedicated(&bts->connections[burst->subchannel], is_sacch, block_start, block))
                return false;
            gsmtap_channel = gsm_bts_get_sdcch_gsmtap_channel(bts, is_sacch);
            break;
    }
    gsm_bts_gsmtap(bts, false, timeslot, burst->subchannel, block_start, gsmtap_channel, block, GSM_XCCH_BLOCK_BYTES);
    return true;
}

static bool gsm_bts_is_block_ciphered(const GSMBts *bts, const GSMBtsControlBurst *burst) {
    bool is_dedicated = burst->channel == GSM_BTS_CONTROL_SDCCH || burst->channel == GSM_BTS_CONTROL_SACCH;

    return is_dedicated && bts->connections[burst->subchannel].cipher_state == GSM_BTS_CIPHERED;
}

void gsm_bts_l1_put_burst(
    GSMBurst *burst,
    const uint8_t data[GSM_BURST_DATA_BITS],
    const GSMBtsConnection *cipher,
    uint32_t frame_number
) {
    uint8_t bits[GSM_BURST_DATA_BITS];

    memcpy(bits, data, sizeof(bits));
    if (cipher)
        gsm_a5_cipher_burst(cipher->cipher, cipher->kc, gsm_frame_number_to_count(frame_number), false, 1, bits);
    gsm_normal_burst(burst, GSM_BTS_TSC, bits);
}

bool gsm_bts_l1_read_burst(
    const GSMUplinkBurst *burst,
    uint8_t soft_bits[GSM_BURST_DATA_BITS],
    const GSMBtsConnection *cipher,
    uint32_t frame_number
) {
    size_t start;

    if (!gsm_uplink_find_normal_burst(burst, GSM_BTS_TSC, &start))
        return false;
    gsm_uplink_normal_burst_data(burst, start, soft_bits);
    if (cipher) {
        gsm_a5_cipher_burst(cipher->cipher, cipher->kc, gsm_frame_number_to_count(frame_number), true,
            GSM_SOFT_BIT_ONE, soft_bits);
    }
    return true;
}

static void gsm_bts_control_burst(GSMBts *bts, uint8_t timeslot, uint32_t frame_number, GSMBurst *burst) {
    GSMBtsControlBurst control = gsm_bts_get_downlink_burst(bts, timeslot, frame_number);
    GSMBtsDownlinkBlock *cache = &bts->downlink_blocks[timeslot];
    uint32_t block_start = frame_number - control.burst_index;

    switch (control.channel) {
        case GSM_BTS_CONTROL_FCCH:
            memset(burst->bits, 0, sizeof(burst->bits));
            return;
        case GSM_BTS_CONTROL_SCH:
            gsm_sch_burst(burst, GSM_BTS_BSIC, frame_number);
            return;
        case GSM_BTS_CONTROL_IDLE:
            gsm_dummy_burst(burst);
            return;
        default:
            break;
    }

    if (!cache->valid || cache->frame_number != block_start) {
        uint8_t block[GSM_XCCH_BLOCK_BYTES];

        cache->has_data = gsm_bts_transmit_block(bts, timeslot, &control, block_start, block);
        if (cache->has_data)
            gsm_xcch_encode(block, cache->data);
        cache->is_ciphered = gsm_bts_is_block_ciphered(bts, &control);
        cache->frame_number = block_start;
        cache->valid = true;
    }
    if (!cache->has_data) {
        gsm_dummy_burst(burst);
        return;
    }

    gsm_bts_l1_put_burst(burst, cache->data[control.burst_index],
        cache->is_ciphered ? &bts->connections[control.subchannel] : NULL, frame_number);
}

void gsm_bts_l1_downlink_burst(GSMBts *bts, uint32_t frame_number, uint8_t timeslot, GSMBurst *burst) {
    if (timeslot == GSM_BTS_PDCH_TIMESLOT) {
        gsm_bts_gprs_downlink_burst(bts, frame_number, burst);
    } else if (timeslot == GSM_BTS_TCH_TIMESLOT) {
        gsm_bts_tch_downlink_burst(&bts->tch, frame_number, burst);
    } else {
        gsm_bts_control_burst(bts, timeslot, frame_number, burst);
    }
}

static void gsm_bts_uplink_rach(GSMBts *bts, uint8_t timeslot, uint32_t frame_number, const GSMUplinkBurst *burst) {
    uint8_t coded[GSM_RACH_CODED_BITS];
    uint8_t ra;
    size_t start;

    if (!gsm_uplink_find_access_burst(burst, &start))
        return;
    gsm_uplink_access_burst_data(burst, start, coded);
    if (!gsm_rach_decode(coded, GSM_BTS_BSIC, &ra))
        return;

    gsm_bts_gsmtap(bts, true, timeslot, 0, frame_number, GSMTAP_CHANNEL_RACH, &ra, sizeof(ra));
    bts->ccch_timeslot = timeslot;
    gsm_bts_rr_handle_rach(bts, ra, frame_number);
}

static void gsm_bts_uplink_dedicated(
    GSMBts *bts,
    uint8_t timeslot,
    const GSMSdcchBurst *sdcch,
    uint32_t frame_number,
    const GSMUplinkBurst *burst
) {
    GSMBtsConnection *connection = &bts->connections[sdcch->subchannel];
    GSMBtsUplinkBlock *uplink = &bts->uplink_blocks[timeslot];
    uint32_t block_start = frame_number - sdcch->burst_index;
    uint8_t block[GSM_XCCH_BLOCK_BYTES];

    if (!gsm_bts_is_sdcch_active(connection))
        return;
    if (uplink->frame_number != block_start) {
        uplink->frame_number = block_start;
        uplink->is_ciphered = connection->cipher_state >= GSM_BTS_CIPHER_RECEIVING;
        memset(uplink->soft_bits, GSM_SOFT_BIT_UNKNOWN, sizeof(uplink->soft_bits));
    }
    if (!gsm_bts_l1_read_burst(burst, uplink->soft_bits[sdcch->burst_index], uplink->is_ciphered ? connection : NULL,
            frame_number))
        return;
    if (sdcch->burst_index != GSM_XCCH_BLOCK_BURSTS - 1)
        return;
    if (!gsm_xcch_decode(uplink->soft_bits, block))
        return;
    if (uplink->is_ciphered)
        connection->cipher_state = GSM_BTS_CIPHERED;

    gsm_bts_gsmtap(bts, true, timeslot, sdcch->subchannel, block_start,
        gsm_bts_get_sdcch_gsmtap_channel(bts, sdcch->is_sacch), block, sizeof(block));
    if (sdcch->is_sacch) {
        gsm_bts_l1_receive_sacch(connection, &connection->sdcch, block);
    } else {
        gsm_lapdm_receive(&connection->sdcch, block, sizeof(block));
    }
}

/* 45.002 7 table 3: every uplink frame of a CCCH timeslot is RACH, except the SDCCH/4 blocks of a combined TS0. */
void gsm_bts_l1_uplink_burst(GSMBts *bts, uint32_t frame_number, uint8_t timeslot, const GSMUplinkBurst *burst) {
    GSMSdcchBurst sdcch;

    if (timeslot == GSM_BTS_PDCH_TIMESLOT) {
        gsm_bts_gprs_uplink_burst(bts, frame_number, burst);
    } else if (timeslot == GSM_BTS_TCH_TIMESLOT) {
        gsm_bts_tch_uplink_burst(&bts->tch, frame_number, burst);
    } else if (gsm_bts_is_sdcch_timeslot(bts, timeslot) && gsm_bts_find_sdcch_burst(bts, frame_number, true, &sdcch)) {
        gsm_bts_uplink_dedicated(bts, timeslot, &sdcch, frame_number, burst);
    } else if (gsm_bts_is_ccch_timeslot(bts, timeslot)) {
        gsm_bts_uplink_rach(bts, timeslot, frame_number, burst);
    }
}
