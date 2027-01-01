/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

/* 44.006 8.8.3 and 8.8.5: the information field on SDCCH and FACCH and the largest L3 message. */
#define GSM_LAPDM_N201 20
#define GSM_LAPDM_MESSAGE_MAX 251
#define GSM_LAPDM_HEADER_BYTES 3
#define GSM_LAPDM_SAPIS 2
#define GSM_LAPDM_QUEUE 8

typedef enum GSMLapdmRole GSMLapdmRole;
typedef enum GSMLapdmChannel GSMLapdmChannel;
typedef enum GSMLapdmSapi GSMLapdmSapi;
typedef enum GSMLapdmState GSMLapdmState;
typedef struct GSMLapdmMessage GSMLapdmMessage;
typedef struct GSMLapdmLink GSMLapdmLink;
typedef struct GSMLapdmOps GSMLapdmOps;
typedef struct GSMLapdm GSMLapdm;

enum GSMLapdmRole {
    GSM_LAPDM_MOBILE,
    GSM_LAPDM_NETWORK,
};

/* The main DCCH; next to a TCH/F SAPI 3 goes on SACCH instead. */
enum GSMLapdmChannel {
    GSM_LAPDM_SDCCH,
    GSM_LAPDM_FACCH_F,
};

/* 44.006 6.3.3: SAPI 0 carries RR, MM and CC, SAPI 3 short messages. */
enum GSMLapdmSapi {
    GSM_LAPDM_SAPI_0 = 0,
    GSM_LAPDM_SAPI_3 = 3,
};

enum GSMLapdmState {
    GSM_LAPDM_IDLE,
    GSM_LAPDM_ESTABLISHING,
    GSM_LAPDM_ESTABLISHED,
    GSM_LAPDM_RELEASING,
};

struct GSMLapdmMessage {
    uint8_t data[GSM_LAPDM_MESSAGE_MAX];
    size_t length;
};

/**
 * GSMLapdmLink: one data link in multiple frame operation with window 1 (44.006 9).
 * @contention: the L3 message of the SABM for contention resolution; in the network it stays until the first I or
 * supervisory frame, while @is_contention_open.
 * @queue: the @queued messages to send; @sent octets of the first one are acknowledged.
 * @segment: the length of the I frame waiting for acknowledgement, 0 when none waits.
 * @t200_start: the frame that started T200.
 * @is_sequence_error: an I frame out of sequence came; @is_reject_due until REJ reports it.
 * @response: the UA or DM response to send, with its F bit; 0 when none is due.
 * @receive: the segments of the message being received.
 */
struct GSMLapdmLink {
    GSMLapdmState state;
    uint8_t vs;
    uint8_t va;
    uint8_t vr;
    uint8_t contention[GSM_LAPDM_N201];
    size_t contention_length;
    bool is_contention_open;
    GSMLapdmMessage queue[GSM_LAPDM_QUEUE];
    size_t queued;
    size_t sent;
    size_t segment;
    bool is_t200_running;
    uint32_t t200_start;
    bool is_timer_recovery;
    uint32_t retransmissions;
    bool is_sequence_error;
    bool is_reject_due;
    bool is_ack_due;
    bool is_final_due;
    uint8_t response;
    GSMLapdmMessage receive;
};

/**
 * GSMLapdmOps: what the links report to L3. A callback may reset the links or change the channel.
 * @established: the link of @sapi is up; @message is the one the SABM of the mobile carried, @length 0 without it.
 * @received: an L3 message came in I frames or a UI frame.
 * @released: the peer or both sides released the link.
 * @failed: the link failed and is idle; its unacknowledged messages wait for gsm_lapdm_reestablish().
 */
struct GSMLapdmOps {
    void (*established)(GSMLapdm *lapdm, GSMLapdmSapi sapi, const uint8_t *message, size_t length);
    void (*received)(GSMLapdm *lapdm, GSMLapdmSapi sapi, const uint8_t *message, size_t length);
    void (*released)(GSMLapdm *lapdm, GSMLapdmSapi sapi);
    void (*failed)(GSMLapdm *lapdm, GSMLapdmSapi sapi);
};

/**
 * GSMLapdm: the data links of one dedicated channel (3GPP TS 44.006), of the mobile or of the network.
 */
struct GSMLapdm {
    GSMLapdmRole role;
    const GSMLapdmOps *ops;
    GSMLapdmChannel channel;
    GSMLapdmLink links[GSM_LAPDM_SAPIS];
};

void gsm_lapdm_init(GSMLapdm *lapdm, GSMLapdmRole role, const GSMLapdmOps *ops);

/**
 * gsm_lapdm_reset: all links are idle on a new @channel; nothing is reported.
 */
void gsm_lapdm_reset(GSMLapdm *lapdm, GSMLapdmChannel channel);

/**
 * gsm_lapdm_establish: send SABM. On SAPI 0 of the mobile @message resolves the contention, @length is 0 otherwise.
 */
void gsm_lapdm_establish(GSMLapdm *lapdm, GSMLapdmSapi sapi, const uint8_t *message, size_t length);

/**
 * gsm_lapdm_reestablish: 44.006 8.4.3, for the mobile: send SABM on the new @channel; the messages the network has not
 * acknowledged wait for SAPI 0, and SAPI 3 is reported as failed when it was in use.
 */
void gsm_lapdm_reestablish(GSMLapdm *lapdm, GSMLapdmChannel channel);

/**
 * gsm_lapdm_send: queue @message for I frames; returns false without a link or when the queue is full.
 */
bool gsm_lapdm_send(GSMLapdm *lapdm, GSMLapdmSapi sapi, const uint8_t *message, size_t length);

/**
 * gsm_lapdm_release: send DISC, dropping the queued messages.
 */
void gsm_lapdm_release(GSMLapdm *lapdm, GSMLapdmSapi sapi);

bool gsm_lapdm_is_established(const GSMLapdm *lapdm, GSMLapdmSapi sapi);

/**
 * gsm_lapdm_is_sending: the peer has not acknowledged all messages of @sapi yet.
 */
bool gsm_lapdm_is_sending(const GSMLapdm *lapdm, GSMLapdmSapi sapi);

/**
 * gsm_lapdm_receive: handle the frame of @length octets in @data, with a length indicator, from the DCCH or SACCH.
 */
void gsm_lapdm_receive(GSMLapdm *lapdm, const uint8_t *data, size_t length);

/**
 * gsm_lapdm_transmit_dcch: fill @frame for the DCCH block that starts in TDMA frame @frame_number; returns false for a
 * fill frame, whose place speech may take.
 */
bool gsm_lapdm_transmit_dcch(GSMLapdm *lapdm, uint32_t frame_number, uint8_t *frame, size_t length);

/**
 * gsm_lapdm_transmit_sacch: fill @frame for the SACCH block that starts in TDMA frame @frame_number; returns false
 * and leaves it alone when no frame of SAPI 3 is due.
 */
bool gsm_lapdm_transmit_sacch(GSMLapdm *lapdm, uint32_t frame_number, uint8_t *frame, size_t length);

/**
 * gsm_lapdm_put_unit_data: fill @frame with a UI command on SAPI 0 carrying @info.
 */
void gsm_lapdm_put_unit_data(
    const GSMLapdm *lapdm,
    uint8_t *frame,
    size_t length,
    const uint8_t *info,
    size_t info_length
);
