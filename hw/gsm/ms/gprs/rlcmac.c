/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "hw/gsm/ms/ms.h"

/* 44.060 10.2.1 and 10.2.2: the MAC header and the RLC header of a CS-1 data block. */
#define RLC_HEADER_BYTES 3
#define RLC_DATA_BYTES 20
#define RLC_TLLI_BYTES 4
#define RLC_MAC_OCTET 0
#define RLC_TFI_OCTET 1
#define RLC_BSN_OCTET 2
#define RLC_PAYLOAD_TYPE_SHIFT 6
#define RLC_PAYLOAD_TYPE_BITS 2
#define RLC_UPLINK_CONTROL_SPARE_BITS 6
#define RLC_RRBP_SHIFT 4
#define RLC_RRBP_MASK 0x03
#define RLC_POLL 0x08
#define RLC_USF_MASK 0x07
#define RLC_COUNTDOWN_SHIFT 2
#define RLC_COUNTDOWN_MAX 15
#define RLC_TFI_SHIFT 1
#define RLC_TFI_MASK 0x1F
#define RLC_TLLI_INDICATOR 0x01
#define RLC_FINAL_BLOCK 0x01
#define RLC_BSN_SHIFT 1
#define RLC_EXTENSION 0x01
#define RLC_LI_SHIFT 2
#define RLC_LI_MORE 0x02
#define RLC_CONTROL_HEADER_BITS 8
#define RLC_CONTROL_OPTIONAL_AC 0x01
#define RLC_CONTROL_OPTIONAL_BYTES 1

/* 44.060 10.4.5 Table 10.4.5.1: the earliest frame of the block an RRBP value reserves, after the polled block. */
static const uint8_t RLC_RRBP_FRAMES[] = { 13, 17, 21, 26 };

/* 45.002 6.3.2.2: twelve PDCH blocks in four groups of three in a 52-multiframe. */
#define PDCH_MULTIFRAME_FRAMES 52
#define PDCH_GROUP_FRAMES 13

/*
 * 44.060 13.1: T3192 keeps the mobile on the PDCH 500 ms after its last downlink block; T3180 ends an uplink TBF
 * that got no USF for 5 s, 250 block periods of 240 ms / 12.
 */
#define T3192_FRAMES 109
#define T3180_BLOCKS 250
/* The non-DRX period the Attach Request asks for (24.008 10.5.5.6). */
#define NON_DRX_NS (8 * NANOSECONDS_PER_SECOND)

/* 44.060 Table 11.2.0.1 and 11.2.0.2: the RLC/MAC control messages. */
enum RlcmacPayloadType {
    RLCMAC_DATA = 0,
    RLCMAC_CONTROL = 1,
    RLCMAC_CONTROL_OPTIONAL = 2,
};

enum RlcmacDownlinkMessage {
    RLCMAC_PACKET_DOWNLINK_ASSIGNMENT = 0x02,
    RLCMAC_PACKET_TBF_RELEASE = 0x08,
    RLCMAC_PACKET_UPLINK_ACK_NACK = 0x09,
    RLCMAC_PACKET_UPLINK_ASSIGNMENT = 0x0A,
};

enum RlcmacUplinkMessage {
    RLCMAC_PACKET_CONTROL_ACK = 0x01,
    RLCMAC_PACKET_DOWNLINK_ACK_NACK = 0x02,
};

/* 44.060 11.2: field widths of the messages this RLC/MAC reads and writes. */
#define CSN_MESSAGE_TYPE_BITS 6
#define CSN_PAGE_MODE_BITS 2
#define CSN_PERSISTENCE_BITS 16
#define CSN_TFI_BITS 5
#define CSN_TLLI_BITS 32
#define CSN_SSN_BITS 7
#define CSN_TIMING_ADVANCE_BITS 6
#define CSN_TIMING_ADVANCE_INDEX_BITS 7
#define CSN_TSC_BITS 3
#define CSN_ARFCN_BITS 10
#define CSN_FREQUENCY_CHOICE_BITS 2
#define CSN_FREQUENCY_ARFCN 0
#define CSN_CHANNEL_CODING_BITS 2
#define CSN_USF_BITS 3
#define CSN_GAMMA_BITS 5
#define CSN_ALPHA_BITS 4
/* 44.060 11.2.7 and 11.2.29: P0 is followed by PR_MODE, on the downlink after BTS_PWR_CTRL_MODE. */
#define CSN_P0_BITS 4
#define CSN_MODE_BIT 1
#define CSN_RELATIVE_FN_BITS 13
#define CSN_ACK_ESCAPE_BITS 2
#define CSN_ALLOCATION_BITS 2
#define CSN_DATA_BLOCKS_GRANTED_BITS 8
#define CSN_STARTING_TIME_BITS 16
#define CSN_MAC_MODE_BITS 2
#define CSN_CONTROL_ACK_BITS 1
#define CSN_TIMESLOT_ALLOCATION_BITS 8
#define CSN_CTRL_ACK_BITS 2
#define CSN_CTRL_ACK_POLL 0x03
#define CSN_CHANNEL_QUALITY_BITS 15
#define CSN_PEAK_THROUGHPUT_BITS 4
#define CSN_PEAK_THROUGHPUT_CLASS_1 1
#define CSN_RADIO_PRIORITY_BITS 2
#define CSN_RADIO_PRIORITY_1 0
#define CSN_LLC_PDU_NOT_ACK 1
#define CSN_RLC_OCTET_COUNT_BITS 16

/* 44.060 12.7 and 11.2.7: RLC_MODE of a Channel Request Description and of a downlink assignment. */
enum CsnRlcMode {
    CSN_RLC_MODE_ACKNOWLEDGED = 0,
    CSN_RLC_MODE_UNACKNOWLEDGED = 1,
};

/* 44.060 11.2.29: the allocations of Packet Uplink Assignment, of which the stack takes the dynamic one. */
enum CsnAllocation {
    CSN_ALLOCATION_DYNAMIC = 1,
};

/* 44.018 9.1.18 and 10.5.2.25a: the Immediate Assignment of a TBF and its Packet Channel Description. */
#define IA_MODE 2
#define IA_MODE_DOWNLINK 0x20
#define IA_CHANNEL_DESCRIPTION 3
#define IA_TIMING_ADVANCE 9
#define IA_MOBILE_ALLOCATION_LENGTH 10
#define IA_TIMESLOT_MASK 0x07
#define IA_TIMING_ADVANCE_MASK 0x3F
#define IA_TSC_SHIFT 5
#define IA_HOPPING 0x10
#define IA_ASSIGNMENT_BITS 2

/* 44.018 10.5.2.16: the packet assignments of the IA Rest Octets after "HH". */
enum IaAssignment {
    IA_UPLINK_ASSIGNMENT = 0,
    IA_DOWNLINK_ASSIGNMENT = 1,
};

typedef struct RlcmacAssignment RlcmacAssignment;
typedef struct RlcmacPollRequest RlcmacPollRequest;

/* 44.060 10.4.4 and 10.4.5: a downlink block with S/P set polls for the uplink block RRBP gives after it. */
struct RlcmacPollRequest {
    bool is_requested;
    uint32_t block_start;
    uint8_t rrbp;
};

/*
 * The PDCH, timing advance and TFI an assignment gives, with the USF of an uplink one; a downlink one may give
 * several PDCHs in @timeslots, TN 0 in bit 0.
 */
struct RlcmacAssignment {
    uint8_t timeslot;
    uint8_t timeslots;
    uint8_t tsc;
    uint8_t timing_advance;
    bool has_timing_advance;
    uint8_t tfi;
    uint8_t usf;
};

static uint8_t rlc_mod(int value) {
    return (value + GSM_MS_RLC_SNS) % GSM_MS_RLC_SNS;
}

static uint32_t pdch_frame_add(uint32_t frame, uint32_t frames) {
    return (frame + frames) % GSM_HYPERFRAME_FRAMES;
}

static bool pdch_is_block_start(uint32_t frame) {
    uint32_t position = frame % PDCH_MULTIFRAME_FRAMES;
    uint32_t group = position / PDCH_GROUP_FRAMES;

    return position % PDCH_GROUP_FRAMES != PDCH_GROUP_FRAMES - 1 && (position - group) % GSM_XCCH_BLOCK_BURSTS == 0;
}

static uint32_t pdch_block_at_or_after(uint32_t frame) {
    while (!pdch_is_block_start(frame))
        frame = pdch_frame_add(frame, 1);
    return frame;
}

static uint32_t pdch_next_block(uint32_t block_start) {
    return pdch_block_at_or_after(pdch_frame_add(block_start, 1));
}

/* @a lies after @b, within half a hyperframe. */
static bool pdch_frame_after(uint32_t a, uint32_t b) {
    uint32_t difference = (a + GSM_HYPERFRAME_FRAMES - b) % GSM_HYPERFRAME_FRAMES;

    return difference != 0 && difference < GSM_HYPERFRAME_FRAMES / 2;
}

/* The PDCHs of the running TBFs, and of the last downlink TBF while T3192 runs, TN 0 in bit 0. */
static uint8_t gsm_ms_rlcmac_timeslots(const GSMMsRlcmac *rlcmac) {
    uint8_t timeslots = 0;

    if (rlcmac->ul.is_active)
        timeslots |= BIT(rlcmac->ul.timeslot);
    if (rlcmac->dl.is_active || rlcmac->is_t3192_running)
        timeslots |= rlcmac->dl.timeslots;
    return timeslots;
}

/* The PDCHs follow the TBFs; without one, and with every poll answered, the mobile goes back to the CCCH. */
static void gsm_ms_rlcmac_update_channel(GSMMs *ms) {
    GSMMsRlcmac *rlcmac = &ms->rlcmac;
    uint8_t timeslots = gsm_ms_rlcmac_timeslots(rlcmac);

    if (timeslots && ms->l1.is_packet && timeslots != ms->l1.packet_timeslots)
        gsm_ms_l1_start_packet(ms, timeslots, ms->l1.packet_tsc, ms->l1.timing_advance);
    if (!timeslots && ms->l1.is_packet && rlcmac->poll_count == 0 && !rlcmac->is_poll_answered) {
        DEBUG_LOG(&ms->dbg, "RLC: back to the CCCH\n");
        gsm_ms_l1_stop_packet(ms);
        gsm_ms_l1_set_non_drx(ms, true);
        timer_mod(rlcmac->non_drx_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + NON_DRX_NS);
    }
}

/*
 * 44.060 7.1.2.1: frames waiting go out in an uplink TBF; during a downlink TBF the next Packet Downlink Ack/Nack
 * asks for one, otherwise a packet access on RACH does.
 */
void gsm_ms_rlcmac_request_uplink(GSMMs *ms) {
    GSMMsRlcmac *rlcmac = &ms->rlcmac;

    if (rlcmac->queued == 0 || rlcmac->ul.is_active || rlcmac->ul.is_access)
        return;
    if (rlcmac->dl.is_active) {
        rlcmac->needs_uplink = true;
        return;
    }
    rlcmac->is_t3192_running = false;
    gsm_ms_rlcmac_update_channel(ms);
    rlcmac->ul.is_access = gsm_ms_rr_request_packet_access(ms);
}

bool gsm_ms_rlcmac_send(GSMMs *ms, const uint8_t *frame, size_t length) {
    GSMMsRlcmac *rlcmac = &ms->rlcmac;

    if (rlcmac->queued == GSM_MS_RLCMAC_QUEUE || length > GSM_MS_LLC_FRAME_MAX)
        return false;
    memcpy(rlcmac->queue[rlcmac->queued].data, frame, length);
    rlcmac->queue[rlcmac->queued].length = length;
    rlcmac->queued++;
    gsm_ms_rlcmac_request_uplink(ms);
    return true;
}

/*
 * One LLC frame per block, as 44.060 10.4.14 allows: a frame ending inside the block gets its length indicator,
 * one ending exactly at the end of a block that is not the last of the TBF gets LI 0 and leaves its last octet to
 * the next block. @space is the room for data in a block.
 */
static size_t rlc_chunk(size_t remaining, size_t space, bool is_last_frame, bool *has_li) {
    *has_li = remaining < space || (remaining == space && !is_last_frame);
    if (remaining < space)
        return remaining;
    return remaining == space && !is_last_frame ? space - 1 : space;
}

static size_t rlc_block_space(const GSMMsRlcmacUplink *ul) {
    return RLC_DATA_BYTES - (ul->has_tlli ? RLC_TLLI_BYTES : 0);
}

/* The blocks still to create for the frames from the current position on. */
static uint32_t rlc_count_blocks(const GSMMsRlcmacUplink *ul) {
    uint32_t count = 0;

    for (size_t i = ul->frame_index; i < ul->frame_count; i++) {
        size_t remaining = ul->frames[i].length - (i == ul->frame_index ? ul->frame_offset : 0);
        bool is_last_frame = i + 1 == ul->frame_count;
        while (remaining) {
            bool has_li;
            remaining -= rlc_chunk(remaining, rlc_block_space(ul), is_last_frame, &has_li);
            count++;
        }
    }
    return count;
}

/*
 * 44.060 9.3.1: CV counts the blocks still to come after this one, 15 while more than BS_CV_MAX remain; the stack
 * does not read BS_CV_MAX from SI13 and takes its largest value, 15.
 */
static void rlc_create_block(GSMMs *ms, uint8_t block[GSM_XCCH_BLOCK_BYTES]) {
    GSMMsRlcmacUplink *ul = &ms->rlcmac.ul;
    const GSMMsLlcFrame *frame = &ul->frames[ul->frame_index];
    bool is_last_frame = ul->frame_index + 1 == ul->frame_count;
    uint32_t remaining_blocks = ul->block_count - ul->created - 1;
    size_t offset = RLC_HEADER_BYTES;
    bool has_li;

    size_t chunk = rlc_chunk(frame->length - ul->frame_offset, rlc_block_space(ul), is_last_frame, &has_li);
    memset(block, GSM_MACBLOCK_PADDING, GSM_XCCH_BLOCK_BYTES);
    block[RLC_MAC_OCTET] = MIN(remaining_blocks, RLC_COUNTDOWN_MAX) << RLC_COUNTDOWN_SHIFT;
    block[RLC_TFI_OCTET] = (ul->tfi << RLC_TFI_SHIFT) | (ul->has_tlli ? RLC_TLLI_INDICATOR : 0);
    block[RLC_BSN_OCTET] = (ul->vs << RLC_BSN_SHIFT) | (has_li ? 0 : RLC_EXTENSION);
    if (has_li) {
        bool is_complete = ul->frame_offset + chunk == frame->length;
        block[offset++] = ((is_complete ? chunk : 0) << RLC_LI_SHIFT) | RLC_EXTENSION;
    }
    if (ul->has_tlli) {
        stl_be_p(&block[offset], ms->gmm.tlli);
        offset += RLC_TLLI_BYTES;
    }
    memcpy(&block[offset], &frame->data[ul->frame_offset], chunk);
    ul->frame_offset += chunk;
    if (ul->frame_offset == frame->length) {
        ul->frame_index++;
        ul->frame_offset = 0;
    }
    ul->created++;
}

/*
 * The queued frames make up the new uplink TBF; 44.060 8.1.1.1.2: an assignment during a running TBF only moves it
 * to another TFI, USF or PDCH.
 */
static void gsm_ms_rlcmac_start_uplink(GSMMs *ms, const RlcmacAssignment *assignment, bool has_tlli) {
    GSMMsRlcmac *rlcmac = &ms->rlcmac;
    GSMMsRlcmacUplink *ul = &rlcmac->ul;

    if (ul->is_active) {
        ul->tfi = assignment->tfi;
        ul->usf = assignment->usf;
        ul->timeslot = assignment->timeslot;
        ul->has_grant = false;
        return;
    }
    if (rlcmac->queued == 0)
        return;
    memset(ul, 0, offsetof(GSMMsRlcmacUplink, is_acked));
    memset(ul->is_acked, 0, sizeof(ul->is_acked));
    memset(ul->is_nacked, 0, sizeof(ul->is_nacked));
    memcpy(ul->frames, rlcmac->queue, rlcmac->queued * sizeof(rlcmac->queue[0]));
    ul->frame_count = rlcmac->queued;
    rlcmac->queued = 0;
    ul->is_active = true;
    ul->tfi = assignment->tfi;
    ul->usf = assignment->usf;
    ul->timeslot = assignment->timeslot;
    ul->has_tlli = has_tlli;
    ul->block_count = rlc_count_blocks(ul);
    DEBUG_LOG(&ms->dbg, "RLC: uplink TBF %u, USF %u, %u blocks\n", ul->tfi, ul->usf, ul->block_count);
}

static void gsm_ms_rlcmac_end_uplink(GSMMs *ms) {
    DEBUG_LOG(&ms->dbg, "RLC: uplink TBF ended\n");
    ms->rlcmac.ul.is_active = false;
    gsm_ms_rlcmac_update_channel(ms);
    gsm_ms_rlcmac_request_uplink(ms);
}

/*
 * 44.060 7.1.2.3 and 8.7.2: a lost contention or T3180 aborts every TBF; the frames of an uplink TBF the network
 * has not acknowledged in full go back in front of the queue for a new packet access.
 */
static void gsm_ms_rlcmac_abort_uplink(GSMMs *ms) {
    GSMMsRlcmac *rlcmac = &ms->rlcmac;
    GSMMsRlcmacUplink *ul = &rlcmac->ul;
    size_t requeued = ul->is_final_acked ? 0 : ul->frame_count;
    size_t kept = MIN(rlcmac->queued, GSM_MS_RLCMAC_QUEUE - requeued);

    memmove(&rlcmac->queue[requeued], rlcmac->queue, kept * sizeof(rlcmac->queue[0]));
    memcpy(rlcmac->queue, ul->frames, requeued * sizeof(rlcmac->queue[0]));
    rlcmac->queued = requeued + kept;
    rlcmac->dl.is_active = false;
    rlcmac->is_t3192_running = false;
    gsm_ms_rlcmac_end_uplink(ms);
}

static void gsm_ms_rlcmac_start_downlink(GSMMs *ms, const RlcmacAssignment *assignment) {
    GSMMsRlcmacDownlink *dl = &ms->rlcmac.dl;

    memset(dl, 0, offsetof(GSMMsRlcmacDownlink, is_received));
    memset(dl->is_received, 0, sizeof(dl->is_received));
    dl->is_active = true;
    dl->tfi = assignment->tfi;
    dl->timeslots = assignment->timeslots;
    dl->frame.length = 0;
    ms->rlcmac.is_t3192_running = false;
    DEBUG_LOG(&ms->dbg, "RLC: downlink TBF %u\n", dl->tfi);
}

static void gsm_ms_rlcmac_enter_pdch(GSMMs *ms, const RlcmacAssignment *assignment) {
    uint8_t timing_advance = assignment->has_timing_advance ? assignment->timing_advance : ms->l1.timing_advance;
    uint8_t timeslots = gsm_ms_rlcmac_timeslots(&ms->rlcmac);

    DEBUG_LOG(&ms->dbg, "RLC: PDCHs %02x, TSC %u, TA %u\n", timeslots, assignment->tsc, timing_advance);
    timer_del(ms->rlcmac.non_drx_timer);
    gsm_ms_l1_set_non_drx(ms, false);
    gsm_ms_l1_start_packet(ms, timeslots, assignment->tsc, timing_advance);
}

/* Starts the TBF of an Immediate Assignment; false when it is not one the mobile can use. */
static bool gsm_ms_rlcmac_take_assignment(GSMMs *ms, const uint8_t *message, size_t length, bool is_access_answer) {
    const uint8_t *description = &message[IA_CHANNEL_DESCRIPTION];

    if (length <= IA_MOBILE_ALLOCATION_LENGTH || (description[1] & IA_HOPPING))
        return false;
    size_t rest = IA_MOBILE_ALLOCATION_LENGTH + 1 + message[IA_MOBILE_ALLOCATION_LENGTH];
    if (rest >= length)
        return false;
    GSMBitReader reader = { .data = &message[rest], .size = (length - rest) * 8 };
    uint8_t timeslot = description[0] & IA_TIMESLOT_MASK;
    RlcmacAssignment assignment = {
        .timeslot = timeslot,
        .timeslots = BIT(timeslot),
        .tsc = description[1] >> IA_TSC_SHIFT,
        .timing_advance = message[IA_TIMING_ADVANCE] & IA_TIMING_ADVANCE_MASK,
        .has_timing_advance = true,
    };

    if (!gsm_bit_reader_get_lh(&reader) || !gsm_bit_reader_get_lh(&reader))
        return false;
    uint32_t direction = gsm_bit_reader_get(&reader, IA_ASSIGNMENT_BITS);
    bool is_downlink = message[IA_MODE] & IA_MODE_DOWNLINK;
    if (direction == IA_DOWNLINK_ASSIGNMENT && is_downlink) {
        uint32_t tlli = gsm_bit_reader_get(&reader, CSN_TLLI_BITS);
        if (!gsm_bit_reader_get(&reader, 1) || tlli != ms->gmm.tlli || reader.is_overrun)
            return false;
        assignment.tfi = gsm_bit_reader_get(&reader, CSN_TFI_BITS);
        if (gsm_bit_reader_get(&reader, 1) == CSN_RLC_MODE_UNACKNOWLEDGED || reader.is_overrun)
            return false;
        gsm_ms_rlcmac_start_downlink(ms, &assignment);
        gsm_ms_rlcmac_enter_pdch(ms, &assignment);
        return true;
    }
    if (direction != IA_UPLINK_ASSIGNMENT || is_downlink || !is_access_answer)
        return false;
    bool is_dynamic = gsm_bit_reader_get(&reader, 1);
    assignment.tfi = gsm_bit_reader_get(&reader, CSN_TFI_BITS);
    gsm_bit_reader_get(&reader, 1);
    bool is_fixed = gsm_bit_reader_get(&reader, 1);
    assignment.usf = gsm_bit_reader_get(&reader, CSN_USF_BITS);
    if (!is_dynamic || is_fixed || reader.is_overrun)
        return false;
    gsm_ms_rlcmac_start_uplink(ms, &assignment, true);
    gsm_ms_rlcmac_enter_pdch(ms, &assignment);
    return true;
}

/*
 * 44.018 10.5.2.16: the IA Rest Octets of a packet assignment. An uplink one answers the packet access, which ends
 * with it, a usable assignment or not; a downlink one names the mobile by its TLLI.
 */
void gsm_ms_rlcmac_handle_assignment(GSMMs *ms, const uint8_t *message, size_t length, bool is_access_answer) {
    if (is_access_answer)
        ms->rlcmac.ul.is_access = false;
    bool is_taken = gsm_ms_rlcmac_take_assignment(ms, message, length, is_access_answer);
    if (is_access_answer && !is_taken) {
        DEBUG_LOG(&ms->dbg, "RLC: unsupported uplink assignment\n");
        gsm_ms_rlcmac_handle_access_failure(ms);
        return;
    }
    gsm_ms_rlcmac_request_uplink(ms);
}

void gsm_ms_rlcmac_handle_access_failure(GSMMs *ms) {
    DEBUG_LOG(&ms->dbg, "RLC: packet access failed\n");
    ms->rlcmac.ul.is_access = false;
    ms->rlcmac.queued = 0;
}

static void gsm_ms_rlcmac_add_poll(GSMMs *ms, const RlcmacPollRequest *poll, GSMMsRlcmacPollAnswer answer) {
    GSMMsRlcmac *rlcmac = &ms->rlcmac;

    if (!poll->is_requested)
        return;
    if (rlcmac->poll_count == GSM_MS_RLCMAC_POLLS) {
        DEBUG_LOG(&ms->dbg, "RLC: too many polls, one dropped\n");
        return;
    }
    uint32_t frame = pdch_block_at_or_after(pdch_frame_add(poll->block_start, RLC_RRBP_FRAMES[poll->rrbp]));
    rlcmac->polls[rlcmac->poll_count++] = (GSMMsRlcmacPoll) { frame, rlcmac->rx_timeslot, answer };
}

/*
 * 44.060 9.1.8: the Ack/Nack description acknowledges blocks SSN - 64 to SSN - 1, the oldest first. 7.1.2.3: our
 * TLLI in it resolves the contention, and the blocks stop carrying the TLLI. A final one ends the TBF, after the
 * Packet Control Ack when it polls.
 */
static void gsm_ms_rlcmac_handle_uplink_ack(GSMMs *ms, GSMBitReader *reader, const RlcmacPollRequest *poll) {
    GSMMsRlcmacUplink *ul = &ms->rlcmac.ul;
    bool rbb[GSM_MS_RLC_WINDOW];

    if (!ul->is_active || gsm_bit_reader_get(reader, CSN_ACK_ESCAPE_BITS) != 0)
        return;
    if (gsm_bit_reader_get(reader, CSN_TFI_BITS) != ul->tfi)
        return;
    if (gsm_bit_reader_get(reader, 1))
        return;
    gsm_bit_reader_get(reader, CSN_CHANNEL_CODING_BITS);
    bool is_final = gsm_bit_reader_get(reader, 1);
    uint8_t ssn = gsm_bit_reader_get(reader, CSN_SSN_BITS);
    for (size_t i = 0; i < GSM_MS_RLC_WINDOW; i++)
        rbb[i] = gsm_bit_reader_get(reader, 1);
    bool has_tlli = gsm_bit_reader_get(reader, 1);
    uint32_t tlli = has_tlli ? gsm_bit_reader_get(reader, CSN_TLLI_BITS) : 0;
    if (reader->is_overrun)
        return;

    if (has_tlli && ul->has_tlli && tlli != ms->gmm.tlli) {
        DEBUG_LOG(&ms->dbg, "RLC: contention lost\n");
        gsm_ms_rlcmac_abort_uplink(ms);
        return;
    }
    if (has_tlli && ul->has_tlli) {
        ul->has_tlli = false;
        ul->block_count = ul->created + rlc_count_blocks(ul);
    }
    for (size_t i = 0; i < GSM_MS_RLC_WINDOW; i++) {
        uint8_t bsn = rlc_mod(ssn - GSM_MS_RLC_WINDOW + i);
        bool is_outstanding = rlc_mod(bsn - ul->va) < rlc_mod(ul->vs - ul->va);
        if (!is_outstanding)
            continue;
        ul->is_acked[bsn] = rbb[i];
        ul->is_nacked[bsn] = !rbb[i];
    }
    while (ul->va != ul->vs && ul->is_acked[ul->va])
        ul->va = rlc_mod(ul->va + 1);
    ul->is_final_acked = is_final;
    gsm_ms_rlcmac_add_poll(ms, poll, GSM_MS_RLCMAC_CONTROL_ACK);
    if (is_final && !poll->is_requested)
        gsm_ms_rlcmac_end_uplink(ms);
}

/* 44.060 12.12: Packet Timing Advance, of which only the value matters on one PDCH. */
static void gsm_ms_rlcmac_read_timing_advance(GSMBitReader *reader, RlcmacAssignment *assignment) {
    assignment->has_timing_advance = gsm_bit_reader_get(reader, 1);
    if (assignment->has_timing_advance)
        assignment->timing_advance = gsm_bit_reader_get(reader, CSN_TIMING_ADVANCE_BITS);
    if (gsm_bit_reader_get(reader, 1))
        gsm_bit_reader_get(reader, CSN_TIMING_ADVANCE_INDEX_BITS);
}

/* 44.060 12.8: optional Frequency Parameters; the mobile follows only a single ARFCN, the one it camps on. */
static bool gsm_ms_rlcmac_read_frequency(GSMBitReader *reader, RlcmacAssignment *assignment) {
    if (!gsm_bit_reader_get(reader, 1))
        return true;
    assignment->tsc = gsm_bit_reader_get(reader, CSN_TSC_BITS);
    if (gsm_bit_reader_get(reader, CSN_FREQUENCY_CHOICE_BITS) != CSN_FREQUENCY_ARFCN)
        return false;
    gsm_bit_reader_get(reader, CSN_ARFCN_BITS);
    return true;
}

/* The lowest timeslot of an allocation bitmap, TN 0 in the first bit; false without one. */
static bool gsm_ms_rlcmac_first_timeslot(uint32_t allocation, uint8_t *timeslot) {
    for (uint8_t tn = 0; tn < GSM_TIMESLOTS; tn++) {
        if (allocation & (0x80 >> tn)) {
            *timeslot = tn;
            return true;
        }
    }
    return false;
}

/*
 * 44.060 11.2.7 and 11.2.31: the referenced address of an assignment on PACCH, a Global TFI of a running TBF, of the
 * downlink TBF while T3192 runs after it, or the TLLI.
 */
static bool gsm_ms_rlcmac_is_addressed(GSMMs *ms, GSMBitReader *reader) {
    GSMMsRlcmac *rlcmac = &ms->rlcmac;

    if (gsm_bit_reader_get(reader, 1)) {
        if (gsm_bit_reader_get(reader, 1))
            return false;
        return gsm_bit_reader_get(reader, CSN_TLLI_BITS) == ms->gmm.tlli;
    }
    bool is_downlink = gsm_bit_reader_get(reader, 1);
    uint8_t tfi = gsm_bit_reader_get(reader, CSN_TFI_BITS);
    if (is_downlink)
        return (rlcmac->dl.is_active || rlcmac->is_t3192_running) && tfi == rlcmac->dl.tfi;
    return rlcmac->ul.is_active && tfi == rlcmac->ul.tfi;
}

/* 44.060 11.2.7: Packet Downlink Assignment of an acknowledged TBF, polled to confirm it. */
static void gsm_ms_rlcmac_handle_downlink_assignment(
    GSMMs *ms,
    GSMBitReader *reader,
    const RlcmacPollRequest *poll
) {
    RlcmacAssignment assignment = { .tsc = ms->l1.packet_tsc };

    if (gsm_bit_reader_get(reader, 1))
        gsm_bit_reader_get(reader, CSN_PERSISTENCE_BITS);
    if (!gsm_ms_rlcmac_is_addressed(ms, reader) || gsm_bit_reader_get(reader, 1))
        return;
    gsm_bit_reader_get(reader, CSN_MAC_MODE_BITS);
    bool is_unacknowledged = gsm_bit_reader_get(reader, 1) == CSN_RLC_MODE_UNACKNOWLEDGED;
    gsm_bit_reader_get(reader, CSN_CONTROL_ACK_BITS);
    uint32_t allocation = gsm_bit_reader_get(reader, CSN_TIMESLOT_ALLOCATION_BITS);
    bool has_timeslot = gsm_ms_rlcmac_first_timeslot(allocation, &assignment.timeslot);
    for (uint8_t tn = 0; tn < GSM_TIMESLOTS; tn++) {
        if (allocation & (0x80 >> tn))
            assignment.timeslots |= BIT(tn);
    }
    gsm_ms_rlcmac_read_timing_advance(reader, &assignment);
    if (gsm_bit_reader_get(reader, 1))
        gsm_bit_reader_get(reader, CSN_P0_BITS + 2 * CSN_MODE_BIT);
    bool has_frequency = gsm_ms_rlcmac_read_frequency(reader, &assignment);
    bool has_tfi = gsm_bit_reader_get(reader, 1);
    assignment.tfi = gsm_bit_reader_get(reader, CSN_TFI_BITS);
    if (!has_timeslot || !has_frequency || !has_tfi || reader->is_overrun)
        return;
    if (is_unacknowledged) {
        DEBUG_LOG(&ms->dbg, "RLC: unacknowledged downlink TBF not supported\n");
        return;
    }
    gsm_ms_rlcmac_start_downlink(ms, &assignment);
    gsm_ms_rlcmac_enter_pdch(ms, &assignment);
    gsm_ms_rlcmac_add_poll(ms, poll, GSM_MS_RLCMAC_CONTROL_ACK);
}

/* 44.060 11.2.31: Packet Uplink Assignment with dynamic allocation on one timeslot. */
static void gsm_ms_rlcmac_handle_uplink_assignment(
    GSMMs *ms,
    GSMBitReader *reader,
    const RlcmacPollRequest *poll
) {
    RlcmacAssignment assignment = { .tsc = ms->l1.packet_tsc };
    bool has_usf = false;

    if (gsm_bit_reader_get(reader, 1))
        gsm_bit_reader_get(reader, CSN_PERSISTENCE_BITS);
    if (!gsm_ms_rlcmac_is_addressed(ms, reader) || gsm_bit_reader_get(reader, 1))
        return;
    gsm_bit_reader_get(reader, CSN_CHANNEL_CODING_BITS + 1);
    gsm_ms_rlcmac_read_timing_advance(reader, &assignment);
    bool has_frequency = gsm_ms_rlcmac_read_frequency(reader, &assignment);
    if (gsm_bit_reader_get(reader, CSN_ALLOCATION_BITS) != CSN_ALLOCATION_DYNAMIC || gsm_bit_reader_get(reader, 1))
        return;
    if (gsm_bit_reader_get(reader, 1))
        gsm_bit_reader_get(reader, CSN_P0_BITS + CSN_MODE_BIT);
    gsm_bit_reader_get(reader, 1);
    bool has_tfi = gsm_bit_reader_get(reader, 1);
    assignment.tfi = gsm_bit_reader_get(reader, CSN_TFI_BITS);
    if (gsm_bit_reader_get(reader, 1))
        gsm_bit_reader_get(reader, CSN_DATA_BLOCKS_GRANTED_BITS);
    if (gsm_bit_reader_get(reader, 1))
        gsm_bit_reader_get(reader, gsm_bit_reader_get(reader, 1) ? CSN_RELATIVE_FN_BITS : CSN_STARTING_TIME_BITS);
    bool has_gamma = gsm_bit_reader_get(reader, 1);
    if (has_gamma)
        gsm_bit_reader_get(reader, CSN_ALPHA_BITS);
    for (uint8_t tn = 0; tn < GSM_TIMESLOTS; tn++) {
        if (!gsm_bit_reader_get(reader, 1))
            continue;
        uint8_t usf = gsm_bit_reader_get(reader, CSN_USF_BITS);
        if (has_gamma)
            gsm_bit_reader_get(reader, CSN_GAMMA_BITS);
        if (!has_usf) {
            assignment.timeslot = tn;
            assignment.usf = usf;
            has_usf = true;
        }
    }
    if (!has_frequency || !has_tfi || !has_usf || reader->is_overrun)
        return;
    gsm_ms_rlcmac_start_uplink(ms, &assignment, false);
    gsm_ms_rlcmac_enter_pdch(ms, &assignment);
    gsm_ms_rlcmac_add_poll(ms, poll, GSM_MS_RLCMAC_CONTROL_ACK);
}

/* 44.060 11.2.26: Packet TBF Release of a running TBF, answered with Packet Control Ack when it polls. */
static void gsm_ms_rlcmac_handle_release(GSMMs *ms, GSMBitReader *reader, const RlcmacPollRequest *poll) {
    GSMMsRlcmac *rlcmac = &ms->rlcmac;

    if (gsm_bit_reader_get(reader, 1))
        return;
    bool is_downlink = gsm_bit_reader_get(reader, 1);
    uint8_t tfi = gsm_bit_reader_get(reader, CSN_TFI_BITS);
    bool is_uplink_released = gsm_bit_reader_get(reader, 1);
    bool is_downlink_released = gsm_bit_reader_get(reader, 1);
    bool is_addressed = is_downlink ? rlcmac->dl.is_active && tfi == rlcmac->dl.tfi :
        rlcmac->ul.is_active && tfi == rlcmac->ul.tfi;
    if (!is_addressed || reader->is_overrun)
        return;
    gsm_ms_rlcmac_add_poll(ms, poll, GSM_MS_RLCMAC_CONTROL_ACK);
    if (is_downlink_released)
        rlcmac->dl.is_active = false;
    if (is_uplink_released) {
        gsm_ms_rlcmac_end_uplink(ms);
    } else {
        gsm_ms_rlcmac_update_channel(ms);
        gsm_ms_rlcmac_request_uplink(ms);
    }
}

static void gsm_ms_rlcmac_handle_control(
    GSMMs *ms,
    const uint8_t block[GSM_XCCH_BLOCK_BYTES],
    const RlcmacPollRequest *poll
) {
    GSMBitReader reader = { .data = block, .size = GSM_XCCH_BLOCK_BYTES * 8, .position = RLC_CONTROL_HEADER_BITS };

    if (block[RLC_MAC_OCTET] >> RLC_PAYLOAD_TYPE_SHIFT == RLCMAC_CONTROL_OPTIONAL) {
        bool has_tfi_octet = block[RLC_TFI_OCTET] & RLC_CONTROL_OPTIONAL_AC;
        reader.position += 8 * (RLC_CONTROL_OPTIONAL_BYTES + has_tfi_octet);
    }
    uint32_t message_type = gsm_bit_reader_get(&reader, CSN_MESSAGE_TYPE_BITS);
    gsm_bit_reader_get(&reader, CSN_PAGE_MODE_BITS);
    switch (message_type) {
        case RLCMAC_PACKET_UPLINK_ACK_NACK:
            gsm_ms_rlcmac_handle_uplink_ack(ms, &reader, poll);
            break;
        case RLCMAC_PACKET_DOWNLINK_ASSIGNMENT:
            gsm_ms_rlcmac_handle_downlink_assignment(ms, &reader, poll);
            break;
        case RLCMAC_PACKET_UPLINK_ASSIGNMENT:
            gsm_ms_rlcmac_handle_uplink_assignment(ms, &reader, poll);
            break;
        case RLCMAC_PACKET_TBF_RELEASE:
            gsm_ms_rlcmac_handle_release(ms, &reader, poll);
            break;
    }
}

/*
 * 44.060 10.4.14: the length indicators split the data of a block between LLC frames; LI 0 and a missing one mean
 * that the frame goes on to the end of the block. The final block ends the last frame.
 */
static void gsm_ms_rlcmac_deliver(GSMMs *ms, const uint8_t *block, size_t block_length) {
    GSMMsLlcFrame *frame = &ms->rlcmac.dl.frame;
    bool is_final = block[RLC_TFI_OCTET] & RLC_FINAL_BLOCK;
    bool has_li = !(block[RLC_BSN_OCTET] & RLC_EXTENSION);
    size_t offset = RLC_HEADER_BYTES;
    size_t lengths[GSM_PDTCH_BLOCK_BYTES_MAX];
    size_t count = 0;
    bool is_open_end = !has_li;

    while (has_li && offset < block_length && count < ARRAY_SIZE(lengths)) {
        uint8_t li = block[offset] >> RLC_LI_SHIFT;
        bool is_more = block[offset] & RLC_LI_MORE;
        has_li = !(block[offset] & RLC_EXTENSION);
        offset++;
        if (li == 0) {
            is_open_end = true;
            break;
        }
        lengths[count++] = li;
        is_open_end = !has_li && is_more;
    }
    for (size_t i = 0; i < count && offset < block_length; i++) {
        size_t length = MIN(lengths[i], block_length - offset);
        if (frame->length + length <= sizeof(frame->data)) {
            memcpy(&frame->data[frame->length], &block[offset], length);
            gsm_ms_llc_handle_frame(ms, frame->data, frame->length + length);
        }
        frame->length = 0;
        offset += length;
    }
    if (!is_open_end || offset >= block_length)
        return;
    size_t length = block_length - offset;
    if (frame->length + length > sizeof(frame->data)) {
        frame->length = 0;
        return;
    }
    memcpy(&frame->data[frame->length], &block[offset], length);
    frame->length += length;
    if (is_final) {
        gsm_ms_llc_handle_frame(ms, frame->data, frame->length);
        frame->length = 0;
    }
}

/*
 * 44.060 9.1.5: blocks inside the window are kept and passed on in order. 9.3.2.5: while T3192 runs, a poll of the
 * ended TBF gets the final Packet Downlink Ack/Nack again.
 */
static void gsm_ms_rlcmac_handle_data(GSMMs *ms, const uint8_t *block, size_t length, const RlcmacPollRequest *poll) {
    GSMMsRlcmac *rlcmac = &ms->rlcmac;
    GSMMsRlcmacDownlink *dl = &rlcmac->dl;
    uint8_t tfi = (block[RLC_TFI_OCTET] >> RLC_TFI_SHIFT) & RLC_TFI_MASK;
    uint8_t bsn = block[RLC_BSN_OCTET] >> RLC_BSN_SHIFT;
    bool is_ended = !dl->is_active && rlcmac->is_t3192_running;

    if ((!dl->is_active && !is_ended) || tfi != dl->tfi)
        return;
    gsm_ms_rlcmac_add_poll(ms, poll, GSM_MS_RLCMAC_DOWNLINK_ACK);
    if (is_ended)
        return;
    if (block[RLC_TFI_OCTET] & RLC_FINAL_BLOCK) {
        dl->is_final_received = true;
        dl->final_bsn = bsn;
    }
    if (rlc_mod(bsn - dl->vq) >= GSM_MS_RLC_WINDOW || dl->is_received[bsn])
        return;
    dl->is_received[bsn] = true;
    memcpy(dl->blocks[bsn], block, length);
    dl->block_lengths[bsn] = length;
    if (rlc_mod(bsn - dl->vr) < GSM_MS_RLC_WINDOW)
        dl->vr = rlc_mod(bsn + 1);
    while (dl->is_received[dl->vq] && dl->vq != dl->vr) {
        gsm_ms_rlcmac_deliver(ms, dl->blocks[dl->vq], dl->block_lengths[dl->vq]);
        dl->is_received[rlc_mod(dl->vq - GSM_MS_RLC_WINDOW)] = false;
        dl->vq = rlc_mod(dl->vq + 1);
    }
}

static void gsm_ms_rlcmac_handle_payload(GSMMs *ms, uint32_t block_start, const uint8_t *block, size_t length) {
    RlcmacPollRequest poll = {
        .is_requested = block[RLC_MAC_OCTET] & RLC_POLL,
        .block_start = block_start,
        .rrbp = (block[RLC_MAC_OCTET] >> RLC_RRBP_SHIFT) & RLC_RRBP_MASK,
    };

    switch (block[RLC_MAC_OCTET] >> RLC_PAYLOAD_TYPE_SHIFT) {
        case RLCMAC_DATA:
            gsm_ms_rlcmac_handle_data(ms, block, length, &poll);
            break;
        case RLCMAC_CONTROL:
        case RLCMAC_CONTROL_OPTIONAL:
            if (length == GSM_XCCH_BLOCK_BYTES)
                gsm_ms_rlcmac_handle_control(ms, block, &poll);
            break;
    }
}

/*
 * 44.060 10.4.1 and 10.4.5: every downlink block on the PDCH carries the USF of the next uplink block and may poll
 * for a later one. A block that did not decode (@length 0) still counts for T3180 and T3192.
 */
void gsm_ms_rlcmac_handle_block(
    GSMMs *ms,
    uint8_t timeslot,
    uint32_t block_start,
    const uint8_t *block,
    size_t length
) {
    GSMMsRlcmac *rlcmac = &ms->rlcmac;
    GSMMsRlcmacUplink *ul = &rlcmac->ul;
    bool is_uplink_pdch = ul->is_active && timeslot == ul->timeslot;
    bool is_granted = length > 0 && (block[RLC_MAC_OCTET] & RLC_USF_MASK) == ul->usf;

    rlcmac->rx_timeslot = timeslot;
    if (is_uplink_pdch && is_granted) {
        ul->grant_block = pdch_next_block(block_start);
        ul->has_grant = true;
        ul->idle_blocks = 0;
    } else if (is_uplink_pdch && ++ul->idle_blocks > T3180_BLOCKS) {
        DEBUG_LOG(&ms->dbg, "RLC: no uplink grant (T3180)\n");
        gsm_ms_rlcmac_abort_uplink(ms);
    }
    if (length > 0)
        gsm_ms_rlcmac_handle_payload(ms, block_start, block, length);
    if (rlcmac->is_t3192_running && pdch_frame_after(block_start, rlcmac->t3192_end)) {
        rlcmac->is_t3192_running = false;
        gsm_ms_rlcmac_update_channel(ms);
        gsm_ms_rlcmac_request_uplink(ms);
    }
}

/* 44.060 11.2.2: Packet Control Ack. */
static void gsm_ms_rlcmac_encode_control_ack(GSMMs *ms, GSMBitWriter *writer) {
    gsm_bit_writer_put(writer, RLCMAC_PACKET_CONTROL_ACK, CSN_MESSAGE_TYPE_BITS);
    gsm_bit_writer_put(writer, ms->gmm.tlli, CSN_TLLI_BITS);
    gsm_bit_writer_put(writer, CSN_CTRL_ACK_POLL, CSN_CTRL_ACK_BITS);
}

/* 44.060 12.7: Channel Request Description of an acknowledged TBF for the queued octets, peak class 1, priority 1. */
static void gsm_ms_rlcmac_encode_channel_request(const GSMMsRlcmac *rlcmac, GSMBitWriter *writer) {
    size_t octets = 0;

    for (size_t i = 0; i < rlcmac->queued; i++)
        octets += rlcmac->queue[i].length;
    gsm_bit_writer_put(writer, CSN_PEAK_THROUGHPUT_CLASS_1, CSN_PEAK_THROUGHPUT_BITS);
    gsm_bit_writer_put(writer, CSN_RADIO_PRIORITY_1, CSN_RADIO_PRIORITY_BITS);
    gsm_bit_writer_put(writer, CSN_RLC_MODE_ACKNOWLEDGED, 1);
    gsm_bit_writer_put(writer, CSN_LLC_PDU_NOT_ACK, 1);
    gsm_bit_writer_put(writer, MIN(octets, UINT16_MAX), CSN_RLC_OCTET_COUNT_BITS);
}

/*
 * 44.060 11.2.6: Packet Downlink Ack/Nack, with a Channel Request Description when frames wait for an uplink TBF
 * and a Channel Quality Report of a clean channel. The final one ends the downlink TBF and starts T3192.
 */
static void gsm_ms_rlcmac_encode_downlink_ack(GSMMs *ms, GSMBitWriter *writer, uint32_t block_start) {
    GSMMsRlcmac *rlcmac = &ms->rlcmac;
    GSMMsRlcmacDownlink *dl = &rlcmac->dl;
    bool is_final = dl->is_final_received && dl->vq == rlc_mod(dl->final_bsn + 1);
    bool has_request = rlcmac->needs_uplink && rlcmac->queued > 0;

    gsm_bit_writer_put(writer, RLCMAC_PACKET_DOWNLINK_ACK_NACK, CSN_MESSAGE_TYPE_BITS);
    gsm_bit_writer_put(writer, dl->tfi, CSN_TFI_BITS);
    gsm_bit_writer_put(writer, is_final, 1);
    gsm_bit_writer_put(writer, dl->vr, CSN_SSN_BITS);
    for (size_t i = 0; i < GSM_MS_RLC_WINDOW; i++) {
        uint8_t bsn = rlc_mod(dl->vr - GSM_MS_RLC_WINDOW + i);
        uint8_t behind_vq = rlc_mod(dl->vq - bsn);
        bool is_delivered = behind_vq != 0 && behind_vq <= GSM_MS_RLC_WINDOW;
        gsm_bit_writer_put(writer, dl->is_received[bsn] || is_delivered, 1);
    }
    gsm_bit_writer_put(writer, has_request, 1);
    if (has_request) {
        gsm_ms_rlcmac_encode_channel_request(rlcmac, writer);
        rlcmac->needs_uplink = false;
    }
    gsm_bit_writer_put(writer, 0, CSN_CHANNEL_QUALITY_BITS);
    gsm_bit_writer_put(writer, 0, GSM_TIMESLOTS);
    if (!is_final)
        return;
    DEBUG_LOG(&ms->dbg, "RLC: downlink TBF ended\n");
    dl->is_active = false;
    rlcmac->is_t3192_running = true;
    rlcmac->t3192_end = pdch_frame_add(block_start, T3192_FRAMES);
}

static bool gsm_ms_rlcmac_take_poll(
    GSMMs *ms,
    uint32_t block_start,
    uint8_t *timeslot,
    uint8_t block[GSM_XCCH_BLOCK_BYTES]
) {
    GSMMsRlcmac *rlcmac = &ms->rlcmac;
    GSMBitWriter writer = { .data = block };

    for (size_t i = 0; i < rlcmac->poll_count;) {
        if (pdch_frame_after(block_start, rlcmac->polls[i].block_start)) {
            rlcmac->polls[i] = rlcmac->polls[--rlcmac->poll_count];
        } else {
            i++;
        }
    }
    for (size_t i = 0; i < rlcmac->poll_count; i++) {
        if (rlcmac->polls[i].block_start != block_start)
            continue;
        GSMMsRlcmacPollAnswer answer = rlcmac->polls[i].answer;
        *timeslot = rlcmac->polls[i].timeslot;
        rlcmac->polls[i] = rlcmac->polls[--rlcmac->poll_count];
        gsm_bit_writer_put(&writer, RLCMAC_CONTROL, RLC_PAYLOAD_TYPE_BITS);
        gsm_bit_writer_put(&writer, 0, RLC_UPLINK_CONTROL_SPARE_BITS);
        if (answer == GSM_MS_RLCMAC_DOWNLINK_ACK) {
            gsm_ms_rlcmac_encode_downlink_ack(ms, &writer, block_start);
        } else {
            gsm_ms_rlcmac_encode_control_ack(ms, &writer);
        }
        gsm_bit_writer_pad(&writer, GSM_XCCH_BLOCK_BYTES);
        rlcmac->is_poll_answered = true;
        rlcmac->ends_uplink = answer == GSM_MS_RLCMAC_CONTROL_ACK && rlcmac->ul.is_active && rlcmac->ul.is_final_acked;
        return true;
    }
    return false;
}

/*
 * 44.060 9.1.3: a granted block repeats a negatively acknowledged block, otherwise brings the next new one while
 * the window allows, otherwise repeats the oldest one not acknowledged yet.
 */
static bool gsm_ms_rlcmac_take_data(GSMMs *ms, uint8_t block[GSM_XCCH_BLOCK_BYTES]) {
    GSMMsRlcmacUplink *ul = &ms->rlcmac.ul;

    for (uint8_t bsn = ul->va; bsn != ul->vs; bsn = rlc_mod(bsn + 1)) {
        if (ul->is_nacked[bsn]) {
            ul->is_nacked[bsn] = false;
            memcpy(block, ul->blocks[bsn], GSM_XCCH_BLOCK_BYTES);
            return true;
        }
    }
    if (ul->created < ul->block_count && rlc_mod(ul->vs - ul->va) < GSM_MS_RLC_WINDOW) {
        rlc_create_block(ms, ul->blocks[ul->vs]);
        ul->is_acked[ul->vs] = false;
        memcpy(block, ul->blocks[ul->vs], GSM_XCCH_BLOCK_BYTES);
        ul->vs = rlc_mod(ul->vs + 1);
        return true;
    }
    if (ul->va == ul->vs)
        return false;
    memcpy(block, ul->blocks[ul->va], GSM_XCCH_BLOCK_BYTES);
    return true;
}

/* The block period after an answer to a poll: its bursts are all out, so the TBF it ended and the PDCHs may go. */
static void gsm_ms_rlcmac_finish_poll_answer(GSMMs *ms) {
    GSMMsRlcmac *rlcmac = &ms->rlcmac;
    bool ends_uplink = rlcmac->ends_uplink;

    rlcmac->is_poll_answered = false;
    rlcmac->ends_uplink = false;
    if (ends_uplink && rlcmac->ul.is_active) {
        gsm_ms_rlcmac_end_uplink(ms);
    } else {
        gsm_ms_rlcmac_update_channel(ms);
    }
}

/* One uplink block per block period: the answer to a poll in the timeslot of the poll, else granted data. */
bool gsm_ms_rlcmac_take_block(GSMMs *ms, uint32_t block_start, uint8_t *timeslot, uint8_t block[GSM_XCCH_BLOCK_BYTES]) {
    GSMMsRlcmacUplink *ul = &ms->rlcmac.ul;

    if (ms->rlcmac.is_poll_answered)
        gsm_ms_rlcmac_finish_poll_answer(ms);
    if (!ms->l1.is_packet)
        return false;
    if (gsm_ms_rlcmac_take_poll(ms, block_start, timeslot, block))
        return true;
    if (!ul->is_active || !ul->has_grant || ul->grant_block != block_start)
        return false;
    ul->has_grant = false;
    *timeslot = ul->timeslot;
    return gsm_ms_rlcmac_take_data(ms, block);
}

static void gsm_ms_rlcmac_handle_non_drx_timer(void *opaque) {
    gsm_ms_l1_set_non_drx(opaque, false);
}

void gsm_ms_rlcmac_init(GSMMs *ms) {
    ms->rlcmac.non_drx_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_ms_rlcmac_handle_non_drx_timer, ms);
}

void gsm_ms_rlcmac_finalize(GSMMs *ms) {
    timer_free(ms->rlcmac.non_drx_timer);
}

void gsm_ms_rlcmac_reset(GSMMs *ms) {
    GSMMsRlcmac *rlcmac = &ms->rlcmac;

    timer_del(rlcmac->non_drx_timer);

    rlcmac->queued = 0;
    rlcmac->ul.is_access = false;
    rlcmac->ul.is_active = false;
    rlcmac->dl.is_active = false;
    rlcmac->poll_count = 0;
    rlcmac->needs_uplink = false;
    rlcmac->is_t3192_running = false;
    rlcmac->is_poll_answered = false;
    rlcmac->ends_uplink = false;
}
