/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qapi/qapi-types-qom.h"
#include "qom/object.h"
#include "net/net.h"
#include "qemu/timer.h"
#include "hw/gsm/a5.h"
#include "hw/gsm/bts/peer.h"
#include "hw/gsm/gsm-cc.h"
#include "hw/gsm/gsm-channels.h"
#include "hw/gsm/gsm-coding.h"
#include "hw/gsm/gsm-network.h"
#include "hw/gsm/gsm-sms.h"
#include "hw/gsm/gsm-ss.h"
#include "hw/gsm/gsm-tch-f.h"
#include "hw/gsm/gsm48.h"
#include "hw/gsm/lapdm.h"
#include "hw/smartcard/gsm-test-algorithm.h"

#define TYPE_GSM_BTS "gsm-bts"
OBJECT_DECLARE_SIMPLE_TYPE(GSMBts, GSM_BTS)

#define GSM_BTS_BSIC 0
#define GSM_BTS_RAC 0
#define GSM_BTS_TSC 0
/* 45.005 4.1.1: 33 dBm in GSM850 and GSM900, 20 dBm in DCS1800 and PCS1900. */
#define GSM_BTS_MS_POWER_LEVEL 5
#define GSM_BTS_PDCH_TIMESLOT 7
#define GSM_BTS_SDCCH8_TIMESLOT 1
#define GSM_BTS_TCH_TIMESLOT 3
#define GSM_BTS_CCCH_TIMESLOTS_MAX 4
#define GSM_BTS_AG_BLOCKS_RESERVED 1
#define GSM_BTS_PAGING_MULTIFRAMES 2
#define GSM_CCCH_QUEUE_SIZE 8
/* 23.003 2.2: MCC, MNC and the MSIN. */
#define GSM_BTS_IMSI_DIGITS_MIN 6
#define GSM_BTS_IMSI_DIGITS_MAX 15
#define GSM_BTS_CONNECTIONS_MAX GSM_SDCCH8_SUBCHANNELS
#define GSM_CHANNEL_DESCRIPTION_BYTES 3
#define GSM48_MCC_DIGITS 3
/* 44.018 10.5.2.37b and 44.060 11.2.25: SGSNR. */
#define GSM_BTS_SGSN_RELEASE_99 1
/* 45.003 5.1: CS-1 to CS-4. */
#define GSM_BTS_CODING_SCHEMES 4
/* The longest message that the MMS center takes. */
#define GSM_BTS_MMS_MAX (1024 * 1024)
/* The user data that a UDP packet to the mobile carries without fragments. */
#define GSM_BTS_UDP_PAYLOAD_MAX 1472
/* 29.002 17.7.4: Password. */
#define GSM_BTS_PASSWORD_DIGITS 4
/* A Facility element with NotifySS, a code and a status or notification. */
#define GSM_BTS_NOTIFICATION_IE_BYTES 18
/* 60 ms of speech smooth out the way between two emulators; more than 200 ms of delay are dropped. */
#define GSM_BTS_SPEECH_PREFILL 3
#define GSM_BTS_SPEECH_QUEUE 10
/* 23.040 9.2.2.2a: SMS-SUBMIT-REPORT for RP-ERROR without the optional fields. */
#define GSM_BTS_SUBMIT_REPORT_BYTES (3 + GSM_SMS_TIMESTAMP_BYTES)
#define GSM_IA_REST_OCTETS_BYTES 11
#define CSN_ABSENT 0
#define CSN_PRESENT 1

#define GSMTAP_CHANNEL_BCCH 0x01
#define GSMTAP_CHANNEL_CCCH 0x02
#define GSMTAP_CHANNEL_RACH 0x03
#define GSMTAP_CHANNEL_SDCCH4 0x07
#define GSMTAP_CHANNEL_SDCCH8 0x08
#define GSMTAP_CHANNEL_TCH_F 0x09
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
typedef enum GSMBtsMmRequest GSMBtsMmRequest;
typedef enum GSMBtsUssdService GSMBtsUssdService;
typedef struct GSMBtsSs GSMBtsSs;
typedef enum GSMBtsSmsState GSMBtsSmsState;
typedef enum GSMBtsSmsResult GSMBtsSmsResult;
typedef struct GSMBtsSmsAddress GSMBtsSmsAddress;
typedef struct GSMBtsSmsTransfer GSMBtsSmsTransfer;
typedef struct GSMBtsSmsDelivery GSMBtsSmsDelivery;
typedef struct GSMBtsSms GSMBtsSms;
typedef struct GSMBtsStoredMessage GSMBtsStoredMessage;
typedef enum GSMBtsCallState GSMBtsCallState;
typedef enum GSMBtsForwardingCondition GSMBtsForwardingCondition;
typedef enum GSMBtsBarring GSMBtsBarring;
typedef enum GSMBtsServiceGroup GSMBtsServiceGroup;
typedef enum GSMBtsForwardedParty GSMBtsForwardedParty;
typedef struct GSMBtsForwarding GSMBtsForwarding;
typedef struct GSMBtsServices GSMBtsServices;
typedef struct GSMBtsServiceRequest GSMBtsServiceRequest;
typedef struct GSMBtsTone GSMBtsTone;
typedef struct GSMBtsCall GSMBtsCall;
typedef struct GSMBtsSpeech GSMBtsSpeech;
typedef struct GSMBtsTch GSMBtsTch;
typedef void GSMBtsSmsDone(void *opaque, GSMBtsSmsResult result);
typedef struct GSMBtsGprs GSMBtsGprs;
typedef struct GSMBtsNat GSMBtsNat;
typedef struct GSMBtsHttp GSMBtsHttp;
typedef struct GSMBtsMmsc GSMBtsMmsc;
typedef struct GSMBtsUdpFlow GSMBtsUdpFlow;
typedef struct GSMBtsWtp GSMBtsWtp;
typedef struct GSMBtsWtpTransaction GSMBtsWtpTransaction;
typedef struct GSMBtsWsp GSMBtsWsp;
typedef enum GSMBtsWtpClass GSMBtsWtpClass;
/* @response: the whole HTTP response, NULL when there is none. */
typedef void GSMBtsHttpDone(void *opaque, const GByteArray *response);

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
 * A CLOSING connection has no services any more and waits for SAPI 3 before its CHANNEL RELEASE, at most for T3109.
 */
enum GSMBtsConnectionState {
    GSM_BTS_CONNECTION_FREE,
    GSM_BTS_CONNECTION_ASSIGNED,
    GSM_BTS_CONNECTION_ACTIVE,
    GSM_BTS_CONNECTION_CLOSING,
    GSM_BTS_CONNECTION_RELEASING,
    GSM_BTS_CONNECTION_DISCONNECTED,
};

/* The step of an MM procedure that waits for the mobile, under a network timer; SERVICE waits for the CM message. */
enum GSMBtsMmProcedure {
    GSM_BTS_MM_NONE,
    GSM_BTS_MM_IDENTIFICATION,
    GSM_BTS_MM_AUTHENTICATION,
    GSM_BTS_MM_CLASSMARK,
    GSM_BTS_MM_CIPHERING,
    GSM_BTS_MM_TMSI_REALLOCATION,
    GSM_BTS_MM_SERVICE,
};

/* What the mobile set the RR connection up for. */
enum GSMBtsMmRequest {
    GSM_BTS_MM_LOCATION_UPDATE,
    GSM_BTS_MM_CM_SERVICE,
    GSM_BTS_MM_PAGING_RESPONSE,
};

/* The USSD service whose question or notification the mobile has yet to answer. */
enum GSMBtsUssdService {
    GSM_BTS_USSD_NONE,
    GSM_BTS_USSD_MENU,
    GSM_BTS_USSD_IDLE_SESSION,
    GSM_BTS_USSD_NETWORK_QUESTION,
    GSM_BTS_USSD_NETWORK_NOTIFICATION,
};

/*
 * GSMBtsSubscriber: the mobile registered in the cell, with an empty @imsi when there is none.
 * @new_tmsi: the TMSI sent last; it becomes @tmsi once the mobile confirms it.
 * @is_attached: false after an IMSI detach; the cell does not page such a mobile.
 */
struct GSMBtsSubscriber {
    char imsi[GSM_BTS_IMSI_DIGITS_MAX + 1];
    uint32_t tmsi;
    uint32_t new_tmsi;
    bool is_attached;
};

/* 22.082: in the order in which an incoming call meets them. */
enum GSMBtsForwardingCondition {
    GSM_BTS_FORWARD_UNCONDITIONAL,
    GSM_BTS_FORWARD_BUSY,
    GSM_BTS_FORWARD_NO_REPLY,
    GSM_BTS_FORWARD_NOT_REACHABLE,
    GSM_BTS_FORWARDINGS,
};

/* 22.088: the barring programs. */
enum GSMBtsBarring {
    GSM_BTS_BAR_OUTGOING,
    GSM_BTS_BAR_OUTGOING_INTERNATIONAL,
    GSM_BTS_BAR_OUTGOING_EXCEPT_HOME,
    GSM_BTS_BAR_INCOMING,
    GSM_BTS_BAR_INCOMING_ROAMING,
    GSM_BTS_BARRINGS,
};

/* The basic service groups of the cell, combined as flags. */
enum GSMBtsServiceGroup {
    GSM_BTS_SERVICE_SPEECH = 1 << 0,
    GSM_BTS_SERVICE_SMS = 1 << 1,
};

/* 24.080 4.4.2: SS-Notification to the party that a forwarded call reaches or that made it. */
enum GSMBtsForwardedParty {
    GSM_BTS_FORWARDED_TO = 0x01,
    GSM_BTS_FORWARDED_CALLER = 0x04,
};

struct GSMBtsForwarding {
    bool is_registered;
    bool is_active;
    GSMCallNumber number;
    uint8_t no_reply_seconds;
};

/*
 * GSMBtsServices: the supplementary services of the subscriber, kept while the emulator runs.
 * @barrings: the GSMBtsServiceGroup flags for which each program is active.
 */
struct GSMBtsServices {
    GSMBtsForwarding forwardings[GSM_BTS_FORWARDINGS];
    uint8_t barrings[GSM_BTS_BARRINGS];
    char password[GSM_BTS_PASSWORD_DIGITS + 1];
    uint8_t wrong_passwords;
};

/* GSMBtsServiceRequest: an operation that waits for a password; @guidance tells which one the cell asked for. */
struct GSMBtsServiceRequest {
    GSMSsOperation operation;
    uint8_t code;
    uint8_t groups;
    uint8_t guidance;
    char new_password[GSM_BTS_PASSWORD_DIGITS + 1];
};

/*
 * GSMBtsSs: the one call independent SS transaction of a connection (24.090); @timer waits for an answer.
 * @mobile_invoke_id: the operation that started a mobile originated transaction and gets its result at the end.
 * @network_invoke_id: the last operation the cell invoked.
 */
struct GSMBtsSs {
    bool is_active;
    bool is_mobile_originated;
    uint8_t transaction;
    uint8_t mobile_invoke_id;
    uint8_t network_invoke_id;
    GSMBtsUssdService service;
    GSMBtsServiceRequest request;
    QEMUTimer *timer;
};

enum GSMBtsSmsState {
    GSM_BTS_SMS_IDLE,
    GSM_BTS_SMS_WAIT_LINK,
    GSM_BTS_SMS_WAIT_CP_ACK,
    GSM_BTS_SMS_WAIT_RP_ACK,
};

/* 23.040 3.3.1: the end of a delivery; only REJECTED is permanent. Cells exchange these values. */
enum GSMBtsSmsResult {
    GSM_BTS_SMS_DELIVERED,
    GSM_BTS_SMS_ABSENT,
    GSM_BTS_SMS_MEMORY_FULL,
    GSM_BTS_SMS_REJECTED,
    GSM_BTS_SMS_BARRED,
};

/* GSMBtsSmsAddress: the value of an RP address (24.011 8.2.5.1). */
struct GSMBtsSmsAddress {
    uint8_t value[GSM_SMS_RP_ADDRESS_MAX];
    uint8_t length;
};

/*
 * GSMBtsSmsTransfer: a transaction of 24.011; @rpdu is the last one the cell sent and @attempts counts its CP-DATA.
 */
struct GSMBtsSmsTransfer {
    GSMBtsSmsState state;
    uint8_t transaction;
    uint8_t rpdu[GSM_SMS_RPDU_MAX];
    size_t rpdu_length;
    unsigned attempts;
    QEMUTimer *timer;
};

/* GSMBtsSmsDelivery: a message for the subscriber, in the queue until its result goes to @done. */
struct GSMBtsSmsDelivery {
    GSMBtsSmsAddress smsc;
    uint8_t tpdu[GSM_SMS_TPDU_MAX];
    size_t tpdu_length;
    bool is_sending;
    GSMBtsSmsDone *done;
    void *opaque;
    QTAILQ_ENTRY(GSMBtsSmsDelivery) next;
};

/*
 * GSMBtsSms: 24.011 5.2 lets a message of the mobile, @submission, and one for it, @delivery, go at the same time.
 * @current: the message of @delivery.
 */
struct GSMBtsSms {
    GSMBtsSmsTransfer submission;
    GSMBtsSmsTransfer delivery;
    GSMBtsSmsDelivery *current;
};

/*
 * 24.008 5.1.2.2: the states of a call in the network, by the codes of 10.5.4.6. The last two have none: OFFERED waits
 * for the SETUP of the other cell, and PAGING is N0.1.
 */
enum GSMBtsCallState {
    GSM_BTS_CALL_NULL = 0,
    GSM_BTS_CALL_PROCEEDING = 3,
    GSM_BTS_CALL_DELIVERED = 4,
    GSM_BTS_CALL_PRESENT = 6,
    GSM_BTS_CALL_RECEIVED = 7,
    GSM_BTS_CALL_CONFIRMED = 9,
    GSM_BTS_CALL_ACTIVE = 10,
    GSM_BTS_CALL_DISCONNECT_INDICATION = 12,
    GSM_BTS_CALL_RELEASE_REQUEST = 19,
    GSM_BTS_CALL_CONNECT_INDICATION = 28,
    GSM_BTS_CALL_OFFERED = 64,
    GSM_BTS_CALL_PAGING,
};

/* GSMBtsTone: the DTMF tone of a key; @time counts its samples. */
struct GSMBtsTone {
    bool is_on;
    uint16_t low_hz;
    uint16_t high_hz;
    uint32_t time;
    GSMFrEncoder encoder;
};

/*
 * GSMBtsCall: the call of the subscriber, free in GSM_BTS_CALL_NULL.
 * @connection: NULL while the cell pages the mobile.
 * @session: the way to the cell of the other party, NULL for the echo and after that party left.
 * @number: the other party, the last one when the call was forwarded.
 * @redirecting: the party that forwarded the call last, with the SS-Code @forwarding_code; empty for a direct call.
 * @forwarding_count: how often the call of the mobile was forwarded.
 * @is_withheld: the mobile does not show its number (24.081 2.1).
 * @is_reached: the cell of the other party has answered.
 * @timer: the wait of GSM_BTS_CALL_OFFERED, T301, T303, T305, T308, T310, T313 or the no reply condition timer, by
 * @state.
 * @cause: the cause of the release under way.
 */
struct GSMBtsCall {
    GSMBtsCallState state;
    bool is_mobile_originated;
    uint8_t transaction;
    GSMBtsConnection *connection;
    GSMPeerSession *session;
    GSMCallNumber number;
    GSMCallNumber redirecting;
    uint8_t forwarding_code;
    uint8_t forwarding_count;
    bool is_withheld;
    bool is_reached;
    QEMUTimer *timer;
    uint8_t cause;
    bool is_release_repeated;
    GSMBtsTone tone;
};

struct GSMBtsSpeech {
    bool is_lost;
    GSMFrFrame frame;
};

/*
 * GSMBtsTch: the TCH/F of the cell on GSM_BTS_TCH_TIMESLOT, free without a @connection.
 * @assignment_timer: T3107.
 * @speech: the frames for the mobile; @is_buffering until GSM_BTS_SPEECH_PREFILL of them wait.
 * @last_speech: the frame that takes the place of a lost one.
 */
struct GSMBtsTch {
    GSMBtsConnection *connection;
    QEMUTimer *assignment_timer;
    GSMLapdm lapdm;
    GSMTchReceiver rx;
    GSMTchTransmitter tx;
    GSMBtsSpeech speech[GSM_BTS_SPEECH_QUEUE];
    size_t speech_head;
    size_t speech_count;
    bool is_buffering;
    GSMFrFrame last_speech;
    GSMFrFrame silence;
};

/*
 * GSMBtsConnection: an RR connection, which starts on the SDCCH of @subchannel and may go on to the TCH/F.
 * @sdcch: the data links of the SDCCH; @lapdm points to those of the channel the mobile is on.
 * @is_assigning: an ASSIGNMENT COMMAND is out; the @held messages wait for its end.
 * @sends_si6: the next SACCH block carries SI6 instead of SI5.
 * @cipher: the A5 algorithm of the connection under @kc, unless @cipher_state is GSM_BTS_NOT_CIPHERED.
 * @is_service_open: the mobile is identified and secured, and CM messages may go both ways.
 * @imsi: the mobile of the connection; a location update makes it the subscriber when the cell accepts it.
 * @classmark: Mobile Station Classmark 2 (24.008 10.5.1.6); without @has_classmark_2 only its first octet, Classmark 1.
 * @sres: the response the cell expects to its challenge.
 */
struct GSMBtsConnection {
    GSMBts *bts;
    uint8_t subchannel;
    GSMBtsConnectionState state;
    QEMUTimer *timer;
    GSMLapdm sdcch;
    GSMLapdm *lapdm;
    bool is_assigning;
    GSMLapdmMessage held[GSM_LAPDM_QUEUE];
    size_t held_count;
    bool sends_si6;
    GSMBtsCipherState cipher_state;
    GSMA5Algorithm cipher;
    uint8_t kc[GSM_KC_BYTES];
    GSMBtsMmRequest mm_request;
    GSMBtsMmProcedure mm_procedure;
    QEMUTimer *mm_timer;
    bool is_service_open;
    char imsi[GSM_BTS_IMSI_DIGITS_MAX + 1];
    bool has_classmark_2;
    uint8_t classmark[GSM48_CLASSMARK_2_BYTES];
    uint8_t sres[GSM48_SRES_BYTES];
    GSMBtsSs ss;
    GSMBtsSms sms;
};

/* WAP-224 4.2: without an acknowledgement, with one, and with a result. */
enum GSMBtsWtpClass {
    GSM_BTS_WTP_CLASS_0 = 0,
    GSM_BTS_WTP_CLASS_1 = 1,
    GSM_BTS_WTP_CLASS_2 = 2,
};

/* GSMBtsUdpFlow: the mobile and the server @address and @port that it talks to. */
struct GSMBtsUdpFlow {
    uint32_t mobile_address;
    uint16_t mobile_port;
    uint32_t address;
    uint16_t port;
};

struct GSMBts {
    Object parent_obj;

    char *netdev;
    char *lan;
    char *number;
    GSMPeer *peer;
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
    uint8_t coding_scheme;
    bool sends_provisioning;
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
    bool is_paging;
    QEMUTimer *paging_timer;
    GSMBtsConnection connections[GSM_BTS_CONNECTIONS_MAX];
    GSMBtsTch tch;
    GSMBtsCall call;
    GSMBtsSubscriber subscriber;
    GSMBtsServices services;
    uint8_t cksn;
    bool is_ussd_pending;
    QEMUTimer *ussd_timer;
    uint8_t rp_reference;
    QTAILQ_HEAD(, GSMBtsSmsDelivery) sms_deliveries;
    QTAILQ_HEAD(, GSMBtsStoredMessage) sms_messages;
    size_t sms_message_count;
    QEMUTimer *smsc_timer;

    GSMBtsGprs *gprs;
    GSMBtsNat *nat;
    GSMBtsHttp *http;
    GSMBtsMmsc *mmsc;
    GSMBtsWtp *wtp;
    GSMBtsWsp *wsp;
    uint8_t push_id;
    uint8_t datagram_reference;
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
bool gsm_bts_l1_transmit_sacch(
    GSMBtsConnection *connection,
    GSMLapdm *lapdm,
    uint32_t block_start,
    uint8_t block[GSM_XCCH_BLOCK_BYTES]
);
void gsm_bts_l1_receive_sacch(
    GSMBtsConnection *connection,
    GSMLapdm *lapdm,
    const uint8_t block[GSM_XCCH_BLOCK_BYTES]
);
/* The keys of @cipher cover the burst, unless it is NULL. */
void gsm_bts_l1_put_burst(
    GSMBurst *burst,
    const uint8_t data[GSM_BURST_DATA_BITS],
    const GSMBtsConnection *cipher,
    uint32_t frame_number
);
bool gsm_bts_l1_read_burst(
    const GSMUplinkBurst *burst,
    uint8_t soft_bits[GSM_BURST_DATA_BITS],
    const GSMBtsConnection *cipher,
    uint32_t frame_number
);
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
/* The fields that SI13 and PSI13 share, up to the additions of release 99. */
void gsm_bts_put_si13_content(GSMBitWriter *writer);
void gsm_bts_encode_si5(uint8_t block[GSM_XCCH_BLOCK_BYTES]);
void gsm_bts_encode_si6(const GSMBts *bts, uint8_t block[GSM_XCCH_BLOCK_BYTES]);

/* rr.c */
void gsm_bts_rr_init(GSMBts *bts);
void gsm_bts_rr_cleanup(GSMBts *bts);
void gsm_bts_ccch_enqueue(GSMBts *bts, const uint8_t message[GSM_XCCH_BLOCK_BYTES]);
void gsm_bts_rr_transmit_ccch(
    GSMBts *bts,
    uint8_t timeslot,
    uint8_t ccch_block,
    uint32_t frame_number,
    uint8_t block[GSM_XCCH_BLOCK_BYTES]
);
void gsm_bts_rr_start_paging(GSMBts *bts);
void gsm_bts_rr_stop_paging(GSMBts *bts);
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
void gsm_bts_rr_continue_release(GSMBtsConnection *connection);
void gsm_bts_rr_assign_traffic(GSMBtsConnection *connection);

/* tch.c */
void gsm_bts_tch_start(GSMBtsTch *tch, GSMBtsConnection *connection);
void gsm_bts_tch_stop(GSMBtsTch *tch);
void gsm_bts_tch_put_speech(GSMBtsTch *tch, const GSMFrFrame *speech);
void gsm_bts_tch_downlink_burst(GSMBtsTch *tch, uint32_t frame_number, GSMBurst *burst);
void gsm_bts_tch_uplink_burst(GSMBtsTch *tch, uint32_t frame_number, const GSMUplinkBurst *burst);

/* mm.c */
void gsm_bts_mm_init(GSMBtsConnection *connection);
void gsm_bts_mm_cleanup(GSMBtsConnection *connection);
void gsm_bts_mm_reset(GSMBtsConnection *connection);
size_t gsm_bts_mm_encode_paging_identity(const GSMBts *bts, uint8_t identity[GSM48_MOBILE_IDENTITY_MAX]);
void gsm_bts_mm_handle_initial(GSMBtsConnection *connection, const uint8_t *message, size_t length);
void gsm_bts_mm_handle_message(GSMBtsConnection *connection, const uint8_t *message, size_t length);
void gsm_bts_mm_handle_classmark(GSMBtsConnection *connection);
void gsm_bts_mm_handle_ciphered(GSMBtsConnection *connection);
void gsm_bts_mm_handle_service_message(GSMBtsConnection *connection, const uint8_t *message, size_t length);
void gsm_bts_mm_request_service(GSMBts *bts);
void gsm_bts_mm_handle_paging_failed(GSMBts *bts);
void gsm_bts_mm_run_services(GSMBtsConnection *connection);
void gsm_bts_mm_handle_sms_link_lost(GSMBtsConnection *connection);

/* ss.c */
void gsm_bts_ss_init(GSMBtsConnection *connection);
void gsm_bts_ss_cleanup(GSMBtsConnection *connection);
void gsm_bts_ss_reset(GSMBtsConnection *connection);
void gsm_bts_ss_handle_message(GSMBtsConnection *connection, const uint8_t *message, size_t length);
void gsm_bts_ss_invoke(GSMBtsConnection *connection, GSMSsOperation operation, const char *text);
void gsm_bts_ss_finish(GSMBtsConnection *connection, const char *text);
void gsm_bts_ss_refuse(GSMBtsConnection *connection, GSMSsError error);
void gsm_bts_ss_release(GSMBtsConnection *connection, const uint8_t *component, size_t component_length);
void gsm_bts_ss_start_operation(
    GSMBtsConnection *connection,
    GSMSsOperation operation,
    const uint8_t *argument,
    size_t length
);
void gsm_bts_ss_finish_operation(
    GSMBtsConnection *connection,
    GSMSsOperation operation,
    const uint8_t *result,
    size_t length
);

/* services.c */
void gsm_bts_services_init(GSMBts *bts);
/* The two requests return false for an argument that is not coded as the standard says. */
bool gsm_bts_services_handle_request(
    GSMBtsConnection *connection,
    GSMSsOperation operation,
    const uint8_t *parameters,
    size_t length,
    bool is_phase_2
);
bool gsm_bts_services_handle_password_request(GSMBtsConnection *connection, const uint8_t *parameters, size_t length);
void gsm_bts_services_handle_password(GSMBtsConnection *connection, const uint8_t *digits, size_t length);
/* The number a call goes to under @condition, NULL when it is not forwarded. */
const GSMCallNumber *gsm_bts_services_find_forwarding(const GSMBts *bts, GSMBtsForwardingCondition condition);
uint8_t gsm_bts_services_get_forwarding_code(GSMBtsForwardingCondition condition);
int64_t gsm_bts_services_get_no_reply_time(const GSMBts *bts);
bool gsm_bts_services_is_call_barred(const GSMBts *bts, const GSMCallNumber *number);
bool gsm_bts_services_is_message_barred(const GSMBts *bts);
bool gsm_bts_services_is_incoming_barred(const GSMBts *bts, GSMBtsServiceGroup group);
/* Each writes a Facility element of GSM_BTS_NOTIFICATION_IE_BYTES; the reminder has none without a forwarding. */
size_t gsm_bts_services_put_forwarded(uint8_t *ie, uint8_t code, GSMBtsForwardedParty party);
size_t gsm_bts_services_put_reminder(const GSMBts *bts, uint8_t *ie);
size_t gsm_bts_services_put_barring(uint8_t *ie, GSMSsCode code);

/* ussd.c */
void gsm_bts_ussd_init(GSMBts *bts);
void gsm_bts_ussd_cleanup(GSMBts *bts);
void gsm_bts_ussd_handle_request(GSMBtsConnection *connection, const char *text);
void gsm_bts_ussd_handle_reply(GSMBtsConnection *connection, const char *text);
bool gsm_bts_ussd_start_pending(GSMBtsConnection *connection);

/* sms.c */
void gsm_bts_sms_init(GSMBtsConnection *connection);
void gsm_bts_sms_cleanup(GSMBtsConnection *connection);
void gsm_bts_sms_reset(GSMBtsConnection *connection);
bool gsm_bts_sms_is_active(const GSMBtsConnection *connection);
bool gsm_bts_sms_is_waiting(const GSMBts *bts);
void gsm_bts_sms_deliver(
    GSMBts *bts,
    const GSMBtsSmsAddress *smsc,
    const uint8_t *tpdu,
    size_t tpdu_length,
    GSMBtsSmsDone *done,
    void *opaque
);
void gsm_bts_sms_cancel(GSMBts *bts, void *opaque);
void gsm_bts_sms_fail_waiting(GSMBts *bts);
void gsm_bts_sms_start_delivery(GSMBtsConnection *connection);
void gsm_bts_sms_handle_link(GSMBtsConnection *connection);
void gsm_bts_sms_handle_message(GSMBtsConnection *connection, const uint8_t *message, size_t length);

/* smsc.c */
/* 23.040 9.2.3.11: the time of the host and its time zone; the time itself is local unless @is_universal. */
void gsm_bts_encode_timestamp(bool is_universal, uint8_t timestamp[GSM_SMS_TIMESTAMP_BYTES]);
void gsm_bts_smsc_init(GSMBts *bts);
void gsm_bts_smsc_cleanup(GSMBts *bts);
GSMRpCause gsm_bts_smsc_submit(
    GSMBts *bts,
    const GSMBtsSmsAddress *smsc,
    const uint8_t *tpdu,
    size_t length,
    uint8_t report[GSM_BTS_SUBMIT_REPORT_BYTES],
    size_t *report_length
);
void gsm_bts_smsc_retry(GSMBts *bts);
void gsm_bts_smsc_alert(GSMBts *bts);
void gsm_bts_smsc_handle_session(GSMBts *bts, GSMPeerSession *session);
/* WAP-259 6.3: sends a WDP datagram to the mobile of this cell; false when the service centre is full. */
bool gsm_bts_smsc_send_datagram(
    GSMBts *bts,
    uint16_t destination_port,
    uint16_t source_port,
    const uint8_t *data,
    size_t length
);

/* cc.c */
void gsm_bts_cc_init(GSMBts *bts);
void gsm_bts_cc_cleanup(GSMBts *bts);
void gsm_bts_cc_reset(GSMBtsConnection *connection);
bool gsm_bts_cc_is_paging(const GSMBts *bts);
bool gsm_bts_cc_is_active(const GSMBtsConnection *connection);
void gsm_bts_cc_fail_paging(GSMBts *bts);
void gsm_bts_cc_start_pending(GSMBtsConnection *connection);
void gsm_bts_cc_handle_assigned(GSMBtsConnection *connection, bool is_assigned);
void gsm_bts_cc_handle_message(GSMBtsConnection *connection, const uint8_t *message, size_t length);
void gsm_bts_cc_handle_speech(GSMBtsConnection *connection, const GSMFrFrame *speech);
void gsm_bts_cc_handle_session(GSMBts *bts, GSMPeerSession *session);

/* voice.c */
bool gsm_bts_tone_start(GSMBtsTone *tone, char key);
void gsm_bts_tone_get_speech(GSMBtsTone *tone, GSMFrFrame *speech);

/* gprs.c */
void gsm_bts_gprs_init(GSMBts *bts);
void gsm_bts_gprs_cleanup(GSMBts *bts);
bool gsm_bts_gprs_take_ccch_block(GSMBts *bts, uint32_t frame_number, uint8_t block[GSM_XCCH_BLOCK_BYTES]);
bool gsm_bts_gprs_handle_rach(GSMBts *bts, uint8_t ra, uint32_t frame_number);
void gsm_bts_gprs_downlink_burst(GSMBts *bts, uint32_t frame_number, GSMBurst *burst);
void gsm_bts_gprs_uplink_burst(GSMBts *bts, uint32_t frame_number, const GSMUplinkBurst *burst);
void gsm_bts_gprs_handle_ethernet(GSMBts *bts, const uint8_t *frame, size_t size);
void gsm_bts_gprs_send_ip(GSMBts *bts, const uint8_t *packet, size_t length);

/* nat.c */
void gsm_bts_nat_init(GSMBts *bts);
void gsm_bts_nat_cleanup(GSMBts *bts);
/* Both change the packet in place; the uplink one returns true when the cell has answered it. */
bool gsm_bts_nat_handle_uplink(GSMBts *bts, uint8_t *data, size_t length);
void gsm_bts_nat_handle_downlink(GSMBts *bts, uint8_t *data, size_t length);
bool gsm_bts_nat_is_mmsc(const char *host);
void gsm_bts_nat_send_udp(GSMBts *bts, const GSMBtsUdpFlow *flow, const uint8_t *data, size_t length);
bool gsm_bts_udp_flow_is_equal(const GSMBtsUdpFlow *left, const GSMBtsUdpFlow *right);

/* http.c */
bool gsm_bts_http_init(GSMBts *bts, Error **errp);
void gsm_bts_http_cleanup(GSMBts *bts);
uint16_t gsm_bts_http_get_port(const GSMBts *bts);
/* Passes @request to the proxy. @done may run before this function returns, and never after the cancel. */
void gsm_bts_http_fetch(GSMBts *bts, const GByteArray *request, GSMBtsHttpDone *done, void *opaque);
void gsm_bts_http_cancel(GSMBts *bts, void *opaque);

/* mmsc.c */
void gsm_bts_mmsc_init(GSMBts *bts);
void gsm_bts_mmsc_cleanup(GSMBts *bts);
void gsm_bts_mmsc_handle_pdu(GSMBts *bts, const uint8_t *data, size_t length, GByteArray *answer);
void gsm_bts_mmsc_retrieve(GSMBts *bts, const char *path, GByteArray *answer);
void gsm_bts_mmsc_retry(GSMBts *bts);
void gsm_bts_mmsc_handle_session(GSMBts *bts, GSMPeerSession *session);

/* wtp.c */
void gsm_bts_wtp_init(GSMBts *bts);
void gsm_bts_wtp_cleanup(GSMBts *bts);
void gsm_bts_wtp_handle_datagram(GSMBts *bts, const GSMBtsUdpFlow *flow, const uint8_t *data, size_t length);
GSMBts *gsm_bts_wtp_get_bts(const GSMBtsWtpTransaction *transaction);
/* Each ends the work of the user on a class 2 transaction. */
void gsm_bts_wtp_send_result(GSMBtsWtpTransaction *transaction, const GByteArray *result);
void gsm_bts_wtp_abort(GSMBtsWtpTransaction *transaction, uint8_t reason);

/* wsp.c */
void gsm_bts_wsp_init(GSMBts *bts);
void gsm_bts_wsp_cleanup(GSMBts *bts);
void gsm_bts_wsp_handle_invoke(
    GSMBtsWtpTransaction *transaction,
    const GSMBtsUdpFlow *flow,
    GSMBtsWtpClass class,
    const uint8_t *pdu,
    size_t length
);
void gsm_bts_wsp_handle_abort(GSMBtsWtpTransaction *transaction);
void gsm_bts_wsp_handle_datagram(GSMBts *bts, const GSMBtsUdpFlow *flow, const uint8_t *data, size_t length);
/* WAP-230 8.4.1.2: the first octet tells where a value ends; returns 0 when it does not end. */
size_t gsm_bts_wsp_get_value_length(const uint8_t *data, size_t length);
/* Skips the Value-length in front of a value. */
const uint8_t *gsm_bts_wsp_get_contents(const uint8_t *value, size_t *length);

/* push.c */
bool gsm_bts_push_send_mms(GSMBts *bts, const uint8_t *pdu, size_t length);
void gsm_bts_push_send_provisioning(GSMBts *bts);
