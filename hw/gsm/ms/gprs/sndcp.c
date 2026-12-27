/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/ms/ms.h"

/* 44.065 7.2: the SN-UNITDATA PDU header; the first segment adds the compression octet. */
#define SNDCP_F 0x40
#define SNDCP_T 0x20
#define SNDCP_M 0x10
#define SNDCP_NSAPI_MASK 0x0F
#define SNDCP_NPDU_MASK 0x0FFF
#define SNDCP_NPDU_HIGH_SHIFT 8
#define SNDCP_NPDU_HIGH_MASK 0x0F
#define SNDCP_SEGMENT_SHIFT 4
#define SNDCP_NO_COMPRESSION 0x00
#define SNDCP_FIRST_HEADER_BYTES 4
#define SNDCP_NEXT_HEADER_BYTES 3

void gsm_ms_sndcp_reset(GSMMs *ms) {
    memset(ms->sndcp.npdu, 0, sizeof(ms->sndcp.npdu));
    ms->sndcp.length = 0;
}

/*
 * 44.065 6.7.2: a packet longer than N201-U goes in several segments of one N-PDU number; it goes only when the
 * queue of RLC takes all of them.
 */
bool gsm_ms_gprs_send(GSMMs *ms, uint8_t nsapi, const uint8_t *packet, size_t length) {
    const GSMMsPdpContext *context = gsm_ms_sm_find_context(ms, nsapi);
    uint8_t segment = 0;
    size_t offset = 0;

    if (!context || context->state != GSM_MS_PDP_ACTIVE)
        return false;
    if (length == 0 || length > GSM_MS_SNDCP_NPDU_MAX)
        return false;
    size_t n201 = ms->llc.n201_u[context->llc_sapi];
    size_t first_space = n201 - SNDCP_FIRST_HEADER_BYTES;
    size_t next_space = n201 - SNDCP_NEXT_HEADER_BYTES;
    size_t segments = length <= first_space ? 1 : 1 + DIV_ROUND_UP(length - first_space, next_space);
    if (segments > GSM_MS_RLCMAC_QUEUE - ms->rlcmac.queued)
        return false;

    uint16_t npdu = ms->sndcp.npdu[nsapi];
    ms->sndcp.npdu[nsapi] = (npdu + 1) & SNDCP_NPDU_MASK;
    while (offset < length) {
        uint8_t pdu[GSM_MS_LLC_N201_U];
        bool is_first = offset == 0;
        size_t header = is_first ? SNDCP_FIRST_HEADER_BYTES : SNDCP_NEXT_HEADER_BYTES;
        size_t chunk = MIN(length - offset, n201 - header);
        bool is_more = offset + chunk < length;
        size_t position = 0;

        pdu[position++] = (is_first ? SNDCP_F : 0) | SNDCP_T | (is_more ? SNDCP_M : 0) | nsapi;
        if (is_first)
            pdu[position++] = SNDCP_NO_COMPRESSION;
        pdu[position++] = (segment << SNDCP_SEGMENT_SHIFT) | (npdu >> SNDCP_NPDU_HIGH_SHIFT);
        pdu[position++] = npdu & 0xFF;
        memcpy(&pdu[position], &packet[offset], chunk);
        if (!gsm_ms_llc_send(ms, context->llc_sapi, pdu, position + chunk, true))
            return false;
        offset += chunk;
        segment++;
    }
    return true;
}

/*
 * 44.065 6.7.3: the segments of an SN-UNITDATA N-PDU come in order, the first with F and the compression octet,
 * the last with M 0; a segment out of order, of another N-PDU, or a compressed N-PDU is dropped.
 */
void gsm_ms_sndcp_handle_pdu(GSMMs *ms, uint8_t sapi, const uint8_t *pdu, size_t length) {
    GSMMsSndcp *sndcp = &ms->sndcp;

    if (length == 0 || !(pdu[0] & SNDCP_T))
        return;
    bool is_first = pdu[0] & SNDCP_F;
    size_t header = is_first ? SNDCP_FIRST_HEADER_BYTES : SNDCP_NEXT_HEADER_BYTES;
    uint8_t nsapi = pdu[0] & SNDCP_NSAPI_MASK;
    const GSMMsPdpContext *context = gsm_ms_sm_find_context(ms, nsapi);
    if (length < header || !context || context->state != GSM_MS_PDP_ACTIVE || context->llc_sapi != sapi)
        return;
    const uint8_t *numbers = &pdu[header - 2];
    uint8_t segment = numbers[0] >> SNDCP_SEGMENT_SHIFT;
    uint16_t npdu = ((numbers[0] & SNDCP_NPDU_HIGH_MASK) << SNDCP_NPDU_HIGH_SHIFT) | numbers[1];
    if (is_first) {
        sndcp->length = 0;
        if (pdu[1] != SNDCP_NO_COMPRESSION || segment != 0)
            return;
        sndcp->receive_nsapi = nsapi;
        sndcp->receive_npdu = npdu;
        sndcp->next_segment = 0;
    } else {
        bool is_next = sndcp->length && nsapi == sndcp->receive_nsapi && npdu == sndcp->receive_npdu &&
            segment == sndcp->next_segment;
        if (!is_next) {
            sndcp->length = 0;
            return;
        }
    }
    if (sndcp->length + length - header > sizeof(sndcp->packet)) {
        sndcp->length = 0;
        return;
    }
    sndcp->next_segment++;
    memcpy(&sndcp->packet[sndcp->length], &pdu[header], length - header);
    sndcp->length += length - header;
    if (pdu[0] & SNDCP_M)
        return;
    ms->ops->gprs_received(ms->opaque, nsapi, sndcp->packet, sndcp->length);
    sndcp->length = 0;
}
