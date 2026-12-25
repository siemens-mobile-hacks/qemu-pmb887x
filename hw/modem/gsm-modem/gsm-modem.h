/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/fifo8.h"
#include "qemu/timer.h"
#include "hw/char/uart-bus.h"
#include "hw/core/qdev.h"
#include "system/debug-channel.h"

#include "at.h"
#include "charset.h"
#include "cmux.h"
#include "sim-access.h"

#define TYPE_GSM_MODEM "gsm-modem"
OBJECT_DECLARE_TYPE(GsmModem, GsmModemClass, GSM_MODEM)

#define GSM_MODEM_PHONEBOOK_ENTRIES 100
#define GSM_MODEM_PHONEBOOK_NUMBER_MAX 40
#define GSM_MODEM_PHONEBOOK_TEXT_MAX 40
#define GSM_MODEM_SMS_ENTRIES 50
/* GSM 11.11 section 10.5.3: a record of EF SMS holds the status and 175 bytes of SMSC address and TPDU. */
#define GSM_MODEM_SMS_PDU_MAX 175
#define GSM_MODEM_LOCK_CODE_MAX 8
/* GSM 11.14 section 5.2: the profile bytes the modem keeps for TERMINAL PROFILE. */
#define GSM_MODEM_TERMINAL_PROFILE_MAX 32
/* A test IMEI whose last digit is the Luhn check digit of 3GPP TS 23.003 section 6.2.1. */
#define GSM_MODEM_DEFAULT_IMEI "490154203237518"

typedef struct GsmModemChannel GsmModemChannel;
typedef struct GsmModemCommand GsmModemCommand;
typedef struct GsmModemPhonebookEntry GsmModemPhonebookEntry;
typedef struct GsmModemPhonebook GsmModemPhonebook;
typedef struct GsmModemSms GsmModemSms;
typedef struct GsmModemLock GsmModemLock;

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

struct GsmModemLock {
    bool is_active;
    char code[GSM_MODEM_LOCK_CODE_MAX + 1];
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

/* One TE connection: the plain line before +CMUX, or one DLCI of the multiplexer. */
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
    void (*reset)(GsmModem *s);
};

void gsm_modem_send(GsmModem *s, uint8_t dlci, const uint8_t *data, size_t size);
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

void gsm_modem_reset_channel_settings(GsmModemChannel *channel);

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
