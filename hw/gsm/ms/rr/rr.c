/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "hw/gsm/gsm-air.h"
#include "hw/gsm/ms/ms.h"

/* 44.018 10.1: the L2 pseudo length octet before the protocol discriminator of CCCH and BCCH messages. */
#define RR_PSEUDO_LENGTH_BYTES 1
#define RR_MESSAGE_TYPE 1

/* 44.018 9.1.18: Immediate Assignment, offsets from the protocol discriminator. */
#define IA_DEDICATED_MODE 2
#define IA_TBF 0x10
#define IA_CHANNEL_DESCRIPTION 3
#define IA_REQUEST_REFERENCE 6
#define IA_TIMING_ADVANCE 9
#define IA_BYTES 11
/* 44.018 9.1.19: Immediate Assignment Extended, two channel descriptions, each with its reference and TA. */
#define IAX_CHANNEL_DESCRIPTION_1 3
#define IAX_REQUEST_REFERENCE_1 6
#define IAX_TIMING_ADVANCE_1 9
#define IAX_CHANNEL_DESCRIPTION_2 10
#define IAX_REQUEST_REFERENCE_2 13
#define IAX_TIMING_ADVANCE_2 16
#define IAX_BYTES 18
#define IAR_REQUEST_REFERENCES 3
#define IAR_ENTRY_BYTES 4
#define IAR_ENTRIES 4
#define IAR_WAIT_INDICATION 3
#define REQUEST_REFERENCE_BYTES 3
#define TIMING_ADVANCE_MASK 0x3F

/* 44.018 10.5.2.5: Channel Description without hopping. */
#define CD_TYPE_SHIFT 3
#define CD_TIMESLOT_MASK 0x07
#define CD_TCH_F 0x01
#define CD_SDCCH4_MASK 0x1C
#define CD_SDCCH4 0x04
#define CD_SDCCH4_SUBCHANNEL_MASK 0x03
#define CD_SDCCH8_MASK 0x18
#define CD_SDCCH8 0x08
#define CD_SDCCH8_SUBCHANNEL_MASK 0x07
#define CD_TSC_SHIFT 5
#define CD_HOPPING 0x10
#define CD_ARFCN_HIGH_MASK 0x03

/* 44.018 10.5.2.38: Starting Time and Request Reference frame: T1' (5 bits), T3 (6 bits), T2 (5 bits). */
#define STARTING_TIME_T1_MODULUS 32
#define STARTING_TIME_T1_SHIFT 3
#define STARTING_TIME_T3_HIGH_SHIFT 3
#define STARTING_TIME_T3_LOW_MASK 0x07
#define STARTING_TIME_T3_LOW_SHIFT 5
#define STARTING_TIME_T2_MASK 0x1F

/* 44.018 9.1.22-9.1.24: Paging Request types 1, 2 and 3. */
#define PAGING_IDENTITY_1 3
#define PAGING_TMSI_BYTES 4
#define PAGING_2_TMSIS 2
#define PAGING_3_TMSIS 4
#define PAGING_TMSI_START 3

/* 44.018 9.1.9: Cipher Mode Setting and Cipher Response. */
#define CIPHER_MODE 2
#define CIPHER_START 0x01
#define CIPHER_ALGORITHM_SHIFT 1
#define CIPHER_ALGORITHM_MASK 0x07
#define CIPHER_RESPONSE_IMEISV 0x10

/* 44.018 9.1.2: Assignment Command, offsets from the protocol discriminator. */
#define ASSIGNMENT_CHANNEL_DESCRIPTION 2
#define ASSIGNMENT_POWER 5
#define ASSIGNMENT_POWER_MASK 0x1F
#define ASSIGNMENT_BYTES 6
/* 44.018 9.1.5 and 9.1.6: Channel Mode Modify and its acknowledgement. */
#define MODE_MODIFY_MODE 5
#define MODE_MODIFY_BYTES 6

/* 24.007 11.2.1.1: an IEI with bit 8 set is a whole element of one octet; a type 1 value is in its low nibble. */
#define IEI_ONE_OCTET 0x80
#define IEI_TYPE_1_MASK 0xF0
#define IEI_TYPE_1_VALUE_MASK 0x0F

typedef enum CipherAlgorithm CipherAlgorithm;
typedef enum RrCause RrCause;
typedef enum ChannelMode ChannelMode;
typedef enum AssignmentIei AssignmentIei;

/* 44.018 10.5.2.31: the RR causes this stack reports. */
enum RrCause {
    RR_CAUSE_NORMAL = 0x00,
    RR_CAUSE_MODE_UNACCEPTABLE = 0x09,
    RR_CAUSE_PROTOCOL_ERROR = 0x6F,
};

/* 44.018 10.5.2.6: the channel modes this stack has. */
enum ChannelMode {
    CHANNEL_MODE_SIGNALLING = 0x00,
    CHANNEL_MODE_SPEECH_FULL_RATE_V1 = 0x01,
};

/* 44.018 9.1.2: the optional elements of an Assignment Command the stack reads or has to skip by their length. */
enum AssignmentIei {
    ASSIGNMENT_CHANNEL_SET_2_MODE = 0x11,
    ASSIGNMENT_CHANNEL_SET_3_MODE = 0x13,
    ASSIGNMENT_CHANNEL_SET_8_MODE = 0x18,
    ASSIGNMENT_CHANNEL_1_BEFORE_TIME = 0x1C,
    ASSIGNMENT_CHANNEL_2_BEFORE_TIME = 0x1D,
    ASSIGNMENT_FREQUENCY_SEQUENCE = 0x1E,
    ASSIGNMENT_CELL_CHANNELS = 0x62,
    ASSIGNMENT_CHANNEL_MODE = 0x63,
    ASSIGNMENT_CHANNEL_2 = 0x64,
    ASSIGNMENT_CHANNEL_MODE_2 = 0x66,
    ASSIGNMENT_EXTENDED_TSC = 0x6D,
    ASSIGNMENT_EXTENDED_TSC_BEFORE_TIME = 0x6E,
    ASSIGNMENT_STARTING_TIME = 0x7C,
    ASSIGNMENT_CIPHER_MODE = 0x90,
};

/* 44.018 10.5.2.9: the algorithm identifier of the Cipher Mode Setting; the stack has A5/1 and A5/3. */
enum CipherAlgorithm {
    CIPHER_ALGORITHM_A5_1 = 0,
    CIPHER_ALGORITHM_A5_3 = 2,
};

/*
 * 24.007 11.2.3.2.3: bits 7 and 8 of the message type of MM, CC and SS messages carry N(SD), modulo 4 towards an
 * MSC of R99 or later and modulo 2 (bit 7 only) towards an older one.
 */
#define SEND_SEQUENCE_SHIFT 6
#define SEND_SEQUENCE_MODULUS_R99 4
#define SEND_SEQUENCE_MODULUS_R98 2

/* 44.018 3.3.1.1.2 Tables 3.3.1.1.2.1 and 10.5.2.29.1: RACH slots for each Tx-integer. */
static const uint8_t RACH_TX_INTEGER_SLOTS[] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 16, 20, 25, 32, 50 };
static const uint8_t RACH_S_NON_COMBINED[] = {
    55, 76, 109, 163, 217, 55, 76, 109, 163, 217, 55, 76, 109, 163, 217, 55
};
static const uint8_t RACH_S_COMBINED[] = { 41, 52, 58, 86, 115, 41, 52, 58, 86, 115, 41, 52, 58, 86, 115, 41 };
#define RACH_FIRST_DELAY_MIN_SLOTS 8

/*
 * 44.018 9.1.8 Table 9.1.8.1: Channel Request random references. Location updating takes 0000xxxx with NECI and
 * 000xxxxx without, other SDCCH procedures 0001xxxx with NECI and 111xxxxx without, an originating call on a TCH/F
 * 111xxxxx, and answer to paging 100xxxxx.
 */
#define RA_LU_NECI 0x00
#define RA_LU 0x00
#define RA_OTHER_NECI 0x10
#define RA_OTHER 0xE0
#define RA_PAGING 0x80
/* 44.018 Table 9.1.8.1: 011110xx, 01111x0x and 01111xx0 ask for a one phase packet access. */
#define RA_ONE_PHASE_PACKET_ACCESS 0x78
#define RA_ONE_PHASE_RANDOM_VALUES 7
#define RA_RANDOM_4_BITS 0x0F
#define RA_RANDOM_5_BITS 0x1F

#define T3126_MIN_NS (250 * SCALE_MS)
#define T3126_MAX_NS (5 * NANOSECONDS_PER_SECOND)
/* 44.018 11.1.2: T3110 lets the release of the main link finish; a 51-multiframe carries the UA on SDCCH/4. */
#define T3110_NS (600 * SCALE_MS)

/* 45.008 6.5: the downlink signalling failure counter. */
#define DSC_PAGING_BLOCKS 90
#define DSC_LOSS 4
/* 45.008 6.6.1: SI3 or SI4 comes at least every eight 51-multiframes; four seconds cover two such periods. */
#define SI_WAIT_NS (4 * NANOSECONDS_PER_SECOND)

/*
 * The measurement results of 44.018 10.5.2.20: RXLEV 50 on the full and sub sets, measurements valid, RXQUAL 0 and
 * no neighbour cell.
 */
#define MEASUREMENT_RXLEV 50
#define MEASUREMENT_RESULTS_BYTES 16

/* 24.008 10.5.1.5 and 10.5.1.6: revision level R99, A5/1 available, RF power class 1 of DCS 1800. */
#define CLASSMARK_REVISION_R99 (2 << 5)
#define CLASSMARK_2_LENGTH 3
#define CLASSMARK_2_SS_SCREENING_PHASE2 0x10
#define CLASSMARK_2_SM_CAPABILITY 0x08
#define CLASSMARK_2_A5_3 0x02
#define CLASSMARK_2_CM3 0x80

/*
 * 24.008 10.5.1.7: Classmark 3 of an E-GSM 900 and DCS 1800 mobile without A5/4 to A5/7, power class 1 in DCS 1800
 * and 4 in E-GSM 900, and none of the optional capabilities.
 */
#define CLASSMARK_3_IEI 0x20
static const uint8_t CLASSMARK_3[] = { 0x60, 0x14, 0x00, 0x00 };

static void gsm_ms_rr_number_message(GSMMsRr *rr, uint8_t *message) {
    switch (message[0] & GSM48_PD_MASK) {
        case GSM48_PD_MM:
        case GSM48_PD_CC:
        case GSM48_PD_SS:
            message[1] = (message[1] & GSM48_MT_MASK) | (rr->send_sequence << SEND_SEQUENCE_SHIFT);
            rr->send_sequence = (rr->send_sequence + 1) %
                (rr->cell.is_msc_r99 ? SEND_SEQUENCE_MODULUS_R99 : SEND_SEQUENCE_MODULUS_R98);
            break;
    }
}

static uint32_t gsm_ms_rr_random(GSMMsRr *rr) {
    rr->random = rr->random * 1103515245U + 12345U;
    return rr->random >> 16;
}

static void gsm_ms_rr_set_timer(GSMMs *ms, int64_t delay_ns) {
    timer_mod(ms->rr.timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + delay_ns);
}

static void gsm_ms_rr_handle_no_cell(GSMMs *ms) {
    GSMMsRr *rr = &ms->rr;

    rr->state = GSM_MS_RR_SEARCHING;
    timer_del(rr->timer);
    gsm_ms_mm_handle_no_cell(ms);
}

void gsm_ms_rr_handle_sync(GSMMs *ms, uint16_t arfcn, uint8_t bsic) {
    GSMMsRr *rr = &ms->rr;

    rr->cell = (GSMMsRrCell) { .arfcn = arfcn, .bsic = bsic };
    rr->state = GSM_MS_RR_READING;
    gsm_ms_l1_read_bcch(ms, true);
    gsm_ms_rr_set_timer(ms, SI_WAIT_NS);
}

/* 45.008 6.5: the nearest integer to 90/BS_PA_MFRMS. */
static int gsm_ms_rr_initial_dsc(const GSMMsRrCell *cell) {
    return (DSC_PAGING_BLOCKS + cell->pa_multiframes / 2) / cell->pa_multiframes;
}

/*
 * 45.008 6.5: DSC starts at 90/BS_PA_MFRMS, grows by 1 for each paging block decoded and falls by 4 for each one lost;
 * at 0 the downlink signalling has failed and the mobile selects a cell anew.
 */
void gsm_ms_rr_handle_paging_result(GSMMs *ms, bool is_decoded) {
    GSMMsRr *rr = &ms->rr;

    if (rr->state != GSM_MS_RR_IDLE)
        return;
    int initial = gsm_ms_rr_initial_dsc(&rr->cell);
    if (is_decoded) {
        rr->downlink_counter = MIN(rr->downlink_counter + 1, initial);
        return;
    }
    rr->downlink_counter -= DSC_LOSS;
    if (rr->downlink_counter > 0)
        return;
    DEBUG_LOG(&ms->dbg, "RR: downlink signalling failure\n");
    gsm_ms_rr_handle_no_cell(ms);
    gsm_ms_rr_search(ms);
}

/*
 * 43.022 4.5 and 23.122 4.4.3: a search reads SI3 on every carrier, reports the PLMNs, then camps on the suitable
 * cell of the PLMN MM ranks first. MM stays as it is until the search ends.
 */
bool gsm_ms_rr_search(GSMMs *ms) {
    GSMMsRr *rr = &ms->rr;

    if (rr->state == GSM_MS_RR_ACCESS || rr->state == GSM_MS_RR_DEDICATED)
        return false;
    if (ms->l1.is_packet) {
        gsm_ms_rlcmac_reset(ms);
        gsm_ms_l1_stop_packet(ms);
    }
    timer_del(rr->timer);
    rr->state = GSM_MS_RR_SEARCHING;
    rr->found_count = 0;
    rr->is_camping = false;
    gsm_ms_l1_scan(ms);
    return true;
}

static void gsm_ms_rr_record_cell(GSMMs *ms, bool has_si3) {
    GSMMsRr *rr = &ms->rr;

    timer_del(rr->timer);
    rr->state = GSM_MS_RR_SEARCHING;
    if (has_si3 && rr->found_count < GSM_MS_RR_FOUND_MAX) {
        GSMMsRrFound *found = &rr->found[rr->found_count++];
        found->arfcn = rr->cell.arfcn;
        memcpy(found->lai, rr->cell.lai, GSM48_LAI_BYTES);
        found->is_suitable = gsm_ms_rr_is_suitable(ms);
    }
    gsm_ms_l1_sync_next(ms);
}

static void gsm_ms_rr_report_plmns(GSMMs *ms) {
    GSMMsRr *rr = &ms->rr;
    GSMMsPlmn plmns[GSM_MS_RR_FOUND_MAX];
    size_t count = 0;

    for (size_t i = 0; i < rr->found_count; i++) {
        const uint8_t *plmn = rr->found[i].lai;
        size_t known = 0;
        while (known < count && memcmp(plmns[known].plmn, plmn, GSM_MS_PLMN_BYTES))
            known++;
        if (known < count)
            continue;
        memcpy(plmns[count].plmn, plmn, GSM_MS_PLMN_BYTES);
        plmns[count].is_forbidden = gsm_ms_mm_is_forbidden_plmn(ms, plmn);
        count++;
    }
    ms->ops->plmn_list(ms->opaque, plmns, count);
}

void gsm_ms_rr_handle_search_done(GSMMs *ms) {
    GSMMsRr *rr = &ms->rr;
    const GSMMsRrFound *best = NULL;
    int best_rank = 0;

    if (rr->is_camping) {
        rr->is_camping = false;
        gsm_ms_rr_handle_no_cell(ms);
        return;
    }
    gsm_ms_rr_report_plmns(ms);
    for (size_t i = 0; i < rr->found_count; i++) {
        int rank = rr->found[i].is_suitable ? gsm_ms_mm_rank_cell(ms, rr->found[i].lai) : -1;
        if (rank >= 0 && (!best || rank < best_rank)) {
            best = &rr->found[i];
            best_rank = rank;
        }
    }
    rr->found_count = 0;
    if (!best) {
        gsm_ms_rr_handle_no_cell(ms);
        return;
    }
    rr->is_camping = true;
    gsm_ms_l1_sync_carrier(ms, best->arfcn);
}

static void gsm_ms_rr_camp(GSMMs *ms) {
    GSMMsRr *rr = &ms->rr;
    GSMMsRrCell *cell = &rr->cell;

    timer_del(rr->timer);
    rr->is_camping = false;
    if (!gsm_ms_rr_is_suitable(ms)) {
        DEBUG_LOG(&ms->dbg, "RR: cell %u not suitable\n", cell->arfcn & GSM_ARFCN_NUMBER);
        gsm_ms_rr_search(ms);
        return;
    }
    rr->state = GSM_MS_RR_IDLE;
    rr->downlink_counter = gsm_ms_rr_initial_dsc(cell);
    gsm_ms_l1_read_bcch(ms, false);
    gsm_ms_l1_configure_ccch(ms, cell->is_combined, cell->ag_blocks_reserved, cell->pa_multiframes,
        gsm_ms_rr_get_paging(ms));
    DEBUG_LOG(&ms->dbg, "RR: camped on ARFCN %u, LAC %04x\n", cell->arfcn & GSM_ARFCN_NUMBER,
        lduw_be_p(&cell->lai[3]));
    gsm_ms_mm_handle_cell(ms);
    gsm_ms_gmm_handle_cell(ms);
    gsm_ms_rlcmac_request_uplink(ms);
}

void gsm_ms_rr_handle_bcch(GSMMs *ms, uint32_t _frame, const uint8_t *block) {
    GSMMsRr *rr = &ms->rr;

    gsm_ms_rr_parse_system_information(ms, &block[RR_PSEUDO_LENGTH_BYTES],
        GSM_XCCH_BLOCK_BYTES - RR_PSEUDO_LENGTH_BYTES);
    if (rr->state != GSM_MS_RR_READING || !rr->cell.has_si3)
        return;
    if (rr->is_camping) {
        gsm_ms_rr_camp(ms);
    } else {
        gsm_ms_rr_record_cell(ms, true);
    }
}

/* 44.018 10.5.2.38: the T1', T3 and T2 of @frame as a Request Reference encodes them after the RA octet. */
static bool gsm_ms_rr_is_frame_reference(uint32_t frame, const uint8_t *reference) {
    uint32_t t1 = (frame / (GSM_TRAFFIC_MULTIFRAME_FRAMES * GSM_CONTROL_MULTIFRAME_FRAMES)) %
        STARTING_TIME_T1_MODULUS;
    uint32_t t2 = frame % GSM_TRAFFIC_MULTIFRAME_FRAMES;
    uint32_t t3 = frame % GSM_CONTROL_MULTIFRAME_FRAMES;
    uint8_t first = (t1 << STARTING_TIME_T1_SHIFT) | (t3 >> STARTING_TIME_T3_HIGH_SHIFT);
    uint8_t second = ((t3 & STARTING_TIME_T3_LOW_MASK) << STARTING_TIME_T3_LOW_SHIFT) | (t2 & STARTING_TIME_T2_MASK);

    return reference[0] == first && reference[1] == second;
}

/* 44.018 3.3.1.1.3.1: an assignment answers one of the last three channel requests by RA and frame. */
static bool gsm_ms_rr_is_our_reference(GSMMs *ms, const uint8_t *reference) {
    GSMMsRr *rr = &ms->rr;
    uint32_t count = MIN(rr->rach_count, GSM_MS_RR_RACH_HISTORY);

    for (uint32_t i = 0; i < count; i++) {
        if (reference[0] == rr->rach_ras[i] && gsm_ms_rr_is_frame_reference(rr->rach_frames[i], &reference[1]))
            return true;
    }
    return false;
}

static bool gsm_ms_rr_decode_channel(const uint8_t *description, GSMMsL1ChannelDescription *channel) {
    uint8_t type = description[0] >> CD_TYPE_SHIFT;

    if (description[1] & CD_HOPPING)
        return false;
    if ((type & CD_SDCCH4_MASK) == CD_SDCCH4) {
        channel->channel = GSM_MS_L1_SDCCH4;
        channel->subchannel = type & CD_SDCCH4_SUBCHANNEL_MASK;
    } else if ((type & CD_SDCCH8_MASK) == CD_SDCCH8) {
        channel->channel = GSM_MS_L1_SDCCH8;
        channel->subchannel = type & CD_SDCCH8_SUBCHANNEL_MASK;
    } else if (type == CD_TCH_F) {
        channel->channel = GSM_MS_L1_TCH_F;
        channel->subchannel = 0;
    } else {
        return false;
    }
    channel->timeslot = description[0] & CD_TIMESLOT_MASK;
    channel->tsc = description[1] >> CD_TSC_SHIFT;
    channel->arfcn = ((description[1] & CD_ARFCN_HIGH_MASK) << 8) | description[2];
    return true;
}

static const char *gsm_ms_rr_get_channel_name(const GSMMsL1ChannelDescription *channel) {
    switch (channel->channel) {
        case GSM_MS_L1_SDCCH4:
            return "SDCCH/4";
        case GSM_MS_L1_SDCCH8:
            return "SDCCH/8";
        case GSM_MS_L1_TCH_F:
            return "TCH/F";
        case GSM_MS_L1_NO_CHANNEL:
            break;
    }
    return "no channel";
}

/* The owner hears of speech only when it starts or stops, not when an assignment moves it to another channel. */
static void gsm_ms_rr_set_speech(GSMMs *ms, bool is_speech) {
    GSMMsRr *rr = &ms->rr;

    ms->l1.tch.is_speech = is_speech;
    if (rr->is_speech == is_speech)
        return;
    rr->is_speech = is_speech;
    DEBUG_LOG(&ms->dbg, "RR: speech %s\n", is_speech ? "on" : "off");
    ms->ops->speech_channel(ms->opaque, is_speech);
}

static void gsm_ms_rr_enter_dedicated(GSMMs *ms, const uint8_t *description, uint8_t timing_advance) {
    GSMMsRr *rr = &ms->rr;
    GSMMsL1ChannelDescription channel;

    if (!gsm_ms_rr_decode_channel(description, &channel)) {
        DEBUG_LOG(&ms->dbg, "RR: assignment to an unsupported channel\n");
        return;
    }
    timer_del(rr->timer);
    rr->channel = channel;
    rr->state = GSM_MS_RR_DEDICATED;
    rr->is_ciphering_ordered = false;
    rr->assignment = GSM_MS_RR_ASSIGNMENT_NONE;
    rr->radio_link_counter = rr->cell.radio_link_timeout;
    gsm_ms_l1_read_all_ccch(ms, false);
    gsm_ms_l1_establish(ms, &channel, timing_advance & TIMING_ADVANCE_MASK);
    gsm_ms_l2_reset(ms);
    gsm_lapdm_establish(&ms->l2.lapdm, GSM_LAPDM_SAPI_0, rr->initial, rr->initial_length);
    DEBUG_LOG(&ms->dbg, "RR: %s subchannel %u on TS %u\n", gsm_ms_rr_get_channel_name(&channel), channel.subchannel,
        channel.timeslot);
}

static void gsm_ms_rr_fail_access(GSMMs *ms) {
    GSMMsRr *rr = &ms->rr;

    timer_del(rr->timer);
    rr->state = GSM_MS_RR_IDLE;
    ms->l1.is_rach_pending = false;
    gsm_ms_l1_read_all_ccch(ms, false);
    if (rr->cause == GSM_MS_RR_CAUSE_PACKET_ACCESS) {
        gsm_ms_rlcmac_handle_access_failure(ms);
        gsm_ms_mm_handle_idle(ms);
    } else {
        gsm_ms_mm_handle_establish_failure(ms, rr->is_rejected);
        gsm_ms_rlcmac_request_uplink(ms);
    }
}

/*
 * 44.018 3.5.2.1.3 and 3.5.3.1.2: an assignment of a TBF goes to RLC/MAC, the one of an uplink TBF only when it
 * answers our packet access.
 */
static void gsm_ms_rr_handle_tbf_assignment(GSMMs *ms, const uint8_t *message, size_t length) {
    GSMMsRr *rr = &ms->rr;
    bool is_packet_access = rr->state == GSM_MS_RR_ACCESS && rr->cause == GSM_MS_RR_CAUSE_PACKET_ACCESS;

    if (is_packet_access && gsm_ms_rr_is_our_reference(ms, &message[IA_REQUEST_REFERENCE])) {
        timer_del(rr->timer);
        rr->state = GSM_MS_RR_IDLE;
        ms->l1.is_rach_pending = false;
        gsm_ms_l1_read_all_ccch(ms, false);
        gsm_ms_rlcmac_handle_assignment(ms, message, length, true);
        gsm_ms_mm_handle_idle(ms);
    } else if (rr->state == GSM_MS_RR_IDLE) {
        gsm_ms_rlcmac_handle_assignment(ms, message, length, false);
    }
}

static void gsm_ms_rr_handle_assignment(GSMMs *ms, const uint8_t *message, size_t length) {
    if (length < IA_BYTES)
        return;
    if (message[IA_DEDICATED_MODE] & IA_TBF) {
        gsm_ms_rr_handle_tbf_assignment(ms, message, length);
        return;
    }
    if (ms->rr.state != GSM_MS_RR_ACCESS || ms->rr.cause == GSM_MS_RR_CAUSE_PACKET_ACCESS)
        return;
    DEBUG_LOG(&ms->dbg, "RR: assignment for %02x %02x%02x\n", message[IA_REQUEST_REFERENCE],
        message[IA_REQUEST_REFERENCE + 1], message[IA_REQUEST_REFERENCE + 2]);
    if (gsm_ms_rr_is_our_reference(ms, &message[IA_REQUEST_REFERENCE]))
        gsm_ms_rr_enter_dedicated(ms, &message[IA_CHANNEL_DESCRIPTION], message[IA_TIMING_ADVANCE]);
}

static void gsm_ms_rr_handle_assignment_extended(GSMMs *ms, const uint8_t *message, size_t length) {
    if (length < IAX_BYTES)
        return;
    if (gsm_ms_rr_is_our_reference(ms, &message[IAX_REQUEST_REFERENCE_1])) {
        gsm_ms_rr_enter_dedicated(ms, &message[IAX_CHANNEL_DESCRIPTION_1], message[IAX_TIMING_ADVANCE_1]);
    } else if (gsm_ms_rr_is_our_reference(ms, &message[IAX_REQUEST_REFERENCE_2])) {
        gsm_ms_rr_enter_dedicated(ms, &message[IAX_CHANNEL_DESCRIPTION_2], message[IAX_TIMING_ADVANCE_2]);
    }
}

static uint32_t gsm_ms_rr_rach_s(GSMMsRrCell *cell) {
    return cell->is_combined ? RACH_S_COMBINED[cell->tx_integer] : RACH_S_NON_COMBINED[cell->tx_integer];
}

/* 44.018 11.1.2: T3126, or T3146 of a packet access, lasts T + 2S slots, at least 250 ms and at most 5 s. */
static void gsm_ms_rr_start_response_timer(GSMMs *ms) {
    GSMMsRr *rr = &ms->rr;
    uint32_t slots = RACH_TX_INTEGER_SLOTS[rr->cell.tx_integer] + 2 * gsm_ms_rr_rach_s(&rr->cell);

    gsm_ms_rr_set_timer(ms, MIN(MAX(gsm_air_frames_to_ns(slots), T3126_MIN_NS), T3126_MAX_NS));
}

/*
 * 44.018 3.3.1.1.3.2 and 3.5.2.1.3.4: a reject of one of the last requests stops the access bursts and starts T3122,
 * or T3142 for a packet access, with its wait indication; RR keeps listening for an assignment until T3126 or T3146
 * ends and ignores further rejects.
 */
static void gsm_ms_rr_handle_assignment_reject(GSMMs *ms, const uint8_t *message, size_t length) {
    GSMMsRr *rr = &ms->rr;

    if (rr->is_rejected)
        return;
    for (size_t i = 0; i < IAR_ENTRIES; i++) {
        size_t offset = IAR_REQUEST_REFERENCES + i * IAR_ENTRY_BYTES;
        if (offset + IAR_WAIT_INDICATION >= length || !gsm_ms_rr_is_our_reference(ms, &message[offset]))
            continue;
        uint8_t wait_s = message[offset + IAR_WAIT_INDICATION];
        GSMMsRrWait *wait = rr->cause == GSM_MS_RR_CAUSE_PACKET_ACCESS ? &rr->t3142 : &rr->t3122;
        DEBUG_LOG(&ms->dbg, "RR: assignment rejected, wait %u s\n", wait_s);
        rr->is_rejected = true;
        *wait = (GSMMsRrWait) {
            .end_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + wait_s * NANOSECONDS_PER_SECOND,
            .arfcn = rr->cell.arfcn,
        };
        ms->l1.is_rach_pending = false;
        if (!timer_pending(rr->timer))
            gsm_ms_rr_start_response_timer(ms);
        return;
    }
}

/* 44.018 3.3.1.1.3.2 and 3.5.2.1.3.4: the time a wait still holds back an access in its cell, 0 when none. */
int64_t gsm_ms_rr_get_wait_ns(GSMMs *ms, const GSMMsRrWait *wait) {
    int64_t remaining_ns = wait->end_ns - qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    return ms->rr.cell.arfcn == wait->arfcn && remaining_ns > 0 ? remaining_ns : 0;
}

static void gsm_ms_rr_put_paging_response(GSMMs *ms) {
    GSMMsRr *rr = &ms->rr;
    uint8_t *message = rr->initial;
    size_t length = 0;

    message[length++] = GSM48_PD_RR;
    message[length++] = GSM48_MT_RR_PAGING_RESPONSE;
    message[length++] = ms->subscriber.cksn & GSM48_CKSN_MASK;
    length += gsm_ms_rr_put_classmark2(ms, &message[length]);
    length += gsm_ms_mm_put_identity(ms, ms->subscriber.tmsi, &message[length]);
    rr->initial_length = length;
}

static void gsm_ms_rr_answer_paging(GSMMs *ms) {
    DEBUG_LOG(&ms->dbg, "RR: paged\n");
    gsm_ms_rr_put_paging_response(ms);
    gsm_ms_rr_establish(ms, GSM_MS_RR_CAUSE_PAGING_RESPONSE, ms->rr.initial, ms->rr.initial_length);
}

static void gsm_ms_rr_handle_paging(GSMMs *ms, const uint8_t *message, size_t length) {
    uint8_t type = message[RR_MESSAGE_TYPE];

    if (type == GSM48_MT_RR_PAGING_REQUEST_1) {
        size_t identity = PAGING_IDENTITY_1;
        while (identity < length && identity + 1 + message[identity] <= length) {
            if (gsm_ms_mm_matches_identity(ms, &message[identity + 1], message[identity])) {
                gsm_ms_rr_answer_paging(ms);
                return;
            }
            identity += 1 + message[identity];
            if (identity + 1 >= length || message[identity] != GSM48_MOBILE_IDENTITY_IEI)
                return;
            identity++;
        }
        return;
    }

    size_t tmsis = type == GSM48_MT_RR_PAGING_REQUEST_2 ? PAGING_2_TMSIS : PAGING_3_TMSIS;
    for (size_t i = 0; i < tmsis; i++) {
        size_t offset = PAGING_TMSI_START + i * PAGING_TMSI_BYTES;
        if (offset + PAGING_TMSI_BYTES <= length && ldl_be_p(&message[offset]) == ms->subscriber.tmsi &&
            ms->subscriber.tmsi != GSM48_TMSI_NONE) {
            gsm_ms_rr_answer_paging(ms);
            return;
        }
    }
}

void gsm_ms_rr_handle_ccch(GSMMs *ms, uint32_t _frame, const uint8_t *block) {
    GSMMsRr *rr = &ms->rr;
    const uint8_t *message = &block[RR_PSEUDO_LENGTH_BYTES];
    size_t length = GSM_XCCH_BLOCK_BYTES - RR_PSEUDO_LENGTH_BYTES;

    if ((message[0] & GSM48_PD_MASK) != GSM48_PD_RR)
        return;
    switch (message[RR_MESSAGE_TYPE]) {
        case GSM48_MT_RR_IMMEDIATE_ASSIGNMENT:
            if (rr->state == GSM_MS_RR_ACCESS || rr->state == GSM_MS_RR_IDLE)
                gsm_ms_rr_handle_assignment(ms, message, length);
            break;
        case GSM48_MT_RR_IMMEDIATE_ASSIGNMENT_EXTENDED:
            if (rr->state == GSM_MS_RR_ACCESS)
                gsm_ms_rr_handle_assignment_extended(ms, message, length);
            break;
        case GSM48_MT_RR_IMMEDIATE_ASSIGNMENT_REJECT:
            if (rr->state == GSM_MS_RR_ACCESS)
                gsm_ms_rr_handle_assignment_reject(ms, message, length);
            break;
        case GSM48_MT_RR_PAGING_REQUEST_1:
        case GSM48_MT_RR_PAGING_REQUEST_2:
        case GSM48_MT_RR_PAGING_REQUEST_3:
            if (rr->state == GSM_MS_RR_IDLE)
                gsm_ms_rr_handle_paging(ms, message, length);
            break;
    }
}

static uint8_t gsm_ms_rr_random_reference(GSMMs *ms) {
    GSMMsRr *rr = &ms->rr;
    uint32_t random = gsm_ms_rr_random(rr);

    switch (rr->cause) {
        case GSM_MS_RR_CAUSE_LOCATION_UPDATING:
            return rr->cell.neci ? RA_LU_NECI | (random & RA_RANDOM_4_BITS) : RA_LU | (random & RA_RANDOM_5_BITS);
        case GSM_MS_RR_CAUSE_PAGING_RESPONSE:
            return RA_PAGING | (random & RA_RANDOM_5_BITS);
        case GSM_MS_RR_CAUSE_PACKET_ACCESS:
            return RA_ONE_PHASE_PACKET_ACCESS + random % RA_ONE_PHASE_RANDOM_VALUES;
        case GSM_MS_RR_CAUSE_ORIGINATING_CALL:
            return RA_OTHER | (random & RA_RANDOM_5_BITS);
        case GSM_MS_RR_CAUSE_OTHER_SDCCH:
            break;
    }
    return rr->cell.neci ? RA_OTHER_NECI | (random & RA_RANDOM_4_BITS) : RA_OTHER | (random & RA_RANDOM_5_BITS);
}

/* 44.018 3.3.1.1.2: the first request waits 0..max(T, 8) - 1 slots, each later one S..S + T - 1. */
static void gsm_ms_rr_send_rach(GSMMs *ms) {
    GSMMsRr *rr = &ms->rr;
    uint32_t t = RACH_TX_INTEGER_SLOTS[rr->cell.tx_integer];
    uint32_t slots;

    if (rr->rach_attempts == 0) {
        slots = gsm_ms_rr_random(rr) % MAX(t, RACH_FIRST_DELAY_MIN_SLOTS);
    } else {
        slots = gsm_ms_rr_rach_s(&rr->cell) + gsm_ms_rr_random(rr) % t;
    }
    rr->ra = gsm_ms_rr_random_reference(ms);
    gsm_ms_l1_send_rach(ms, rr->ra, slots);
}

void gsm_ms_rr_handle_rach_sent(GSMMs *ms, uint32_t frame) {
    GSMMsRr *rr = &ms->rr;

    if (rr->state != GSM_MS_RR_ACCESS)
        return;
    if (rr->rach_count >= GSM_MS_RR_RACH_HISTORY) {
        memmove(rr->rach_frames, &rr->rach_frames[1], sizeof(rr->rach_frames) - sizeof(rr->rach_frames[0]));
        memmove(rr->rach_ras, &rr->rach_ras[1], sizeof(rr->rach_ras) - sizeof(rr->rach_ras[0]));
    }
    rr->rach_frames[MIN(rr->rach_count, GSM_MS_RR_RACH_HISTORY - 1)] = frame;
    rr->rach_ras[MIN(rr->rach_count, GSM_MS_RR_RACH_HISTORY - 1)] = rr->ra;
    rr->rach_count++;
    rr->rach_attempts++;
    DEBUG_LOG(&ms->dbg, "RR: channel request %02x in frame %u\n", rr->ra, frame);

    if (rr->rach_attempts <= rr->cell.max_retransmissions) {
        gsm_ms_rr_send_rach(ms);
        return;
    }
    gsm_ms_rr_start_response_timer(ms);
}

void gsm_ms_rr_establish(GSMMs *ms, GSMMsRrCause cause, const uint8_t *message, size_t length) {
    GSMMsRr *rr = &ms->rr;

    if (rr->state != GSM_MS_RR_IDLE) {
        gsm_ms_mm_handle_establish_failure(ms, false);
        return;
    }
    if (gsm_ms_rr_get_wait_ns(ms, &rr->t3122)) {
        gsm_ms_mm_handle_establish_failure(ms, true);
        return;
    }
    if (ms->l1.is_packet) {
        gsm_ms_rlcmac_reset(ms);
        gsm_ms_l1_stop_packet(ms);
    }
    if (message != rr->initial)
        memcpy(rr->initial, message, length);
    rr->initial_length = length;
    rr->send_sequence = 0;
    gsm_ms_rr_number_message(rr, rr->initial);
    rr->cause = cause;
    rr->rach_count = 0;
    rr->rach_attempts = 0;
    rr->is_rejected = false;
    rr->state = GSM_MS_RR_ACCESS;
    gsm_ms_l1_read_all_ccch(ms, true);
    gsm_ms_rr_send_rach(ms);
}

/*
 * 44.018 3.5.2.1.2: the one phase packet access of 44.060 7.1.2.1 asks for an uplink TBF on RACH. 3.5.2.1.3.4: while
 * T3142 runs in its cell the access fails at once.
 */
bool gsm_ms_rr_request_packet_access(GSMMs *ms) {
    GSMMsRr *rr = &ms->rr;

    if (rr->state != GSM_MS_RR_IDLE)
        return false;
    if (gsm_ms_rr_get_wait_ns(ms, &rr->t3142)) {
        gsm_ms_rlcmac_handle_access_failure(ms);
        return false;
    }
    rr->cause = GSM_MS_RR_CAUSE_PACKET_ACCESS;
    rr->rach_count = 0;
    rr->rach_attempts = 0;
    rr->is_rejected = false;
    rr->state = GSM_MS_RR_ACCESS;
    gsm_ms_l1_read_all_ccch(ms, true);
    gsm_ms_rr_send_rach(ms);
    return true;
}

void gsm_ms_rr_send(GSMMs *ms, const uint8_t *message, size_t length) {
    uint8_t numbered[GSM_LAPDM_MESSAGE_MAX];

    if (ms->rr.state != GSM_MS_RR_DEDICATED || length > sizeof(numbered))
        return;
    memcpy(numbered, message, length);
    gsm_ms_rr_number_message(&ms->rr, numbered);
    gsm_lapdm_send(&ms->l2.lapdm, GSM_LAPDM_SAPI_0, numbered, length);
}

/*
 * The dedicated connection carries messages from the UA of its main link until its release starts T3110; during a
 * change of channel they wait for the new main link.
 */
bool gsm_ms_rr_is_connected(GSMMs *ms) {
    return ms->rr.state == GSM_MS_RR_DEDICATED && !timer_pending(ms->rr.timer) &&
        (ms->rr.assignment != GSM_MS_RR_ASSIGNMENT_NONE ||
        gsm_lapdm_is_established(&ms->l2.lapdm, GSM_LAPDM_SAPI_0));
}

static void gsm_ms_rr_leave_dedicated(GSMMs *ms) {
    GSMMsRr *rr = &ms->rr;

    timer_del(rr->timer);
    gsm_ms_rr_set_speech(ms, false);
    gsm_ms_l2_reset(ms);
    gsm_ms_l1_release(ms);
    rr->state = GSM_MS_RR_IDLE;
    DEBUG_LOG(&ms->dbg, "RR: back to idle\n");
    gsm_ms_mm_handle_released(ms);
    gsm_ms_rlcmac_request_uplink(ms);
}

/*
 * 45.008 5.2: S starts at RADIO-LINK-TIMEOUT, grows by 2 for each SACCH block decoded and falls by 1 for each one
 * lost; at 0 the radio link has failed.
 */
void gsm_ms_rr_handle_sacch_result(GSMMs *ms, bool is_decoded) {
    GSMMsRr *rr = &ms->rr;

    if (rr->state != GSM_MS_RR_DEDICATED)
        return;
    if (is_decoded) {
        rr->radio_link_counter = MIN(rr->radio_link_counter + 2, rr->cell.radio_link_timeout);
        return;
    }
    if (--rr->radio_link_counter > 0)
        return;
    DEBUG_LOG(&ms->dbg, "RR: radio link failure\n");
    gsm_ms_rr_leave_dedicated(ms);
}

static void gsm_ms_rr_send_cause(GSMMs *ms, GSM48RrMessage type, RrCause cause) {
    uint8_t message[] = { GSM48_PD_RR, type, cause };

    gsm_lapdm_send(&ms->l2.lapdm, GSM_LAPDM_SAPI_0, message, sizeof(message));
}

/* 44.018 10.5.2.9: apply a Cipher Mode Setting; false when its algorithm is missing here. */
static bool gsm_ms_rr_set_ciphering(GSMMs *ms, uint8_t setting) {
    CipherAlgorithm algorithm = (setting >> CIPHER_ALGORITHM_SHIFT) & CIPHER_ALGORITHM_MASK;

    if (!(setting & CIPHER_START)) {
        ms->l1.is_ciphering = false;
        return true;
    }
    if (algorithm != CIPHER_ALGORITHM_A5_1 && algorithm != CIPHER_ALGORITHM_A5_3) {
        DEBUG_LOG(&ms->dbg, "RR: cipher algorithm A5/%u not supported\n", algorithm + 1);
        return false;
    }
    gsm_ms_l1_start_ciphering(ms, algorithm == CIPHER_ALGORITHM_A5_3 ? GSM_A5_3 : GSM_A5_1, ms->subscriber.kc);
    DEBUG_LOG(&ms->dbg, "RR: ciphering with A5/%u\n", algorithm + 1);
    return true;
}

/*
 * 44.018 3.4.7.2: "start ciphering" is valid only in the "not ciphered" mode and "no ciphering" in both; an erroneous
 * command gets RR STATUS with cause "Protocol error unspecified" and no further action.
 */
static void gsm_ms_rr_handle_ciphering(GSMMs *ms, const uint8_t *message, size_t length) {
    uint8_t response[GSM48_L3_HEADER_BYTES + 1 + 1 + GSM48_MOBILE_IDENTITY_MAX];
    size_t response_length = 0;

    if (length <= CIPHER_MODE)
        return;
    uint8_t setting = message[CIPHER_MODE];
    ms->rr.is_ciphering_ordered = true;
    if ((setting & CIPHER_START) && ms->l1.is_ciphering) {
        DEBUG_LOG(&ms->dbg, "RR: ciphering already started\n");
        gsm_ms_rr_send_cause(ms, GSM48_MT_RR_STATUS, RR_CAUSE_PROTOCOL_ERROR);
        return;
    }
    if (!gsm_ms_rr_set_ciphering(ms, setting))
        return;

    response[response_length++] = GSM48_PD_RR;
    response[response_length++] = GSM48_MT_RR_CIPHERING_MODE_COMPLETE;
    if (setting & CIPHER_RESPONSE_IMEISV) {
        response[response_length++] = GSM48_MOBILE_IDENTITY_IEI;
        response_length += gsm_ms_mm_put_imeisv(ms, &response[response_length]);
    }
    gsm_lapdm_send(&ms->l2.lapdm, GSM_LAPDM_SAPI_0, response, response_length);
    gsm_ms_mm_handle_ciphering(ms);
}

/* 44.018 3.4.11: Classmark Change answers a Classmark Enquiry with Classmark 2 and 3. */
static void gsm_ms_rr_send_classmark(GSMMs *ms) {
    uint8_t message[GSM48_L3_HEADER_BYTES + 1 + GSM48_CLASSMARK_2_BYTES + 2 + sizeof(CLASSMARK_3)];
    size_t length = 0;

    message[length++] = GSM48_PD_RR;
    message[length++] = GSM48_MT_RR_CLASSMARK_CHANGE;
    length += gsm_ms_rr_put_classmark2(ms, &message[length]);
    message[length++] = CLASSMARK_3_IEI;
    message[length++] = sizeof(CLASSMARK_3);
    memcpy(&message[length], CLASSMARK_3, sizeof(CLASSMARK_3));
    length += sizeof(CLASSMARK_3);
    gsm_lapdm_send(&ms->l2.lapdm, GSM_LAPDM_SAPI_0, message, length);
}

/* The value of the optional element @iei after the @offset octets of mandatory ones, NULL when it is absent. */
static const uint8_t *gsm_ms_rr_find_assignment_element(
    const uint8_t *message,
    size_t length,
    size_t offset,
    AssignmentIei iei
) {
    while (offset < length) {
        size_t size;

        if (message[offset] & IEI_ONE_OCTET) {
            if ((message[offset] & IEI_TYPE_1_MASK) == iei)
                return &message[offset];
            offset++;
            continue;
        }
        switch (message[offset]) {
            case ASSIGNMENT_CHANNEL_MODE:
            case ASSIGNMENT_CHANNEL_MODE_2:
            case ASSIGNMENT_CHANNEL_SET_2_MODE:
            case ASSIGNMENT_CHANNEL_SET_3_MODE ... ASSIGNMENT_CHANNEL_SET_8_MODE:
            case ASSIGNMENT_EXTENDED_TSC:
            case ASSIGNMENT_EXTENDED_TSC_BEFORE_TIME:
                size = 2;
                break;
            case ASSIGNMENT_STARTING_TIME:
                size = 3;
                break;
            case ASSIGNMENT_CHANNEL_1_BEFORE_TIME:
            case ASSIGNMENT_CHANNEL_2_BEFORE_TIME:
            case ASSIGNMENT_CHANNEL_2:
                size = 4;
                break;
            case ASSIGNMENT_FREQUENCY_SEQUENCE:
                size = 10;
                break;
            case ASSIGNMENT_CELL_CHANNELS:
                size = 17;
                break;
            default:
                size = offset + 1 < length ? 2 + message[offset + 1] : 2;
                break;
        }
        if (offset + size > length)
            return NULL;
        if (message[offset] == iei)
            return &message[offset + 1];
        offset += size;
    }
    return NULL;
}

static ChannelMode gsm_ms_rr_get_channel_mode(const GSMMsRr *rr) {
    return rr->is_speech ? CHANNEL_MODE_SPEECH_FULL_RATE_V1 : CHANNEL_MODE_SIGNALLING;
}

static bool gsm_ms_rr_is_mode_supported(const GSMMsL1ChannelDescription *channel, uint8_t mode) {
    return mode == CHANNEL_MODE_SIGNALLING ||
        (mode == CHANNEL_MODE_SPEECH_FULL_RATE_V1 && channel->channel == GSM_MS_L1_TCH_F);
}

/* 44.018 3.4.3.1: the main link starts over on the new channel. */
static void gsm_ms_rr_change_channel(GSMMs *ms, const GSMMsL1ChannelDescription *channel, bool is_speech) {
    GSMMsRr *rr = &ms->rr;

    rr->channel = *channel;
    rr->radio_link_counter = rr->cell.radio_link_timeout;
    gsm_ms_l1_change_channel(ms, channel);
    gsm_ms_rr_set_speech(ms, is_speech);
    gsm_ms_l2_reestablish(ms);
    DEBUG_LOG(&ms->dbg, "RR: moved to %s on TS %u\n", gsm_ms_rr_get_channel_name(channel), channel->timeslot);
}

static void gsm_ms_rr_restore_channel(GSMMs *ms) {
    const GSMMsRrOldChannel *old = &ms->rr.old_channel;

    ms->l1.ms_power_level = old->ms_power_level;
    ms->l1.is_ciphering = old->is_ciphering;
    ms->l1.cipher = old->cipher;
    gsm_ms_rr_change_channel(ms, &old->description, old->is_speech);
}

/*
 * 44.018 3.4.3.1: "start ciphering" is valid only after a Ciphering Mode Command, here in the "ciphered" mode too;
 * false for an erroneous setting.
 */
static bool gsm_ms_rr_set_assigned_ciphering(GSMMs *ms, uint8_t setting) {
    if ((setting & CIPHER_START) && !ms->rr.is_ciphering_ordered)
        return false;
    return gsm_ms_rr_set_ciphering(ms, setting);
}

/*
 * 44.018 3.4.3. The starting time is not used: the mobile takes the new channel at once. 9.1.2.1: without a Mode of the
 * First Channel the mode stays.
 */
static void gsm_ms_rr_handle_assignment_command(GSMMs *ms, const uint8_t *message, size_t length) {
    GSMMsRr *rr = &ms->rr;
    GSMMsL1 *l1 = &ms->l1;
    GSMMsL1ChannelDescription channel;

    if (length < ASSIGNMENT_BYTES || rr->assignment != GSM_MS_RR_ASSIGNMENT_NONE)
        return;
    const uint8_t *assigned_mode =
        gsm_ms_rr_find_assignment_element(message, length, ASSIGNMENT_BYTES, ASSIGNMENT_CHANNEL_MODE);
    uint8_t mode = assigned_mode ? *assigned_mode : gsm_ms_rr_get_channel_mode(rr);
    if (!gsm_ms_rr_decode_channel(&message[ASSIGNMENT_CHANNEL_DESCRIPTION], &channel) ||
        !gsm_ms_rr_is_mode_supported(&channel, mode)) {
        DEBUG_LOG(&ms->dbg, "RR: assignment of an unsupported channel or mode\n");
        gsm_ms_rr_send_cause(ms, GSM48_MT_RR_ASSIGNMENT_FAILURE, RR_CAUSE_MODE_UNACCEPTABLE);
        return;
    }

    rr->old_channel = (GSMMsRrOldChannel) {
        .description = rr->channel,
        .is_speech = rr->is_speech,
        .ms_power_level = l1->ms_power_level,
        .is_ciphering = l1->is_ciphering,
        .cipher = l1->cipher,
    };
    const uint8_t *cipher =
        gsm_ms_rr_find_assignment_element(message, length, ASSIGNMENT_BYTES, ASSIGNMENT_CIPHER_MODE);
    if (cipher && !gsm_ms_rr_set_assigned_ciphering(ms, *cipher & IEI_TYPE_1_VALUE_MASK)) {
        gsm_ms_rr_send_cause(ms, GSM48_MT_RR_ASSIGNMENT_FAILURE, RR_CAUSE_PROTOCOL_ERROR);
        return;
    }
    l1->ms_power_level = message[ASSIGNMENT_POWER] & ASSIGNMENT_POWER_MASK;
    rr->assignment = GSM_MS_RR_ASSIGNMENT_NEW_CHANNEL;
    gsm_ms_rr_change_channel(ms, &channel, mode == CHANNEL_MODE_SPEECH_FULL_RATE_V1);
}

/* 44.018 3.4.3.2 and 3.4.3.3: the main link is up on the new channel, or again on the old one after a failure. */
static void gsm_ms_rr_finish_assignment(GSMMs *ms) {
    bool is_failed = ms->rr.assignment == GSM_MS_RR_ASSIGNMENT_OLD_CHANNEL;

    ms->rr.assignment = GSM_MS_RR_ASSIGNMENT_NONE;
    if (is_failed) {
        gsm_ms_rr_send_cause(ms, GSM48_MT_RR_ASSIGNMENT_FAILURE, RR_CAUSE_PROTOCOL_ERROR);
    } else {
        gsm_ms_rr_send_cause(ms, GSM48_MT_RR_ASSIGNMENT_COMPLETE, RR_CAUSE_NORMAL);
    }
    if (ms->rr.is_speech)
        gsm_ms_cc_handle_speech_channel(ms);
}

/* 44.018 3.4.6.1.3: the mobile acknowledges with the mode it has when it does not support the ordered one. */
static void gsm_ms_rr_handle_mode_modify(GSMMs *ms, const uint8_t *message, size_t length) {
    GSMMsRr *rr = &ms->rr;
    uint8_t answer[MODE_MODIFY_BYTES];

    if (length < sizeof(answer))
        return;
    if (gsm_ms_rr_is_mode_supported(&rr->channel, message[MODE_MODIFY_MODE])) {
        gsm_ms_rr_set_speech(ms, message[MODE_MODIFY_MODE] == CHANNEL_MODE_SPEECH_FULL_RATE_V1);
    } else {
        DEBUG_LOG(&ms->dbg, "RR: unsupported channel mode %02x\n", message[MODE_MODIFY_MODE]);
    }
    memcpy(answer, message, sizeof(answer));
    answer[RR_MESSAGE_TYPE] = GSM48_MT_RR_CHANNEL_MODE_MODIFY_ACKNOWLEDGE;
    answer[MODE_MODIFY_MODE] = gsm_ms_rr_get_channel_mode(rr);
    gsm_lapdm_send(&ms->l2.lapdm, GSM_LAPDM_SAPI_0, answer, sizeof(answer));
    if (rr->is_speech)
        gsm_ms_cc_handle_speech_channel(ms);
}

static void gsm_ms_rr_handle_rr_message(GSMMs *ms, const uint8_t *message, size_t length) {
    switch (message[RR_MESSAGE_TYPE]) {
        case GSM48_MT_RR_CHANNEL_RELEASE:
            DEBUG_LOG(&ms->dbg, "RR: channel release\n");
            gsm_ms_rr_set_timer(ms, T3110_NS);
            gsm_lapdm_release(&ms->l2.lapdm, GSM_LAPDM_SAPI_0);
            break;
        case GSM48_MT_RR_CIPHERING_MODE_COMMAND:
            gsm_ms_rr_handle_ciphering(ms, message, length);
            break;
        case GSM48_MT_RR_CLASSMARK_ENQUIRY:
            gsm_ms_rr_send_classmark(ms);
            break;
        case GSM48_MT_RR_ASSIGNMENT_COMMAND:
            gsm_ms_rr_handle_assignment_command(ms, message, length);
            break;
        case GSM48_MT_RR_CHANNEL_MODE_MODIFY:
            gsm_ms_rr_handle_mode_modify(ms, message, length);
            break;
        default:
            DEBUG_LOG(&ms->dbg, "RR: message type %02x ignored\n", message[RR_MESSAGE_TYPE]);
            break;
    }
}

void gsm_ms_rr_handle_l2_established(GSMMs *ms, GSMLapdmSapi sapi) {
    if (sapi == GSM_LAPDM_SAPI_3) {
        gsm_ms_sms_handle_link(ms);
    } else if (ms->rr.assignment != GSM_MS_RR_ASSIGNMENT_NONE) {
        gsm_ms_rr_finish_assignment(ms);
    } else {
        gsm_ms_mm_handle_established(ms);
    }
}

/* 44.006 6.3.3: SAPI 3 carries only short messages. */
void gsm_ms_rr_handle_l2_data(GSMMs *ms, GSMLapdmSapi sapi, const uint8_t *message, size_t length) {
    if (length < GSM48_L3_HEADER_BYTES)
        return;
    if (sapi == GSM_LAPDM_SAPI_3 && (message[0] & GSM48_PD_MASK) != GSM48_PD_SMS)
        return;
    switch (message[0] & GSM48_PD_MASK) {
        case GSM48_PD_RR:
            gsm_ms_rr_handle_rr_message(ms, message, length);
            break;
        case GSM48_PD_SMS:
            gsm_ms_sms_handle_data(ms, message, length);
            break;
        case GSM48_PD_SS:
            gsm_ms_ss_handle_data(ms, message, length);
            break;
        case GSM48_PD_CC:
            gsm_ms_cc_handle_data(ms, message, length);
            break;
        default:
            gsm_ms_mm_handle_data(ms, message, length);
            break;
    }
}

/*
 * 44.018 3.4.13.1.1: the release the mobile started under T3110 is confirmed; a DISC of the network starts T3110, which
 * leaves time for the UA.
 */
void gsm_ms_rr_handle_l2_released(GSMMs *ms, GSMLapdmSapi sapi) {
    if (sapi != GSM_LAPDM_SAPI_0 || ms->rr.state != GSM_MS_RR_DEDICATED)
        return;
    if (ms->rr.assignment != GSM_MS_RR_ASSIGNMENT_NONE) {
        gsm_ms_rr_handle_l2_error(ms, sapi);
    } else if (timer_pending(ms->rr.timer)) {
        gsm_ms_rr_leave_dedicated(ms);
    } else {
        gsm_ms_rr_set_timer(ms, T3110_NS);
    }
}

/* 44.018 3.4.13.3: an upper layer that gives up on the network aborts the RR connection locally. */
void gsm_ms_rr_abort(GSMMs *ms) {
    if (ms->rr.state == GSM_MS_RR_DEDICATED)
        gsm_ms_rr_leave_dedicated(ms);
}

/*
 * 44.018 3.4.3.3 and 3.4.13.2: without a main link on the assigned channel the mobile goes back to the old one; any
 * other main link failure ends the dedicated mode at once. A SAPI 3 failure ends the short message.
 */
void gsm_ms_rr_handle_l2_error(GSMMs *ms, GSMLapdmSapi sapi) {
    GSMMsRr *rr = &ms->rr;

    if (sapi == GSM_LAPDM_SAPI_3) {
        gsm_ms_sms_handle_link_error(ms);
    } else if (rr->assignment == GSM_MS_RR_ASSIGNMENT_NEW_CHANNEL) {
        DEBUG_LOG(&ms->dbg, "RR: no main link on the assigned channel\n");
        rr->assignment = GSM_MS_RR_ASSIGNMENT_OLD_CHANNEL;
        gsm_ms_rr_restore_channel(ms);
    } else if (rr->state == GSM_MS_RR_DEDICATED) {
        DEBUG_LOG(&ms->dbg, "RR: main link failure\n");
        gsm_ms_rr_leave_dedicated(ms);
    }
}

size_t gsm_ms_rr_measurement_report(GSMMs *ms, uint8_t *report, size_t size) {
    size_t length = GSM48_L3_HEADER_BYTES + MEASUREMENT_RESULTS_BYTES;

    if (size < length)
        return 0;
    memset(report, 0, length);
    report[0] = GSM48_PD_RR;
    report[1] = GSM48_MT_RR_MEASUREMENT_REPORT;
    report[2] = MEASUREMENT_RXLEV;
    report[3] = MEASUREMENT_RXLEV;
    return length;
}

void gsm_ms_rr_put_classmark1(GSMMs *_ms, uint8_t *classmark) {
    classmark[0] = CLASSMARK_REVISION_R99;
}

size_t gsm_ms_rr_put_classmark2(GSMMs *_ms, uint8_t *classmark) {
    classmark[0] = CLASSMARK_2_LENGTH;
    classmark[1] = CLASSMARK_REVISION_R99;
    classmark[2] = CLASSMARK_2_SS_SCREENING_PHASE2 | CLASSMARK_2_SM_CAPABILITY;
    classmark[3] = CLASSMARK_2_CM3 | CLASSMARK_2_A5_3;
    return 1 + CLASSMARK_2_LENGTH;
}

static void gsm_ms_rr_handle_timer(void *opaque) {
    GSMMs *ms = opaque;

    switch (ms->rr.state) {
        case GSM_MS_RR_READING:
            DEBUG_LOG(&ms->dbg, "RR: no SI3 on the carrier\n");
            if (ms->rr.is_camping) {
                gsm_ms_rr_search(ms);
            } else {
                gsm_ms_rr_record_cell(ms, false);
            }
            break;
        case GSM_MS_RR_ACCESS:
            DEBUG_LOG(&ms->dbg, "RR: no assignment (T3126)\n");
            gsm_ms_rr_fail_access(ms);
            break;
        case GSM_MS_RR_DEDICATED:
            gsm_ms_rr_leave_dedicated(ms);
            break;
        default:
            break;
    }
}

void gsm_ms_rr_init(GSMMs *ms) {
    ms->rr.timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_ms_rr_handle_timer, ms);
}

void gsm_ms_rr_finalize(GSMMs *ms) {
    timer_free(ms->rr.timer);
}

/* The random references and delays are deterministic for a subscriber, seeded with the IMSI digits. */
void gsm_ms_rr_start(GSMMs *ms) {
    GSMMsRr *rr = &ms->rr;

    *rr = (GSMMsRr) { .timer = rr->timer, .state = GSM_MS_RR_SEARCHING };
    for (const char *digit = ms->subscriber.imsi; *digit; digit++)
        rr->random = rr->random * 10 + (*digit - '0');
}

void gsm_ms_rr_stop(GSMMs *ms) {
    timer_del(ms->rr.timer);
    gsm_ms_rr_set_speech(ms, false);
    ms->rr.state = GSM_MS_RR_NULL;
}
