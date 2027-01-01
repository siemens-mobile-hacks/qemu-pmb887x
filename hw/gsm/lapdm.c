/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/gsm-network.h"
#include "hw/gsm/lapdm.h"

/* 44.006 6.2, 6.4 and 6.6: address, control and length octets of frame format B. */
#define LAPDM_ADDRESS_EA 0x01
#define LAPDM_ADDRESS_CR 0x02
#define LAPDM_ADDRESS_SAPI_SHIFT 2
#define LAPDM_ADDRESS_SAPI_MASK 0x07
#define LAPDM_ADDRESS_LPD_MASK 0x60
#define LAPDM_LENGTH_EL 0x01
#define LAPDM_LENGTH_M 0x02
#define LAPDM_LENGTH_SHIFT 2
#define LAPDM_FILL 0x2B

#define LAPDM_CONTROL_PF 0x10
#define LAPDM_CONTROL_NR_SHIFT 5
#define LAPDM_CONTROL_NS_SHIFT 1
#define LAPDM_SEQUENCE_MASK 0x07
#define LAPDM_CONTROL_I_MASK 0x01
#define LAPDM_CONTROL_U_MASK 0x03
#define LAPDM_CONTROL_U_TYPE_MASK 0xEF
#define LAPDM_CONTROL_S_TYPE_MASK 0x0F

typedef enum LapdmSupervisory LapdmSupervisory;
typedef enum LapdmUnnumbered LapdmUnnumbered;
typedef struct LapdmFrame LapdmFrame;

/* 44.006 6.4: the supervisory and unnumbered commands and responses without N(R) and the P/F bit. */
enum LapdmSupervisory {
    LAPDM_RR = 0x01,
    LAPDM_RNR = 0x05,
    LAPDM_REJ = 0x09,
};

enum LapdmUnnumbered {
    LAPDM_UI = 0x03,
    LAPDM_DM = 0x0F,
    LAPDM_SABM = 0x2F,
    LAPDM_DISC = 0x43,
    LAPDM_UA = 0x63,
};

struct LapdmFrame {
    GSMLapdmSapi sapi;
    bool is_command;
    uint8_t control;
    bool has_poll_final;
    bool has_more;
    const uint8_t *info;
    size_t info_length;
};

/*
 * 44.006 8.8.1 and table 8: T200 in TDMA frames. It runs out right before the first block that keeps the smallest
 * repetition delay: 51 frames on SDCCH, 26 on FACCH/F, 312 on SACCH.
 */
#define LAPDM_T200_SDCCH_FRAMES 48
#define LAPDM_T200_FACCH_F_FRAMES 26
#define LAPDM_T200_SACCH_FRAMES 312
/* 44.006 8.8.2.1. */
#define LAPDM_N200_ESTABLISH_RELEASE 5
#define LAPDM_N200_TIMER_RECOVERY_SDCCH 23
#define LAPDM_N200_TIMER_RECOVERY_FACCH_F 34
#define LAPDM_N200_TIMER_RECOVERY_SACCH 5

static GSMLapdmLink *gsm_lapdm_link(GSMLapdm *lapdm, GSMLapdmSapi sapi) {
    return &lapdm->links[sapi == GSM_LAPDM_SAPI_0 ? 0 : 1];
}

static GSMLapdmSapi gsm_lapdm_link_to_sapi(const GSMLapdm *lapdm, const GSMLapdmLink *link) {
    return link == &lapdm->links[0] ? GSM_LAPDM_SAPI_0 : GSM_LAPDM_SAPI_3;
}

static void gsm_lapdm_clear_link(GSMLapdmLink *link, GSMLapdmState state) {
    *link = (GSMLapdmLink) { .state = state };
}

void gsm_lapdm_init(GSMLapdm *lapdm, GSMLapdmRole role, const GSMLapdmOps *ops) {
    *lapdm = (GSMLapdm) { .role = role, .ops = ops };
}

void gsm_lapdm_reset(GSMLapdm *lapdm, GSMLapdmChannel channel) {
    lapdm->channel = channel;
    for (size_t i = 0; i < GSM_LAPDM_SAPIS; i++)
        gsm_lapdm_clear_link(&lapdm->links[i], GSM_LAPDM_IDLE);
}

void gsm_lapdm_establish(GSMLapdm *lapdm, GSMLapdmSapi sapi, const uint8_t *message, size_t length) {
    GSMLapdmLink *link = gsm_lapdm_link(lapdm, sapi);

    assert(length <= sizeof(link->contention));
    gsm_lapdm_clear_link(link, GSM_LAPDM_ESTABLISHING);
    if (length > 0)
        memcpy(link->contention, message, length);
    link->contention_length = length;
}

void gsm_lapdm_reestablish(GSMLapdm *lapdm, GSMLapdmChannel channel) {
    GSMLapdmLink old = *gsm_lapdm_link(lapdm, GSM_LAPDM_SAPI_0);
    bool is_sapi3_cut = gsm_lapdm_link(lapdm, GSM_LAPDM_SAPI_3)->state != GSM_LAPDM_IDLE;

    gsm_lapdm_reset(lapdm, channel);
    gsm_lapdm_establish(lapdm, GSM_LAPDM_SAPI_0, NULL, 0);
    GSMLapdmLink *link = gsm_lapdm_link(lapdm, GSM_LAPDM_SAPI_0);
    memcpy(link->queue, old.queue, sizeof(link->queue));
    link->queued = old.queued;
    if (is_sapi3_cut)
        lapdm->ops->failed(lapdm, GSM_LAPDM_SAPI_3);
}

bool gsm_lapdm_send(GSMLapdm *lapdm, GSMLapdmSapi sapi, const uint8_t *message, size_t length) {
    GSMLapdmLink *link = gsm_lapdm_link(lapdm, sapi);

    if (link->state != GSM_LAPDM_ESTABLISHED && link->state != GSM_LAPDM_ESTABLISHING)
        return false;
    if (length == 0 || length > GSM_LAPDM_MESSAGE_MAX || link->queued == GSM_LAPDM_QUEUE)
        return false;
    GSMLapdmMessage *queued = &link->queue[link->queued++];
    memcpy(queued->data, message, length);
    queued->length = length;
    return true;
}

void gsm_lapdm_release(GSMLapdm *lapdm, GSMLapdmSapi sapi) {
    GSMLapdmLink *link = gsm_lapdm_link(lapdm, sapi);

    if (link->state != GSM_LAPDM_IDLE)
        gsm_lapdm_clear_link(link, GSM_LAPDM_RELEASING);
}

bool gsm_lapdm_is_established(const GSMLapdm *lapdm, GSMLapdmSapi sapi) {
    return lapdm->links[sapi == GSM_LAPDM_SAPI_0 ? 0 : 1].state == GSM_LAPDM_ESTABLISHED;
}

bool gsm_lapdm_is_sending(const GSMLapdm *lapdm, GSMLapdmSapi sapi) {
    return gsm_lapdm_is_established(lapdm, sapi) && lapdm->links[sapi == GSM_LAPDM_SAPI_0 ? 0 : 1].queued > 0;
}

static void gsm_lapdm_fail(GSMLapdm *lapdm, GSMLapdmLink *link) {
    link->state = GSM_LAPDM_IDLE;
    link->is_contention_open = false;
    link->response = 0;
    lapdm->ops->failed(lapdm, gsm_lapdm_link_to_sapi(lapdm, link));
}

static void gsm_lapdm_finish_release(GSMLapdm *lapdm, GSMLapdmLink *link) {
    gsm_lapdm_clear_link(link, GSM_LAPDM_IDLE);
    lapdm->ops->released(lapdm, gsm_lapdm_link_to_sapi(lapdm, link));
}

/* 44.006 8.7.4: N(R) is valid from V(A) to V(S). */
static bool gsm_lapdm_is_nr_valid(const GSMLapdmLink *link, uint8_t nr) {
    return ((nr - link->va) & LAPDM_SEQUENCE_MASK) <= ((link->vs - link->va) & LAPDM_SEQUENCE_MASK);
}

static void gsm_lapdm_finish_segment(GSMLapdmLink *link) {
    link->sent += link->segment;
    link->segment = 0;
    if (link->sent < link->queue[0].length)
        return;
    link->sent = 0;
    link->queued--;
    memmove(&link->queue[0], &link->queue[1], link->queued * sizeof(link->queue[0]));
}

/* 44.006 8.5.3.1: in timer recovery only a supervisory response with the F bit ends the wait for the I frame. */
static void gsm_lapdm_acknowledge(GSMLapdmLink *link, uint8_t nr) {
    link->va = nr;
    if (link->segment == 0 || link->is_timer_recovery || nr != link->vs)
        return;
    link->is_t200_running = false;
    gsm_lapdm_finish_segment(link);
}

/* 44.006 8.5.4.1 and 8.5.7: V(S) goes back to @nr, so an unacknowledged I frame goes out again as a new one. */
static void gsm_lapdm_resume(GSMLapdmLink *link, uint8_t nr) {
    bool is_acknowledged = link->segment != 0 && nr == link->vs;

    link->vs = nr;
    link->va = nr;
    link->is_timer_recovery = false;
    link->is_t200_running = false;
    if (is_acknowledged) {
        gsm_lapdm_finish_segment(link);
    } else {
        link->segment = 0;
    }
}

/* 44.006 9: RNR can be ignored on SAPI 0 and 3. */
static void gsm_lapdm_handle_supervisory(GSMLapdm *lapdm, GSMLapdmLink *link, const LapdmFrame *frame) {
    uint8_t type = frame->control & LAPDM_CONTROL_S_TYPE_MASK;
    uint8_t nr = frame->control >> LAPDM_CONTROL_NR_SHIFT;
    bool is_final = !frame->is_command && frame->has_poll_final;

    if (type == LAPDM_RNR)
        return;
    link->is_contention_open = false;
    if (frame->is_command && frame->has_poll_final)
        link->is_final_due = true;
    if (!gsm_lapdm_is_nr_valid(link, nr)) {
        gsm_lapdm_fail(lapdm, link);
        return;
    }
    if (link->is_timer_recovery ? is_final : type == LAPDM_REJ) {
        gsm_lapdm_resume(link, nr);
    } else {
        gsm_lapdm_acknowledge(link, nr);
    }
}

static void gsm_lapdm_handle_segment(GSMLapdm *lapdm, GSMLapdmLink *link, const LapdmFrame *frame) {
    GSMLapdmMessage *receive = &link->receive;

    if (receive->length + frame->info_length > sizeof(receive->data)) {
        receive->length = 0;
        return;
    }
    memcpy(&receive->data[receive->length], frame->info, frame->info_length);
    receive->length += frame->info_length;
    if (frame->has_more)
        return;

    GSMLapdmMessage message = *receive;
    receive->length = 0;
    lapdm->ops->received(lapdm, frame->sapi, message.data, message.length);
}

/*
 * 44.006 8.5.2 and 8.7.1: an I frame out of sequence is dropped and reported by REJ once, but its N(R) and P bit count.
 * 8.4.1.4: in the network it fails the link while the contention is open. 8.7.4: an invalid N(R) fails the link after
 * the information is delivered.
 */
static void gsm_lapdm_handle_information(GSMLapdm *lapdm, GSMLapdmLink *link, const LapdmFrame *frame) {
    uint8_t nr = frame->control >> LAPDM_CONTROL_NR_SHIFT;
    uint8_t ns = (frame->control >> LAPDM_CONTROL_NS_SHIFT) & LAPDM_SEQUENCE_MASK;
    bool was_contention_open = link->is_contention_open;
    bool is_nr_valid = gsm_lapdm_is_nr_valid(link, nr);
    bool is_in_sequence = ns == link->vr;

    link->is_contention_open = false;
    if (!is_in_sequence && was_contention_open) {
        gsm_lapdm_fail(lapdm, link);
        return;
    }
    if (is_nr_valid)
        gsm_lapdm_acknowledge(link, nr);
    link->is_final_due |= frame->has_poll_final;
    if (is_in_sequence) {
        link->vr = (link->vr + 1) & LAPDM_SEQUENCE_MASK;
        link->is_sequence_error = false;
        link->is_reject_due = false;
        link->is_ack_due = true;
        gsm_lapdm_handle_segment(lapdm, link, frame);
    } else if (!link->is_sequence_error) {
        link->is_sequence_error = true;
        link->is_reject_due = true;
    }
    if (!is_nr_valid && link->state == GSM_LAPDM_ESTABLISHED)
        gsm_lapdm_fail(lapdm, link);
}

/* 44.006 8.4.1.4: UA carrying another information field than our SABM means that another mobile won the channel. */
static void gsm_lapdm_handle_ua(GSMLapdm *lapdm, GSMLapdmLink *link, const LapdmFrame *frame) {
    if (!frame->has_poll_final)
        return;
    if (link->state == GSM_LAPDM_RELEASING) {
        gsm_lapdm_finish_release(lapdm, link);
        return;
    }
    if (link->state != GSM_LAPDM_ESTABLISHING)
        return;
    if (frame->info_length != link->contention_length ||
        memcmp(frame->info, link->contention, frame->info_length) != 0) {
        gsm_lapdm_fail(lapdm, link);
        return;
    }
    link->state = GSM_LAPDM_ESTABLISHED;
    link->is_t200_running = false;
    link->retransmissions = 0;
    lapdm->ops->established(lapdm, frame->sapi, NULL, 0);
}

/*
 * 44.006 8.4.1.4: in the network the SABM of the first mobile opens the contention, and its repetition gets the same
 * UA; one from another mobile is ignored. The mobile never gets such a SABM.
 */
static void gsm_lapdm_handle_contention(GSMLapdm *lapdm, GSMLapdmLink *link, const LapdmFrame *frame) {
    uint8_t response = LAPDM_UA | (frame->control & LAPDM_CONTROL_PF);

    if (lapdm->role != GSM_LAPDM_NETWORK || frame->sapi != GSM_LAPDM_SAPI_0)
        return;
    if (link->state == GSM_LAPDM_ESTABLISHED) {
        bool is_repeated = link->is_contention_open && frame->info_length == link->contention_length &&
            memcmp(frame->info, link->contention, frame->info_length) == 0;
        if (is_repeated)
            link->response = response;
        return;
    }
    if (link->state != GSM_LAPDM_IDLE)
        return;
    gsm_lapdm_clear_link(link, GSM_LAPDM_ESTABLISHED);
    memcpy(link->contention, frame->info, frame->info_length);
    link->contention_length = frame->info_length;
    link->is_contention_open = true;
    link->response = response;
    lapdm->ops->established(lapdm, frame->sapi, frame->info, frame->info_length);
}

/* 44.006 8.4.1.2, 8.4.6 and 8.6.3: a SABM opens an idle link and starts an established one over. */
static void gsm_lapdm_handle_sabm(GSMLapdm *lapdm, GSMLapdmLink *link, const LapdmFrame *frame) {
    uint8_t final = frame->control & LAPDM_CONTROL_PF;

    if (frame->info_length > 0) {
        gsm_lapdm_handle_contention(lapdm, link, frame);
        return;
    }
    switch (link->state) {
        case GSM_LAPDM_ESTABLISHING:
            link->response = LAPDM_UA | final;
            break;
        case GSM_LAPDM_RELEASING:
            link->response = LAPDM_DM | final;
            break;
        case GSM_LAPDM_IDLE:
        case GSM_LAPDM_ESTABLISHED:
            gsm_lapdm_clear_link(link, GSM_LAPDM_ESTABLISHED);
            link->response = LAPDM_UA | final;
            lapdm->ops->established(lapdm, frame->sapi, NULL, 0);
            break;
    }
}

/* 44.006 8.4.4.2, 8.4.5 and 8.4.6. */
static void gsm_lapdm_handle_disc(GSMLapdm *lapdm, GSMLapdmLink *link, const LapdmFrame *frame) {
    uint8_t final = frame->control & LAPDM_CONTROL_PF;

    switch (link->state) {
        case GSM_LAPDM_IDLE:
        case GSM_LAPDM_ESTABLISHING:
            link->response = LAPDM_DM | final;
            break;
        case GSM_LAPDM_RELEASING:
            link->response = LAPDM_UA | final;
            break;
        case GSM_LAPDM_ESTABLISHED:
            gsm_lapdm_clear_link(link, GSM_LAPDM_IDLE);
            link->response = LAPDM_UA | final;
            lapdm->ops->released(lapdm, frame->sapi);
            break;
    }
}

/* 44.006 8.4.1.2, 8.4.4.2 and table 7: DM ends the wait for UA with the F bit and an established link without it. */
static void gsm_lapdm_handle_dm(GSMLapdm *lapdm, GSMLapdmLink *link, const LapdmFrame *frame) {
    switch (link->state) {
        case GSM_LAPDM_IDLE:
            break;
        case GSM_LAPDM_ESTABLISHING:
        case GSM_LAPDM_RELEASING:
            if (frame->has_poll_final)
                gsm_lapdm_finish_release(lapdm, link);
            break;
        case GSM_LAPDM_ESTABLISHED:
            if (!frame->has_poll_final || link->is_timer_recovery)
                gsm_lapdm_fail(lapdm, link);
            break;
    }
}

static void gsm_lapdm_handle_unnumbered(GSMLapdm *lapdm, GSMLapdmLink *link, const LapdmFrame *frame) {
    switch (frame->control & LAPDM_CONTROL_U_TYPE_MASK) {
        case LAPDM_UA:
            gsm_lapdm_handle_ua(lapdm, link, frame);
            break;
        case LAPDM_SABM:
            gsm_lapdm_handle_sabm(lapdm, link, frame);
            break;
        case LAPDM_DISC:
            gsm_lapdm_handle_disc(lapdm, link, frame);
            break;
        case LAPDM_DM:
            gsm_lapdm_handle_dm(lapdm, link, frame);
            break;
        case LAPDM_UI:
            if (frame->info_length > 0)
                lapdm->ops->received(lapdm, frame->sapi, frame->info, frame->info_length);
            break;
    }
}

/* 44.006 annex G: the C/R bit, the length indicator and the M bit that each control field allows. */
static bool gsm_lapdm_validate_frame(const LapdmFrame *frame, size_t max_info) {
    if (frame->info_length > max_info)
        return false;
    if ((frame->control & LAPDM_CONTROL_I_MASK) == 0) {
        bool is_segment_full = frame->info_length == max_info;
        return frame->is_command && frame->info_length > 0 && (!frame->has_more || is_segment_full);
    }
    if (frame->has_more)
        return false;
    if ((frame->control & LAPDM_CONTROL_U_MASK) != LAPDM_CONTROL_U_MASK) {
        uint8_t type = frame->control & LAPDM_CONTROL_S_TYPE_MASK;
        return frame->info_length == 0 && (type == LAPDM_RR || type == LAPDM_RNR || type == LAPDM_REJ);
    }
    switch (frame->control & LAPDM_CONTROL_U_TYPE_MASK) {
        case LAPDM_SABM:
        case LAPDM_UI:
            return frame->is_command;
        case LAPDM_DISC:
            return frame->is_command && frame->info_length == 0;
        case LAPDM_UA:
            return !frame->is_command;
        case LAPDM_DM:
            return !frame->is_command && frame->info_length == 0;
        default:
            return false;
    }
}

/* 44.006 6.3.2: the network sends commands with the C/R bit set, the mobile responses. */
static bool gsm_lapdm_decode_frame(const GSMLapdm *lapdm, const uint8_t *data, size_t length, LapdmFrame *frame) {
    uint8_t address = data[0];
    uint8_t sapi = (address >> LAPDM_ADDRESS_SAPI_SHIFT) & LAPDM_ADDRESS_SAPI_MASK;
    bool has_command_bit = address & LAPDM_ADDRESS_CR;

    if (!(address & LAPDM_ADDRESS_EA) || (address & LAPDM_ADDRESS_LPD_MASK) || !(data[2] & LAPDM_LENGTH_EL))
        return false;
    if (sapi != GSM_LAPDM_SAPI_0 && sapi != GSM_LAPDM_SAPI_3)
        return false;
    *frame = (LapdmFrame) {
        .sapi = sapi,
        .is_command = has_command_bit == (lapdm->role == GSM_LAPDM_MOBILE),
        .control = data[1],
        .has_poll_final = data[1] & LAPDM_CONTROL_PF,
        .has_more = data[2] & LAPDM_LENGTH_M,
        .info = &data[GSM_LAPDM_HEADER_BYTES],
        .info_length = data[2] >> LAPDM_LENGTH_SHIFT,
    };
    return gsm_lapdm_validate_frame(frame, length - GSM_LAPDM_HEADER_BYTES);
}

/* 44.006 8.4.5: an idle link answers a poll with DM; one being set up or released takes only unnumbered frames. */
void gsm_lapdm_receive(GSMLapdm *lapdm, const uint8_t *data, size_t length) {
    LapdmFrame frame;

    if (!gsm_lapdm_decode_frame(lapdm, data, length, &frame))
        return;
    GSMLapdmLink *link = gsm_lapdm_link(lapdm, frame.sapi);
    if ((frame.control & LAPDM_CONTROL_U_MASK) == LAPDM_CONTROL_U_MASK) {
        gsm_lapdm_handle_unnumbered(lapdm, link, &frame);
        return;
    }
    if (link->state == GSM_LAPDM_IDLE && frame.is_command && frame.has_poll_final)
        link->response = LAPDM_DM | LAPDM_CONTROL_PF;
    if (link->state != GSM_LAPDM_ESTABLISHED)
        return;
    if ((frame.control & LAPDM_CONTROL_I_MASK) == 0) {
        gsm_lapdm_handle_information(lapdm, link, &frame);
    } else {
        gsm_lapdm_handle_supervisory(lapdm, link, &frame);
    }
}

static void gsm_lapdm_put_frame(
    const GSMLapdm *lapdm,
    uint8_t *frame,
    size_t length,
    GSMLapdmSapi sapi,
    bool is_command,
    uint8_t control,
    const uint8_t *info,
    size_t info_length,
    bool has_more
) {
    bool has_command_bit = is_command == (lapdm->role == GSM_LAPDM_NETWORK);

    memset(frame, LAPDM_FILL, length);
    frame[0] = (sapi << LAPDM_ADDRESS_SAPI_SHIFT) | (has_command_bit ? LAPDM_ADDRESS_CR : 0) | LAPDM_ADDRESS_EA;
    frame[1] = control;
    frame[2] = (info_length << LAPDM_LENGTH_SHIFT) | (has_more ? LAPDM_LENGTH_M : 0) | LAPDM_LENGTH_EL;
    if (info_length > 0)
        memcpy(&frame[GSM_LAPDM_HEADER_BYTES], info, info_length);
}

void gsm_lapdm_put_unit_data(
    const GSMLapdm *lapdm,
    uint8_t *frame,
    size_t length,
    const uint8_t *info,
    size_t info_length
) {
    gsm_lapdm_put_frame(lapdm, frame, length, GSM_LAPDM_SAPI_0, true, LAPDM_UI, info, info_length, false);
}

static uint32_t gsm_lapdm_get_t200(const GSMLapdm *lapdm, GSMLapdmSapi sapi) {
    if (lapdm->channel == GSM_LAPDM_SDCCH)
        return LAPDM_T200_SDCCH_FRAMES;
    return sapi == GSM_LAPDM_SAPI_0 ? LAPDM_T200_FACCH_F_FRAMES : LAPDM_T200_SACCH_FRAMES;
}

static uint32_t gsm_lapdm_get_n200(const GSMLapdm *lapdm, GSMLapdmSapi sapi, GSMLapdmState state) {
    if (state != GSM_LAPDM_ESTABLISHED)
        return LAPDM_N200_ESTABLISH_RELEASE;
    if (lapdm->channel == GSM_LAPDM_SDCCH)
        return LAPDM_N200_TIMER_RECOVERY_SDCCH;
    return sapi == GSM_LAPDM_SAPI_0 ? LAPDM_N200_TIMER_RECOVERY_FACCH_F : LAPDM_N200_TIMER_RECOVERY_SACCH;
}

static void gsm_lapdm_start_t200(GSMLapdmLink *link, uint32_t frame_number) {
    link->is_t200_running = true;
    link->t200_start = frame_number;
}

static bool gsm_lapdm_is_t200_expired(const GSMLapdm *lapdm, const GSMLapdmLink *link, uint32_t frame_number) {
    uint32_t elapsed = (frame_number + GSM_HYPERFRAME_FRAMES - link->t200_start) % GSM_HYPERFRAME_FRAMES;

    return link->is_t200_running && elapsed >= gsm_lapdm_get_t200(lapdm, gsm_lapdm_link_to_sapi(lapdm, link));
}

/* 44.006 8.4.1.3, 8.4.4.3 and 8.5.7: N200 repetitions, then the link fails; a release then counts as done. */
static bool gsm_lapdm_count_retransmission(GSMLapdm *lapdm, GSMLapdmLink *link) {
    GSMLapdmSapi sapi = gsm_lapdm_link_to_sapi(lapdm, link);

    if (++link->retransmissions <= gsm_lapdm_get_n200(lapdm, sapi, link->state))
        return true;
    if (link->state == GSM_LAPDM_RELEASING) {
        gsm_lapdm_finish_release(lapdm, link);
    } else {
        gsm_lapdm_fail(lapdm, link);
    }
    return false;
}

static bool gsm_lapdm_transmit_command(
    GSMLapdm *lapdm,
    GSMLapdmLink *link,
    uint32_t frame_number,
    uint8_t *frame,
    size_t length
) {
    GSMLapdmSapi sapi = gsm_lapdm_link_to_sapi(lapdm, link);
    LapdmUnnumbered type = link->state == GSM_LAPDM_ESTABLISHING ? LAPDM_SABM : LAPDM_DISC;

    if (link->is_t200_running) {
        if (!gsm_lapdm_is_t200_expired(lapdm, link, frame_number) || !gsm_lapdm_count_retransmission(lapdm, link))
            return false;
    }
    gsm_lapdm_start_t200(link, frame_number);
    gsm_lapdm_put_frame(lapdm, frame, length, sapi, true, type | LAPDM_CONTROL_PF, link->contention,
        link->contention_length, false);
    return true;
}

static void gsm_lapdm_transmit_segment(
    GSMLapdm *lapdm,
    GSMLapdmLink *link,
    uint32_t frame_number,
    uint8_t ns,
    uint8_t *frame,
    size_t length
) {
    const GSMLapdmMessage *message = &link->queue[0];
    bool has_more = link->sent + link->segment < message->length;
    uint8_t control = (link->vr << LAPDM_CONTROL_NR_SHIFT) | (ns << LAPDM_CONTROL_NS_SHIFT) |
        (link->is_timer_recovery ? LAPDM_CONTROL_PF : 0);

    link->is_ack_due = false;
    gsm_lapdm_start_t200(link, frame_number);
    gsm_lapdm_put_frame(lapdm, frame, length, gsm_lapdm_link_to_sapi(lapdm, link), true, control,
        &message->data[link->sent], link->segment, has_more);
}

/* 44.006 8.5.2, 8.5.3.2 and 8.7.1: an unreported sequence error makes the response REJ. */
static void gsm_lapdm_transmit_supervisory(GSMLapdm *lapdm, GSMLapdmLink *link, uint8_t *frame, size_t length) {
    uint8_t control = (link->vr << LAPDM_CONTROL_NR_SHIFT) | (link->is_reject_due ? LAPDM_REJ : LAPDM_RR) |
        (link->is_final_due ? LAPDM_CONTROL_PF : 0);

    link->is_reject_due = false;
    link->is_final_due = false;
    link->is_ack_due = false;
    gsm_lapdm_put_frame(lapdm, frame, length, gsm_lapdm_link_to_sapi(lapdm, link), false, control, NULL, 0, false);
}

static bool gsm_lapdm_transmit_link(
    GSMLapdm *lapdm,
    GSMLapdmSapi sapi,
    uint32_t frame_number,
    uint8_t *frame,
    size_t length
) {
    GSMLapdmLink *link = gsm_lapdm_link(lapdm, sapi);
    size_t max_info = length - GSM_LAPDM_HEADER_BYTES;

    if (link->response) {
        size_t info_length = link->is_contention_open ? link->contention_length : 0;

        gsm_lapdm_put_frame(lapdm, frame, length, sapi, false, link->response, link->contention, info_length, false);
        link->response = 0;
        return true;
    }
    if (link->state == GSM_LAPDM_IDLE)
        return false;
    if (link->state != GSM_LAPDM_ESTABLISHED)
        return gsm_lapdm_transmit_command(lapdm, link, frame_number, frame, length);

    if (link->is_final_due || link->is_reject_due) {
        gsm_lapdm_transmit_supervisory(lapdm, link, frame, length);
        return true;
    }
    if (gsm_lapdm_is_t200_expired(lapdm, link, frame_number)) {
        if (!link->is_timer_recovery)
            link->retransmissions = 0;
        link->is_timer_recovery = true;
        if (!gsm_lapdm_count_retransmission(lapdm, link))
            return false;
        gsm_lapdm_transmit_segment(lapdm, link, frame_number, (link->vs - 1) & LAPDM_SEQUENCE_MASK, frame, length);
        return true;
    }
    if (link->segment == 0 && link->queued > 0) {
        uint8_t ns = link->vs;

        link->segment = MIN(link->queue[0].length - link->sent, max_info);
        link->vs = (link->vs + 1) & LAPDM_SEQUENCE_MASK;
        gsm_lapdm_transmit_segment(lapdm, link, frame_number, ns, frame, length);
        return true;
    }
    if (link->is_ack_due) {
        gsm_lapdm_transmit_supervisory(lapdm, link, frame, length);
        return true;
    }
    return false;
}

/* 44.006 table 8, note 1: SAPI 0 goes before SAPI 3. 8.4.2.3: with nothing to send, a fill frame goes out. */
bool gsm_lapdm_transmit_dcch(GSMLapdm *lapdm, uint32_t frame_number, uint8_t *frame, size_t length) {
    if (gsm_lapdm_transmit_link(lapdm, GSM_LAPDM_SAPI_0, frame_number, frame, length))
        return true;
    if (lapdm->channel == GSM_LAPDM_SDCCH &&
        gsm_lapdm_transmit_link(lapdm, GSM_LAPDM_SAPI_3, frame_number, frame, length)) {
        return true;
    }
    gsm_lapdm_put_unit_data(lapdm, frame, length, NULL, 0);
    return false;
}

bool gsm_lapdm_transmit_sacch(GSMLapdm *lapdm, uint32_t frame_number, uint8_t *frame, size_t length) {
    return lapdm->channel == GSM_LAPDM_FACCH_F &&
        gsm_lapdm_transmit_link(lapdm, GSM_LAPDM_SAPI_3, frame_number, frame, length);
}
