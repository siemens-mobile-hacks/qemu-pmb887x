/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qapi/qapi-types-qom.h"
#include "qom/object.h"
#include "net/net.h"
#include "qemu/timer.h"
#include "hw/gsm/a5.h"
#include "hw/gsm/gsm-channels.h"
#include "hw/gsm/gsm-coding.h"
#include "hw/gsm/gsm-network.h"
#include "hw/gsm/gsm48.h"
#include "hw/gsm/lapdm.h"
#include "hw/smartcard/gsm-test-algorithm.h"

#define TYPE_GSM_BTS "gsm-bts"
OBJECT_DECLARE_SIMPLE_TYPE(GSMBts, GSM_BTS)

#define GSM_BTS_BSIC 0
#define GSM_BTS_RAC 0
#define GSM_BTS_TSC 0
#define GSM_BTS_PDCH_TIMESLOT 7
#define GSM_BTS_SDCCH8_TIMESLOT 1
#define GSM_BTS_CCCH_TIMESLOTS_MAX 4
#define GSM_CCCH_QUEUE_SIZE 8
#define GSM_BTS_IMSI_DIGITS_MAX 15
#define GSM_BTS_CONNECTIONS_MAX GSM_SDCCH8_SUBCHANNELS
#define GSM_CHANNEL_DESCRIPTION_BYTES 3
#define GSM_IA_REST_OCTETS_BYTES 11
#define CSN_ABSENT 0
#define CSN_PRESENT 1

#define GSMTAP_CHANNEL_BCCH 0x01
#define GSMTAP_CHANNEL_CCCH 0x02
#define GSMTAP_CHANNEL_RACH 0x03
#define GSMTAP_CHANNEL_SDCCH4 0x07
#define GSMTAP_CHANNEL_SDCCH8 0x08
#define GSMTAP_CHANNEL_PACCH 0x0B
#define GSMTAP_CHANNEL_PDTCH 0x0D
#define GSMTAP_CHANNEL_ACCH 0x80

typedef enum GSMBtsConnectionState GSMBtsConnectionState;
typedef enum GSMBtsCipherState GSMBtsCipherState;
typedef enum GSMBtsMmProcedure GSMBtsMmProcedure;
typedef struct GSMImmediateAssignment GSMImmediateAssignment;
typedef struct GSMBtsDownlinkBlock GSMBtsDownlinkBlock;
typedef struct GSMBtsUplinkBlock GSMBtsUplinkBlock;
typedef struct GSMSystemInformationHeader GSMSystemInformationHeader;
typedef struct GSMBtsConnection GSMBtsConnection;
typedef struct GSMBtsSubscriber GSMBtsSubscriber;
typedef struct GSMBtsGprs GSMBtsGprs;

struct QEMU_PACKED GSMSystemInformationHeader {
    uint8_t l2_pseudo_length;
    uint8_t protocol_discriminator;
    uint8_t message_type;
};

struct QEMU_PACKED GSMImmediateAssignment {
    uint8_t l2_pseudo_length;
    uint8_t protocol_discriminator;
    uint8_t message_type;
    uint8_t mode;
    uint8_t channel_description[GSM_CHANNEL_DESCRIPTION_BYTES];
    uint8_t request_reference_ra;
    uint8_t request_reference_time[2];
    uint8_t timing_advance;
    uint8_t mobile_allocation_length;
    uint8_t rest_octets[GSM_IA_REST_OCTETS_BYTES];
};

_Static_assert(sizeof(GSMImmediateAssignment) == GSM_XCCH_BLOCK_BYTES, "Immediate Assignment layout");

/*
 * 44.018 3.4.7: the cell deciphers from the CIPHERING MODE COMMAND on, COMMANDED until it goes out, and ciphers once a
 * frame came in the new mode.
 */
enum GSMBtsCipherState {
    GSM_BTS_NOT_CIPHERED,
    GSM_BTS_CIPHER_COMMANDED,
    GSM_BTS_CIPHER_RECEIVING,
    GSM_BTS_CIPHERED,
};

/*
 * GSMBtsDownlinkBlock: the block that started in @frame_number on a timeslot; without @has_data its channel is not
 * active and dummy bursts go out. @is_ciphered: A5 of its connection covers the block.
 */
struct GSMBtsDownlinkBlock {
    uint32_t frame_number;
    bool valid;
    bool has_data;
    bool is_ciphered;
    uint8_t data[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];
};

struct GSMBtsUplinkBlock {
    uint32_t frame_number;
    bool is_ciphered;
    uint8_t soft_bits[GSM_XCCH_BLOCK_BURSTS][GSM_BURST_DATA_BITS];
};

/*
 * 44.018 3.3.1, 3.4.13 and 11.1.2: the life of a dedicated channel on the network side. The timer of a connection is
 * T3101 while ASSIGNED, the radio link timeout while ACTIVE, T3109 while RELEASING and T3111 while DISCONNECTED.
 */
enum GSMBtsConnectionState {
    GSM_BTS_CONNECTION_FREE,
    GSM_BTS_CONNECTION_ASSIGNED,
    GSM_BTS_CONNECTION_ACTIVE,
    GSM_BTS_CONNECTION_RELEASING,
    GSM_BTS_CONNECTION_DISCONNECTED,
};

/* The step of a location update that waits for the mobile, under a network timer. */
enum GSMBtsMmProcedure {
    GSM_BTS_MM_NONE,
    GSM_BTS_MM_IDENTIFICATION,
    GSM_BTS_MM_AUTHENTICATION,
    GSM_BTS_MM_CLASSMARK,
    GSM_BTS_MM_CIPHERING,
    GSM_BTS_MM_TMSI_REALLOCATION,
};

/*
 * GSMBtsSubscriber: the mobile registered in the cell, with an empty @imsi when there is none.
 * @new_tmsi: the TMSI sent last; it becomes @tmsi once the mobile confirms it.
 */
struct GSMBtsSubscriber {
    char imsi[GSM_BTS_IMSI_DIGITS_MAX + 1];
    uint32_t tmsi;
    uint32_t new_tmsi;
};

/*
 * GSMBtsConnection: the RR connection on one SDCCH subchannel.
 * @sends_si6: the next SACCH block carries SI6 instead of SI5.
 * @cipher: the A5 algorithm of the connection under @kc, unless @cipher_state is GSM_BTS_NOT_CIPHERED.
 * @imsi: the mobile that updates its location; it becomes the subscriber when the cell accepts it.
 * @classmark: Mobile Station Classmark 2 (24.008 10.5.1.6); Classmark 1 is its first octet.
 * @sres: the response the cell expects to its challenge.
 */
struct GSMBtsConnection {
    GSMBts *bts;
    uint8_t subchannel;
    GSMBtsConnectionState state;
    QEMUTimer *timer;
    GSMLapdm lapdm;
    bool sends_si6;
    GSMBtsCipherState cipher_state;
    GSMA5Algorithm cipher;
    uint8_t kc[GSM_KC_BYTES];
    GSMBtsMmProcedure mm_procedure;
    QEMUTimer *mm_timer;
    char imsi[GSM_BTS_IMSI_DIGITS_MAX + 1];
    uint8_t classmark[GSM48_CLASSMARK_2_BYTES];
    uint8_t sres[GSM48_SRES_BYTES];
};

struct GSMBts {
    Object parent_obj;

    char *netdev;
    char *gsmtap;
    NICState *nic;
    NICConf nic_conf;
    MemReentrancyGuard reentrancy_guard;
    Notifier machine_done;
    int gsmtap_fd;
    uint16_t arfcn;
    bool pcs1900;
    uint16_t channel;
    char *plmn;
    uint8_t lu_reject_cause;
    uint8_t attach_reject_cause;
    uint8_t access_reject_count;
    uint8_t ccch_timeslots;
    GsmBtsCipher cipher;
    char *ki_text;
    uint8_t ki[GSM_TEST_ALGORITHM_KI_SIZE];
    uint8_t lai[GSM48_LAI_BYTES];

    GSMBtsDownlinkBlock downlink_blocks[GSM_TIMESLOTS];
    uint8_t ccch_timeslot;
    GSMBtsUplinkBlock uplink_blocks[GSM_TIMESLOTS];
    uint8_t ccch_queue[GSM_CCCH_QUEUE_SIZE][GSM_XCCH_BLOCK_BYTES];
    size_t ccch_head;
    size_t ccch_count;
    GSMBtsConnection connections[GSM_BTS_CONNECTIONS_MAX];
    GSMBtsSubscriber subscriber;
    uint8_t cksn;

    GSMBtsGprs *gprs;
};

/* bts.c */
void gsm_bts_send_ethernet(GSMBts *bts, const uint8_t *frame, size_t size);
uint8_t gsm_bts_create_challenge(
    GSMBts *bts,
    uint8_t rand[GSM48_RAND_BYTES],
    uint8_t sres[GSM48_SRES_BYTES],
    uint8_t kc[GSM_KC_BYTES]
);

/* l1.c */
void gsm_bts_l1_downlink_burst(GSMBts *bts, uint32_t frame_number, uint8_t timeslot, GSMBurst *burst);
void gsm_bts_l1_uplink_burst(GSMBts *bts, uint32_t frame_number, uint8_t timeslot, const GSMUplinkBurst *burst);
uint32_t gsm_bts_frame_number_add(uint32_t frame_number, uint32_t frames);
uint16_t gsm_starting_time(uint32_t frame_number);
bool gsm_bts_open_gsmtap(GSMBts *bts, Error **errp);
void gsm_bts_gsmtap(
    GSMBts *bts,
    bool uplink,
    uint8_t timeslot,
    uint8_t subslot,
    uint32_t frame_number,
    uint8_t channel,
    const uint8_t *data,
    size_t length
);

/* si.c */
bool gsm_bts_is_combined(const GSMBts *bts);
bool gsm_bts_encode_lai(const char *plmn, uint8_t lai[GSM48_LAI_BYTES]);
uint8_t gsm_l2_pseudo_length(size_t length);
void gsm_bts_encode_header(GSMSystemInformationHeader *header, uint8_t message_type, size_t rest_offset);
void gsm_bts_encode_bcch(const GSMBts *bts, uint32_t frame_number, uint8_t block[GSM_XCCH_BLOCK_BYTES]);
void gsm_bts_encode_si5(uint8_t block[GSM_XCCH_BLOCK_BYTES]);
void gsm_bts_encode_si6(const GSMBts *bts, uint8_t block[GSM_XCCH_BLOCK_BYTES]);

/* rr.c */
void gsm_bts_rr_init(GSMBts *bts);
void gsm_bts_rr_cleanup(GSMBts *bts);
void gsm_bts_ccch_enqueue(GSMBts *bts, const uint8_t message[GSM_XCCH_BLOCK_BYTES]);
void gsm_bts_ccch_dequeue(GSMBts *bts, uint32_t frame_number, uint8_t block[GSM_XCCH_BLOCK_BYTES]);
void gsm_bts_encode_empty_paging(uint8_t block[GSM_XCCH_BLOCK_BYTES]);
void gsm_bts_encode_immediate_assignment(
    GSMImmediateAssignment *ia,
    uint8_t mode,
    const uint8_t channel_description[GSM_CHANNEL_DESCRIPTION_BYTES],
    uint8_t ra,
    uint32_t frame_number
);
void gsm_bts_rr_handle_rach(GSMBts *bts, uint8_t ra, uint32_t frame_number);
void gsm_bts_rr_handle_sacch_received(GSMBtsConnection *connection);
void gsm_bts_rr_send(GSMBtsConnection *connection, const uint8_t *message, size_t length);
void gsm_bts_rr_start_ciphering(GSMBtsConnection *connection, GSMA5Algorithm algorithm);
void gsm_bts_rr_release(GSMBtsConnection *connection);

/* mm.c */
void gsm_bts_mm_init(GSMBtsConnection *connection);
void gsm_bts_mm_reset(GSMBtsConnection *connection);
void gsm_bts_mm_handle_initial(GSMBtsConnection *connection, const uint8_t *message, size_t length);
void gsm_bts_mm_handle_message(GSMBtsConnection *connection, const uint8_t *message, size_t length);
void gsm_bts_mm_handle_classmark(GSMBtsConnection *connection);
void gsm_bts_mm_handle_ciphered(GSMBtsConnection *connection);

/* gprs.c */
void gsm_bts_gprs_init(GSMBts *bts);
void gsm_bts_gprs_cleanup(GSMBts *bts);
bool gsm_bts_gprs_take_ccch_block(GSMBts *bts, uint32_t frame_number, uint8_t block[GSM_XCCH_BLOCK_BYTES]);
bool gsm_bts_gprs_handle_rach(GSMBts *bts, uint8_t ra, uint32_t frame_number);
void gsm_bts_gprs_downlink_burst(GSMBts *bts, uint32_t frame_number, GSMBurst *burst);
void gsm_bts_gprs_uplink_burst(GSMBts *bts, uint32_t frame_number, const GSMUplinkBurst *burst);
void gsm_bts_gprs_handle_ethernet(GSMBts *bts, const uint8_t *frame, size_t size);
