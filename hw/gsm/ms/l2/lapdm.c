/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/ms/ms.h"

/* 44.006 6.2, 6.4 and 6.6: address, control and length octets of frame format B. */
#define LAPDM_ADDRESS_EA 0x01
#define LAPDM_ADDRESS_CR 0x02
#define LAPDM_ADDRESS_SAPI_SHIFT 2
#define LAPDM_ADDRESS_SAPI_MASK 0x07
#define LAPDM_LENGTH_EL 0x01
#define LAPDM_LENGTH_M 0x02
#define LAPDM_LENGTH_SHIFT 2
#define LAPDM_HEADER_BYTES 3
#define LAPDM_FILL 0x2B

#define LAPDM_CONTROL_PF 0x10
#define LAPDM_CONTROL_NR_SHIFT 5
#define LAPDM_CONTROL_NS_SHIFT 1
#define LAPDM_SEQUENCE_MASK 0x07
#define LAPDM_CONTROL_I_MASK 0x01
#define LAPDM_CONTROL_S_MASK 0x03
#define LAPDM_CONTROL_U_MASK 0xEF
#define LAPDM_CONTROL_S_TYPE_MASK 0x0F

typedef enum LapdmSupervisory LapdmSupervisory;
typedef enum LapdmUnnumbered LapdmUnnumbered;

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

/*
 * 44.006 8.8.1 leaves T200 to the implementation: 220 ms on SAPI 0 and 500 ms on SAPI 3, in frames of 60/13 ms,
 * rounded up, and four SACCH blocks on SACCH. 8.8.2.1: N200 is 5 for establishment and release, in timer recovery 23
 * on SDCCH, 34 on FACCH/F and 5 on SACCH; 8.8.3: N201 is 20.
 */
#define LAPDM_T200_SAPI0_FRAMES 48
#define LAPDM_T200_SAPI3_FRAMES 109
#define LAPDM_T200_SACCH_FRAMES 416
#define LAPDM_N200_ESTABLISH_RELEASE 5
#define LAPDM_N200_TIMER_RECOVERY_SDCCH 23
#define LAPDM_N200_TIMER_RECOVERY_FACCH 34
#define LAPDM_N200_TIMER_RECOVERY_SACCH 5
#define LAPDM_N201 20

static GSMMsLapdmLink *gsm_ms_lapdm_link(GSMMs *ms, GSMMsLapdmSapi sapi) {
    return &ms->lapdm.links[sapi == GSM_MS_LAPDM_SAPI_0 ? 0 : 1];
}

static GSMMsLapdmSapi gsm_ms_lapdm_link_sapi(GSMMs *ms, GSMMsLapdmLink *link) {
    return link == &ms->lapdm.links[0] ? GSM_MS_LAPDM_SAPI_0 : GSM_MS_LAPDM_SAPI_3;
}

static uint32_t gsm_ms_lapdm_now(GSMMs *ms) {
    return gsm_ms_l1_network_frame(ms, ms->l1.timer_frame);
}

static void gsm_ms_lapdm_clear(GSMMsLapdmLink *link) {
    *link = (GSMMsLapdmLink) { .state = GSM_MS_LAPDM_RELEASED };
}

void gsm_ms_lapdm_reset(GSMMs *ms) {
    for (size_t i = 0; i < GSM_MS_LAPDM_SAPIS; i++)
        gsm_ms_lapdm_clear(&ms->lapdm.links[i]);
    ms->lapdm.sends_sapi3 = false;
    ms->lapdm.is_report_due = false;
}

/* 44.006 8.4.1.4: SABM on SAPI 0 carries the first L3 message for contention resolution. */
void gsm_ms_lapdm_establish(GSMMs *ms, GSMMsLapdmSapi sapi, const uint8_t *message, size_t length) {
    GSMMsLapdmLink *link = gsm_ms_lapdm_link(ms, sapi);

    assert(length <= LAPDM_N201);
    gsm_ms_lapdm_clear(link);
    if (length)
        memcpy(link->send, message, length);
    link->send_length = length;
    link->state = GSM_MS_LAPDM_ESTABLISHING;
    link->needs_command = true;
}

/*
 * 44.018 3.4.3.1: on a new channel the main link starts over without a message, and SAPI 3 is released. The messages
 * the network has not acknowledged on the old channel wait for the main link, the unfinished one from its start.
 */
void gsm_ms_lapdm_reestablish(GSMMs *ms) {
    GSMMsLapdmLink *link = gsm_ms_lapdm_link(ms, GSM_MS_LAPDM_SAPI_0);
    GSMMsLapdmLink old = *link;
    bool is_sapi3_cut = gsm_ms_lapdm_link(ms, GSM_MS_LAPDM_SAPI_3)->state != GSM_MS_LAPDM_RELEASED;

    gsm_ms_lapdm_reset(ms);
    gsm_ms_lapdm_establish(ms, GSM_MS_LAPDM_SAPI_0, NULL, 0);
    if (old.state == GSM_MS_LAPDM_ESTABLISHED && old.sent < old.send_length) {
        memcpy(link->queue[0].data, old.send, old.send_length);
        link->queue[0].length = old.send_length;
        link->queued = 1;
    }
    for (size_t i = 0; i < old.queued && link->queued < GSM_MS_LAPDM_QUEUE; i++)
        link->queue[link->queued++] = old.queue[i];
    if (is_sapi3_cut)
        gsm_ms_rr_handle_l2_error(ms, GSM_MS_LAPDM_SAPI_3);
}

void gsm_ms_lapdm_send(GSMMs *ms, GSMMsLapdmSapi sapi, const uint8_t *message, size_t length) {
    GSMMsLapdmLink *link = gsm_ms_lapdm_link(ms, sapi);
    bool is_establishing = link->state == GSM_MS_LAPDM_ESTABLISHING;

    if ((link->state != GSM_MS_LAPDM_ESTABLISHED && !is_establishing) || length > GSM_MS_LAPDM_MESSAGE_MAX)
        return;
    if (is_establishing || link->sent < link->send_length) {
        if (link->queued == GSM_MS_LAPDM_QUEUE) {
            DEBUG_LOG(&ms->dbg, "L2: SAPI %u queue full, message dropped\n", sapi);
            return;
        }
        GSMMsLapdmMessage *queued = &link->queue[link->queued++];
        memcpy(queued->data, message, length);
        queued->length = length;
        return;
    }
    memcpy(link->send, message, length);
    link->send_length = length;
    link->sent = 0;
}

static void gsm_ms_lapdm_send_next(GSMMsLapdmLink *link) {
    if (link->sent < link->send_length || link->queued == 0)
        return;
    memcpy(link->send, link->queue[0].data, link->queue[0].length);
    link->send_length = link->queue[0].length;
    link->sent = 0;
    link->queued--;
    memmove(link->queue, &link->queue[1], link->queued * sizeof(link->queue[0]));
}

bool gsm_ms_lapdm_is_established(GSMMs *ms, GSMMsLapdmSapi sapi) {
    return gsm_ms_lapdm_link(ms, sapi)->state == GSM_MS_LAPDM_ESTABLISHED;
}

void gsm_ms_lapdm_release(GSMMs *ms, GSMMsLapdmSapi sapi) {
    GSMMsLapdmLink *link = gsm_ms_lapdm_link(ms, sapi);

    if (link->state == GSM_MS_LAPDM_RELEASED)
        return;
    link->state = GSM_MS_LAPDM_RELEASING;
    link->needs_command = true;
    link->is_command_sent = false;
    link->retransmissions = 0;
}

static void gsm_ms_lapdm_put_frame(
    uint8_t *frame,
    size_t length,
    GSMMsLapdmSapi sapi,
    bool is_command,
    uint8_t control,
    const uint8_t *info,
    size_t info_length,
    bool more
) {
    memset(frame, LAPDM_FILL, length);
    frame[0] = (sapi << LAPDM_ADDRESS_SAPI_SHIFT) | (is_command ? 0 : LAPDM_ADDRESS_CR) | LAPDM_ADDRESS_EA;
    frame[1] = control;
    frame[2] = (info_length << LAPDM_LENGTH_SHIFT) | (more ? LAPDM_LENGTH_M : 0) | LAPDM_LENGTH_EL;
    memcpy(&frame[LAPDM_HEADER_BYTES], info, info_length);
}

static void gsm_ms_lapdm_handle_ack(GSMMsLapdmLink *link, uint8_t nr) {
    if (link->segment == 0 || nr != ((link->vs + 1) & LAPDM_SEQUENCE_MASK))
        return;
    link->vs = nr;
    link->sent += link->segment;
    link->segment = 0;
    link->retransmissions = 0;
    gsm_ms_lapdm_send_next(link);
}

/*
 * 44.006 8.5.3 to 8.5.5 with window 1: RNR stops new I frames until RR or REJ, REJ asks for the unacknowledged
 * I frame again at once, and a command with P set wants a response with F set.
 */
static void gsm_ms_lapdm_handle_supervisory(GSMMsLapdmLink *link, uint8_t control, bool is_command) {
    uint8_t nr = control >> LAPDM_CONTROL_NR_SHIFT;

    gsm_ms_lapdm_handle_ack(link, nr);
    switch (control & LAPDM_CONTROL_S_TYPE_MASK) {
        case LAPDM_RR:
            link->is_peer_busy = false;
            break;
        case LAPDM_RNR:
            link->is_peer_busy = true;
            break;
        case LAPDM_REJ:
            link->is_peer_busy = false;
            link->needs_retransmission = link->segment != 0;
            break;
    }
    if (is_command && (control & LAPDM_CONTROL_PF)) {
        link->needs_ack = true;
        link->needs_final = true;
    }
}

static void gsm_ms_lapdm_handle_info(GSMMs *ms, GSMMsLapdmLink *link, const uint8_t *info, size_t length, bool more) {
    if (link->receive_length + length > sizeof(link->receive)) {
        link->receive_length = 0;
        return;
    }
    memcpy(&link->receive[link->receive_length], info, length);
    link->receive_length += length;
    if (more)
        return;

    size_t message_length = link->receive_length;
    link->receive_length = 0;
    gsm_ms_rr_handle_l2_data(ms, gsm_ms_lapdm_link_sapi(ms, link), link->receive, message_length);
}

/* 44.006 8.4.1.4: UA carrying the information field of our SABM resolves the contention for us. */
static void gsm_ms_lapdm_handle_ua(GSMMs *ms, GSMMsLapdmLink *link, const uint8_t *info, size_t length) {
    GSMMsLapdmSapi sapi = gsm_ms_lapdm_link_sapi(ms, link);

    if (link->state == GSM_MS_LAPDM_RELEASING) {
        gsm_ms_lapdm_clear(link);
        gsm_ms_rr_handle_l2_released(ms, sapi);
        return;
    }
    if (link->state != GSM_MS_LAPDM_ESTABLISHING)
        return;
    DEBUG_LOG(&ms->dbg, "L2: SAPI %u UA\n", sapi);
    if (length != link->send_length || memcmp(info, link->send, length) != 0) {
        link->state = GSM_MS_LAPDM_RELEASED;
        gsm_ms_rr_handle_l2_error(ms, sapi);
        return;
    }

    link->state = GSM_MS_LAPDM_ESTABLISHED;
    link->needs_command = false;
    link->send_length = 0;
    link->sent = 0;
    link->vs = 0;
    link->vr = 0;
    gsm_ms_rr_handle_l2_established(ms, sapi);
    gsm_ms_lapdm_send_next(link);
}

/* 44.006 8.4.1.2: the network sets up SAPI 3 for a short message to the mobile; a repeated SABM gets UA again. */
static void gsm_ms_lapdm_accept(GSMMs *ms, GSMMsLapdmLink *link) {
    GSMMsLapdmSapi sapi = gsm_ms_lapdm_link_sapi(ms, link);

    if (link->state == GSM_MS_LAPDM_ESTABLISHED) {
        link->needs_ua = true;
        return;
    }
    if (link->state != GSM_MS_LAPDM_RELEASED) {
        link->needs_dm = true;
        return;
    }
    gsm_ms_lapdm_clear(link);
    link->state = GSM_MS_LAPDM_ESTABLISHED;
    link->needs_ua = true;
    gsm_ms_rr_handle_l2_established(ms, sapi);
}

static void gsm_ms_lapdm_handle_unnumbered(
    GSMMs *ms,
    GSMMsLapdmLink *link,
    uint8_t control,
    const uint8_t *info,
    size_t length
) {
    GSMMsLapdmSapi sapi = gsm_ms_lapdm_link_sapi(ms, link);

    switch (control & LAPDM_CONTROL_U_MASK) {
        case LAPDM_UA:
            gsm_ms_lapdm_handle_ua(ms, link, info, length);
            break;
        case LAPDM_DISC:
            if (link->state == GSM_MS_LAPDM_RELEASED) {
                link->needs_dm = true;
                break;
            }
            gsm_ms_lapdm_clear(link);
            link->needs_ua = true;
            gsm_ms_rr_handle_l2_released(ms, sapi);
            break;
        case LAPDM_DM:
            if (link->state != GSM_MS_LAPDM_RELEASED) {
                link->state = GSM_MS_LAPDM_RELEASED;
                gsm_ms_rr_handle_l2_released(ms, sapi);
            }
            break;
        case LAPDM_SABM:
            gsm_ms_lapdm_accept(ms, link);
            break;
        case LAPDM_UI:
            if (length > 0)
                gsm_ms_rr_handle_l2_data(ms, sapi, info, length);
            break;
    }
}

static void gsm_ms_lapdm_handle_frame(GSMMs *ms, const uint8_t *frame, size_t length) {
    uint8_t sapi = (frame[0] >> LAPDM_ADDRESS_SAPI_SHIFT) & LAPDM_ADDRESS_SAPI_MASK;
    uint8_t control = frame[1];
    size_t info_length = frame[2] >> LAPDM_LENGTH_SHIFT;
    bool more = frame[2] & LAPDM_LENGTH_M;

    if (sapi != GSM_MS_LAPDM_SAPI_0 && sapi != GSM_MS_LAPDM_SAPI_3)
        return;
    if (LAPDM_HEADER_BYTES + info_length > length)
        return;

    GSMMsLapdmLink *link = gsm_ms_lapdm_link(ms, sapi);
    const uint8_t *info = &frame[LAPDM_HEADER_BYTES];
    if ((control & LAPDM_CONTROL_I_MASK) == 0) {
        if (link->state != GSM_MS_LAPDM_ESTABLISHED)
            return;
        gsm_ms_lapdm_handle_ack(link, control >> LAPDM_CONTROL_NR_SHIFT);
        link->needs_ack = true;
        link->needs_final |= control & LAPDM_CONTROL_PF;
        if (((control >> LAPDM_CONTROL_NS_SHIFT) & LAPDM_SEQUENCE_MASK) == link->vr) {
            link->vr = (link->vr + 1) & LAPDM_SEQUENCE_MASK;
            gsm_ms_lapdm_handle_info(ms, link, info, info_length, more);
        }
        return;
    }
    if ((control & LAPDM_CONTROL_S_MASK) == LAPDM_RR) {
        if (link->state == GSM_MS_LAPDM_ESTABLISHED)
            gsm_ms_lapdm_handle_supervisory(link, control, frame[0] & LAPDM_ADDRESS_CR);
        return;
    }
    if ((control & LAPDM_CONTROL_S_MASK) == LAPDM_CONTROL_S_MASK)
        gsm_ms_lapdm_handle_unnumbered(ms, link, control, info, info_length);
}

/* 44.006 5.1: on SACCH the network sends SI5 and SI6 in UI frames of format B4, which the stack does not use. */
void gsm_ms_lapdm_receive(GSMMs *ms, bool is_sacch, const uint8_t *frame, size_t length) {
    bool is_ui = (frame[1] & LAPDM_CONTROL_U_MASK) == LAPDM_UI;

    if (is_sacch && is_ui)
        return;
    gsm_ms_lapdm_handle_frame(ms, frame, length);
}

/* 44.006 6.3.3 and 45.002 6.2: next to a TCH, SAPI 3 goes on SACCH. */
static bool gsm_ms_lapdm_is_on_sacch(GSMMs *ms, GSMMsLapdmSapi sapi) {
    return sapi == GSM_MS_LAPDM_SAPI_3 && ms->l1.dedicated.channel == GSM_MS_L1_TCH_F;
}

static uint32_t gsm_ms_lapdm_t200(GSMMs *ms, GSMMsLapdmSapi sapi) {
    if (gsm_ms_lapdm_is_on_sacch(ms, sapi))
        return LAPDM_T200_SACCH_FRAMES;
    return sapi == GSM_MS_LAPDM_SAPI_0 ? LAPDM_T200_SAPI0_FRAMES : LAPDM_T200_SAPI3_FRAMES;
}

static uint32_t gsm_ms_lapdm_n200_timer_recovery(GSMMs *ms, GSMMsLapdmSapi sapi) {
    if (ms->l1.dedicated.channel != GSM_MS_L1_TCH_F)
        return LAPDM_N200_TIMER_RECOVERY_SDCCH;
    return sapi == GSM_MS_LAPDM_SAPI_0 ? LAPDM_N200_TIMER_RECOVERY_FACCH : LAPDM_N200_TIMER_RECOVERY_SACCH;
}

static bool gsm_ms_lapdm_is_t200_expired(GSMMs *ms, GSMMsLapdmLink *link) {
    uint32_t elapsed = (gsm_ms_lapdm_now(ms) + GSM_HYPERFRAME_FRAMES - link->sent_frame) % GSM_HYPERFRAME_FRAMES;

    return elapsed >= gsm_ms_lapdm_t200(ms, gsm_ms_lapdm_link_sapi(ms, link));
}

/*
 * 44.006 8.4.1.3, 8.4.4.3 and 8.7.2: a frame is repeated on T200 up to N200 times, then the link fails. Its queue stays
 * for gsm_ms_lapdm_reestablish.
 */
static bool gsm_ms_lapdm_may_retransmit(GSMMs *ms, GSMMsLapdmLink *link, uint32_t n200) {
    GSMMsLapdmSapi sapi = gsm_ms_lapdm_link_sapi(ms, link);

    if (!gsm_ms_lapdm_is_t200_expired(ms, link))
        return false;
    if (++link->retransmissions <= n200)
        return true;
    link->state = GSM_MS_LAPDM_RELEASED;
    gsm_ms_rr_handle_l2_error(ms, sapi);
    return false;
}

static bool gsm_ms_lapdm_transmit_link(GSMMs *ms, GSMMsLapdmLink *link, uint8_t *frame, size_t length) {
    GSMMsLapdmSapi sapi = gsm_ms_lapdm_link_sapi(ms, link);
    size_t max_info = length - LAPDM_HEADER_BYTES;
    uint8_t ack = link->vr << LAPDM_CONTROL_NR_SHIFT;

    if (link->needs_ua || link->needs_dm) {
        uint8_t control = (link->needs_ua ? LAPDM_UA : LAPDM_DM) | LAPDM_CONTROL_PF;
        link->needs_ua = false;
        link->needs_dm = false;
        gsm_ms_lapdm_put_frame(frame, length, sapi, false, control, NULL, 0, false);
        return true;
    }

    switch (link->state) {
        case GSM_MS_LAPDM_ESTABLISHING:
        case GSM_MS_LAPDM_RELEASING:
            if (!link->needs_command)
                return false;
            if (link->is_command_sent && !gsm_ms_lapdm_may_retransmit(ms, link, LAPDM_N200_ESTABLISH_RELEASE))
                return false;
            link->is_command_sent = true;
            link->sent_frame = gsm_ms_lapdm_now(ms);
            if (link->state == GSM_MS_LAPDM_ESTABLISHING) {
                gsm_ms_lapdm_put_frame(frame, length, sapi, true, LAPDM_SABM | LAPDM_CONTROL_PF, link->send,
                    link->send_length, false);
            } else {
                gsm_ms_lapdm_put_frame(frame, length, sapi, true, LAPDM_DISC | LAPDM_CONTROL_PF, NULL, 0, false);
            }
            return true;
        case GSM_MS_LAPDM_ESTABLISHED:
            break;
        case GSM_MS_LAPDM_RELEASED:
            return false;
    }

    if (link->needs_final) {
        link->needs_ack = false;
        link->needs_final = false;
        gsm_ms_lapdm_put_frame(frame, length, sapi, false, LAPDM_RR | ack | LAPDM_CONTROL_PF, NULL, 0, false);
        return true;
    }

    bool is_rejected = link->segment != 0 && link->needs_retransmission;
    bool is_timed_out = link->segment != 0 && !is_rejected &&
        gsm_ms_lapdm_may_retransmit(ms, link, gsm_ms_lapdm_n200_timer_recovery(ms, sapi));
    if (link->state != GSM_MS_LAPDM_ESTABLISHED)
        return false;
    bool has_unsent = link->sent < link->send_length;
    bool may_send_new = link->segment == 0 && !link->is_peer_busy;
    if (has_unsent && (may_send_new || is_rejected || is_timed_out)) {
        size_t segment = MIN(link->send_length - link->sent, max_info);
        bool more = link->sent + segment < link->send_length;
        uint8_t control = ack | (link->vs << LAPDM_CONTROL_NS_SHIFT) | (is_timed_out ? LAPDM_CONTROL_PF : 0);

        link->segment = segment;
        link->sent_frame = gsm_ms_lapdm_now(ms);
        link->needs_ack = false;
        link->needs_retransmission = false;
        gsm_ms_lapdm_put_frame(frame, length, sapi, true, control, &link->send[link->sent], segment, more);
        return true;
    }
    if (link->needs_ack) {
        link->needs_ack = false;
        gsm_ms_lapdm_put_frame(frame, length, sapi, false, LAPDM_RR | ack, NULL, 0, false);
        return true;
    }
    return false;
}

/*
 * 44.018 3.4.1.2: SACCH carries a measurement report at least in every second block, SAPI 3 messages of a mobile on a
 * TCH in the others.
 */
static void gsm_ms_lapdm_transmit_sacch(GSMMs *ms, uint8_t *frame, size_t length) {
    GSMMsLapdm *lapdm = &ms->lapdm;
    uint8_t report[GSM_XCCH_BLOCK_BYTES];

    if (!lapdm->is_report_due && gsm_ms_lapdm_is_on_sacch(ms, GSM_MS_LAPDM_SAPI_3) &&
        gsm_ms_lapdm_transmit_link(ms, gsm_ms_lapdm_link(ms, GSM_MS_LAPDM_SAPI_3), frame, length)) {
        lapdm->is_report_due = true;
        return;
    }
    lapdm->is_report_due = false;
    size_t report_length = gsm_ms_rr_measurement_report(ms, report, length - LAPDM_HEADER_BYTES);
    gsm_ms_lapdm_put_frame(frame, length, GSM_MS_LAPDM_SAPI_0, true, LAPDM_UI, report, report_length, false);
}

static bool gsm_ms_lapdm_transmit_dcch(GSMMs *ms, uint8_t *frame, size_t length) {
    GSMMsLapdm *lapdm = &ms->lapdm;

    if (gsm_ms_lapdm_is_on_sacch(ms, GSM_MS_LAPDM_SAPI_3))
        return gsm_ms_lapdm_transmit_link(ms, gsm_ms_lapdm_link(ms, GSM_MS_LAPDM_SAPI_0), frame, length);
    GSMMsLapdmLink *first = &lapdm->links[lapdm->sends_sapi3 ? 1 : 0];
    GSMMsLapdmLink *second = &lapdm->links[lapdm->sends_sapi3 ? 0 : 1];
    lapdm->sends_sapi3 = !lapdm->sends_sapi3;
    return gsm_ms_lapdm_transmit_link(ms, first, frame, length) ||
        gsm_ms_lapdm_transmit_link(ms, second, frame, length);
}

/*
 * 44.006 8.4.2.3: with nothing to send the mobile sends a fill frame, a UI command on SAPI 0 without information;
 * returns false for it, as speech may take its place.
 */
bool gsm_ms_lapdm_transmit(GSMMs *ms, bool is_sacch, uint8_t *frame, size_t length) {
    if (is_sacch) {
        gsm_ms_lapdm_transmit_sacch(ms, frame, length);
        return true;
    }
    if (gsm_ms_lapdm_transmit_dcch(ms, frame, length))
        return true;
    gsm_ms_lapdm_put_frame(frame, length, GSM_MS_LAPDM_SAPI_0, true, LAPDM_UI, NULL, 0, false);
    return false;
}
