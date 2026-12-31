/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/debug-channel.h"
#include "hw/gsm/a5.h"
#include "hw/gsm/gsm-fr.h"
#include "hw/gsm/gsm-network.h"
#include "hw/gsm/gsm48.h"

/*
 * GSMMs is the protocol stack of a mobile station from L1 up to MM, CC, SMS and GPRS.
 * It sends and receives bursts on a GSMNetwork in TDMA frames of
 * virtual time and reports to its owner, the terminal adapter, through
 * GSMMsOps. The owner keeps the SIM: it runs the authentication algorithm and
 * stores the location data the stack hands back.
 */

#define GSM_MS_IMSI_DIGITS 15
#define GSM_MS_IMEI_DIGITS 15
/* 24.008 10.5.1.3: MCC and MNC, the first three octets of a LAI. */
#define GSM_MS_PLMN_BYTES 3
/* GSM 11.11 10.3.16: EF FPLMN holds four PLMNs. */
#define GSM_MS_FORBIDDEN_PLMNS 4
/* The most carriers, and so cells and PLMNs, one search finds. */
#define GSM_MS_PLMNS_MAX 16
#define GSM_MS_IPV4_BYTES 4
#define GSM_MS_DNS_SERVERS 2
/* GSM 11.11 10.3.16 and 10.3.17: the octet of a free PLMN entry and of a deleted LAI. */
#define GSM_MS_PLMN_FREE 0xFF

typedef struct GSMMs GSMMs;
typedef struct GSMMsSubscriber GSMMsSubscriber;
typedef struct GSMMsCell GSMMsCell;
typedef struct GSMMsPlmn GSMMsPlmn;
typedef struct GSMMsOps GSMMsOps;
typedef enum GSMMsUssdResult GSMMsUssdResult;
typedef enum GSMMsRegistration GSMMsRegistration;
typedef enum GSMMsUpdateStatus GSMMsUpdateStatus;
typedef enum GSMMsRpCause GSMMsRpCause;
typedef enum GSMMsDomain GSMMsDomain;
typedef struct GSMMsCall GSMMsCall;
typedef struct GSMMsCallNumber GSMMsCallNumber;
typedef enum GSMMsCallState GSMMsCallState;
typedef enum GSMMsCcCause GSMMsCcCause;
typedef enum GSMMsClir GSMMsClir;

/* 24.011 8.2.5.4: the RP causes the mobile itself gives. */
enum GSMMsRpCause {
    GSM_MS_RP_CAUSE_MEMORY_CAPACITY_EXCEEDED = 22,
    GSM_MS_RP_CAUSE_TEMPORARY_FAILURE = 41,
    GSM_MS_RP_CAUSE_INVALID_MANDATORY_INFORMATION = 96,
};

/*
 * 24.008 4.1.2.2: the location update status kept on the SIM, in the coding of GSM 11.11 10.3.17: ROAMING NOT
 * ALLOWED (U3) is stored as "PLMN not allowed" or "Location Area not allowed".
 */
enum GSMMsUpdateStatus {
    GSM_MS_UPDATED = 0,
    GSM_MS_NOT_UPDATED = 1,
    GSM_MS_PLMN_NOT_ALLOWED = 2,
    GSM_MS_ROAMING_NOT_ALLOWED = 3,
};

/**
 * GSMMsSubscriber: what the stack knows of the SIM and the terminal.
 * @imsi: the IMSI digits, NUL-terminated.
 * @imei: the IMEI digits, NUL-terminated.
 * @tmsi: the TMSI, GSM48_TMSI_NONE when there is none.
 * @lai: the location area of @tmsi in 24.008 10.5.1.3 coding.
 * @kc: the cipher key of the last authentication.
 * @cksn: the cipher key sequence number of @kc, GSM48_CKSN_NONE when there is none.
 * @home_plmn: the PLMN of the IMSI, coded as the first octets of a LAI.
 * @forbidden_plmns: EF FPLMN, the same coding; a free entry is 0xFF.
 * @ptmsi, @ptmsi_signature, @rai, @gprs_update_status: EF LOCIGPRS of GSM 11.11 10.3.33.
 * @gprs_kc, @gprs_cksn: EF KcGPRS of GSM 11.11 10.3.32.
 */
struct GSMMsSubscriber {
    char imsi[GSM_MS_IMSI_DIGITS + 1];
    char imei[GSM_MS_IMEI_DIGITS + 1];
    uint32_t tmsi;
    uint8_t lai[GSM48_LAI_BYTES];
    uint8_t kc[GSM_KC_BYTES];
    uint8_t cksn;
    GSMMsUpdateStatus update_status;
    uint8_t home_plmn[GSM_MS_PLMN_BYTES];
    uint8_t forbidden_plmns[GSM_MS_FORBIDDEN_PLMNS][GSM_MS_PLMN_BYTES];
    uint32_t ptmsi;
    uint8_t ptmsi_signature[GSM48_PTMSI_SIGNATURE_BYTES];
    uint8_t rai[GSM48_RAI_BYTES];
    GSMMsUpdateStatus gprs_update_status;
    uint8_t gprs_kc[GSM_KC_BYTES];
    uint8_t gprs_cksn;
};

/* 27.007 7.2: the registration states of +CREG that the stack reports. */
enum GSMMsRegistration {
    GSM_MS_REGISTRATION_IDLE = 0,
    GSM_MS_REGISTRATION_HOME = 1,
    GSM_MS_REGISTRATION_SEARCHING = 2,
    GSM_MS_REGISTRATION_DENIED = 3,
    GSM_MS_REGISTRATION_ROAMING = 5,
};

/* A PLMN a search found, and whether it is on the forbidden list. */
struct GSMMsPlmn {
    uint8_t plmn[GSM_MS_PLMN_BYTES];
    bool is_forbidden;
};

/**
 * GSMMsCell: the serving cell.
 * @lai: its location area in 24.008 10.5.1.3 coding.
 * @cell_identity: the cell identity of 24.008 10.5.1.1.
 */
struct GSMMsCell {
    uint16_t arfcn;
    uint8_t bsic;
    uint8_t lai[GSM48_LAI_BYTES];
    uint16_t cell_identity;
};

/* 24.008 4.3.2 and 4.7.7: MM authenticates in the circuit switched domain, GMM in the packet switched one. */
enum GSMMsDomain {
    GSM_MS_DOMAIN_CS,
    GSM_MS_DOMAIN_PS,
};

/* 29.002 17.7.4: maxUSSD-StringLength. */
#define GSM_MS_USSD_STRING_MAX 160

/*
 * GSMMsUssdResult: what a USSD answer means for the dialogue (24.090): a result or notification that needs no reply,
 * a request of the network the user answers with gsm_ms_ussd_send(), a release without an answer, or a failure
 * (Return Error, Reject, no MM connection).
 */
enum GSMMsUssdResult {
    GSM_MS_USSD_RESULT,
    GSM_MS_USSD_REQUEST,
    GSM_MS_USSD_RELEASED,
    GSM_MS_USSD_FAILED,
};

/* Longer than any number of the public network; 24.008 10.5.4.7 allows as much in SETUP. */
#define GSM_MS_CALL_DIGITS_MAX 40
/* 24.008 5.5.7.1: the digits of START DTMF. */
#define GSM_MS_DTMF_DIGITS "0123456789*#ABCD"

/* The call as its user sees it. */
enum GSMMsCallState {
    GSM_MS_CALL_NONE,
    GSM_MS_CALL_DIALING,
    GSM_MS_CALL_ALERTING,
    GSM_MS_CALL_INCOMING,
    GSM_MS_CALL_ACTIVE,
};

/* 24.008 Table 10.5.123: the causes the stack gives or its owner tells apart. */
enum GSMMsCcCause {
    GSM_MS_CC_CAUSE_NORMAL = 16,
    GSM_MS_CC_CAUSE_USER_BUSY = 17,
    GSM_MS_CC_CAUSE_NO_USER_RESPONDING = 18,
    GSM_MS_CC_CAUSE_NO_ANSWER = 19,
    GSM_MS_CC_CAUSE_STATUS_RESPONSE = 30,
    GSM_MS_CC_CAUSE_TEMPORARY_FAILURE = 41,
    GSM_MS_CC_CAUSE_INVALID_TRANSACTION = 81,
    GSM_MS_CC_CAUSE_INCOMPATIBLE_DESTINATION = 88,
    GSM_MS_CC_CAUSE_MESSAGE_NOT_IMPLEMENTED = 97,
    GSM_MS_CC_CAUSE_TYPE_NOT_COMPATIBLE_WITH_STATE = 98,
    GSM_MS_CC_CAUSE_NOT_COMPATIBLE_WITH_STATE = 101,
    GSM_MS_CC_CAUSE_TIMER_RECOVERY = 102,
    GSM_MS_CC_CAUSE_INTERWORKING = 127,
};

/* 27.007 7.7: whether the called user may see the own number, by the subscription or as asked for one call. */
enum GSMMsClir {
    GSM_MS_CLIR_SUBSCRIPTION = 0,
    GSM_MS_CLIR_INVOCATION = 1,
    GSM_MS_CLIR_SUPPRESSION = 2,
};

/**
 * GSMMsCallNumber: a party number.
 * @digits: 0-9, *, #, a, b and c, NUL-terminated; empty when it is unknown.
 * @type: the type of number and numbering plan octet of 24.008 10.5.4.7, 0x81 or 0x91 in most cases.
 * @is_withheld: the network does not present it.
 */
struct GSMMsCallNumber {
    char digits[GSM_MS_CALL_DIGITS_MAX + 1];
    uint8_t type;
    bool is_withheld;
};

/**
 * GSMMsCall:
 * @number: the called number, or the calling one when @is_incoming.
 * @connected_number: the number that answered an outgoing call, if the network tells it.
 * @cause: with GSM_MS_CALL_NONE, the cause of 24.008 10.5.4.11 the call ended with.
 */
struct GSMMsCall {
    GSMMsCallState state;
    bool is_incoming;
    GSMMsCallNumber number;
    GSMMsCallNumber connected_number;
    uint8_t cause;
};

/**
 * GSMMsOps:
 * @registration: the registration state changed; @cell is NULL without a serving cell.
 * @authenticate: run the GSM algorithm of the SIM on @rand for the @domain and answer with gsm_ms_authenticated().
 * @update_subscriber: store the location data, cipher key and forbidden PLMNs of @subscriber on the SIM.
 * @sms_sent: the network answered gsm_ms_sms_send() with RP-ACK (@cause 0) or RP-ERROR with the RP @cause
 * of 24.011 8.2.5.4; a failure of the connection reports RP cause 41.
 * @sms_received: a short message @tpdu arrived from the service centre @smsc (24.011 8.2.5.1 address value);
 * answer with gsm_ms_sms_report().
 * @ussd: the network answered gsm_ms_ussd_send() or started a dialogue; @string is the USSD-String of 29.002
 * coded by the data coding scheme @dcs of 23.038 5, NULL with length 0 when the answer carries none.
 * @call: the state of @call changed.
 * @speech_channel: the network switched the traffic channel to speech, or back to signalling or off.
 * @speech_requested: fill @frame with the next 20 ms of speech for the network, on average every 20 ms; signalling
 * may take its place.
 * @speech_received: the next 20 ms of speech from the network, NULL when they are lost or signalling took their place.
 * @network_name: MM Information named the serving network: @name is the value of a Network Name IE of 24.008
 * 10.5.3.5a, @is_full tells the full name from the short one.
 * @plmn_list: a search for cells ended; @plmns are the PLMNs it found, @count of them.
 * @gprs_registration: the GPRS attachment changed, in the values of +CGREG.
 * @pdp_context: the PDP context of @nsapi went up with @address and the primary and secondary DNS servers in
 * @dns, or down.
 * @gprs_received: an IP packet arrived on the PDP context of @nsapi.
 */
struct GSMMsOps {
    void (*registration)(void *opaque, GSMMsRegistration state, const GSMMsCell *cell);
    void (*authenticate)(void *opaque, GSMMsDomain domain, const uint8_t rand[GSM48_RAND_BYTES]);
    void (*update_subscriber)(void *opaque, const GSMMsSubscriber *subscriber);
    void (*sms_sent)(void *opaque, uint8_t cause);
    void (*sms_received)(void *opaque, const uint8_t *smsc, size_t smsc_length, const uint8_t *tpdu, size_t length);
    void (*ussd)(void *opaque, GSMMsUssdResult result, uint8_t dcs, const uint8_t *string, size_t length);
    void (*call)(void *opaque, const GSMMsCall *call);
    void (*speech_channel)(void *opaque, bool is_on);
    void (*speech_requested)(void *opaque, GSMFrFrame *frame);
    void (*speech_received)(void *opaque, const GSMFrFrame *frame);
    void (*network_name)(void *opaque, bool is_full, const uint8_t *name, size_t length);
    void (*plmn_list)(void *opaque, const GSMMsPlmn *plmns, size_t count);
    void (*gprs_registration)(void *opaque, GSMMsRegistration state);
    void (*pdp_context)(
        void *opaque,
        uint8_t nsapi,
        bool is_active,
        const uint8_t address[GSM_MS_IPV4_BYTES],
        const uint8_t dns[GSM_MS_DNS_SERVERS][GSM_MS_IPV4_BYTES]
    );
    void (*gprs_received)(void *opaque, uint8_t nsapi, const uint8_t *packet, size_t length);
};

/**
 * gsm_ms_new: create a stack on @network that logs to a child of @parent_dbg.
 */
GSMMs *gsm_ms_new(GSMNetwork *network, const DebugChannel *parent_dbg, const GSMMsOps *ops, void *opaque);
void gsm_ms_free(GSMMs *ms);

/**
 * gsm_ms_start: switch the radio on for @subscriber: search a cell and register.
 */
void gsm_ms_start(GSMMs *ms, const GSMMsSubscriber *subscriber);

/**
 * gsm_ms_stop: switch the radio off at once.
 */
void gsm_ms_stop(GSMMs *ms);

/**
 * gsm_ms_detach: announce the switch off to the network if it asks for that, then switch the radio off;
 * GSMMsOps.registration reports GSM_MS_REGISTRATION_IDLE when it is off.
 */
void gsm_ms_detach(GSMMs *ms);

/**
 * gsm_ms_select_plmn: 23.122 4.4.3: select @plmn by hand, or select automatically when it is NULL, and search for
 * a cell; GSMMsOps.plmn_list reports the end of the search. Returns false when no search follows: the radio is off,
 * the SIM is invalid or the stack detaches.
 */
bool gsm_ms_select_plmn(GSMMs *ms, const uint8_t *plmn);

/**
 * gsm_ms_list_plmns: 23.122 4.4.3.1.2: search all carriers for the available PLMNs, then camp again; a connection
 * is waited for. Returns false with the radio off. GSMMsOps.plmn_list gives the result.
 */
bool gsm_ms_list_plmns(GSMMs *ms);

/**
 * gsm_ms_gprs_attach: 24.008 4.7.3: attach to GPRS; GSMMsOps.gprs_registration reports the result. Returns false
 * with the radio off.
 */
bool gsm_ms_gprs_attach(GSMMs *ms);

/**
 * gsm_ms_gprs_detach: 24.008 4.7.4.1: detach from GPRS. Returns false when the mobile is not attached; otherwise
 * GSMMsOps.gprs_registration reports the end of the detach.
 */
bool gsm_ms_gprs_detach(GSMMs *ms);

/**
 * gsm_ms_pdp_activate: 24.008 6.1.3.1: activate an IPv4 PDP context on @nsapi (5 to 15) for @apn, with the PAP
 * credentials @user and @password when either is not empty; GSMMsOps.pdp_context reports the result. Returns
 * false when the mobile is not attached, the context exists or the strings are too long.
 */
bool gsm_ms_pdp_activate(GSMMs *ms, uint8_t nsapi, const char *apn, const char *user, const char *password);

/**
 * gsm_ms_pdp_deactivate: 24.008 6.1.3.4: deactivate the PDP context of @nsapi; GSMMsOps.pdp_context reports the
 * end once the network confirms it or the requests run out. The NSAPI stays taken until then.
 */
void gsm_ms_pdp_deactivate(GSMMs *ms, uint8_t nsapi);

/**
 * gsm_ms_gprs_send: send the IP packet @packet on the PDP context of @nsapi; false without an active context.
 */
bool gsm_ms_gprs_send(GSMMs *ms, uint8_t nsapi, const uint8_t *packet, size_t length);

/**
 * gsm_ms_authenticated: the SIM answered the last GSMMsOps.authenticate of the @domain.
 */
void gsm_ms_authenticated(
    GSMMs *ms,
    GSMMsDomain domain,
    const uint8_t sres[GSM48_SRES_BYTES],
    const uint8_t kc[GSM_KC_BYTES]
);

/**
 * gsm_ms_sms_send: send the SMS-SUBMIT @tpdu through the service centre @smsc, an address value of
 * 24.011 8.2.5.2 (TON and NPI, then the digits). Returns false when another short message is in progress.
 */
bool gsm_ms_sms_send(GSMMs *ms, const uint8_t *smsc, size_t smsc_length, const uint8_t *tpdu, size_t tpdu_length);

/**
 * gsm_ms_sms_report: the answer to GSMMsOps.sms_received: RP-ACK for @cause 0, otherwise RP-ERROR with the RP
 * @cause of 24.011 8.2.5.4. @report is the SMS-DELIVER-REPORT TPDU for the network, or NULL for none.
 */
void gsm_ms_sms_report(GSMMs *ms, uint8_t cause, const uint8_t *report, size_t report_length);

/**
 * gsm_ms_ussd_send: start a USSD dialogue with @string coded by the data coding scheme @dcs, or answer the
 * GSM_MS_USSD_REQUEST of the network. Returns false when a dialogue is in progress that waits for no answer of the
 * user, or when the string is empty or longer than GSM_MS_USSD_STRING_MAX.
 */
bool gsm_ms_ussd_send(GSMMs *ms, uint8_t dcs, const uint8_t *string, size_t length);

/**
 * gsm_ms_ussd_cancel: end the USSD dialogue in progress, if any.
 */
void gsm_ms_ussd_cancel(GSMMs *ms);

/**
 * gsm_ms_call_dial: call @number, presenting the own number as @clir says; GSMMsOps.call reports how the call goes,
 * also a failure. Returns false beside another call or for a number that is empty or has other characters.
 */
bool gsm_ms_call_dial(GSMMs *ms, const GSMMsCallNumber *number, GSMMsClir clir);

/**
 * gsm_ms_call_answer: accept the incoming call. Returns false when none rings.
 */
bool gsm_ms_call_answer(GSMMs *ms);

/**
 * gsm_ms_call_hang_up: end or refuse the call with @cause; GSMMsOps.call reports GSM_MS_CALL_NONE once the network has
 * released it. Returns false without a call.
 */
bool gsm_ms_call_hang_up(GSMMs *ms, GSMMsCcCause cause);

/**
 * gsm_ms_call_send_dtmf: have the network send a tone of @duration_ms for each of @digits, out of GSM_MS_DTMF_DIGITS,
 * after the tones already asked for. Returns false without an active call or when too many tones wait.
 */
bool gsm_ms_call_send_dtmf(GSMMs *ms, const char *digits, uint32_t duration_ms);

/**
 * gsm_ms_call_hold_dtmf: as gsm_ms_call_send_dtmf for one digit, whose tone lasts until gsm_ms_call_release_dtmf.
 */
bool gsm_ms_call_hold_dtmf(GSMMs *ms, char digit);

/**
 * gsm_ms_call_release_dtmf: end the tone of gsm_ms_call_hold_dtmf, if any.
 */
void gsm_ms_call_release_dtmf(GSMMs *ms);

/**
 * gsm_ms_get_call: the current call, with GSM_MS_CALL_NONE when there is none.
 */
const GSMMsCall *gsm_ms_get_call(GSMMs *ms);
