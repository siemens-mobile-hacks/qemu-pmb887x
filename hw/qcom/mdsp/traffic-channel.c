/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"

#include "gsm-commands.h"
#include "gsm-demod.h"
#include "traffic-channel.h"

#define TRAFFIC_SPEECH_WORDS DIV_ROUND_UP(GSM_FR_SPEECH_BITS, 16)
#define TRAFFIC_L2_WORDS DIV_ROUND_UP(GSM_XCCH_BLOCK_BYTES, 2)
#define TRAFFIC_F96_WORDS DIV_ROUND_UP(GSM_TCH_F96_DATA_BITS, 16)
/* The status bits M1 and M2 of a 14.4 kbit/s block have a word of their own. */
#define TRAFFIC_F144_STATUS_BITS 2
#define TRAFFIC_F144_WORDS (1 + DIV_ROUND_UP(GSM_TCH_F144_DATA_BITS - TRAFFIC_F144_STATUS_BITS, 16))

/* 46.031 6.1.1 and 46.081 6.1.1: a frame with fewer wrong bits in the SID code word is a valid or invalid SID frame. */
#define TRAFFIC_VALID_SID_ERRORS 2
#define TRAFFIC_INVALID_SID_ERRORS 16
/* The ARM accepts up to two wrong bits in class 1 of a half rate SID frame. */
#define TRAFFIC_HS_SID_CLASS_1_BITS 62
#define TRAFFIC_HS_VALID_SID_ERRORS 3

/* The header of an adaptive multi rate block of the ARM. */
#define TRAFFIC_AMR_SID_FIRST_INHIBIT BIT(8)
#define TRAFFIC_AMR_SID_UPDATE_INHIBIT BIT(9)
#define TRAFFIC_AMR_ONSET BIT(10)
#define TRAFFIC_AMR_INDICATION BIT(11)
#define TRAFFIC_AMR_MODE_INDICATION_SHIFT 12
#define TRAFFIC_AMR_MODE_COMMAND_SHIFT 14
#define TRAFFIC_AMR_SET_INDEX 3
#define TRAFFIC_AMR_MODE 0xFF
#define TRAFFIC_AMR_TYPE_SHIFT 8

enum TrafficSidFlag {
    TRAFFIC_SID_NONE = 0,
    TRAFFIC_SID_INVALID = 1,
    TRAFFIC_SID_VALID = 2,
};

enum TrafficAmrType {
    TRAFFIC_AMR_SPEECH = 0,
    TRAFFIC_AMR_SID_FIRST = 1,
    TRAFFIC_AMR_SID_UPDATE = 2,
    TRAFFIC_AMR_RATSCCH = 4,
};

enum TrafficBitOrder {
    TRAFFIC_LSB_FIRST,
    TRAFFIC_MSB_FIRST,
};

static int traffic_get_bit_shift(enum TrafficBitOrder order, int bit) {
    return order == TRAFFIC_MSB_FIRST ? 15 - bit % 16 : bit % 16;
}

static void traffic_bits_to_words(const uint8_t *bits, int count, enum TrafficBitOrder order, uint16_t *words) {
    for (int i = 0; i < count; i++)
        words[i / 16] |= bits[i] << traffic_get_bit_shift(order, i);
}

static void traffic_words_to_bits(const uint16_t *words, int count, enum TrafficBitOrder order, uint8_t *bits) {
    for (int i = 0; i < count; i++)
        bits[i] = (words[i / 16] >> traffic_get_bit_shift(order, i)) & 1;
}

static void traffic_block_to_words(const uint8_t block[GSM_XCCH_BLOCK_BYTES], uint16_t words[TRAFFIC_L2_WORDS]) {
    uint8_t bytes[TRAFFIC_L2_WORDS * 2] = { 0 };

    memcpy(bytes, block, GSM_XCCH_BLOCK_BYTES);
    for (int i = 0; i < TRAFFIC_L2_WORDS; i++)
        words[i] = lduw_le_p(&bytes[i * 2]);
}

static void traffic_words_to_block(const uint16_t words[TRAFFIC_L2_WORDS], uint8_t block[GSM_XCCH_BLOCK_BYTES]) {
    uint8_t bytes[TRAFFIC_L2_WORDS * 2];

    for (int i = 0; i < TRAFFIC_L2_WORDS; i++)
        stw_le_p(&bytes[i * 2], words[i]);
    memcpy(block, bytes, GSM_XCCH_BLOCK_BYTES);
}

void traffic_channel_reset(TrafficChannel *traffic) {
    memset(traffic, 0, sizeof(*traffic));
    memset(traffic->rx, GSM_SOFT_BIT_UNKNOWN, sizeof(traffic->rx));
}

void traffic_channel_add_burst(TrafficChannel *traffic, const uint8_t soft_bits[GSM_BURST_DATA_BITS]) {
    memmove(traffic->rx[0], traffic->rx[1], sizeof(traffic->rx) - sizeof(traffic->rx[0]));
    memcpy(traffic->rx[GSM_TCH_DATA_BLOCK_BURSTS - 1], soft_bits, GSM_BURST_DATA_BITS);
}

/*
 * The decoders return whether the block is valid. They also code it again into @expected, which has unknown bits before
 * that, to compare it with the received bits.
 */
static bool traffic_decode_facch_fs(
    const uint8_t received[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    uint8_t expected[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    TrafficBlock *block
) {
    uint8_t l2_block[GSM_XCCH_BLOCK_BYTES];

    block->status = GSM_STATUS_FACCH;
    if (!gsm_facch_decode(received, l2_block))
        return false;
    traffic_block_to_words(l2_block, block->data);
    gsm_facch_encode(l2_block, expected);
    return true;
}

static bool traffic_decode_facch_hs(
    const uint8_t received[GSM_FACCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    uint8_t expected[GSM_FACCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    TrafficBlock *block
) {
    uint8_t l2_block[GSM_XCCH_BLOCK_BYTES];

    block->status = GSM_STATUS_FACCH;
    if (!gsm_facch_hs_decode(received, l2_block))
        return false;
    traffic_block_to_words(l2_block, block->data);
    gsm_facch_hs_encode(l2_block, expected);
    return true;
}

/*
 * Without a signal the decoder gives zeros, which look like the full rate SID code word, so a block without one of its
 * bursts has no SID flag.
 */
static enum TrafficSidFlag traffic_get_sid_flag(
    const uint8_t received[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    size_t errors
) {
    for (int burst = 0; burst < GSM_TCH_BLOCK_BURSTS; burst++) {
        if (received[burst][0] == GSM_SOFT_BIT_UNKNOWN)
            return TRAFFIC_SID_NONE;
    }
    if (errors < TRAFFIC_VALID_SID_ERRORS)
        return TRAFFIC_SID_VALID;
    return errors < TRAFFIC_INVALID_SID_ERRORS ? TRAFFIC_SID_INVALID : TRAFFIC_SID_NONE;
}

static bool traffic_decode_fs(
    const uint8_t received[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    uint8_t expected[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    TrafficBlock *block
) {
    uint8_t speech[GSM_FR_SPEECH_BITS];
    bool is_valid = gsm_tch_fr_decode(received, speech);

    traffic_bits_to_words(speech, GSM_FR_SPEECH_BITS, TRAFFIC_LSB_FIRST, block->data);
    block->status = traffic_get_sid_flag(received, gsm_tch_fr_count_sid_errors(speech)) << GSM_STATUS_SID_SHIFT;
    gsm_tch_fr_encode(speech, expected);
    return is_valid;
}

static bool traffic_decode_efs(
    const uint8_t received[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    uint8_t expected[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    TrafficBlock *block
) {
    uint8_t speech[GSM_EFR_SPEECH_BITS];
    bool is_valid = gsm_tch_efr_decode(received, speech);

    traffic_bits_to_words(speech, GSM_EFR_SPEECH_BITS, TRAFFIC_MSB_FIRST, block->data);
    block->status = traffic_get_sid_flag(received, gsm_tch_efr_count_sid_errors(speech)) << GSM_STATUS_SID_SHIFT;
    gsm_tch_efr_encode(speech, expected);
    return is_valid;
}

/* The first word counts the bits of the SID code word that are set: all in the high byte, class 1 in the low one. */
static bool traffic_decode_hs(
    const uint8_t received[GSM_TCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    uint8_t expected[GSM_TCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    TrafficBlock *block
) {
    uint8_t speech[GSM_HR_SPEECH_BITS];
    bool is_valid = gsm_tch_hs_decode(received, speech);
    size_t class_1_sid_bits;
    size_t sid_bits;

    gsm_tch_hs_count_sid_bits(speech, &class_1_sid_bits, &sid_bits);
    block->data[0] = (sid_bits << 8) | class_1_sid_bits;
    traffic_bits_to_words(speech, GSM_HR_SPEECH_BITS, TRAFFIC_MSB_FIRST, &block->data[1]);
    if (TRAFFIC_HS_SID_CLASS_1_BITS - class_1_sid_bits < TRAFFIC_HS_VALID_SID_ERRORS)
        block->status = TRAFFIC_SID_VALID << GSM_STATUS_SID_SHIFT;
    gsm_tch_hs_encode(speech, expected);
    return is_valid;
}

/* A data block has no parity, so it is always valid. */
static void traffic_decode_data(
    const uint8_t received[GSM_TCH_DATA_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    uint8_t expected[GSM_TCH_DATA_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    size_t bits_count,
    TrafficBlock *block
) {
    uint8_t bits[GSM_TCH_F144_DATA_BITS];

    gsm_tch_data_decode(received, bits_count, bits);
    if (bits_count == GSM_TCH_F96_DATA_BITS) {
        traffic_bits_to_words(bits, bits_count, TRAFFIC_LSB_FIRST, block->data);
    } else {
        traffic_bits_to_words(bits, TRAFFIC_F144_STATUS_BITS, TRAFFIC_MSB_FIRST, block->data);
        traffic_bits_to_words(&bits[TRAFFIC_F144_STATUS_BITS], bits_count - TRAFFIC_F144_STATUS_BITS,
            TRAFFIC_LSB_FIRST, &block->data[1]);
    }

    for (int burst = 0; burst < GSM_TCH_DATA_BLOCK_BURSTS; burst++) {
        for (int i = 0; i < GSM_STEALING_FLAGS_COUNT; i++) {
            int flag = GSM_STEALING_FLAGS_POSITION + i;

            expected[burst][flag] = received[burst][flag] > GSM_SOFT_BIT_UNKNOWN;
        }
    }
    gsm_tch_data_encode(bits, bits_count, expected);
}

static uint16_t traffic_get_amr_status(GSMAmrFrameType type) {
    switch (type) {
        case GSM_AMR_SID_FIRST:
            return GSM_STATUS_AMR_SID_FIRST;
        case GSM_AMR_SID_FIRST_INHIBIT:
            return GSM_STATUS_AMR_SID_FIRST | GSM_STATUS_AMR_SID_INHIBIT;
        case GSM_AMR_SID_UPDATE:
            return GSM_STATUS_AMR_SID_UPDATE;
        case GSM_AMR_SID_UPDATE_INHIBIT:
            return GSM_STATUS_AMR_SID_UPDATE | GSM_STATUS_AMR_SID_INHIBIT;
        case GSM_AMR_RATSCCH:
            return GSM_STATUS_AMR_RATSCCH;
        case GSM_AMR_RATSCCH_DATA:
            return GSM_STATUS_AMR_RATSCCH_DATA;
        default:
            return 0;
    }
}

/* The ARM has no code for the second part of SID_FIRST, it gets a bad speech frame. */
static bool traffic_decode_amr(
    TrafficChannel *traffic,
    uint8_t channel,
    const uint8_t received[][GSM_BURST_DATA_BITS],
    uint8_t expected[][GSM_BURST_DATA_BITS],
    TrafficBlock *block
) {
    GSMAmrFrame *frame = &traffic->amr_rx;
    bool is_valid = channel == GSM_CHANNEL_TCH_AHS ? gsm_tch_ahs_decode(received, traffic->amr_modes, frame) :
        gsm_tch_afs_decode(received, traffic->amr_modes, frame);

    block->status = traffic_get_amr_status(frame->type);
    if (!is_valid || frame->type == GSM_AMR_SID_FIRST_P2)
        return false;

    if (frame->type == GSM_AMR_SPEECH) {
        traffic_bits_to_words(frame->bits, gsm_amr_get_mode_bits(frame->mode), TRAFFIC_MSB_FIRST, block->data);
    } else if (frame->type == GSM_AMR_SID_UPDATE) {
        traffic_bits_to_words(frame->bits, GSM_AMR_MESSAGE_BITS, TRAFFIC_MSB_FIRST, block->data);
    } else if (frame->type == GSM_AMR_RATSCCH || frame->type == GSM_AMR_RATSCCH_DATA) {
        traffic_bits_to_words(frame->bits, GSM_AMR_MESSAGE_BITS, TRAFFIC_LSB_FIRST, block->data);
    }

    if (channel == GSM_CHANNEL_TCH_AFS) {
        gsm_tch_afs_encode(frame, expected);
    } else if (frame->type == GSM_AMR_SID_FIRST_INHIBIT || frame->type == GSM_AMR_SID_UPDATE_INHIBIT) {
        gsm_tch_ahs_encode(frame, expected + GSM_TCH_HS_HALF_BURSTS);
    } else {
        gsm_tch_ahs_encode(frame, expected);
    }
    return true;
}

static const uint8_t (*traffic_get_last_bursts(const TrafficChannel *traffic, int count))[GSM_BURST_DATA_BITS] {
    return traffic->rx + GSM_TCH_DATA_BLOCK_BURSTS - count;
}

/* The decoders of a channel return the number of bursts of the block, 0 if it is not valid. */
static int traffic_decode_full_rate_channel(
    TrafficChannel *traffic,
    uint8_t channel,
    uint8_t expected[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    TrafficBlock *block
) {
    const uint8_t (*received)[GSM_BURST_DATA_BITS] = traffic_get_last_bursts(traffic, GSM_TCH_BLOCK_BURSTS);
    bool is_valid;

    if (gsm_tch_is_stolen(received)) {
        is_valid = traffic_decode_facch_fs(received, expected, block);
    } else if (channel == GSM_CHANNEL_TCH_AFS) {
        is_valid = traffic_decode_amr(traffic, channel, received, expected, block);
    } else if (channel == GSM_CHANNEL_TCH_EFS) {
        is_valid = traffic_decode_efs(received, expected, block);
    } else {
        is_valid = traffic_decode_fs(received, expected, block);
    }
    return is_valid ? GSM_TCH_BLOCK_BURSTS : 0;
}

/* A FACCH takes two speech blocks. The first of them has no valid answer, the second one has the FACCH block. */
static int traffic_decode_half_rate_channel(
    TrafficChannel *traffic,
    uint8_t channel,
    bool is_facch_end,
    uint8_t expected[GSM_FACCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    TrafficBlock *block
) {
    const uint8_t (*facch)[GSM_BURST_DATA_BITS] = traffic_get_last_bursts(traffic, GSM_FACCH_HS_BLOCK_BURSTS);
    const uint8_t (*received)[GSM_BURST_DATA_BITS] = traffic_get_last_bursts(traffic, GSM_TCH_HS_BLOCK_BURSTS);
    bool is_valid;

    if (is_facch_end && gsm_facch_hs_is_present(facch))
        return traffic_decode_facch_hs(facch, expected, block) ? GSM_FACCH_HS_BLOCK_BURSTS : 0;
    if (gsm_tch_hs_is_stolen(received)) {
        traffic->amr_rx.type = GSM_AMR_SPEECH;
        return 0;
    }
    if (channel == GSM_CHANNEL_TCH_AHS) {
        is_valid = traffic_decode_amr(traffic, channel, received, expected, block);
    } else {
        is_valid = traffic_decode_hs(received, expected, block);
    }
    return is_valid ? GSM_TCH_HS_BLOCK_BURSTS : 0;
}

/* The ARM asks for the data block and for the FACCH block at different bursts. */
static int traffic_decode_data_channel(
    TrafficChannel *traffic,
    uint8_t channel,
    bool is_facch_end,
    uint8_t expected[GSM_TCH_DATA_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    TrafficBlock *block
) {
    if (is_facch_end) {
        const uint8_t (*facch)[GSM_BURST_DATA_BITS] = traffic_get_last_bursts(traffic, GSM_TCH_BLOCK_BURSTS);
        bool is_valid = gsm_tch_is_stolen(facch) && traffic_decode_facch_fs(facch, expected, block);

        return is_valid ? GSM_TCH_BLOCK_BURSTS : 0;
    }
    traffic_decode_data(traffic->rx, expected,
        channel == GSM_CHANNEL_TCH_F144 ? GSM_TCH_F144_DATA_BITS : GSM_TCH_F96_DATA_BITS, block);
    return GSM_TCH_DATA_BLOCK_BURSTS;
}

void traffic_channel_decode(
    TrafficChannel *traffic,
    uint8_t channel,
    bool is_facch_end,
    bool is_mode_indication,
    TrafficBlock *block
) {
    uint8_t expected[GSM_TCH_DATA_BLOCK_BURSTS][GSM_BURST_DATA_BITS];
    int bursts_count;

    memset(expected, GSM_SOFT_BIT_UNKNOWN, sizeof(expected));
    memset(block, 0, sizeof(*block));
    traffic->amr_rx.is_indication = is_mode_indication;

    switch (channel) {
        case GSM_CHANNEL_TCH_F96:
        case GSM_CHANNEL_TCH_F144:
            bursts_count = traffic_decode_data_channel(traffic, channel, is_facch_end, expected, block);
            break;
        case GSM_CHANNEL_TCH_HS:
        case GSM_CHANNEL_TCH_AHS:
            bursts_count = traffic_decode_half_rate_channel(traffic, channel, is_facch_end, expected, block);
            break;
        default:
            bursts_count = traffic_decode_full_rate_channel(traffic, channel, expected, block);
            break;
    }

    if (channel == GSM_CHANNEL_TCH_AFS || channel == GSM_CHANNEL_TCH_AHS) {
        block->status |= (is_mode_indication ? GSM_STATUS_AMR_INDICATION : 0) |
            (traffic->amr_rx.mode_indication << GSM_STATUS_AMR_MODE_INDICATION_SHIFT) |
            (traffic->amr_rx.mode_command << GSM_STATUS_AMR_MODE_COMMAND_SHIFT);
    }
    if (bursts_count) {
        block->status |= GSM_STATUS_CRC_OK;
        block->quality = gsm_get_quality(traffic_get_last_bursts(traffic, bursts_count), expected, bursts_count);
    }
}

/* The first two words are the header of the frame. */
static bool traffic_read_amr_frame(uint8_t channel, const uint16_t data[TRAFFIC_TX_WORDS], GSMAmrFrame *frame) {
    int modes_count = channel == GSM_CHANNEL_TCH_AHS ? GSM_AMR_HS_MODES : GSM_AMR_MODES;

    frame->is_indication = data[0] & TRAFFIC_AMR_INDICATION;
    frame->mode_indication = (data[0] >> TRAFFIC_AMR_MODE_INDICATION_SHIFT) & TRAFFIC_AMR_SET_INDEX;
    frame->mode_command = (data[0] >> TRAFFIC_AMR_MODE_COMMAND_SHIFT) & TRAFFIC_AMR_SET_INDEX;
    frame->mode = data[1] & TRAFFIC_AMR_MODE;

    switch (data[1] >> TRAFFIC_AMR_TYPE_SHIFT) {
        case TRAFFIC_AMR_SPEECH:
            if (frame->mode >= modes_count)
                return false;
            frame->type = GSM_AMR_SPEECH;
            traffic_words_to_bits(&data[2], gsm_amr_get_mode_bits(frame->mode), TRAFFIC_MSB_FIRST, frame->bits);
            return true;
        case TRAFFIC_AMR_SID_FIRST:
            frame->type = GSM_AMR_SID_FIRST;
            return true;
        case TRAFFIC_AMR_SID_UPDATE:
            frame->type = GSM_AMR_SID_UPDATE;
            traffic_words_to_bits(&data[2], GSM_AMR_MESSAGE_BITS, TRAFFIC_MSB_FIRST, frame->bits);
            return true;
        case TRAFFIC_AMR_RATSCCH:
            frame->type = GSM_AMR_RATSCCH;
            traffic_words_to_bits(&data[2], GSM_AMR_MESSAGE_BITS, TRAFFIC_LSB_FIRST, frame->bits);
            return true;
        default:
            return false;
    }
}

/* The bits before a speech or FACCH block that the previous frame did not use, or whose rest must not be sent. */
static void traffic_encode_amr_prefix(TrafficChannel *traffic, bool is_half_rate, uint16_t header) {
    GSMAmrFrame prefix = traffic->amr_tx;

    if (header & TRAFFIC_AMR_ONSET) {
        prefix.type = GSM_AMR_ONSET;
        prefix.mode_indication = (header >> TRAFFIC_AMR_MODE_INDICATION_SHIFT) & TRAFFIC_AMR_SET_INDEX;
        if (is_half_rate) {
            gsm_tch_ahs_encode(&prefix, traffic->tx);
        } else {
            gsm_tch_afs_encode(&prefix, traffic->tx);
        }
    } else if (is_half_rate && (header & (TRAFFIC_AMR_SID_FIRST_INHIBIT | TRAFFIC_AMR_SID_UPDATE_INHIBIT))) {
        prefix.type = header & TRAFFIC_AMR_SID_FIRST_INHIBIT ? GSM_AMR_SID_FIRST_INHIBIT : GSM_AMR_SID_UPDATE_INHIBIT;
        gsm_tch_ahs_encode(&prefix, traffic->tx);
    }
}

/* On the half rate channel SID_FIRST and RATSCCH go on in the next frame, whose in-band data has the other phase. */
static void traffic_encode_ahs_frame(TrafficChannel *traffic, const GSMAmrFrame *frame) {
    GSMAmrFrame next = *frame;

    gsm_tch_ahs_encode(frame, traffic->tx);
    next.is_indication = !frame->is_indication;
    if (frame->type == GSM_AMR_SID_FIRST) {
        next.type = GSM_AMR_SID_FIRST_P2;
        gsm_tch_ahs_encode(&next, traffic->tx + GSM_TCH_HS_HALF_BURSTS);
    } else if (frame->type == GSM_AMR_RATSCCH) {
        next.type = GSM_AMR_RATSCCH_DATA;
        gsm_tch_ahs_encode(&next, traffic->tx + GSM_TCH_HS_HALF_BURSTS);
    }
}

static bool traffic_encode_amr(TrafficChannel *traffic, uint8_t channel, const uint16_t data[TRAFFIC_TX_WORDS]) {
    bool is_half_rate = channel == GSM_CHANNEL_TCH_AHS;
    GSMAmrFrame frame = { 0 };

    if (!traffic_read_amr_frame(channel, data, &frame))
        return false;
    if (is_half_rate) {
        traffic_encode_ahs_frame(traffic, &frame);
    } else {
        gsm_tch_afs_encode(&frame, traffic->tx);
    }
    traffic_encode_amr_prefix(traffic, is_half_rate, data[0]);
    traffic->amr_tx = frame;
    return true;
}

static int traffic_get_tx_block_bursts(uint8_t channel) {
    switch (channel) {
        case GSM_CHANNEL_TCH_HS:
        case GSM_CHANNEL_TCH_AHS:
            return GSM_TCH_HS_BLOCK_BURSTS;
        case GSM_CHANNEL_FACCH_HS:
        case GSM_CHANNEL_FACCH_AHS:
            return GSM_FACCH_HS_BLOCK_BURSTS;
        case GSM_CHANNEL_TCH_F96:
        case GSM_CHANNEL_TCH_F144:
        case GSM_CHANNEL_TCH_F96_WITH_FACCH:
        case GSM_CHANNEL_TCH_F144_WITH_FACCH:
            return GSM_TCH_DATA_BLOCK_BURSTS;
        default:
            return GSM_TCH_BLOCK_BURSTS;
    }
}

static void traffic_encode_facch_fs(TrafficChannel *traffic, const uint16_t data[TRAFFIC_L2_WORDS]) {
    uint8_t l2_block[GSM_XCCH_BLOCK_BYTES];

    traffic_words_to_block(data, l2_block);
    gsm_facch_encode(l2_block, traffic->tx);
}

static void traffic_encode_facch_hs(TrafficChannel *traffic, const uint16_t data[TRAFFIC_L2_WORDS]) {
    uint8_t l2_block[GSM_XCCH_BLOCK_BYTES];

    traffic_words_to_block(data, l2_block);
    gsm_facch_hs_encode(l2_block, traffic->tx);
}

static void traffic_encode_f96(TrafficChannel *traffic, const uint16_t data[TRAFFIC_F96_WORDS]) {
    uint8_t bits[GSM_TCH_F96_DATA_BITS];

    traffic_words_to_bits(data, GSM_TCH_F96_DATA_BITS, TRAFFIC_LSB_FIRST, bits);
    gsm_tch_data_encode(bits, GSM_TCH_F96_DATA_BITS, traffic->tx);
}

static void traffic_encode_f144(TrafficChannel *traffic, const uint16_t data[TRAFFIC_F144_WORDS]) {
    uint8_t bits[GSM_TCH_F144_DATA_BITS];

    traffic_words_to_bits(data, TRAFFIC_F144_STATUS_BITS, TRAFFIC_MSB_FIRST, bits);
    traffic_words_to_bits(&data[1], GSM_TCH_F144_DATA_BITS - TRAFFIC_F144_STATUS_BITS, TRAFFIC_LSB_FIRST,
        &bits[TRAFFIC_F144_STATUS_BITS]);
    gsm_tch_data_encode(bits, GSM_TCH_F144_DATA_BITS, traffic->tx);
}

bool traffic_channel_encode(TrafficChannel *traffic, uint8_t channel, const uint16_t data[TRAFFIC_TX_WORDS]) {
    const uint16_t *block = &data[1];
    uint8_t speech[GSM_FR_SPEECH_BITS];

    switch (channel) {
        case GSM_CHANNEL_TCH_FS:
            traffic_words_to_bits(block, GSM_FR_SPEECH_BITS, TRAFFIC_LSB_FIRST, speech);
            gsm_tch_fr_encode(speech, traffic->tx);
            break;
        case GSM_CHANNEL_TCH_EFS:
            traffic_words_to_bits(block, GSM_EFR_SPEECH_BITS, TRAFFIC_MSB_FIRST, speech);
            gsm_tch_efr_encode(speech, traffic->tx);
            break;
        case GSM_CHANNEL_TCH_HS:
            traffic_words_to_bits(block, GSM_HR_SPEECH_BITS, TRAFFIC_MSB_FIRST, speech);
            gsm_tch_hs_encode(speech, traffic->tx);
            break;
        case GSM_CHANNEL_TCH_F96:
            traffic_encode_f96(traffic, block);
            break;
        case GSM_CHANNEL_TCH_F144:
            traffic_encode_f144(traffic, block);
            break;
        case GSM_CHANNEL_TCH_F96_WITH_FACCH:
            traffic_encode_f96(traffic, block);
            traffic_encode_facch_fs(traffic, &block[TRAFFIC_F96_WORDS]);
            break;
        case GSM_CHANNEL_TCH_F144_WITH_FACCH:
            traffic_encode_f144(traffic, block);
            traffic_encode_facch_fs(traffic, &block[TRAFFIC_F144_WORDS]);
            break;
        case GSM_CHANNEL_FACCH_FS:
            traffic_encode_facch_fs(traffic, block);
            break;
        case GSM_CHANNEL_FACCH_HS:
            traffic_encode_facch_hs(traffic, block);
            break;
        case GSM_CHANNEL_FACCH_AFS:
            traffic_encode_facch_fs(traffic, block);
            traffic_encode_amr_prefix(traffic, false, data[0]);
            break;
        case GSM_CHANNEL_FACCH_AHS:
            traffic_encode_facch_hs(traffic, block);
            traffic_encode_amr_prefix(traffic, true, data[0]);
            break;
        default:
            if (!traffic_encode_amr(traffic, channel, data))
                return false;
            break;
    }
    traffic->tx_count = MAX(traffic->tx_count, traffic_get_tx_block_bursts(channel));
    return true;
}

/* Loop C sends the burst of the previous frame of the channel. 44.014 5.1.4.4 allows a delay of up to 25 frames. */
static void traffic_loop_burst(const TrafficChannel *traffic, uint8_t data[GSM_BURST_DATA_BITS]) {
    const uint8_t *received = traffic->rx[GSM_TCH_DATA_BLOCK_BURSTS - 1];

    for (int i = 0; i < GSM_BURST_DATA_BITS; i++)
        data[i] = received[i] > GSM_SOFT_BIT_UNKNOWN;
}

bool traffic_channel_take_burst(TrafficChannel *traffic, uint8_t data[GSM_BURST_DATA_BITS]) {
    if (traffic->is_burst_loopback) {
        traffic_loop_burst(traffic, data);
        return true;
    }
    if (traffic->tx_count == 0)
        return false;

    memcpy(data, traffic->tx[0], GSM_BURST_DATA_BITS);
    memmove(traffic->tx[0], traffic->tx[1], sizeof(traffic->tx) - sizeof(traffic->tx[0]));
    memset(traffic->tx[GSM_TCH_DATA_BLOCK_BURSTS - 1], 0, GSM_BURST_DATA_BITS);
    traffic->tx_count--;
    return true;
}
