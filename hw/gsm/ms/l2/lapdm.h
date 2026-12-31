/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

typedef struct GSMMs GSMMs;
typedef struct GSMMsLapdm GSMMsLapdm;
typedef struct GSMMsLapdmLink GSMMsLapdmLink;
typedef enum GSMMsLapdmSapi GSMMsLapdmSapi;
typedef enum GSMMsLapdmState GSMMsLapdmState;

/* 44.006 8.8.5: the largest L3 message in acknowledged mode. */
#define GSM_MS_LAPDM_MESSAGE_MAX 251
#define GSM_MS_LAPDM_SAPIS 2
#define GSM_MS_LAPDM_QUEUE 4

typedef struct GSMMsLapdmMessage GSMMsLapdmMessage;

struct GSMMsLapdmMessage {
    uint8_t data[GSM_MS_LAPDM_MESSAGE_MAX];
    size_t length;
};

/* 44.006 6.3.3: SAPI 0 carries RR, MM and CC, SAPI 3 short messages. */
enum GSMMsLapdmSapi {
    GSM_MS_LAPDM_SAPI_0 = 0,
    GSM_MS_LAPDM_SAPI_3 = 3,
};

enum GSMMsLapdmState {
    GSM_MS_LAPDM_RELEASED,
    GSM_MS_LAPDM_ESTABLISHING,
    GSM_MS_LAPDM_ESTABLISHED,
    GSM_MS_LAPDM_RELEASING,
};

/*
 * GSMMsLapdmLink: one data link on the DCCH in multiple frame operation with window 1.
 * @send: the L3 message going out in I frames; @sent is how much of it was acknowledged.
 * @queue: the messages waiting for @send to be acknowledged, @queued of them.
 * @segment: the length of the I frame waiting for acknowledgement, 0 when none waits.
 * @sent_frame: the network frame the last command went out, for T200; @is_command_sent tells SABM or DISC went out.
 * @is_peer_busy: the network sent RNR, so no new I frame goes out.
 * @needs_retransmission: REJ asked for the unacknowledged I frame.
 * @needs_final: the RR response answers a poll and carries F.
 * @receive: the segments of the message being received.
 */
struct GSMMsLapdmLink {
    GSMMsLapdmState state;
    uint8_t vs;
    uint8_t vr;
    uint8_t send[GSM_MS_LAPDM_MESSAGE_MAX];
    size_t send_length;
    size_t sent;
    GSMMsLapdmMessage queue[GSM_MS_LAPDM_QUEUE];
    size_t queued;
    size_t segment;
    uint32_t sent_frame;
    bool is_command_sent;
    uint32_t retransmissions;
    bool is_peer_busy;
    bool needs_retransmission;
    bool needs_command;
    bool needs_ack;
    bool needs_final;
    bool needs_ua;
    bool needs_dm;
    uint8_t receive[GSM_MS_LAPDM_MESSAGE_MAX];
    size_t receive_length;
};

/*
 * GSMMsLapdm:
 * @sends_sapi3: the turn of SAPI 3 on the DCCH that both links share.
 * @is_report_due: the last SACCH block carried a SAPI 3 frame instead of a measurement report.
 */
struct GSMMsLapdm {
    GSMMsLapdmLink links[GSM_MS_LAPDM_SAPIS];
    bool sends_sapi3;
    bool is_report_due;
};

void gsm_ms_lapdm_reset(GSMMs *ms);
void gsm_ms_lapdm_establish(GSMMs *ms, GSMMsLapdmSapi sapi, const uint8_t *message, size_t length);
void gsm_ms_lapdm_reestablish(GSMMs *ms);
void gsm_ms_lapdm_send(GSMMs *ms, GSMMsLapdmSapi sapi, const uint8_t *message, size_t length);
void gsm_ms_lapdm_release(GSMMs *ms, GSMMsLapdmSapi sapi);
bool gsm_ms_lapdm_is_established(GSMMs *ms, GSMMsLapdmSapi sapi);

void gsm_ms_lapdm_receive(GSMMs *ms, bool is_sacch, const uint8_t *frame, size_t length);
void gsm_ms_lapdm_transmit(GSMMs *ms, bool is_sacch, uint8_t *frame, size_t length);
