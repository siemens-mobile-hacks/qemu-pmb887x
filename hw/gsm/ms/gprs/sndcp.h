/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

typedef struct GSMMs GSMMs;
typedef struct GSMMsSndcp GSMMsSndcp;

/* 44.065 6.7: the largest N-PDU, an IP packet of 1500 octets with room for the header of a tunnel. */
#define GSM_MS_SNDCP_NPDU_MAX 1520
/* 44.065 7.2: NSAPI 0 to 15. */
#define GSM_MS_SNDCP_NSAPIS 16

/*
 * GSMMsSndcp: SNDCP in unacknowledged mode without compression.
 * @npdu: the N-PDU number of the next packet sent on each NSAPI.
 * @packet: the downlink N-PDU @receive_npdu of @receive_nsapi being reassembled, @length octets of it so far; the
 * next segment it takes is @next_segment, none while @length is 0.
 */
struct GSMMsSndcp {
    uint16_t npdu[GSM_MS_SNDCP_NSAPIS];
    uint8_t receive_nsapi;
    uint16_t receive_npdu;
    uint8_t next_segment;
    uint8_t packet[GSM_MS_SNDCP_NPDU_MAX];
    size_t length;
};

void gsm_ms_sndcp_reset(GSMMs *ms);
void gsm_ms_sndcp_handle_pdu(GSMMs *ms, uint8_t sapi, const uint8_t *pdu, size_t length);
