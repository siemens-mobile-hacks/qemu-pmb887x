/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/fifo8.h"
#include "qemu/queue.h"
#include "qemu/timer.h"
#include "hw/char/uart-bus.h"
#include "hw/core/qdev.h"
#include "hw/gsm/gsm-ms.h"
#include "hw/modem/at.h"
#include "hw/modem/charset.h"
#include "hw/modem/cmux.h"
#include "hw/modem/ppp.h"
#include "hw/modem/sim-access.h"
#include "system/debug-channel.h"

#define TYPE_GSM_MODEM "gsm-modem"
OBJECT_DECLARE_TYPE(GsmModem, GsmModemClass, GSM_MODEM)

#define GSM_MODEM_PHONEBOOK_ENTRIES 100
#define GSM_MODEM_PHONEBOOK_NUMBER_MAX 40
#define GSM_MODEM_PHONEBOOK_TEXT_MAX 40
#define GSM_MODEM_SMS_ENTRIES 50
/* GSM 11.11 section 10.5.3: a record of EF SMS holds the status and 175 bytes of SMSC address and TPDU. */
#define GSM_MODEM_SMS_PDU_MAX 175
/* 24.008 10.5.1.3: MCC and MNC take the first three octets of a LAI. */
#define GSM_MODEM_PLMN_BYTES 3
/* An MCC, an MNC of up to three digits and the NUL. */
#define GSM_MODEM_PLMN_TEXT_SIZE 7
#define GSM_MODEM_NETWORK_NAME_MAX 64
#define GSM_MODEM_LOCK_CODE_MAX 8
/* GSM 11.14 section 5.2: the profile bytes the modem keeps for TERMINAL PROFILE. */
#define GSM_MODEM_TERMINAL_PROFILE_MAX 32
/* R75 AT^SGDCONT: contexts 0 to 4; context 0 is the default context, which +CGDCONT does not reach. */
#define GSM_MODEM_PDP_CONTEXTS 5
/* 3GPP TS 23.003 section 9.1: an APN has at most 100 octets. */
#define GSM_MODEM_APN_MAX 100
/* 3GPP TS 27.007 section 10.1.1: <PDP_addr> is dot-separated decimal octets, 16 of them for IPv6. */
#define GSM_MODEM_PDP_ADDRESS_MAX 63
/* 3GPP TS 27.007 sections 10.1.4 and 10.1.5: precedence, delay, reliability, peak and mean throughput. */
#define GSM_MODEM_QOS_PARAMETERS 5
/* 3GPP TS 27.007 section 8.15: the longest <time> is "yy/MM/dd,hh:mm:ss+zz". */
#define GSM_MODEM_TIME_MAX 20
/* The Siemens commands that no document describes keep their parameters as the TE sent them. */
#define GSM_MODEM_SIEMENS_SETTINGS 12
#define GSM_MODEM_SIEMENS_SETTING_MAX 64
/* A test IMEI whose last digit is the Luhn check digit of 3GPP TS 23.003 section 6.2.1. */
#define GSM_MODEM_DEFAULT_IMEI "490154203237518"

typedef struct GsmModemChannel GsmModemChannel;
typedef struct GsmModemCommand GsmModemCommand;
typedef struct GsmModemPhonebookEntry GsmModemPhonebookEntry;
typedef struct GsmModemPhonebook GsmModemPhonebook;
typedef struct GsmModemSms GsmModemSms;
typedef struct GsmModemLock GsmModemLock;
typedef struct GsmModemNetworkName GsmModemNetworkName;
typedef struct GsmModemPdpContext GsmModemPdpContext;
typedef struct GsmModemWaiter GsmModemWaiter;
typedef struct GsmModemWaiters GsmModemWaiters;

typedef AtResult coroutine_fn GsmModemCommandHandler(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
);

/* 3GPP TS 27.007 section 8.3 and Siemens R75 section 2.2.1: some commands work before the PIN is entered. */
struct GsmModemCommand {
    const char *name;
    GsmModemCommandHandler *handler;
    bool is_allowed_without_pin;
    bool is_sms;
};

/* 3GPP TS 27.005 section 3.2.5: the +CMS ERROR codes. */
enum GsmModemCmsError {
    GSM_MODEM_CMS_ME_FAILURE = 300,
    GSM_MODEM_CMS_OPERATION_NOT_ALLOWED = 302,
    GSM_MODEM_CMS_OPERATION_NOT_SUPPORTED = 303,
    GSM_MODEM_CMS_INVALID_PDU_PARAMETER = 304,
    GSM_MODEM_CMS_INVALID_TEXT_PARAMETER = 305,
    GSM_MODEM_CMS_SIM_NOT_INSERTED = 310,
    GSM_MODEM_CMS_SIM_PIN_REQUIRED = 311,
    GSM_MODEM_CMS_SIM_FAILURE = 313,
    GSM_MODEM_CMS_SIM_BUSY = 314,
    GSM_MODEM_CMS_SIM_PUK_REQUIRED = 316,
    GSM_MODEM_CMS_MEMORY_FAILURE = 320,
    GSM_MODEM_CMS_INVALID_INDEX = 321,
    GSM_MODEM_CMS_MEMORY_FULL = 322,
    GSM_MODEM_CMS_SMSC_ADDRESS_UNKNOWN = 330,
    GSM_MODEM_CMS_NO_NETWORK_SERVICE = 331,
    GSM_MODEM_CMS_NO_CNMA_EXPECTED = 340,
    GSM_MODEM_CMS_UNKNOWN = 500,
};

/*
 * 3GPP TS 27.007 section 8.11 and Siemens R75 AT^SPBS: the phonebook memories; the books after RC are the Siemens
 * ones that only AT^SPBS selects.
 */
enum GsmModemPhonebookStorage {
    GSM_MODEM_PB_SM,
    GSM_MODEM_PB_FD,
    GSM_MODEM_PB_ON,
    GSM_MODEM_PB_LD,
    GSM_MODEM_PB_SD,
    GSM_MODEM_PB_EN,
    GSM_MODEM_PB_ME,
    GSM_MODEM_PB_DC,
    GSM_MODEM_PB_MC,
    GSM_MODEM_PB_RC,
    GSM_MODEM_PB_BL,
    GSM_MODEM_PB_CD,
    GSM_MODEM_PB_MD,
    GSM_MODEM_PB_MS,
    GSM_MODEM_PB_OW,
    GSM_MODEM_PB_BD,
    GSM_MODEM_PB_MB,
    GSM_MODEM_PB_COUNT,
};

/* 3GPP TS 27.005 section 3.2.2: the message storages. */
enum GsmModemSmsStorage {
    GSM_MODEM_SMS_SM,
    GSM_MODEM_SMS_ME,
    GSM_MODEM_SMS_MT,
    GSM_MODEM_SMS_BM,
    GSM_MODEM_SMS_SR,
};

/* 3GPP TS 27.005 section 3.1: the status of a stored message. */
enum GsmModemSmsStatus {
    GSM_MODEM_SMS_REC_UNREAD = 0,
    GSM_MODEM_SMS_REC_READ = 1,
    GSM_MODEM_SMS_STO_UNSENT = 2,
    GSM_MODEM_SMS_STO_SENT = 3,
    GSM_MODEM_SMS_ALL = 4,
};

/* 3GPP TS 27.007 section 7.4: the locks of the ME (GSM 02.22) and the phone code. */
enum GsmModemLockFacility {
    GSM_MODEM_LOCK_PS,
    GSM_MODEM_LOCK_PF,
    GSM_MODEM_LOCK_PN,
    GSM_MODEM_LOCK_PU,
    GSM_MODEM_LOCK_PP,
    GSM_MODEM_LOCK_PC,
    GSM_MODEM_LOCK_COUNT,
};

struct GsmModemPhonebookEntry {
    bool is_used;
    char number[GSM_MODEM_PHONEBOOK_NUMBER_MAX + 1];
    uint8_t type;
    gunichar text[GSM_MODEM_PHONEBOOK_TEXT_MAX];
    size_t text_size;
};

struct GsmModemPhonebook {
    GsmModemPhonebookEntry entries[GSM_MODEM_PHONEBOOK_ENTRIES];
};

struct GsmModemSms {
    bool is_used;
    enum GsmModemSmsStatus status;
    uint8_t pdu[GSM_MODEM_SMS_PDU_MAX];
    size_t pdu_size;
};

/* 3GPP TS 27.007 section 7.3: <mode> of +COPS. */
enum GsmCopsMode {
    GSM_COPS_AUTOMATIC = 0,
    GSM_COPS_MANUAL = 1,
    GSM_COPS_DEREGISTER = 2,
    GSM_COPS_SET_FORMAT = 3,
    GSM_COPS_MANUAL_AUTOMATIC = 4,
};

/* 24.008 9.2.15a: a name the network gave itself for the PLMN of the cell it was received in. */
struct GsmModemNetworkName {
    uint8_t plmn[GSM_MODEM_PLMN_BYTES];
    gunichar chars[GSM_MODEM_NETWORK_NAME_MAX];
    size_t length;
};

struct GsmModemLock {
    bool is_active;
    char code[GSM_MODEM_LOCK_CODE_MAX + 1];
};

/* 3GPP TS 27.007 section 10.1.1: <PDP_type>. */
enum GsmModemPdpType {
    GSM_MODEM_PDP_IP,
    GSM_MODEM_PDP_PPP,
};

/* 3GPP TS 27.007 section 10.1.17 and R75 AT+CGCLASS: <class>. */
enum GsmModemGprsClass {
    GSM_MODEM_GPRS_CLASS_B,
    GSM_MODEM_GPRS_CLASS_CG,
    GSM_MODEM_GPRS_CLASS_CC,
};

/* 3GPP TS 27.007 sections 10.1.1, 10.1.4 and 10.1.5: a PDP context and its quality of service profiles. */
struct GsmModemPdpContext {
    bool is_defined;
    enum GsmModemPdpType type;
    char apn[GSM_MODEM_APN_MAX + 1];
    char address[GSM_MODEM_PDP_ADDRESS_MAX + 1];
    uint8_t data_compression;
    uint8_t header_compression;
    bool is_qos_min_defined;
    uint8_t qos_min[GSM_MODEM_QOS_PARAMETERS];
    bool is_qos_requested_defined;
    uint8_t qos_requested[GSM_MODEM_QOS_PARAMETERS];
    bool is_activating;
    bool is_active;
    bool is_deactivating;
    uint8_t active_address[GSM_MS_IPV4_BYTES];
    uint8_t active_dns[GSM_MS_DNS_SERVERS][GSM_MS_IPV4_BYTES];
};

/* The accessory codes of "^SACD: 3,<accessory>,<state>", doc/sx1.ipc.ods of linux-on-sx1. */
enum SiemensAccessory {
    SIEMENS_ACCESSORY_COM_CABLE = 1,
    SIEMENS_ACCESSORY_USB_CABLE = 15,
    SIEMENS_ACCESSORY_HEADSET = 31,
    SIEMENS_ACCESSORIES,
};

/* 3GPP TS 27.007 sections 7.6 to 7.12: the presentation settings the TA keeps per channel. */
enum GsmModemPresentation {
    GSM_MODEM_CLIP,
    GSM_MODEM_CLIR,
    GSM_MODEM_COLP,
    GSM_MODEM_CCWA,
    GSM_MODEM_CSSN,
    GSM_MODEM_PRESENTATION_COUNT,
};

struct GsmModemWaiter {
    Coroutine *coroutine;
    QSLIST_ENTRY(GsmModemWaiter) next;
};

/* The coroutines that wait for a change of the stack; each checks its own condition again when woken. */
struct GsmModemWaiters {
    QSLIST_HEAD(, GsmModemWaiter) list;
};

/*
 * One TE connection: the plain line before +CMUX, or one DLCI of the multiplexer.
 * @is_ussd_hex: +CUSD shows the USSD-String octets in hexadecimal whatever the data coding scheme.
 */
struct GsmModemChannel {
    GsmModem *modem;
    uint8_t dlci;
    AtServer at;

    enum Charset charset;
    enum GsmModemPhonebookStorage phonebook;
    enum GsmModemSmsStorage sms_storages[3];
    bool is_sms_text_mode;
    bool is_sms_text_header_shown;
    uint8_t csmp[4];
    uint8_t cbs_mode;
    uint8_t cnmi[5];
    uint8_t creg;
    uint8_t cops_format;
    uint8_t presentation[GSM_MODEM_PRESENTATION_COUNT];
    uint8_t cmer[5];
    bool is_aoc_reporting;
    bool is_call_meter_warning;
    bool is_emergency_reporting;
    bool is_card_status_reporting;
    bool is_acm_reporting;
    bool is_sms_overflow_reporting;
    uint8_t cbst[3];
    uint8_t fclass;
    bool is_ussd_reporting;
    bool is_ussd_hex;
    bool is_time_zone_reporting;
    uint8_t cgerep[2];
    uint8_t cgreg;
    bool is_als_reporting;
    uint8_t accessory_mode;
};

struct GsmModem {
    DeviceState parent_obj;
    DebugChannel dbg;
    UARTPort uart;
    qemu_irq txd;
    qemu_irq rts;

    Fifo8 tx_fifo;
    QEMUTimer tx_timer;
    int64_t tx_frame_end_ns;
    bool is_tx_busy;
    bool is_cts_active;
    uint32_t baud;

    bool is_mux;
    QEMUBH *mux_bh;
    CmuxServer cmux;
    GsmModemChannel channels[CMUX_DLCIS];

    SimAccess sim;
    uint8_t functionality;
    bool is_card_reported_present;
    uint32_t connected_accessories;
    bool is_reported_registered;
    GSMMsRegistration reported_registration;
    uint32_t reported_location;

    GSMNetwork *network;
    GSMMs *ms;
    bool is_radio_on;
    bool is_ms_running;
    bool is_ms_starting;
    bool is_sim_stop_pending;
    uint32_t subscriber_writes;
    GSMMsRegistration network_registration;
    bool has_network_cell;
    GSMMsCell network_cell;
    GsmModemNetworkName network_full_name;
    GsmModemNetworkName network_short_name;
    enum GsmCopsMode cops_mode;
    GSMMsPlmn plmns[GSM_MS_PLMNS_MAX];
    size_t plmn_count;
    GsmModemWaiters plmn_waiters;
    uint32_t plmn_searches;
    Coroutine *sms_sender;
    bool is_sms_sending;
    uint8_t sms_cause;
    uint8_t sms_reference;
    uint8_t sms_routing_dlci;
    uint8_t sms_service;
    bool is_cnma_expected;
    QEMUTimer cnma_timer;

    char *manufacturer;
    char *model;
    char *revision;
    char *imei;

    GsmModemPhonebook me_phonebooks[GSM_MODEM_PB_COUNT];
    GsmModemSms me_sms[GSM_MODEM_SMS_ENTRIES];
    GsmModemLock locks[GSM_MODEM_LOCK_COUNT];
    uint32_t ccm;
    bool is_voice_mail_enabled;
    char voice_mail_number[GSM_MODEM_PHONEBOOK_NUMBER_MAX + 1];
    uint8_t voice_mail_type;
    uint8_t terminal_profile[GSM_MODEM_TERMINAL_PROFILE_MAX];
    size_t terminal_profile_size;
    bool is_usat_active;
    uint8_t usat_dlci;

    GsmModemPdpContext pdp_contexts[GSM_MODEM_PDP_CONTEXTS];
    PppServer ppp;
    GsmModemChannel *ppp_channel;
    bool is_online_command;
    uint32_t escape_count;
    int64_t escape_last_ns;
    QEMUTimer escape_timer;
    size_t ppp_cid;
    bool is_gprs_attached;
    GSMMsRegistration gprs_registration;
    GSMMsRegistration reported_gprs_registration;
    uint32_t reported_gprs_location;
    GsmModemWaiters gprs_waiters;
    enum GsmModemGprsClass gprs_class;
    uint8_t mo_sms_service;
    int64_t clock_offset_s;
    int time_zone_quarters;
    bool is_time_zone_update;
    bool is_alarm_set;
    char alarm_time[GSM_MODEM_TIME_MAX + 1];
    bool is_vibration_enabled;
    uint8_t als_line;
    uint8_t audio_device;
    uint8_t audio_volume;
    char siemens_settings[GSM_MODEM_SIEMENS_SETTINGS][GSM_MODEM_SIEMENS_SETTING_MAX + 1];
};

struct GsmModemClass {
    DeviceClass parent_class;

    const char *manufacturer;
    const char *model;
    const char *revision;

    const GsmModemCommand *vendor_commands;
    size_t vendor_commands_count;
    bool is_mux_at_start;
    /* The DLCIs that carry no AT commands; receive_data takes their data. */
    uint64_t data_dlcis;
    void (*receive_data)(GsmModem *s, uint8_t dlci, const uint8_t *data, size_t size);
    void (*handle_sim_state)(GsmModem *s, enum SimAccessState state);
    void (*handle_registration)(GsmModem *s, bool is_registered);
    void (*reset)(GsmModem *s);
    /* The settings of AT&F with a nonzero profile on top of the factory ones. */
    void (*apply_profile)(GsmModemChannel *channel, unsigned profile);
};

void gsm_modem_send(GsmModem *s, uint8_t dlci, const uint8_t *data, size_t size);
void coroutine_fn gsm_modem_waiters_wait(GsmModemWaiters *waiters);
void gsm_modem_waiters_wake(GsmModemWaiters *waiters);
bool gsm_modem_is_at_channel(GsmModem *s, uint8_t dlci);
void gsm_modem_schedule_mux_start(GsmModem *s);
const GsmModemCommand *gsm_modem_find_command(const GsmModemCommand *commands, size_t count, const char *name);

AtResult gsm_modem_get_sim_error(GsmModem *s);
AtResult gsm_modem_get_sms_sim_error(GsmModem *s);
AtResult gsm_modem_sw_to_result(uint16_t sw);
void gsm_modem_append_quoted_text(GsmModemChannel *channel, GString *response, const gunichar *chars, size_t count);

extern const GsmModemCommand gsm_modem_general_commands[];
extern const size_t gsm_modem_general_commands_count;
extern const GsmModemCommand gsm_modem_sim_commands[];
extern const size_t gsm_modem_sim_commands_count;
extern const GsmModemCommand gsm_modem_phonebook_commands[];
extern const size_t gsm_modem_phonebook_commands_count;
extern const GsmModemCommand gsm_modem_sms_commands[];
extern const size_t gsm_modem_sms_commands_count;
extern const GsmModemCommand gsm_modem_siemens_commands[];
extern const size_t gsm_modem_siemens_commands_count;
extern const GsmModemCommand gsm_modem_call_commands[];
extern const size_t gsm_modem_call_commands_count;
extern const GsmModemCommand gsm_modem_gprs_commands[];
extern const size_t gsm_modem_gprs_commands_count;

void gsm_modem_reset_channel_settings(GsmModemChannel *channel);
bool gsm_modem_is_registered(GsmModem *s);
void gsm_modem_update_registration(GsmModem *s);
uint32_t gsm_modem_get_location(GsmModem *s);
void gsm_modem_report_gprs_registration(GsmModem *s);
const char *gsm_modem_get_imei(GsmModem *s);
void gsm_modem_network_init(GsmModem *s);
void gsm_modem_network_finalize(GsmModem *s);
void gsm_modem_update_radio(GsmModem *s);
void gsm_modem_finish_sim_stop(GsmModem *s);
void gsm_modem_cancel_plmn_wait(GsmModem *s);
void gsm_modem_gprs_handle_registration(void *opaque, GSMMsRegistration state);
AtResult coroutine_fn gsm_modem_gprs_handle_dial(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
);
AtResult coroutine_fn gsm_modem_gprs_handle_online(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
);
AtResult coroutine_fn gsm_modem_gprs_handle_hook(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
);
void gsm_modem_gprs_init(GsmModem *s);
void gsm_modem_gprs_finalize(GsmModem *s);
void gsm_modem_gprs_hang_up(GsmModem *s);
void gsm_modem_gprs_end_call(GsmModem *s);
void gsm_modem_handle_ussd(void *opaque, GSMMsUssdResult result, uint8_t dcs, const uint8_t *string, size_t length);
void gsm_modem_gprs_handle_pdp_context(
    void *opaque,
    uint8_t nsapi,
    bool is_active,
    const uint8_t address[GSM_MS_IPV4_BYTES],
    const uint8_t dns[GSM_MS_DNS_SERVERS][GSM_MS_IPV4_BYTES]
);
void gsm_modem_gprs_handle_packet(void *opaque, uint8_t nsapi, const uint8_t *packet, size_t length);
void gsm_modem_gprs_reset(GsmModem *s);
void gsm_modem_plmn_to_text(const uint8_t *plmn, char *text);
bool gsm_modem_plmn_from_text(const char *text, uint8_t *plmn);
void gsm_modem_sms_handle_sent(void *opaque, uint8_t cause);
void gsm_modem_sms_handle_cnma_timeout(void *opaque);
void gsm_modem_sms_deliver(void *opaque, const uint8_t *smsc, size_t smsc_length, const uint8_t *tpdu, size_t length);
void gsm_modem_get_local_time(GsmModem *s, struct tm *tm);
AtResult coroutine_fn gsm_modem_handle_pdp_context(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response,
    size_t first_cid
);

AtResult coroutine_fn gsm_modem_sms_list(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response,
    const char *prefix,
    bool keep_unread
);
AtResult coroutine_fn gsm_modem_sms_read(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response,
    const char *prefix,
    bool keep_unread
);
bool coroutine_fn gsm_modem_sms_is_memory_full(GsmModem *s);

const char *gsm_modem_phonebook_get_name(enum GsmModemPhonebookStorage storage);
bool gsm_modem_phonebook_find(const char *name, enum GsmModemPhonebookStorage *storage);
AtResult coroutine_fn gsm_modem_phonebook_select(
    GsmModemChannel *channel,
    enum GsmModemPhonebookStorage storage,
    const char *password
);
AtResult coroutine_fn gsm_modem_phonebook_get_size(
    GsmModem *s,
    enum GsmModemPhonebookStorage storage,
    size_t *total,
    size_t *used,
    size_t *text_max
);
AtResult coroutine_fn gsm_modem_phonebook_read(
    GsmModem *s,
    enum GsmModemPhonebookStorage storage,
    size_t first,
    size_t count,
    GsmModemPhonebookEntry *entries
);
void gsm_modem_phonebook_append_entry(
    GsmModemChannel *channel,
    GString *response,
    const char *prefix,
    size_t index,
    const GsmModemPhonebookEntry *entry
);
void coroutine_fn gsm_modem_poll_proactive(GsmModem *s);
bool gsm_modem_decode_plmn(const uint8_t *plmn, char *text);
bool gsm_modem_encode_plmn(const char *text, uint8_t *plmn);
AtResult coroutine_fn gsm_modem_read_plmn_list(SimAccess *sim, uint8_t *list, size_t *count);
void gsm_modem_siemens_report_card(GsmModem *s, enum SimAccessState state);
void gsm_modem_siemens_report_accessory(GsmModem *s, enum SiemensAccessory accessory, bool is_connected);
void coroutine_fn gsm_modem_get_home_plmn(GsmModem *s, char *plmn);
void coroutine_fn gsm_modem_append_operator_list(GsmModemChannel *channel, GString *response, const char *prefix);
AtResult coroutine_fn gsm_modem_handle_lock(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response,
    const char *prefix
);
AtResult coroutine_fn gsm_modem_handle_password(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response,
    const char *prefix
);
