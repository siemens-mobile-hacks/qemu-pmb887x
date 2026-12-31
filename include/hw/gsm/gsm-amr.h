/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/gsm/gsm-tch.h"

/* 45.009: a call uses up to four of the codec modes, its active codec set. */
#define GSM_AMR_SET_MODES 4
#define GSM_AMR_MODES 8
/* The half rate channel has the codec modes up to 7.95 kbit/s. */
#define GSM_AMR_HS_MODES 6
#define GSM_AMR_FRAME_BITS_MAX 244
#define GSM_AMR_MESSAGE_BITS 35

typedef enum GSMAmrFrameType GSMAmrFrameType;
typedef struct GSMAmrFrame GSMAmrFrame;

/**
 * GSMAmrFrameType: the frames of TCH/AFS (45.003 3.9) and of TCH/AHS (45.003 3.10).
 * @GSM_AMR_SID_FIRST: SID_FIRST of TCH/AFS, SID_FIRST_P1 of TCH/AHS.
 * @GSM_AMR_RATSCCH: RATSCCH of TCH/AFS, RATSCCH_MARKER of TCH/AHS, which has no message.
 *
 * GSM_AMR_SID_FIRST_P2, GSM_AMR_SID_FIRST_INHIBIT, GSM_AMR_SID_UPDATE_INHIBIT and GSM_AMR_RATSCCH_DATA are only for
 * TCH/AHS.
 */
enum GSMAmrFrameType {
    GSM_AMR_SPEECH,
    GSM_AMR_SID_FIRST,
    GSM_AMR_SID_FIRST_P2,
    GSM_AMR_SID_FIRST_INHIBIT,
    GSM_AMR_SID_UPDATE,
    GSM_AMR_SID_UPDATE_INHIBIT,
    GSM_AMR_ONSET,
    GSM_AMR_RATSCCH,
    GSM_AMR_RATSCCH_DATA,
};

/**
 * GSMAmrFrame: a frame of an adaptive multi rate channel.
 * @mode: the codec mode of a speech frame, 0 for 4.75 kbit/s to 7 for 12.2 kbit/s.
 * @is_indication: whether the in-band data of a frame that has only one value is the mode indication. Otherwise it is
 * the mode command, or the mode request of the uplink. They alternate from frame to frame (45.009 3.2.1).
 * @mode_indication, @mode_command: the in-band data, an index in the active codec set.
 * @bits: the bits s(1), s(2) and so on of a speech frame, or the bits d(0) to d(34) of a SID_UPDATE or RATSCCH message.
 */
struct GSMAmrFrame {
    GSMAmrFrameType type;
    uint8_t mode;
    bool is_indication;
    uint8_t mode_indication;
    uint8_t mode_command;
    uint8_t bits[GSM_AMR_FRAME_BITS_MAX];
};

/**
 * gsm_amr_get_mode_bits: the number of bits in a speech frame of the codec mode @mode.
 */
size_t gsm_amr_get_mode_bits(uint8_t mode);

/**
 * gsm_amr_get_bit_order: the bits of a speech frame of the codec mode @mode by their importance, as indices from 0 for
 * s(1). RFC 4867 stores and 45.003 codes them in this order.
 */
const uint8_t *gsm_amr_get_bit_order(uint8_t mode);

/**
 * gsm_tch_afs_encode: code a frame for TCH/AFS. SID_FIRST, SID_UPDATE and ONSET take only the first four bursts. ONSET
 * is for the bursts of the speech frame that follows it.
 */
void gsm_tch_afs_encode(const GSMAmrFrame *frame, uint8_t data[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS]);

/**
 * gsm_tch_afs_decode: decode a frame of TCH/AFS; return false when its parity check fails.
 * @modes: the active codec set.
 * @frame: the previous frame, except for @is_indication, which the caller sets for the new one. The in-band data that
 * the new frame does not have stays as it was.
 */
bool gsm_tch_afs_decode(
    const uint8_t soft_bits[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    const uint8_t modes[GSM_AMR_SET_MODES],
    GSMAmrFrame *frame
);

/**
 * gsm_tch_ahs_encode: code a frame for TCH/AHS. The codec mode of a speech frame must be below GSM_AMR_HS_MODES. ONSET
 * and the INHIBIT frames take only the first two bursts, those of the speech frame that follows them, and SID_FIRST_P2
 * only the first two of its own.
 */
void gsm_tch_ahs_encode(const GSMAmrFrame *frame, uint8_t data[GSM_TCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS]);

/**
 * gsm_tch_ahs_decode: the same as gsm_tch_afs_decode for a frame of TCH/AHS. An INHIBIT frame is found in the bursts of
 * the frame that it inhibits.
 */
bool gsm_tch_ahs_decode(
    const uint8_t soft_bits[GSM_TCH_HS_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    const uint8_t modes[GSM_AMR_SET_MODES],
    GSMAmrFrame *frame
);
