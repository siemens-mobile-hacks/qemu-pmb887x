/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/gsm/gsm-fr.h"
#include "hw/gsm/gsm-network.h"

#define GSM_TSC_COUNT 8
#define GSM_BURST_DATA_BITS 116
#define GSM_XCCH_BLOCK_BYTES 23
#define GSM_XCCH_BLOCK_BURSTS 4
/* 45.003 5.1.4: CS-4 carries 431 bits, an RLC/MAC block of 53 octets and 7 spare bits. */
#define GSM_PDTCH_BLOCK_BYTES_MAX 54
/* 45.003 3.1 and 4.2: a speech frame or a FACCH block is spread over eight bursts. */
#define GSM_TCH_BLOCK_BURSTS 8
#define GSM_RACH_CODED_BITS 36
#define GSM_CONTROL_MULTIFRAME_FRAMES 51U
#define GSM_TRAFFIC_MULTIFRAME_FRAMES 26U
#define GSM_PACKET_MULTIFRAME_FRAMES 52U
#define GSM_SCH_FCCH_PERIOD 10U
#define GSM_BSIC_MAX 0x3F
/* 44.018 10.5.2.16 and 44.060 11: the padding octet, whose bits are the L of CSN.1 L/H. */
#define GSM_MACBLOCK_PADDING 0x2B

typedef struct GSMBitWriter GSMBitWriter;
typedef struct GSMBitReader GSMBitReader;
typedef enum GSMTchBlock GSMTchBlock;

/* A CSN.1 bit string being written, MSB first; the buffer must hold every bit written. */
struct GSMBitWriter {
    uint8_t *data;
    size_t position;
};

/**
 * GSMBitReader: a CSN.1 bit string being read, MSB first.
 * @size: its length in bits; reading past it gives zeros and sets @is_overrun.
 */
struct GSMBitReader {
    const uint8_t *data;
    size_t size;
    size_t position;
    bool is_overrun;
};

/* What eight bursts of a full rate traffic channel carry. */
enum GSMTchBlock {
    GSM_TCH_BLOCK_BAD,
    GSM_TCH_BLOCK_SPEECH,
    GSM_TCH_BLOCK_FACCH,
};

/**
 * gsm_bit_writer_put: write the @count low bits of @value, the most significant first.
 */
void gsm_bit_writer_put(GSMBitWriter *writer, uint32_t value, uint32_t count);

/**
 * gsm_bit_writer_put_lh: write CSN.1 H when @high, otherwise L: the bit that differs from the padding octet in
 * that position, or the one that equals it.
 */
void gsm_bit_writer_put_lh(GSMBitWriter *writer, bool high);

/**
 * gsm_bit_writer_pad: fill the string up to @bytes octets with the padding octet GSM_MACBLOCK_PADDING.
 */
void gsm_bit_writer_pad(GSMBitWriter *writer, size_t bytes);

/**
 * gsm_bit_reader_get: read @count bits, the first one most significant.
 */
uint32_t gsm_bit_reader_get(GSMBitReader *reader, uint32_t count);

/**
 * gsm_bit_reader_get_lh: read one CSN.1 L/H bit; true for H.
 */
bool gsm_bit_reader_get_lh(GSMBitReader *reader);

/**
 * gsm_normal_burst: fill @burst with a normal burst of training sequence @tsc
 * carrying the @data bits of 45.003 burst mapping: 57 bits, the two stealing
 * flags, 57 bits.
 */
void gsm_normal_burst(GSMBurst *burst, uint8_t tsc, const uint8_t data[GSM_BURST_DATA_BITS]);

/**
 * gsm_dummy_burst: fill @burst with the 45.002 dummy burst.
 */
void gsm_dummy_burst(GSMBurst *burst);

/**
 * gsm_xcch_encode: code the 23-byte L2 block @block like an xCCH or CS-1 PDTCH
 * block (45.003 4.1) into the data bits of four bursts.
 */
void gsm_xcch_encode(
    const uint8_t block[GSM_XCCH_BLOCK_BYTES],
    uint8_t data[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS]
);

/**
 * gsm_xcch_decode: decode the soft data bits of four bursts of an xCCH or CS-1
 * PDTCH block into @block; return false when the parity check fails.
 */
bool gsm_xcch_decode(
    const uint8_t soft_bits[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    uint8_t block[GSM_XCCH_BLOCK_BYTES]
);

/**
 * gsm_pdtch_encode: code an RLC/MAC block of @length octets (23, 33, 39 or 53, 44.060 10.2) like a PDTCH block of
 * CS-1 to CS-4 (45.003 5.1) into the data bits of four bursts. The spare bits of CS-2 to CS-4 are in the octet after
 * the block.
 */
void gsm_pdtch_encode(
    const uint8_t *block,
    size_t length,
    uint8_t data[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS]
);

/**
 * gsm_pdtch_decode: decode a PDTCH block of CS-1 to CS-4 (45.003 5.1), the coding scheme told by the stealing
 * flags; returns the octets of its RLC/MAC block (23, 33, 39 or 53, 44.060 10.2), 0 when the parity fails.
 */
size_t gsm_pdtch_decode(
    const uint8_t soft_bits[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS],
    uint8_t block[GSM_PDTCH_BLOCK_BYTES_MAX]
);

/**
 * gsm_tch_fs_encode: code the speech frame @frame (45.003 3.1) into the data bits of eight bursts: the even bits of
 * the first four and the odd bits of the last four, each with its stealing flag. The other bits are left alone, they
 * belong to the blocks before and after.
 */
void gsm_tch_fs_encode(const GSMFrFrame *frame, uint8_t data[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS]);

/**
 * gsm_facch_encode: code the 23-byte L2 block @block as a FACCH/F block (45.003 4.2) into the same bits as
 * gsm_tch_fs_encode.
 */
void gsm_facch_encode(
    const uint8_t block[GSM_XCCH_BLOCK_BYTES],
    uint8_t data[GSM_TCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS]
);

/**
 * gsm_tch_decode: decode the soft data bits of eight bursts of a full rate traffic channel; the stealing flags tell
 * a speech frame, stored in @frame, from a FACCH block, stored in @block.
 */
GSMTchBlock gsm_tch_decode(
    const uint8_t *const soft_bits[GSM_TCH_BLOCK_BURSTS],
    GSMFrFrame *frame,
    uint8_t block[GSM_XCCH_BLOCK_BYTES]
);

/**
 * gsm_rach_decode: decode the 36 soft coded bits of an access burst sent to a
 * cell with @bsic into the 8-bit random access reference @ra; return false
 * when the parity check fails.
 */
bool gsm_rach_decode(const uint8_t soft_bits[GSM_RACH_CODED_BITS], uint8_t bsic, uint8_t *ra);

/**
 * gsm_uplink_find_normal_burst: store in @start the position in @burst where a
 * normal burst of training sequence @tsc begins; return false if there is none.
 */
bool gsm_uplink_find_normal_burst(const GSMUplinkBurst *burst, uint8_t tsc, size_t *start);

/**
 * gsm_uplink_find_access_burst: store in @start the position in @burst where an
 * access burst begins; return false if there is none.
 */
bool gsm_uplink_find_access_burst(const GSMUplinkBurst *burst, size_t *start);

/**
 * gsm_uplink_normal_burst_data: store the soft data bits of the normal burst
 * that begins at @start in @burst.
 */
void gsm_uplink_normal_burst_data(const GSMUplinkBurst *burst, size_t start, uint8_t data[GSM_BURST_DATA_BITS]);

/**
 * gsm_uplink_access_burst_data: store the soft coded bits of the access burst
 * that begins at @start in @burst.
 */
void gsm_uplink_access_burst_data(const GSMUplinkBurst *burst, size_t start, uint8_t data[GSM_RACH_CODED_BITS]);

/**
 * gsm_frame_number_to_count: the 22-bit COUNT T1 || T3 || T2 of 43.020 for
 * frame @frame_number, the input of A5 and of the RACH starting time.
 */
uint32_t gsm_frame_number_to_count(uint32_t frame_number);

/**
 * gsm_sch_information: return the 25 information bits of the SCH burst of a cell with @bsic in frame @frame_number,
 * the least significant bit of the first octet in bit 0 (44.018 9.1.30).
 */
uint32_t gsm_sch_information(uint8_t bsic, uint32_t frame_number);

/**
 * gsm_sch_burst: fill @burst with the synchronization burst of a cell with
 * @bsic in frame @frame_number (45.003 4.7, 44.018 9.1.30).
 */
void gsm_sch_burst(GSMBurst *burst, uint8_t bsic, uint32_t frame_number);

/**
 * gsm_sch_decode: decode the synchronization burst @burst into the @bsic of
 * its cell and its @frame_number; return false when the parity check fails.
 */
bool gsm_sch_decode(const GSMBurst *burst, uint8_t *bsic, uint32_t *frame_number);

/**
 * gsm_burst_data: store the data bits of the normal burst @burst, with the
 * stealing flags, as soft bits for gsm_xcch_decode and gsm_pdtch_decode.
 */
void gsm_burst_data(const GSMBurst *burst, uint8_t data[GSM_BURST_DATA_BITS]);

/**
 * gsm_rach_encode: code the 8-bit random access reference @ra for a cell
 * with @bsic into the 36 coded bits of an access burst (45.003 4.6).
 */
void gsm_rach_encode(uint8_t ra, uint8_t bsic, uint8_t coded[GSM_RACH_CODED_BITS]);

/**
 * gsm_rach_extended_encode: code the 11-bit message @ra for a cell with @bsic
 * into the 36 coded bits of an access burst (45.003 5.3.2). The upper 8 bits
 * of @ra are the first octet of the message, the lower 3 bits the second.
 */
void gsm_rach_extended_encode(uint16_t ra, uint8_t bsic, uint8_t coded[GSM_RACH_CODED_BITS]);

/**
 * gsm_uplink_normal_burst: fill @uplink with the normal burst @burst sent
 * @timing_advance symbols before the start of the timeslot.
 */
void gsm_uplink_normal_burst(GSMUplinkBurst *uplink, const GSMBurst *burst, uint8_t timing_advance);

/**
 * gsm_uplink_access_burst: fill @uplink with the access burst carrying the
 * 36 coded bits @coded (45.002 5.2.7), sent at the start of the timeslot.
 */
void gsm_uplink_access_burst(GSMUplinkBurst *uplink, const uint8_t coded[GSM_RACH_CODED_BITS]);
