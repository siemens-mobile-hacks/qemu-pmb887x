/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "qemu/error-report.h"
#include "hw/gsm/bts/bts.h"

#define GSM_BTS_REJECT_ENTRIES 4
#define GSM_BTS_T3122_S 1
#define GSM48_RR_CAUSE_NORMAL 0x00
#define GSM48_RR_CAUSE_MESSAGE_TYPE_UNKNOWN 0x61
#define GSM48_MODE_DEDICATED 0x00
#define GSM48_PAGE_MODE_NORMAL 0x00
#define GSM48_MOBILE_IDENTITY_NONE 0xF0
#define GSM48_CHANNEL_TCH_F 0x08
#define GSM48_CHANNEL_SDCCH4 0x20
#define GSM48_CHANNEL_SDCCH8 0x40
#define GSM48_CHANNEL_SUBCHANNEL_SHIFT 3
#define GSM48_CHANNEL_TSC_SHIFT 5
#define GSM48_CHANNEL_ARFCN_HIGH_SHIFT 8

/* 44.018 9.1.9 and 10.5.2.9: the Cipher Mode Setting codes A5/n as n - 1 above the start bit; no IMEISV request. */
#define CIPHER_MODE_START 0x01
#define CIPHER_MODE_ALGORITHM_SHIFT 1

/* 44.018 9.1.2 and 10.5.2.6: Channel Mode of an ASSIGNMENT COMMAND for full rate speech version 1. */
#define ASSIGNMENT_CHANNEL_MODE_IEI 0x63
#define CHANNEL_MODE_SPEECH_FR_V1 0x01

/* 44.018 9.1.11: Classmark 2 with its length octet. */
#define CLASSMARK_CHANGE_CLASSMARK 2

/*
 * 44.018 11.1.2 leaves the values to the network. T3101 outlasts the N200 + 1 SABM of the mobile, one every 51 frames,
 * and the wait for the assignment. T3107 covers the command, six SABM on FACCH and as many back on SDCCH.
 * RADIO-LINK-TIMEOUT is 64 SACCH blocks of 102 frames (45.008 5.2), about 30.1 s, and T3109 outlasts it. T3111 leaves
 * two blocks for a repeated DISC.
 */
#define T3101_NS (3 * NANOSECONDS_PER_SECOND)
#define T3107_NS (5 * NANOSECONDS_PER_SECOND)
#define RADIO_LINK_TIMEOUT_NS (INT64_C(30200) * SCALE_MS)
#define T3109_NS (31 * NANOSECONDS_PER_SECOND)
#define T3111_NS (600 * SCALE_MS)
/* Twenty occasions of the paging group: a mobile that updates its location or resumes from sleep hears a later one. */
#define T3113_NS (10 * NANOSECONDS_PER_SECOND)

/* 45.002 table 5: the CCCH blocks in a 51-multiframe with and without SDCCH/4, and 6.5.2: IMSI mod 1000. */
#define CCCH_BLOCKS_COMBINED 3
#define CCCH_BLOCKS 9
#define PAGING_IMSI_DIGITS 3

typedef struct GSMPagingRequest1 GSMPagingRequest1;
typedef struct GSMRejectedRequest GSMRejectedRequest;
typedef struct GSMImmediateAssignmentReject GSMImmediateAssignmentReject;

struct QEMU_PACKED GSMPagingRequest1 {
    GSMSystemInformationHeader header;
    uint8_t page_mode;
    uint8_t mobile_identity_length;
    uint8_t mobile_identity[18];
};

/* 44.018 9.1.20: a Request Reference and its Wait Indication. */
struct QEMU_PACKED GSMRejectedRequest {
    uint8_t request_reference_ra;
    uint8_t request_reference_time[2];
    uint8_t wait_indication;
};

struct QEMU_PACKED GSMImmediateAssignmentReject {
    uint8_t l2_pseudo_length;
    uint8_t protocol_discriminator;
    uint8_t message_type;
    uint8_t page_mode;
    GSMRejectedRequest requests[GSM_BTS_REJECT_ENTRIES];
    uint8_t rest_octets[3];
};

_Static_assert(sizeof(GSMPagingRequest1) == GSM_XCCH_BLOCK_BYTES, "Paging Request Type 1 layout");
_Static_assert(sizeof(GSMImmediateAssignmentReject) == GSM_XCCH_BLOCK_BYTES, "Immediate Assignment Reject layout");

void gsm_bts_encode_immediate_assignment(
    GSMImmediateAssignment *ia,
    uint8_t mode,
    const uint8_t channel_description[GSM_CHANNEL_DESCRIPTION_BYTES],
    uint8_t ra,
    uint32_t frame_number
) {
    size_t rest_offset = offsetof(GSMImmediateAssignment, rest_octets);

    memset(ia, GSM_MACBLOCK_PADDING, sizeof(*ia));
    ia->l2_pseudo_length = gsm_l2_pseudo_length(rest_offset - sizeof(ia->l2_pseudo_length));
    ia->protocol_discriminator = GSM48_PD_RR;
    ia->message_type = GSM48_MT_RR_IMMEDIATE_ASSIGNMENT;
    ia->mode = mode;
    memcpy(ia->channel_description, channel_description, GSM_CHANNEL_DESCRIPTION_BYTES);
    ia->request_reference_ra = ra;
    stw_be_p(ia->request_reference_time, gsm_starting_time(frame_number));
    ia->timing_advance = 0;
    ia->mobile_allocation_length = 0;
}

/* 44.018 10.5.2.5: a subchannel of SDCCH/4 on TS0 or of SDCCH/8 on its own timeslot. */
static void gsm_bts_encode_sdcch_assignment(
    const GSMBtsConnection *connection,
    uint8_t block[GSM_XCCH_BLOCK_BYTES],
    uint8_t ra,
    uint32_t frame_number
) {
    const GSMBts *bts = connection->bts;
    uint8_t channel = gsm_bts_is_combined(bts) ? GSM48_CHANNEL_SDCCH4 : GSM48_CHANNEL_SDCCH8 | GSM_BTS_SDCCH8_TIMESLOT;
    const uint8_t channel_description[GSM_CHANNEL_DESCRIPTION_BYTES] = {
        channel | (connection->subchannel << GSM48_CHANNEL_SUBCHANNEL_SHIFT),
        (GSM_BTS_TSC << GSM48_CHANNEL_TSC_SHIFT) | (bts->arfcn >> GSM48_CHANNEL_ARFCN_HIGH_SHIFT),
        bts->arfcn & 0xFF,
    };

    gsm_bts_encode_immediate_assignment((GSMImmediateAssignment *) block, GSM48_MODE_DEDICATED,
        channel_description, ra, frame_number);
}

/* 44.018 9.1.20: Immediate Assignment Reject of the request, its reference in all four places. */
static void gsm_bts_encode_assignment_reject(GSMImmediateAssignmentReject *reject, uint8_t ra, uint32_t frame_number) {
    size_t rest_offset = offsetof(GSMImmediateAssignmentReject, rest_octets);

    memset(reject, GSM_MACBLOCK_PADDING, sizeof(*reject));
    reject->l2_pseudo_length = gsm_l2_pseudo_length(rest_offset - sizeof(reject->l2_pseudo_length));
    reject->protocol_discriminator = GSM48_PD_RR;
    reject->message_type = GSM48_MT_RR_IMMEDIATE_ASSIGNMENT_REJECT;
    reject->page_mode = GSM48_PAGE_MODE_NORMAL;
    for (size_t i = 0; i < GSM_BTS_REJECT_ENTRIES; i++) {
        reject->requests[i].request_reference_ra = ra;
        stw_be_p(reject->requests[i].request_reference_time, gsm_starting_time(frame_number));
        reject->requests[i].wait_indication = GSM_BTS_T3122_S;
    }
}

/* 44.018 9.1.22: Paging Request Type 1 with one identity, for any channel; the rest octets follow the identity. */
static void gsm_bts_encode_paging(uint8_t block[GSM_XCCH_BLOCK_BYTES], const uint8_t *identity, size_t length) {
    GSMPagingRequest1 *paging = (GSMPagingRequest1 *) block;

    memset(block, GSM_MACBLOCK_PADDING, GSM_XCCH_BLOCK_BYTES);
    gsm_bts_encode_header(&paging->header, GSM48_MT_RR_PAGING_REQUEST_1,
        offsetof(GSMPagingRequest1, mobile_identity) + length);
    paging->page_mode = GSM48_PAGE_MODE_NORMAL;
    paging->mobile_identity_length = length;
    memcpy(paging->mobile_identity, identity, length);
}

/* 45.002 6.5.2 and 6.5.3. */
static bool gsm_bts_is_paging_block(const GSMBts *bts, uint8_t timeslot, uint8_t ccch_block, uint32_t frame_number) {
    const char *imsi = bts->subscriber.imsi;
    uint32_t blocks = (gsm_bts_is_combined(bts) ? CCCH_BLOCKS_COMBINED : CCCH_BLOCKS) - GSM_BTS_AG_BLOCKS_RESERVED;
    uint32_t groups = blocks * GSM_BTS_PAGING_MULTIFRAMES;
    uint32_t imsi_end = strtoul(&imsi[strlen(imsi) - PAGING_IMSI_DIGITS], NULL, 10);
    uint32_t mobile = imsi_end % (bts->ccch_timeslots * groups);
    uint32_t group = mobile % groups;
    uint32_t multiframe = (frame_number / GSM_CONTROL_MULTIFRAME_FRAMES) % GSM_BTS_PAGING_MULTIFRAMES;

    return timeslot == (mobile / groups) * GSM_CCCH_TIMESLOT_SPACING && multiframe == group / blocks &&
        ccch_block == GSM_BTS_AG_BLOCKS_RESERVED + group % blocks;
}

void gsm_bts_ccch_enqueue(GSMBts *bts, const uint8_t message[GSM_XCCH_BLOCK_BYTES]) {
    size_t tail = (bts->ccch_head + bts->ccch_count) % GSM_CCCH_QUEUE_SIZE;

    if (bts->ccch_count == GSM_CCCH_QUEUE_SIZE) {
        warn_report("gsm-bts: CCCH queue full, dropping a message");
        return;
    }
    memcpy(bts->ccch_queue[tail], message, GSM_XCCH_BLOCK_BYTES);
    bts->ccch_count++;
}

/* The access grants go out on the CCCH of the last channel request; every block without a message is empty paging. */
void gsm_bts_rr_transmit_ccch(
    GSMBts *bts,
    uint8_t timeslot,
    uint8_t ccch_block,
    uint32_t frame_number,
    uint8_t block[GSM_XCCH_BLOCK_BYTES]
) {
    static const uint8_t no_identity[] = { GSM48_MOBILE_IDENTITY_NONE };

    if (bts->is_paging && gsm_bts_is_paging_block(bts, timeslot, ccch_block, frame_number)) {
        uint8_t identity[GSM48_MOBILE_IDENTITY_MAX];
        size_t length = gsm_bts_mm_encode_paging_identity(bts, identity);
        gsm_bts_encode_paging(block, identity, length);
        return;
    }
    if (timeslot == bts->ccch_timeslot) {
        if (bts->ccch_count > 0) {
            memcpy(block, bts->ccch_queue[bts->ccch_head], GSM_XCCH_BLOCK_BYTES);
            bts->ccch_head = (bts->ccch_head + 1) % GSM_CCCH_QUEUE_SIZE;
            bts->ccch_count--;
            return;
        }
        if (gsm_bts_gprs_take_ccch_block(bts, frame_number, block))
            return;
    }
    gsm_bts_encode_paging(block, no_identity, sizeof(no_identity));
}

/* 44.018 3.3.2.1: the subscriber is paged in every block of its group until it answers or T3113 expires. */
void gsm_bts_rr_start_paging(GSMBts *bts) {
    bts->is_paging = true;
    timer_mod(bts->paging_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + T3113_NS);
}

void gsm_bts_rr_stop_paging(GSMBts *bts) {
    bts->is_paging = false;
    timer_del(bts->paging_timer);
}

static void gsm_bts_rr_handle_paging_timer(void *opaque) {
    GSMBts *bts = opaque;

    bts->is_paging = false;
    gsm_bts_mm_handle_paging_failed(bts);
}

static void gsm_bts_set_connection_state(
    GSMBtsConnection *connection,
    GSMBtsConnectionState state,
    int64_t timeout_ns
) {
    connection->state = state;
    if (state != GSM_BTS_CONNECTION_ACTIVE) {
        connection->is_assigning = false;
        connection->held_count = 0;
        gsm_bts_mm_reset(connection);
    }
    timer_mod(connection->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + timeout_ns);
}

static void gsm_bts_free_connection(GSMBtsConnection *connection) {
    GSMBtsTch *tch = &connection->bts->tch;

    gsm_bts_set_connection_state(connection, GSM_BTS_CONNECTION_FREE, 0);
    timer_del(connection->timer);
    if (tch->connection == connection)
        gsm_bts_tch_stop(tch);
}

/* 44.018 3.3.1.1.3.2: without a free channel the request is rejected for T3122. */
void gsm_bts_rr_handle_rach(GSMBts *bts, uint8_t ra, uint32_t frame_number) {
    size_t count = gsm_bts_is_combined(bts) ? GSM_SDCCH4_SUBCHANNELS : GSM_SDCCH8_SUBCHANNELS;
    uint8_t message[GSM_XCCH_BLOCK_BYTES];
    GSMBtsConnection *connection = NULL;

    if (gsm_bts_gprs_handle_rach(bts, ra, frame_number))
        return;
    if (bts->access_reject_count) {
        bts->access_reject_count--;
    } else {
        for (size_t i = 0; i < count && !connection; i++) {
            if (bts->connections[i].state == GSM_BTS_CONNECTION_FREE)
                connection = &bts->connections[i];
        }
    }
    if (!connection) {
        gsm_bts_encode_assignment_reject((GSMImmediateAssignmentReject *) message, ra, frame_number);
        gsm_bts_ccch_enqueue(bts, message);
        return;
    }

    gsm_lapdm_reset(&connection->sdcch, GSM_LAPDM_SDCCH);
    connection->lapdm = &connection->sdcch;
    connection->sends_si6 = false;
    connection->cipher_state = GSM_BTS_NOT_CIPHERED;
    gsm_bts_set_connection_state(connection, GSM_BTS_CONNECTION_ASSIGNED, T3101_NS);
    gsm_bts_encode_sdcch_assignment(connection, message, ra, frame_number);
    gsm_bts_ccch_enqueue(bts, message);
}

/* 45.008 5.3 leaves the radio link failure criterion to the network: here, no SACCH block for RADIO-LINK-TIMEOUT. */
void gsm_bts_rr_handle_sacch_received(GSMBtsConnection *connection) {
    if (connection->state == GSM_BTS_CONNECTION_ACTIVE)
        gsm_bts_set_connection_state(connection, GSM_BTS_CONNECTION_ACTIVE, RADIO_LINK_TIMEOUT_NS);
}

/* 44.018 3.4.3.1: during an assignment only the messages of RR go out. */
void gsm_bts_rr_send(GSMBtsConnection *connection, const uint8_t *message, size_t length) {
    bool is_held = connection->is_assigning && (message[0] & GSM48_PD_MASK) != GSM48_PD_RR;

    if (is_held && connection->held_count < ARRAY_SIZE(connection->held)) {
        GSMLapdmMessage *held = &connection->held[connection->held_count++];
        memcpy(held->data, message, length);
        held->length = length;
    } else if (is_held || !gsm_lapdm_send(connection->lapdm, GSM_LAPDM_SAPI_0, message, length)) {
        warn_report("gsm-bts: cannot queue a message on the signalling link, dropping it");
    }
}

/*
 * 44.018 3.4.3.1: the mobile goes on to the TCH/F, in the ciphering mode it has. The channel belongs to the only
 * subscriber, so another connection on it is one the mobile lost.
 */
void gsm_bts_rr_assign_traffic(GSMBtsConnection *connection) {
    GSMBts *bts = connection->bts;
    const uint8_t command[] = {
        GSM48_PD_RR,
        GSM48_MT_RR_ASSIGNMENT_COMMAND,
        GSM48_CHANNEL_TCH_F | GSM_BTS_TCH_TIMESLOT,
        (GSM_BTS_TSC << GSM48_CHANNEL_TSC_SHIFT) | (bts->arfcn >> GSM48_CHANNEL_ARFCN_HIGH_SHIFT),
        bts->arfcn & 0xFF,
        GSM_BTS_MS_POWER_LEVEL,
        ASSIGNMENT_CHANNEL_MODE_IEI,
        CHANNEL_MODE_SPEECH_FR_V1,
    };

    if (connection->is_assigning)
        return;
    if (connection->lapdm == &bts->tch.lapdm) {
        gsm_bts_cc_handle_assigned(connection, true);
        return;
    }
    if (bts->tch.connection)
        gsm_bts_free_connection(bts->tch.connection);
    gsm_bts_tch_start(&bts->tch, connection);
    gsm_bts_rr_send(connection, command, sizeof(command));
    connection->is_assigning = true;
    timer_mod(bts->tch.assignment_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + T3107_NS);
}

static void gsm_bts_rr_finish_assignment(GSMBtsConnection *connection, bool is_assigned) {
    connection->is_assigning = false;
    for (size_t i = 0; i < connection->held_count; i++)
        gsm_bts_rr_send(connection, connection->held[i].data, connection->held[i].length);
    connection->held_count = 0;
    gsm_bts_cc_handle_assigned(connection, is_assigned);
    gsm_bts_mm_run_services(connection);
}

/* 44.018 3.4.3.2. The link of a short message ends with the SDCCH. */
static void gsm_bts_rr_handle_assignment_complete(GSMBtsConnection *connection) {
    GSMBtsTch *tch = &connection->bts->tch;

    timer_del(tch->assignment_timer);
    connection->lapdm = &tch->lapdm;
    gsm_bts_sms_reset(connection);
    gsm_bts_rr_finish_assignment(connection, true);
}

/* 44.018 3.4.3.3: the mobile is back on the SDCCH. */
static void gsm_bts_rr_handle_assignment_failure(GSMBtsConnection *connection) {
    if (!connection->is_assigning)
        return;
    gsm_bts_tch_stop(&connection->bts->tch);
    gsm_bts_rr_finish_assignment(connection, false);
}

/* 44.018 3.4.3.3: without an answer both channels are released. */
static void gsm_bts_rr_handle_assignment_timer(void *opaque) {
    GSMBtsTch *tch = opaque;

    if (tch->connection->is_assigning)
        gsm_bts_set_connection_state(tch->connection, GSM_BTS_CONNECTION_RELEASING, T3109_NS);
}

/* 44.018 3.4.7.1. */
void gsm_bts_rr_start_ciphering(GSMBtsConnection *connection, GSMA5Algorithm algorithm) {
    const uint8_t command[] = {
        GSM48_PD_RR,
        GSM48_MT_RR_CIPHERING_MODE_COMMAND,
        ((algorithm - 1) << CIPHER_MODE_ALGORITHM_SHIFT) | CIPHER_MODE_START,
    };

    connection->cipher = algorithm;
    connection->cipher_state = GSM_BTS_CIPHER_COMMANDED;
    gsm_bts_rr_send(connection, command, sizeof(command));
}

void gsm_bts_rr_release(GSMBtsConnection *connection) {
    if (connection->state == GSM_BTS_CONNECTION_ACTIVE)
        gsm_bts_set_connection_state(connection, GSM_BTS_CONNECTION_CLOSING, T3109_NS);
}

/* 44.018 3.4.13.1.1: CHANNEL RELEASE ends the link of SAPI 3 too, so the last CP-ACK goes to the mobile before it. */
void gsm_bts_rr_continue_release(GSMBtsConnection *connection) {
    static const uint8_t channel_release[] = { GSM48_PD_RR, GSM48_MT_RR_CHANNEL_RELEASE, GSM48_RR_CAUSE_NORMAL };

    if (connection->state != GSM_BTS_CONNECTION_CLOSING || gsm_lapdm_is_sending(connection->lapdm, GSM_LAPDM_SAPI_3))
        return;
    gsm_bts_rr_send(connection, channel_release, sizeof(channel_release));
    gsm_bts_set_connection_state(connection, GSM_BTS_CONNECTION_RELEASING, T3109_NS);
}

static void gsm_bts_rr_handle_timer(void *opaque) {
    GSMBtsConnection *connection = opaque;

    if (connection->state == GSM_BTS_CONNECTION_ACTIVE) {
        gsm_bts_set_connection_state(connection, GSM_BTS_CONNECTION_RELEASING, T3109_NS);
    } else {
        gsm_bts_free_connection(connection);
    }
}

static GSMBtsConnection *gsm_bts_rr_get_connection(GSMLapdm *lapdm) {
    if (lapdm->channel == GSM_LAPDM_FACCH_F)
        return container_of(lapdm, GSMBtsTch, lapdm)->connection;
    return container_of(lapdm, GSMBtsConnection, sdcch);
}

static void gsm_bts_rr_handle_established(
    GSMLapdm *lapdm,
    GSMLapdmSapi sapi,
    const uint8_t *message,
    size_t length
) {
    GSMBtsConnection *connection = gsm_bts_rr_get_connection(lapdm);

    if (sapi == GSM_LAPDM_SAPI_3) {
        gsm_bts_sms_handle_link(connection);
        return;
    }
    if (connection->state != GSM_BTS_CONNECTION_ASSIGNED)
        return;
    gsm_bts_set_connection_state(connection, GSM_BTS_CONNECTION_ACTIVE, RADIO_LINK_TIMEOUT_NS);
    if (length > 0)
        gsm_bts_mm_handle_initial(connection, message, length);
}

static void gsm_bts_rr_handle_classmark(GSMBtsConnection *connection, const uint8_t *message, size_t length) {
    const uint8_t *classmark = &message[CLASSMARK_CHANGE_CLASSMARK];

    if (length < CLASSMARK_CHANGE_CLASSMARK + 1 + GSM48_CLASSMARK_2_BYTES || classmark[0] != GSM48_CLASSMARK_2_BYTES)
        return;
    memcpy(connection->classmark, &classmark[1], GSM48_CLASSMARK_2_BYTES);
    gsm_bts_mm_handle_classmark(connection);
}

/* 44.018 8.4: a message type the network does not know gets RR STATUS. */
static void gsm_bts_rr_handle_message(GSMBtsConnection *connection, const uint8_t *message, size_t length) {
    static const uint8_t status[] = { GSM48_PD_RR, GSM48_MT_RR_STATUS, GSM48_RR_CAUSE_MESSAGE_TYPE_UNKNOWN };

    switch (message[GSM48_MESSAGE_TYPE_OFFSET]) {
        case GSM48_MT_RR_CLASSMARK_CHANGE:
            gsm_bts_rr_handle_classmark(connection, message, length);
            break;
        case GSM48_MT_RR_CIPHERING_MODE_COMPLETE:
            gsm_bts_mm_handle_ciphered(connection);
            break;
        case GSM48_MT_RR_ASSIGNMENT_FAILURE:
            gsm_bts_rr_handle_assignment_failure(connection);
            break;
        case GSM48_MT_RR_MEASUREMENT_REPORT:
        case GSM48_MT_RR_STATUS:
            break;
        default:
            gsm_bts_rr_send(connection, status, sizeof(status));
            break;
    }
}

/* On the new channel of an assignment, ASSIGNMENT COMPLETE comes before anything else. */
static void gsm_bts_rr_handle_received(
    GSMLapdm *lapdm,
    GSMLapdmSapi _sapi,
    const uint8_t *message,
    size_t length
) {
    GSMBtsConnection *connection = gsm_bts_rr_get_connection(lapdm);

    if (connection->state != GSM_BTS_CONNECTION_ACTIVE || length < GSM48_L3_HEADER_BYTES)
        return;
    if (lapdm != connection->lapdm) {
        bool is_complete = message[0] == GSM48_PD_RR &&
            message[GSM48_MESSAGE_TYPE_OFFSET] == GSM48_MT_RR_ASSIGNMENT_COMPLETE;
        if (connection->is_assigning && is_complete)
            gsm_bts_rr_handle_assignment_complete(connection);
        return;
    }

    /* 44.018 and 24.008 10.3.1: a message of RR or MM with a skip indicator is ignored. */
    uint8_t protocol = message[0] & GSM48_PD_MASK;
    if ((protocol == GSM48_PD_RR || protocol == GSM48_PD_MM) && message[0] != protocol)
        return;
    switch (protocol) {
        case GSM48_PD_RR:
            gsm_bts_rr_handle_message(connection, message, length);
            break;
        case GSM48_PD_MM:
            gsm_bts_mm_handle_message(connection, message, length);
            break;
        case GSM48_PD_CC:
        case GSM48_PD_SS:
        case GSM48_PD_SMS:
            gsm_bts_mm_handle_service_message(connection, message, length);
            break;
    }
}

/* 44.018 3.4.13.1.1: the mobile disconnected the main link; the channel stays for T3111. */
static void gsm_bts_rr_handle_released(GSMLapdm *lapdm, GSMLapdmSapi sapi) {
    GSMBtsConnection *connection = gsm_bts_rr_get_connection(lapdm);

    if (lapdm != connection->lapdm)
        return;
    if (sapi == GSM_LAPDM_SAPI_3) {
        gsm_bts_mm_handle_sms_link_lost(connection);
    } else {
        gsm_bts_set_connection_state(connection, GSM_BTS_CONNECTION_DISCONNECTED, T3111_NS);
    }
}

/*
 * 44.018 3.4.13.2.2: after a lower layer failure SACCH stops and the channel waits for T3109. 3.4.3.3: during an
 * assignment the failures of the old channel do not count, and T3107 waits for the end of those of the new one.
 */
static void gsm_bts_rr_handle_failed(GSMLapdm *lapdm, GSMLapdmSapi sapi) {
    GSMBtsConnection *connection = gsm_bts_rr_get_connection(lapdm);

    if (lapdm != connection->lapdm || connection->is_assigning)
        return;
    if (sapi == GSM_LAPDM_SAPI_3) {
        gsm_bts_mm_handle_sms_link_lost(connection);
    } else if (connection->state == GSM_BTS_CONNECTION_ACTIVE || connection->state == GSM_BTS_CONNECTION_CLOSING) {
        gsm_bts_set_connection_state(connection, GSM_BTS_CONNECTION_RELEASING, T3109_NS);
    }
}

static const GSMLapdmOps gsm_bts_lapdm_ops = {
    .established = gsm_bts_rr_handle_established,
    .received = gsm_bts_rr_handle_received,
    .released = gsm_bts_rr_handle_released,
    .failed = gsm_bts_rr_handle_failed,
};

void gsm_bts_rr_init(GSMBts *bts) {
    bts->paging_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_bts_rr_handle_paging_timer, bts);
    for (size_t i = 0; i < GSM_BTS_CONNECTIONS_MAX; i++) {
        GSMBtsConnection *connection = &bts->connections[i];

        connection->bts = bts;
        connection->subchannel = i;
        connection->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_bts_rr_handle_timer, connection);
        gsm_bts_mm_init(connection);
        connection->lapdm = &connection->sdcch;
        gsm_lapdm_init(&connection->sdcch, GSM_LAPDM_NETWORK, &gsm_bts_lapdm_ops);
    }
    bts->tch.assignment_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_bts_rr_handle_assignment_timer, &bts->tch);
    gsm_lapdm_init(&bts->tch.lapdm, GSM_LAPDM_NETWORK, &gsm_bts_lapdm_ops);
}

void gsm_bts_rr_cleanup(GSMBts *bts) {
    for (size_t i = 0; i < GSM_BTS_CONNECTIONS_MAX; i++) {
        gsm_bts_mm_cleanup(&bts->connections[i]);
        timer_free(bts->connections[i].timer);
    }
    timer_free(bts->tch.assignment_timer);
    timer_free(bts->paging_timer);
}
