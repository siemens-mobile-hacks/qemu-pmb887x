/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/coroutine.h"
#include "qemu/main-loop.h"
#include "qemu/aio.h"

#include "hw/modem/gsm-modem.h"

/* GSM 11.11 sections 10.5.3 to 10.5.6: EF SMS, SMSP, SMSS and CBMI. */
#define SMS_EF_SMS 0x6F3C
#define SMS_EF_SMSP 0x6F42
#define SMS_EF_SMSS 0x6F43
#define SMS_EF_CBMI 0x6F45
#define SMS_RECORD_SIZE 176
#define SMS_RECORD_UNUSED 0xFF
#define SMS_SMSP_TAIL 28
#define SMS_SMSP_SCA_OFFSET 13
#define SMS_SMSP_SCA_ABSENT 0x02
#define SMS_ADDRESS_SIZE 12
#define SMS_SMSS_MEMORY_AVAILABLE 0x01
#define SMS_CBMI_MAX 64
#define SMS_ADDRESS_DIGITS_MAX 20

/* GSM 11.11 section 10.5.3: the status byte of a record of EF SMS. */
enum SmsRecordStatus {
    SMS_RECORD_FREE = 0x00,
    SMS_RECORD_RECEIVED_READ = 0x01,
    SMS_RECORD_RECEIVED_UNREAD = 0x03,
    SMS_RECORD_SENT = 0x05,
    SMS_RECORD_UNSENT = 0x07,
};

/* 3GPP TS 23.040 section 9.2.3.1: TP-MTI in a message the MS stores. */
enum SmsMessageType {
    SMS_DELIVER = 0,
    SMS_SUBMIT = 1,
    SMS_STATUS_REPORT = 2,
};

#define SMS_FO_MTI 0x03
#define SMS_FO_VPF 0x18
#define SMS_FO_VPF_RELATIVE 0x10
#define SMS_FO_UDHI 0x40
#define SMS_DCS_ALPHABET 0x0C
#define SMS_DCS_UCS2 0x08
/* 3GPP TS 23.038 section 4: the coding groups that carry a message class in bits 1 and 0. */
#define SMS_DCS_GROUP_MASK 0xC0
#define SMS_DCS_GROUP_GENERAL 0x00
#define SMS_DCS_HAS_CLASS 0x10
#define SMS_DCS_CODING_GROUP_MASK 0xF0
#define SMS_DCS_GROUP_CLASS 0xF0
#define SMS_DCS_CLASS_MASK 0x03
#define SMS_DCS_CLASS_2 0x02
#define SMS_DCS_CLASS_3 0x03
/* 3GPP TS 23.038 section 4: the coding groups 1100 and 1101 store a message waiting indication. */
#define SMS_DCS_WAITING_GROUP_MASK 0xE0
#define SMS_DCS_GROUP_WAITING_STORE 0xC0
#define SMS_TON_ALPHANUMERIC 0x50
#define SMS_TON_MASK 0x70
#define SMS_TON_INTERNATIONAL 0x10
#define SMS_SCTS_SIZE 7
#define SMS_TYPE_UNKNOWN 129
#define SMS_TYPE_INTERNATIONAL 145
/* 3GPP TS 24.008 10.5.4.7: a type-of-address octet has its bit 8 set. */
#define SMS_TOA_MIN 128
#define SMS_TOA_MAX 255
#define SMS_TEXT_MAX 160
#define SMS_RECORD_USED 0x01
/* 3GPP TS 23.040 section 9.2.3.24: the user data of one message holds at most 140 octets. */
#define SMS_USER_DATA_MAX 140
/* 3GPP TS 23.040 sections 9.2.2.2 and 9.2.2.4: TP-MR follows the first octet of an SMS-SUBMIT and an SMS-COMMAND. */
#define SMS_MR 1
/* 3GPP TS 27.005 section 3.4.1: the positions of <mt> and <ds> in the +CNMI parameters. */
#define SMS_CNMI_MT 1
#define SMS_CNMI_DS 3
/* 3GPP TS 27.005 section 3.2.1: service 1 makes the TE acknowledge every routed message with +CNMA. */
#define SMS_SERVICE_PHASE_2_PLUS 1
/* 3GPP TS 27.005 section 3.4.4: +CNMA 2 rejects the message. */
#define SMS_CNMA_REJECT 2
/*
 * 3GPP TS 24.011 section 10: the network waits at least 12 s (TR2M lower bound) for the answer to its RP-DATA, so the
 * ME gives up on the TE before that.
 */
#define SMS_CNMA_TIMEOUT_NS (10 * NANOSECONDS_PER_SECOND)

/*
 * 3GPP TS 27.005 section 3.4.1: <mt> 1 stores a delivered message and reports +CMTI, 2 routes it as +CMT, 3 routes
 * class 3 messages; a message that is not routed is stored and reported as with 1.
 */
enum SmsCnmiMt {
    SMS_CNMI_MT_NONE = 0,
    SMS_CNMI_MT_STORE = 1,
    SMS_CNMI_MT_ROUTE = 2,
    SMS_CNMI_MT_ROUTE_CLASS_3 = 3,
};

typedef struct SmsDelivery SmsDelivery;

struct SmsDelivery {
    GsmModem *s;
    GsmModemSms sms;
};

/* 3GPP TS 24.008 Table 10.5.118: the BCD digits of an address; F fills the last octet. */
static const char sms_bcd_digits[] = "0123456789*#abc";

static const char *const sms_storage_names[] = {
    [GSM_MODEM_SMS_SM] = "SM",
    [GSM_MODEM_SMS_ME] = "ME",
    [GSM_MODEM_SMS_MT] = "MT",
    [GSM_MODEM_SMS_BM] = "BM",
    [GSM_MODEM_SMS_SR] = "SR",
};

/* 3GPP TS 27.005 section 3.1: <stat> in text mode. */
static const char *const sms_status_names[] = {
    [GSM_MODEM_SMS_REC_UNREAD] = "REC UNREAD",
    [GSM_MODEM_SMS_REC_READ] = "REC READ",
    [GSM_MODEM_SMS_STO_UNSENT] = "STO UNSENT",
    [GSM_MODEM_SMS_STO_SENT] = "STO SENT",
    [GSM_MODEM_SMS_ALL] = "ALL",
};

typedef struct SmsTpdu SmsTpdu;

struct SmsTpdu {
    enum SmsMessageType type;
    uint8_t fo;
    char address[SMS_ADDRESS_DIGITS_MAX + 2];
    uint8_t address_type;
    uint8_t pid;
    uint8_t dcs;
    uint8_t scts[SMS_SCTS_SIZE];
    uint8_t vp;
    uint8_t udl;
    const uint8_t *ud;
    size_t ud_size;
};

static enum GsmModemSmsStatus sms_record_to_status(uint8_t status) {
    switch (status & 0x07) {
        case SMS_RECORD_RECEIVED_READ:
            return GSM_MODEM_SMS_REC_READ;
        case SMS_RECORD_RECEIVED_UNREAD:
            return GSM_MODEM_SMS_REC_UNREAD;
        case SMS_RECORD_SENT:
            return GSM_MODEM_SMS_STO_SENT;
        default:
            return GSM_MODEM_SMS_STO_UNSENT;
    }
}

static uint8_t sms_status_to_record(enum GsmModemSmsStatus status) {
    switch (status) {
        case GSM_MODEM_SMS_REC_UNREAD:
            return SMS_RECORD_RECEIVED_UNREAD;
        case GSM_MODEM_SMS_REC_READ:
            return SMS_RECORD_RECEIVED_READ;
        case GSM_MODEM_SMS_STO_SENT:
            return SMS_RECORD_SENT;
        default:
            return SMS_RECORD_UNSENT;
    }
}

/* 3GPP TS 23.040 section 9.1.2.5: the length counts semi-octets; an alphanumeric address is packed GSM 7-bit. */
static size_t sms_decode_address(const uint8_t *data, size_t max, char *text, uint8_t *type) {
    size_t digits = data[0];
    size_t size = 2 + DIV_ROUND_UP(digits, 2);
    char *p = text;

    if (size > max || digits > SMS_ADDRESS_DIGITS_MAX)
        return 0;
    *type = data[1];
    if ((*type & SMS_TON_MASK) == SMS_TON_ALPHANUMERIC) {
        uint8_t septets[SMS_ADDRESS_DIGITS_MAX];
        gunichar chars[SMS_ADDRESS_DIGITS_MAX];
        size_t count = digits * 4 / 7;
        charset_unpack_gsm7(&data[2], count, 0, septets);
        size_t length = charset_gsm7_to_unicode(septets, count, chars, ARRAY_SIZE(chars));
        for (size_t i = 0; i < length; i++)
            *p++ = chars[i] < 0x80 ? chars[i] : '?';
        *p = '\0';
        return size;
    }
    if ((*type & SMS_TON_MASK) == SMS_TON_INTERNATIONAL)
        *p++ = '+';
    for (size_t i = 0; i < digits; i++) {
        uint8_t digit = (i & 1) ? data[2 + i / 2] >> 4 : data[2 + i / 2] & 0x0F;
        *p++ = digit < strlen(sms_bcd_digits) ? sms_bcd_digits[digit] : '?';
    }
    *p = '\0';
    return size;
}

static size_t sms_encode_address(const char *text, uint8_t type, uint8_t *data) {
    size_t digits = 0;

    if (*text == '+')
        text++;
    data[1] = type;
    for (; *text && digits < SMS_ADDRESS_DIGITS_MAX; text++) {
        const char *digit = strchr(sms_bcd_digits, g_ascii_tolower(*text));
        if (!digit)
            return 0;
        uint8_t value = digit - sms_bcd_digits;
        uint8_t *byte = &data[2 + digits / 2];
        *byte = (digits & 1) ? ((*byte & 0x0F) | (value << 4)) : (0xF0 | value);
        digits++;
    }
    data[0] = digits;
    return 2 + DIV_ROUND_UP(digits, 2);
}

/* 3GPP TS 23.040 section 9.2.3.12: the relative validity period is one octet, the others seven. */
static size_t sms_validity_period_size(uint8_t fo) {
    switch (fo & SMS_FO_VPF) {
        case 0:
            return 0;
        case SMS_FO_VPF_RELATIVE:
            return 1;
        default:
            return SMS_SCTS_SIZE;
    }
}

/* 3GPP TS 23.038 section 4: GSM 7-bit user data counts septets, the other alphabets octets. */
static size_t sms_user_data_size(uint8_t dcs, uint8_t udl) {
    if ((dcs & SMS_DCS_ALPHABET) == 0)
        return DIV_ROUND_UP(udl * 7, 8);
    return udl;
}

/* 3GPP TS 23.040 sections 9.2.2.1 to 9.2.2.3: SMS-DELIVER, SMS-SUBMIT and SMS-STATUS-REPORT. */
static bool sms_decode_tpdu(const uint8_t *data, size_t max, SmsTpdu *tpdu, size_t *length) {
    size_t p = 0;

    *tpdu = (SmsTpdu) { 0 };
    if (max < 2)
        return false;
    tpdu->fo = data[p++];
    tpdu->type = tpdu->fo & SMS_FO_MTI;
    if (tpdu->type == SMS_SUBMIT || tpdu->type == SMS_STATUS_REPORT)
        p++;

    size_t address_size = sms_decode_address(&data[p], max - p, tpdu->address, &tpdu->address_type);
    if (!address_size)
        return false;
    p += address_size;

    if (tpdu->type == SMS_STATUS_REPORT) {
        if (p + 2 * SMS_SCTS_SIZE + 1 > max)
            return false;
        memcpy(tpdu->scts, &data[p], SMS_SCTS_SIZE);
        *length = p + 2 * SMS_SCTS_SIZE + 1;
        return true;
    }
    if (p + 2 > max)
        return false;
    tpdu->pid = data[p++];
    tpdu->dcs = data[p++];
    if (tpdu->type == SMS_DELIVER) {
        if (p + SMS_SCTS_SIZE > max)
            return false;
        memcpy(tpdu->scts, &data[p], SMS_SCTS_SIZE);
        p += SMS_SCTS_SIZE;
    } else {
        size_t vp_size = sms_validity_period_size(tpdu->fo);
        if (vp_size == 1 && p < max)
            tpdu->vp = data[p];
        p += vp_size;
    }
    if (p >= max)
        return false;
    tpdu->udl = data[p++];
    tpdu->ud = &data[p];
    tpdu->ud_size = sms_user_data_size(tpdu->dcs, tpdu->udl);
    if (p + tpdu->ud_size > max)
        return false;
    *length = p + tpdu->ud_size;
    return true;
}

/* 3GPP TS 27.005 section 4.1: <pdu> is the SMSC address of 3GPP TS 24.011 followed by the TPDU. */
static bool sms_get_tpdu(const GsmModemSms *sms, SmsTpdu *tpdu, size_t *tpdu_length) {
    size_t sca_size = 1 + sms->pdu[0];

    if (sca_size >= sms->pdu_size)
        return false;
    return sms_decode_tpdu(&sms->pdu[sca_size], sms->pdu_size - sca_size, tpdu, tpdu_length);
}

static AtResult coroutine_fn sms_get_sim_capacity(GsmModem *s, size_t *total) {
    SimAccessFile file;
    uint16_t sw;

    if (!sim_access_select(&s->sim, SMS_EF_SMS, &file, &sw))
        return at_cms_error(GSM_MODEM_CMS_SIM_FAILURE);
    *total = sw == GSM11_STATUS_SUCCESS ? file.record_count : 0;
    return at_ok();
}

static AtResult coroutine_fn sms_get_capacity(GsmModem *s, enum GsmModemSmsStorage storage, size_t *total) {
    size_t sim_total;

    switch (storage) {
        case GSM_MODEM_SMS_SM:
            return sms_get_sim_capacity(s, total);
        case GSM_MODEM_SMS_ME:
            *total = GSM_MODEM_SMS_ENTRIES;
            return at_ok();
        case GSM_MODEM_SMS_MT: {
            AtResult result = sms_get_sim_capacity(s, &sim_total);
            *total = sim_total + GSM_MODEM_SMS_ENTRIES;
            return result;
        }
        default:
            *total = 0;
            return at_ok();
    }
}

/* Resolves an index of MT to the SM records first, then the ME memory. */
static AtResult coroutine_fn sms_resolve(
    GsmModem *s,
    enum GsmModemSmsStorage storage,
    size_t index,
    enum GsmModemSmsStorage *base,
    size_t *base_index
) {
    size_t sim_total;

    *base = storage;
    *base_index = index;
    if (storage != GSM_MODEM_SMS_MT)
        return at_ok();
    AtResult result = sms_get_sim_capacity(s, &sim_total);
    if (result.code != AT_RESULT_OK)
        return result;
    if (index > sim_total) {
        *base = GSM_MODEM_SMS_ME;
        *base_index = index - sim_total;
    } else {
        *base = GSM_MODEM_SMS_SM;
    }
    return at_ok();
}

static size_t sms_record_pdu_size(const uint8_t *pdu, size_t max) {
    GsmModemSms sms = { .pdu_size = max };
    SmsTpdu tpdu;
    size_t length;

    memcpy(sms.pdu, pdu, max);
    if (!sms_get_tpdu(&sms, &tpdu, &length))
        return max;
    return 1 + pdu[0] + length;
}

static AtResult coroutine_fn sms_read(GsmModem *s, enum GsmModemSmsStorage storage, size_t index, GsmModemSms *sms) {
    enum GsmModemSmsStorage base;
    uint8_t record[SMS_RECORD_SIZE];
    size_t base_index;

    AtResult result = sms_resolve(s, storage, index, &base, &base_index);
    if (result.code != AT_RESULT_OK)
        return result;
    if (base == GSM_MODEM_SMS_ME) {
        if (!base_index || base_index > GSM_MODEM_SMS_ENTRIES)
            return at_cms_error(GSM_MODEM_CMS_INVALID_INDEX);
        *sms = s->me_sms[base_index - 1];
        return at_ok();
    }
    if (base != GSM_MODEM_SMS_SM)
        return at_cms_error(GSM_MODEM_CMS_INVALID_INDEX);

    uint16_t sw = sim_access_read_record(&s->sim, SMS_EF_SMS, base_index, record, sizeof(record));
    if (sw == GSM11_STATUS_OUT_OF_RANGE || sw == GSM11_STATUS_WRONG_PARAMETERS)
        return at_cms_error(GSM_MODEM_CMS_INVALID_INDEX);
    if (sw != GSM11_STATUS_SUCCESS)
        return at_cms_error(GSM_MODEM_CMS_SIM_FAILURE);
    *sms = (GsmModemSms) { 0 };
    sms->is_used = record[0] & SMS_RECORD_USED;
    if (!sms->is_used)
        return at_ok();
    sms->status = sms_record_to_status(record[0]);
    sms->pdu_size = sms_record_pdu_size(&record[1], sizeof(record) - 1);
    memcpy(sms->pdu, &record[1], sms->pdu_size);
    return at_ok();
}

static AtResult coroutine_fn sms_write(
    GsmModem *s,
    enum GsmModemSmsStorage storage,
    size_t index,
    const GsmModemSms *sms
) {
    enum GsmModemSmsStorage base;
    uint8_t record[SMS_RECORD_SIZE];
    size_t base_index;

    AtResult result = sms_resolve(s, storage, index, &base, &base_index);
    if (result.code != AT_RESULT_OK)
        return result;
    if (base == GSM_MODEM_SMS_ME) {
        if (!base_index || base_index > GSM_MODEM_SMS_ENTRIES)
            return at_cms_error(GSM_MODEM_CMS_INVALID_INDEX);
        s->me_sms[base_index - 1] = *sms;
        return at_ok();
    }
    if (base != GSM_MODEM_SMS_SM)
        return at_cms_error(GSM_MODEM_CMS_INVALID_INDEX);

    memset(record, SMS_RECORD_UNUSED, sizeof(record));
    record[0] = sms->is_used ? sms_status_to_record(sms->status) : SMS_RECORD_FREE;
    if (sms->is_used)
        memcpy(&record[1], sms->pdu, MIN(sms->pdu_size, sizeof(record) - 1));
    uint16_t sw = sim_access_update_record(&s->sim, SMS_EF_SMS, base_index, record, sizeof(record));
    if (sw == GSM11_STATUS_OUT_OF_RANGE)
        return at_cms_error(GSM_MODEM_CMS_INVALID_INDEX);
    return sw == GSM11_STATUS_SUCCESS ? at_ok() : at_cms_error(GSM_MODEM_CMS_SIM_FAILURE);
}

static bool sms_find_storage(const char *name, enum GsmModemSmsStorage *storage) {
    for (size_t i = 0; i < ARRAY_SIZE(sms_storage_names); i++) {
        if (!g_ascii_strcasecmp(name, sms_storage_names[i])) {
            *storage = i;
            return true;
        }
    }
    return false;
}

static AtResult coroutine_fn sms_count_used(GsmModem *s, enum GsmModemSmsStorage storage, size_t *used, size_t *total) {
    GsmModemSms sms;

    AtResult result = sms_get_capacity(s, storage, total);
    *used = 0;
    for (size_t i = 1; i <= *total && result.code == AT_RESULT_OK; i++) {
        result = sms_read(s, storage, i, &sms);
        *used += sms.is_used;
    }
    return result;
}

/* 3GPP TS 27.005 section 3.2.1: phase 2 service; the MS supports MT, MO and broadcast messages. */
static AtResult coroutine_fn sms_handle_csms(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    GsmModem *s = channel->modem;
    AtArgs args;
    long service;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CSMS: (0,1)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "+CSMS: %u,1,1,1\r\n", s->sms_service);
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args))
                return at_cms_error(GSM_MODEM_CMS_OPERATION_NOT_SUPPORTED);
            if (!at_args_get_number(&args, 0, 0, SMS_SERVICE_PHASE_2_PLUS, &service))
                return at_cms_error(GSM_MODEM_CMS_OPERATION_NOT_SUPPORTED);
            s->sms_service = service;
            g_string_append(response, "+CSMS: 1,1,1\r\n");
            return at_ok();
    }
}

/* 3GPP TS 27.005 section 3.2.2: <mem1> reads and deletes, <mem2> writes and sends, <mem3> receives. */
static AtResult coroutine_fn sms_handle_cpms(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    GsmModem *s = channel->modem;
    AtArgs args;
    size_t used, total;

    if (command->form == AT_FORM_TEST) {
        g_string_append(response, "+CPMS: (\"SM\",\"ME\",\"MT\",\"BM\",\"SR\"),(\"SM\",\"ME\",\"MT\"),(\"SM\",\"ME\",\"MT\")\r\n");
        return at_ok();
    }
    if (command->form == AT_FORM_SET) {
        if (!at_args_parse(&args, command->args) || !at_args_has(&args, 0))
            return at_cms_error(GSM_MODEM_CMS_OPERATION_NOT_SUPPORTED);
        enum GsmModemSmsStorage storages[3];
        memcpy(storages, channel->sms_storages, sizeof(storages));
        for (size_t i = 0; i < 3 && at_args_has(&args, i); i++) {
            bool is_valid = sms_find_storage(at_args_get_string(&args, i), &storages[i]);
            if (!is_valid || (i && storages[i] >= GSM_MODEM_SMS_BM))
                return at_cms_error(GSM_MODEM_CMS_OPERATION_NOT_SUPPORTED);
        }
        memcpy(channel->sms_storages, storages, sizeof(storages));
    }

    g_string_append(response, "+CPMS: ");
    for (size_t i = 0; i < 3; i++) {
        AtResult result = sms_count_used(s, channel->sms_storages[i], &used, &total);
        if (result.code != AT_RESULT_OK)
            return result;
        if (command->form == AT_FORM_READ)
            g_string_append_printf(response, "\"%s\",", sms_storage_names[channel->sms_storages[i]]);
        g_string_append_printf(response, "%zu,%zu%s", used, total, i < 2 ? "," : "\r\n");
    }
    return at_ok();
}

static AtResult coroutine_fn sms_handle_cmgf(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CMGF: (0,1)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "+CMGF: %d\r\n", channel->is_sms_text_mode);
            return at_ok();
        default:
            if (strcmp(command->args, "0") && strcmp(command->args, "1") && *command->args)
                return at_error();
            channel->is_sms_text_mode = !strcmp(command->args, "1");
            return at_ok();
    }
}

static AtResult coroutine_fn sms_read_smsp(GsmModem *s, uint8_t *record, size_t *record_size) {
    SimAccessFile file;
    uint16_t sw;

    if (!sim_access_select(&s->sim, SMS_EF_SMSP, &file, &sw))
        return at_cms_error(GSM_MODEM_CMS_SIM_FAILURE);
    if (sw != GSM11_STATUS_SUCCESS || file.record_size < SMS_SMSP_TAIL)
        return at_cms_error(GSM_MODEM_CMS_OPERATION_NOT_SUPPORTED);
    *record_size = file.record_size;
    sw = sim_access_read_record(&s->sim, SMS_EF_SMSP, 1, record, file.record_size);
    return sw == GSM11_STATUS_SUCCESS ? at_ok() : at_cms_error(GSM_MODEM_CMS_SIM_FAILURE);
}

/*
 * 3GPP TS 24.011 section 8.2.5.1: the SMSC address counts octets, TON/NPI included, where an address of 3GPP TS 23.040
 * counts digits.
 */
static void sms_decode_sca(const uint8_t *sca, char *number, uint8_t *type) {
    uint8_t address[SMS_ADDRESS_SIZE + 1] = { (sca[0] - 1) * 2, sca[1] };

    memcpy(&address[2], &sca[2], sca[0] - 1);
    if ((sca[sca[0]] >> 4) == 0x0F)
        address[0]--;
    sms_decode_address(address, sizeof(address), number, type);
}

/* GSM 11.11 section 10.5.6: TP-Service Centre Address of the first EF SMSP record, in 24.011 address format. */
static AtResult coroutine_fn sms_handle_csca(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    GsmModem *s = channel->modem;
    uint8_t record[ISO7816_MAX_DATA_SIZE];
    size_t record_size;
    AtArgs args;
    long type;

    if (command->form == AT_FORM_TEST)
        return at_ok();
    AtResult result = sms_read_smsp(s, record, &record_size);
    if (result.code != AT_RESULT_OK)
        return result;
    uint8_t *sca = &record[record_size - SMS_SMSP_TAIL + SMS_SMSP_SCA_OFFSET];
    uint8_t *indicators = &record[record_size - SMS_SMSP_TAIL];

    if (command->form == AT_FORM_READ) {
        char number[SMS_ADDRESS_DIGITS_MAX + 2] = "";
        uint8_t sca_type = SMS_TYPE_UNKNOWN;
        bool has_sca = !(*indicators & SMS_SMSP_SCA_ABSENT) && sca[0] >= 2 && sca[0] < SMS_ADDRESS_SIZE;
        if (has_sca)
            sms_decode_sca(sca, number, &sca_type);
        g_string_append_printf(response, "+CSCA: \"%s\",%u\r\n", number, sca_type);
        return at_ok();
    }
    if (!at_args_parse(&args, command->args) || !at_args_has(&args, 0))
        return at_cms_error(GSM_MODEM_CMS_OPERATION_NOT_ALLOWED);
    const char *number = at_args_get_string(&args, 0);
    if (!at_args_get_optional_number(&args, 1, number[0] == '+' ? SMS_TYPE_INTERNATIONAL : SMS_TYPE_UNKNOWN, 128, 255,
        &type))
        return at_cms_error(GSM_MODEM_CMS_OPERATION_NOT_ALLOWED);

    uint8_t address[SMS_ADDRESS_SIZE + 1];
    memset(address, 0xFF, sizeof(address));
    size_t size = sms_encode_address(number, type, address);
    if (!size || size - 1 > SMS_ADDRESS_SIZE)
        return at_cms_error(GSM_MODEM_CMS_OPERATION_NOT_ALLOWED);
    memset(sca, 0xFF, SMS_ADDRESS_SIZE);
    sca[0] = size - 1;
    memcpy(&sca[1], &address[1], size - 1);
    *indicators &= ~SMS_SMSP_SCA_ABSENT;
    uint16_t sw = sim_access_update_record(&s->sim, SMS_EF_SMSP, 1, record, record_size);
    return sw == GSM11_STATUS_SUCCESS ? at_ok() : at_cms_error(GSM_MODEM_CMS_SIM_FAILURE);
}

/* 3GPP TS 27.005 section 3.3.2: <fo>, <vp>, <pid> and <dcs> of the messages text mode writes. */
static AtResult coroutine_fn sms_handle_csmp(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    AtArgs args;
    long values[4];

    if (command->form == AT_FORM_TEST)
        return at_ok();
    if (command->form == AT_FORM_READ) {
        g_string_append_printf(response, "+CSMP: %u,%u,%u,%u\r\n", channel->csmp[0], channel->csmp[1], channel->csmp[2],
            channel->csmp[3]);
        return at_ok();
    }
    if (!at_args_parse(&args, command->args))
        return at_cms_error(GSM_MODEM_CMS_INVALID_TEXT_PARAMETER);
    for (size_t i = 0; i < 4; i++) {
        if (!at_args_get_optional_number(&args, i, channel->csmp[i], 0, 255, &values[i]))
            return at_cms_error(GSM_MODEM_CMS_INVALID_TEXT_PARAMETER);
    }
    for (size_t i = 0; i < 4; i++)
        channel->csmp[i] = values[i];
    return at_ok();
}

static AtResult coroutine_fn sms_handle_csdh(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CSDH: (0,1)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "+CSDH: %d\r\n", channel->is_sms_text_header_shown);
            return at_ok();
        default:
            channel->is_sms_text_header_shown = !strcmp(command->args, "1");
            return at_ok();
    }
}

/* 3GPP TS 27.005 section 3.3.4 and GSM 11.11 section 10.3.13: the accepted message identifiers live in EF CBMI. */
static AtResult coroutine_fn sms_handle_cscb(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    GsmModem *s = channel->modem;
    uint8_t cbmi[SMS_CBMI_MAX * 2];
    SimAccessFile file;
    uint16_t sw;
    AtArgs args;
    long mode;

    if (command->form == AT_FORM_TEST) {
        g_string_append(response, "+CSCB: (0,1)\r\n");
        return at_ok();
    }
    if (!sim_access_select(&s->sim, SMS_EF_CBMI, &file, &sw))
        return at_cms_error(GSM_MODEM_CMS_SIM_FAILURE);
    size_t size = sw == GSM11_STATUS_SUCCESS ? MIN(file.size, sizeof(cbmi)) : 0;
    memset(cbmi, 0xFF, sizeof(cbmi));
    if (size && sim_access_read_binary(&s->sim, SMS_EF_CBMI, 0, cbmi, size) != GSM11_STATUS_SUCCESS)
        return at_cms_error(GSM_MODEM_CMS_SIM_FAILURE);

    if (command->form == AT_FORM_READ) {
        g_string_append_printf(response, "+CSCB: %u,\"", channel->cbs_mode);
        bool is_first = true;
        for (size_t i = 0; i + 1 < size; i += 2) {
            uint16_t id = lduw_be_p(&cbmi[i]);
            if (id == 0xFFFF)
                continue;
            g_string_append_printf(response, "%s%u", is_first ? "" : ",", id);
            is_first = false;
        }
        g_string_append(response, "\",\"\"\r\n");
        return at_ok();
    }
    if (!at_args_parse(&args, command->args) || !at_args_get_optional_number(&args, 0, 0, 0, 1, &mode))
        return at_cms_error(GSM_MODEM_CMS_OPERATION_NOT_ALLOWED);
    channel->cbs_mode = mode;
    const char *mids = at_args_get_string(&args, 1);
    if (!mids || !size)
        return at_ok();

    memset(cbmi, 0xFF, size);
    g_auto(GStrv) items = g_strsplit(mids, ",", -1);
    size_t count = 0;
    for (size_t i = 0; items[i] && *items[i]; i++) {
        unsigned first, last;
        int fields = sscanf(items[i], "%u-%u", &first, &last);
        if (fields < 1)
            return at_cms_error(GSM_MODEM_CMS_OPERATION_NOT_ALLOWED);
        if (fields == 1)
            last = first;
        for (unsigned id = first; id <= last && id < 0xFFFF; id++) {
            if ((count + 1) * 2 > size)
                return at_cms_error(GSM_MODEM_CMS_MEMORY_FULL);
            stw_be_p(&cbmi[count++ * 2], id);
        }
    }
    sw = sim_access_update_binary(&s->sim, SMS_EF_CBMI, 0, cbmi, size);
    return sw == GSM11_STATUS_SUCCESS ? at_ok() : at_cms_error(GSM_MODEM_CMS_SIM_FAILURE);
}

/* 3GPP TS 27.005 sections 3.3.5 and 3.3.6: the settings live in the TA, so saving and restoring keep them. */
static AtResult coroutine_fn sms_handle_settings(
    GsmModemChannel *_channel,
    const AtCommand *command,
    GString *response
) {
    if (command->form == AT_FORM_TEST)
        g_string_append(response, !strcmp(command->name, "+CSAS") ? "+CSAS: (0)\r\n" : "+CRES: (0)\r\n");
    return at_ok();
}

static AtResult coroutine_fn sms_handle_cnmi(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    static const long maximums[5] = { 3, 3, 3, 2, 1 };
    AtArgs args;
    long values[5];

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CNMI: (0-3),(0-3),(0-3),(0-2),(0,1)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "+CNMI: %u,%u,%u,%u,%u\r\n", channel->cnmi[0], channel->cnmi[1],
                channel->cnmi[2], channel->cnmi[3], channel->cnmi[4]);
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args))
                return at_cms_error(GSM_MODEM_CMS_OPERATION_NOT_SUPPORTED);
            for (size_t i = 0; i < 5; i++) {
                if (!at_args_get_optional_number(&args, i, channel->cnmi[i], 0, maximums[i], &values[i]))
                    return at_cms_error(GSM_MODEM_CMS_OPERATION_NOT_SUPPORTED);
            }
            for (size_t i = 0; i < 5; i++)
                channel->cnmi[i] = values[i];
            channel->modem->sms_routing_dlci = channel - channel->modem->channels;
            return at_ok();
    }
}

static void sms_append_scts(GString *response, const uint8_t *scts) {
    uint8_t v[SMS_SCTS_SIZE];

    for (size_t i = 0; i < SMS_SCTS_SIZE; i++)
        v[i] = (scts[i] & 0x0F) * 10 + (scts[i] >> 4);
    int zone = ((scts[6] & 0x07) * 10 + (scts[6] >> 4)) * ((scts[6] & 0x08) ? -1 : 1);
    g_string_append_printf(response, "\"%02u/%02u/%02u,%02u:%02u:%02u%+03d\"", v[0], v[1], v[2], v[3], v[4], v[5],
        zone);
}

/* 3GPP TS 23.038 section 4: GSM 7-bit text goes in the TE character set, other data as hexadecimal octets. */
static void sms_append_text(GsmModemChannel *channel, GString *response, const SmsTpdu *tpdu) {
    bool has_header = tpdu->fo & SMS_FO_UDHI;

    if ((tpdu->dcs & SMS_DCS_ALPHABET) != 0 || has_header) {
        charset_append_hex(response, tpdu->ud, tpdu->ud_size);
        return;
    }
    uint8_t septets[SMS_TEXT_MAX];
    gunichar chars[SMS_TEXT_MAX];
    size_t count = MIN(tpdu->udl, SMS_TEXT_MAX);
    charset_unpack_gsm7(tpdu->ud, count, 0, septets);
    size_t size = charset_gsm7_to_unicode(septets, count, chars, ARRAY_SIZE(chars));
    charset_unicode_to_te(channel->charset, chars, size, response);
}

/* 3GPP TS 27.005 sections 3.4.2 and 3.4.3: the text mode header of a stored message, then its data. */
static void sms_append_text_message(
    GsmModemChannel *channel,
    GString *response,
    const char *prefix,
    long index,
    const GsmModemSms *sms
) {
    SmsTpdu tpdu;
    size_t length;

    g_string_append_printf(response, "%s: ", prefix);
    if (index)
        g_string_append_printf(response, "%ld,", index);
    g_string_append_printf(response, "\"%s\"", sms_status_names[sms->status]);
    if (!sms_get_tpdu(sms, &tpdu, &length)) {
        g_string_append(response, "\r\n");
        return;
    }

    g_string_append_printf(response, ",\"%s\",,", tpdu.address);
    if (tpdu.type == SMS_DELIVER)
        sms_append_scts(response, tpdu.scts);
    if (channel->is_sms_text_header_shown)
        g_string_append_printf(response, ",%u,%u", tpdu.address_type, tpdu.udl);
    g_string_append(response, "\r\n");
    sms_append_text(channel, response, &tpdu);
    g_string_append(response, "\r\n");
}

static void sms_append_pdu_message(GString *response, const char *prefix, long index, const GsmModemSms *sms) {
    size_t tpdu_length = sms->pdu_size - 1 - sms->pdu[0];

    g_string_append_printf(response, "%s: ", prefix);
    if (index)
        g_string_append_printf(response, "%ld,", index);
    g_string_append_printf(response, "%u,,%zu\r\n", sms->status, tpdu_length);
    charset_append_hex(response, sms->pdu, sms->pdu_size);
    g_string_append(response, "\r\n");
}

static bool sms_parse_status(GsmModemChannel *channel, const char *text, enum GsmModemSmsStatus *status) {
    if (!channel->is_sms_text_mode) {
        char *end;
        long value = strtol(text, &end, 10);
        if (*end || value < 0 || value > GSM_MODEM_SMS_ALL)
            return false;
        *status = value;
        return true;
    }
    for (size_t i = 0; i < ARRAY_SIZE(sms_status_names); i++) {
        if (!g_ascii_strcasecmp(text, sms_status_names[i])) {
            *status = i;
            return true;
        }
    }
    return false;
}

static void sms_append_message(
    GsmModemChannel *channel,
    GString *response,
    const char *prefix,
    long index,
    const GsmModemSms *sms
) {
    if (channel->is_sms_text_mode) {
        sms_append_text_message(channel, response, prefix, index, sms);
    } else {
        sms_append_pdu_message(response, prefix, index, sms);
    }
}

/* 3GPP TS 27.005 sections 3.4.2 and 4.1: listing marks received unread messages as read unless keep_unread is set. */
AtResult coroutine_fn gsm_modem_sms_list(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response,
    const char *prefix,
    bool keep_unread
) {
    GsmModem *s = channel->modem;
    enum GsmModemSmsStatus filter = GSM_MODEM_SMS_REC_UNREAD;
    enum GsmModemSmsStorage storage = channel->sms_storages[0];
    GsmModemSms sms;
    size_t total;

    if (command->form == AT_FORM_TEST) {
        g_string_append_printf(response, channel->is_sms_text_mode ?
            "%s: (\"REC UNREAD\",\"REC READ\",\"STO UNSENT\",\"STO SENT\",\"ALL\")\r\n" : "%s: (0-4)\r\n", prefix);
        return at_ok();
    }
    if (command->form == AT_FORM_SET) {
        AtArgs args;
        if (!at_args_parse(&args, command->args) || !at_args_has(&args, 0) ||
            !sms_parse_status(channel, at_args_get_string(&args, 0), &filter))
            return at_cms_error(GSM_MODEM_CMS_OPERATION_NOT_SUPPORTED);
    }

    AtResult result = sms_get_capacity(s, storage, &total);
    for (size_t i = 1; i <= total && result.code == AT_RESULT_OK; i++) {
        result = sms_read(s, storage, i, &sms);
        if (result.code != AT_RESULT_OK || !sms.is_used)
            continue;
        if (filter != GSM_MODEM_SMS_ALL && sms.status != filter)
            continue;
        sms_append_message(channel, response, prefix, i, &sms);
        if (!keep_unread && sms.status == GSM_MODEM_SMS_REC_UNREAD) {
            sms.status = GSM_MODEM_SMS_REC_READ;
            result = sms_write(s, storage, i, &sms);
        }
    }
    return result;
}

AtResult coroutine_fn gsm_modem_sms_read(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response,
    const char *prefix,
    bool keep_unread
) {
    GsmModem *s = channel->modem;
    enum GsmModemSmsStorage storage = channel->sms_storages[0];
    GsmModemSms sms;
    AtArgs args;
    long index;

    if (command->form == AT_FORM_TEST)
        return at_ok();
    if (command->form != AT_FORM_SET || !at_args_parse(&args, command->args) ||
        !at_args_get_number(&args, 0, 1, 0xFFFF, &index))
        return at_cms_error(GSM_MODEM_CMS_INVALID_INDEX);
    AtResult result = sms_read(s, storage, index, &sms);
    if (result.code != AT_RESULT_OK)
        return result;
    if (!sms.is_used)
        return at_ok();
    sms_append_message(channel, response, prefix, 0, &sms);
    if (keep_unread || sms.status != GSM_MODEM_SMS_REC_UNREAD)
        return at_ok();
    sms.status = GSM_MODEM_SMS_REC_READ;
    return sms_write(s, storage, index, &sms);
}

static AtResult coroutine_fn sms_handle_cmgl(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    return gsm_modem_sms_list(channel, command, response, "+CMGL", false);
}

static AtResult coroutine_fn sms_handle_cmgr(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    return gsm_modem_sms_read(channel, command, response, "+CMGR", false);
}

/*
 * 3GPP TS 27.005 sections 3.4.4 and 4.6: the TE acknowledges a routed message; in PDU mode an SMS-DELIVER-REPORT
 * may follow the prompt and goes to the network in the RP answer.
 */
static AtResult coroutine_fn sms_handle_cnma(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    g_autoptr(GString) text = g_string_new(NULL);
    GsmModem *s = channel->modem;
    uint8_t report[GSM_MODEM_SMS_PDU_MAX];
    int report_length = 0;
    AtArgs args = { 0 };
    long reply = 0;
    long length = 0;

    if (command->form == AT_FORM_TEST) {
        g_string_append(response, "+CNMA: (0-2)\r\n");
        return at_ok();
    }
    if (command->form == AT_FORM_SET && !at_args_parse(&args, command->args))
        return at_cms_error(GSM_MODEM_CMS_OPERATION_NOT_SUPPORTED);
    if (!at_args_get_optional_number(&args, 0, 0, 0, SMS_CNMA_REJECT, &reply))
        return at_cms_error(GSM_MODEM_CMS_OPERATION_NOT_SUPPORTED);
    if (!at_args_get_optional_number(&args, 1, 0, 0, GSM_MODEM_SMS_PDU_MAX, &length))
        return at_cms_error(GSM_MODEM_CMS_OPERATION_NOT_SUPPORTED);
    if (!s->is_cnma_expected)
        return at_cms_error(GSM_MODEM_CMS_NO_CNMA_EXPECTED);
    if (length) {
        if (!at_server_read_text(&channel->at, text))
            return at_ok();
        g_strstrip(text->str);
        report_length = charset_parse_hex(text->str, report, sizeof(report));
        if (report_length != length)
            return at_cms_error(GSM_MODEM_CMS_INVALID_PDU_PARAMETER);
        if (!s->is_cnma_expected)
            return at_cms_error(GSM_MODEM_CMS_NO_CNMA_EXPECTED);
    }

    s->is_cnma_expected = false;
    timer_del(&s->cnma_timer);
    uint8_t cause = reply == SMS_CNMA_REJECT ? GSM_MS_RP_CAUSE_TEMPORARY_FAILURE : 0;
    gsm_ms_sms_report(s->ms, cause, report, report_length);
    return at_ok();
}

/* 3GPP TS 27.005 section 3.4.4: without the acknowledgement the ME rejects the message and stops routing. */
void gsm_modem_sms_handle_cnma_timeout(void *opaque) {
    GsmModem *s = opaque;
    GsmModemChannel *channel = &s->channels[s->sms_routing_dlci];

    s->is_cnma_expected = false;
    channel->cnmi[SMS_CNMI_MT] = SMS_CNMI_MT_NONE;
    channel->cnmi[SMS_CNMI_DS] = 0;
    gsm_ms_sms_report(s->ms, GSM_MS_RP_CAUSE_TEMPORARY_FAILURE, NULL, 0);
}

/* 3GPP TS 27.005 section 3.5.6: the link is kept open only while sending. */
static AtResult coroutine_fn sms_handle_cmms(GsmModemChannel *_channel, const AtCommand *command, GString *response) {
    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CMMS: (0-2)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append(response, "+CMMS: 0\r\n");
            return at_ok();
        default:
            return at_ok();
    }
}

static AtResult coroutine_fn sms_find_free(GsmModem *s, enum GsmModemSmsStorage storage, size_t *index) {
    GsmModemSms sms;
    size_t total;

    AtResult result = sms_get_capacity(s, storage, &total);
    for (size_t i = 1; i <= total && result.code == AT_RESULT_OK; i++) {
        result = sms_read(s, storage, i, &sms);
        if (result.code == AT_RESULT_OK && !sms.is_used) {
            *index = i;
            return at_ok();
        }
    }
    return result.code == AT_RESULT_OK ? at_cms_error(GSM_MODEM_CMS_MEMORY_FULL) : result;
}

/* 3GPP TS 23.040 section 9.2.2.2: an SMS-SUBMIT with the +CSMP parameters, the SMSC address left to the ME. */
static bool sms_build_submit(
    GsmModemChannel *channel,
    const char *address,
    uint8_t type,
    const char *text,
    GsmModemSms *sms
) {
    gunichar chars[SMS_TEXT_MAX];
    uint8_t septets[SMS_TEXT_MAX];
    uint8_t *p = sms->pdu;

    int count = charset_te_to_unicode(channel->charset, text, chars, ARRAY_SIZE(chars));
    if (count < 0)
        return false;
    *p++ = 0;
    *p++ = channel->csmp[0];
    *p++ = 0;
    size_t address_size = sms_encode_address(address, type, p);
    if (!address_size)
        return false;
    p += address_size;
    *p++ = channel->csmp[2];
    *p++ = channel->csmp[3];
    if (sms_validity_period_size(channel->csmp[0]) == 1)
        *p++ = channel->csmp[1];

    if ((channel->csmp[3] & SMS_DCS_ALPHABET) == SMS_DCS_UCS2) {
        size_t octets = (size_t) count * 2;
        if (octets > SMS_USER_DATA_MAX)
            return false;
        *p++ = octets;
        for (size_t i = 0; i < octets; i += 2) {
            p[i] = chars[i / 2] >> 8;
            p[i + 1] = chars[i / 2];
        }
        p += octets;
    } else {
        int septet_count = charset_unicode_to_gsm7(chars, count, septets, SMS_TEXT_MAX);
        if (septet_count < 0)
            return false;
        *p++ = septet_count;
        p += charset_pack_gsm7(septets, septet_count, 0, p);
    }
    sms->pdu_size = p - sms->pdu;
    return true;
}

/* 3GPP TS 24.011 section 8.2.5.2: the SMSC of the message, or of the first EF SMSP record when it has none. */
static AtResult coroutine_fn sms_get_smsc(GsmModem *s, const GsmModemSms *sms, uint8_t *smsc, size_t *smsc_length) {
    uint8_t record[ISO7816_MAX_DATA_SIZE];
    size_t record_size;

    if (sms->pdu[0] >= SMS_ADDRESS_SIZE)
        return at_cms_error(GSM_MODEM_CMS_INVALID_PDU_PARAMETER);
    if (sms->pdu[0]) {
        *smsc_length = sms->pdu[0];
        memcpy(smsc, &sms->pdu[1], *smsc_length);
        return at_ok();
    }
    AtResult result = sms_read_smsp(s, record, &record_size);
    if (result.code != AT_RESULT_OK)
        return result;
    const uint8_t *sca = &record[record_size - SMS_SMSP_TAIL + SMS_SMSP_SCA_OFFSET];
    const uint8_t *indicators = &record[record_size - SMS_SMSP_TAIL];
    if ((*indicators & SMS_SMSP_SCA_ABSENT) || sca[0] < 2 || sca[0] >= SMS_ADDRESS_SIZE)
        return at_cms_error(GSM_MODEM_CMS_SMSC_ADDRESS_UNKNOWN);
    *smsc_length = sca[0];
    memcpy(smsc, &sca[1], *smsc_length);
    return at_ok();
}

/* The message +CMGS takes after its prompt, in PDU or text mode. */
static AtResult coroutine_fn sms_read_submit(GsmModemChannel *channel, AtArgs *args, GsmModemSms *sms, bool *is_read) {
    g_autoptr(GString) text = g_string_new(NULL);
    SmsTpdu tpdu;
    size_t tpdu_length;
    long length;

    *is_read = at_server_read_text(&channel->at, text);
    if (!*is_read)
        return at_ok();
    if (channel->is_sms_text_mode) {
        const char *address = at_args_get_string(args, 0);
        long type;
        if (!address)
            return at_cms_error(GSM_MODEM_CMS_INVALID_TEXT_PARAMETER);
        long default_type = address[0] == '+' ? SMS_TYPE_INTERNATIONAL : SMS_TYPE_UNKNOWN;
        if (!at_args_get_optional_number(args, 1, default_type, SMS_TOA_MIN, SMS_TOA_MAX, &type))
            return at_cms_error(GSM_MODEM_CMS_INVALID_TEXT_PARAMETER);
        g_strdelimit(text->str, "\r", '\n');
        return sms_build_submit(channel, address, type, text->str, sms) ? at_ok() :
            at_cms_error(GSM_MODEM_CMS_INVALID_TEXT_PARAMETER);
    }
    g_strstrip(text->str);
    int size = charset_parse_hex(text->str, sms->pdu, sizeof(sms->pdu));
    if (!at_args_get_number(args, 0, 1, GSM_MODEM_SMS_PDU_MAX, &length) || size <= 0)
        return at_cms_error(GSM_MODEM_CMS_INVALID_PDU_PARAMETER);
    sms->pdu_size = size;
    if (size != 1 + sms->pdu[0] + length || !sms_get_tpdu(sms, &tpdu, &tpdu_length) || tpdu_length != length)
        return at_cms_error(GSM_MODEM_CMS_INVALID_PDU_PARAMETER);
    return at_ok();
}

/*
 * 3GPP TS 27.005 sections 3.5.1, 3.5.2 and 4.3: the message goes to the network and the command waits for its
 * answer; the ME numbers each SMS-SUBMIT with its own TP-MR (23.040 9.2.3.6). An RP cause answers as +CMS ERROR.
 */
static AtResult coroutine_fn sms_handle_send(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    GsmModem *s = channel->modem;
    GsmModemSms sms = { 0 };
    AtArgs args = { 0 };
    uint8_t smsc[SMS_ADDRESS_SIZE];
    size_t smsc_length;
    long index;

    if (command->form == AT_FORM_TEST)
        return at_ok();
    if (command->form == AT_FORM_SET && !at_args_parse(&args, command->args))
        return at_cms_error(GSM_MODEM_CMS_OPERATION_NOT_SUPPORTED);
    if (!strcmp(command->name, "+CMGC") && channel->is_sms_text_mode)
        return at_cms_error(GSM_MODEM_CMS_OPERATION_NOT_SUPPORTED);
    if (!strcmp(command->name, "+CMSS")) {
        if (!at_args_get_number(&args, 0, 1, UINT8_MAX, &index))
            return at_cms_error(GSM_MODEM_CMS_OPERATION_NOT_SUPPORTED);
        AtResult result = sms_read(s, channel->sms_storages[1], index, &sms);
        if (result.code != AT_RESULT_OK)
            return result;
        if (!sms.is_used)
            return at_cms_error(GSM_MODEM_CMS_INVALID_INDEX);
    } else {
        bool is_read;
        AtResult result = sms_read_submit(channel, &args, &sms, &is_read);
        if (!is_read || result.code != AT_RESULT_OK)
            return result;
    }

    if (!s->ms || !gsm_modem_is_registered(s))
        return at_cms_error(GSM_MODEM_CMS_NO_NETWORK_SERVICE);
    AtResult result = sms_get_smsc(s, &sms, smsc, &smsc_length);
    if (result.code != AT_RESULT_OK)
        return result;
    uint8_t *tpdu = &sms.pdu[1 + sms.pdu[0]];
    size_t tpdu_length = sms.pdu_size - 1 - sms.pdu[0];
    if ((tpdu[0] & SMS_FO_MTI) != SMS_DELIVER)
        tpdu[SMS_MR] = ++s->sms_reference;
    s->is_sms_sending = true;
    if (!gsm_ms_sms_send(s->ms, smsc, smsc_length, tpdu, tpdu_length)) {
        s->is_sms_sending = false;
        return at_cms_error(GSM_MODEM_CMS_ME_FAILURE);
    }
    if (s->is_sms_sending) {
        s->sms_sender = qemu_coroutine_self();
        qemu_coroutine_yield();
        s->sms_sender = NULL;
    }
    if (s->sms_cause)
        return at_cms_error(s->sms_cause);
    g_string_append_printf(response, "%s: %u\r\n", command->name, tpdu[SMS_MR]);
    return at_ok();
}

void gsm_modem_sms_handle_sent(void *opaque, uint8_t cause) {
    GsmModem *s = opaque;

    s->is_sms_sending = false;
    s->sms_cause = cause;
    if (s->sms_sender)
        aio_co_schedule(qemu_get_aio_context(), s->sms_sender);
}

/*
 * 3GPP TS 27.005 section 3.4.1: +CMT gives the originator and time stamp and the data in text mode, after +CSDH=1
 * also the address type, first octet, PID, DCS, service centre and length; the length and the PDU in PDU mode.
 */
static void sms_route_delivery(GsmModemChannel *channel, const GsmModemSms *sms) {
    g_autoptr(GString) urc = g_string_new(NULL);
    size_t tpdu_length = sms->pdu_size - 1 - sms->pdu[0];
    SmsTpdu tpdu;
    size_t length;

    if (channel->is_sms_text_mode && sms_get_tpdu(sms, &tpdu, &length)) {
        g_string_append_printf(urc, "+CMT: \"%s\",,", tpdu.address);
        sms_append_scts(urc, tpdu.scts);
        if (channel->is_sms_text_header_shown) {
            char sca[SMS_ADDRESS_DIGITS_MAX + 2] = "";
            uint8_t sca_type = SMS_TYPE_UNKNOWN;
            if (sms->pdu[0] >= 2 && sms->pdu[0] < SMS_ADDRESS_SIZE)
                sms_decode_sca(sms->pdu, sca, &sca_type);
            g_string_append_printf(urc, ",%u,%u,%u,%u,\"%s\",%u,%u", tpdu.address_type, tpdu.fo, tpdu.pid, tpdu.dcs,
                sca, sca_type, tpdu.udl);
        }
        g_string_append(urc, "\r\n");
        sms_append_text(channel, urc, &tpdu);
    } else {
        g_string_append_printf(urc, "+CMT: ,%zu\r\n", tpdu_length);
        charset_append_hex(urc, sms->pdu, sms->pdu_size);
    }
    at_server_send_urc(&channel->at, urc->str);
}

/* 3GPP TS 23.038 section 4: the coding groups 00x1 and 1111 give a message class. */
static bool sms_has_class(uint8_t dcs, uint8_t class) {
    bool has_class;

    if ((dcs & SMS_DCS_GROUP_MASK) == SMS_DCS_GROUP_GENERAL) {
        has_class = dcs & SMS_DCS_HAS_CLASS;
    } else {
        has_class = (dcs & SMS_DCS_CODING_GROUP_MASK) == SMS_DCS_GROUP_CLASS;
    }
    return has_class && (dcs & SMS_DCS_CLASS_MASK) == class;
}

/*
 * 3GPP TS 27.005 section 3.4.1: <mt> 2 routes a message unless it is of class 2 or stores a message waiting
 * indication (3GPP TS 23.038 section 4, groups 1100 and 1101); <mt> 3 routes class 3 only.
 */
static bool sms_is_routed(uint8_t mt, const GsmModemSms *sms) {
    SmsTpdu tpdu;
    size_t length;

    if (!sms_get_tpdu(sms, &tpdu, &length))
        return mt == SMS_CNMI_MT_ROUTE;
    bool is_waiting_store = (tpdu.dcs & SMS_DCS_WAITING_GROUP_MASK) == SMS_DCS_GROUP_WAITING_STORE;
    switch (mt) {
        case SMS_CNMI_MT_ROUTE:
            return !sms_has_class(tpdu.dcs, SMS_DCS_CLASS_2) && !is_waiting_store;
        case SMS_CNMI_MT_ROUTE_CLASS_3:
            return sms_has_class(tpdu.dcs, SMS_DCS_CLASS_3);
        default:
            return false;
    }
}

/* 3GPP TS 27.005 section 3.4.1: the channel that set +CNMI last decides where a delivered message goes. */
static void coroutine_fn sms_run_delivery(void *opaque) {
    g_autofree SmsDelivery *delivery = opaque;
    GsmModem *s = delivery->s;
    GsmModemChannel *channel = &s->channels[s->sms_routing_dlci];
    bool is_at_channel = gsm_modem_is_at_channel(s, s->sms_routing_dlci);
    uint8_t mt = channel->cnmi[SMS_CNMI_MT];
    size_t index;

    if (sms_is_routed(mt, &delivery->sms) && is_at_channel) {
        sms_route_delivery(channel, &delivery->sms);
        if (s->sms_service == SMS_SERVICE_PHASE_2_PLUS) {
            s->is_cnma_expected = true;
            timer_mod(&s->cnma_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + SMS_CNMA_TIMEOUT_NS);
        } else {
            gsm_ms_sms_report(s->ms, 0, NULL, 0);
        }
        return;
    }

    enum GsmModemSmsStorage storage = channel->sms_storages[2];
    AtResult result = sms_find_free(s, storage, &index);
    if (result.code == AT_RESULT_OK)
        result = sms_write(s, storage, index, &delivery->sms);
    gsm_ms_sms_report(s->ms, result.code == AT_RESULT_OK ? 0 : GSM_MS_RP_CAUSE_MEMORY_CAPACITY_EXCEEDED, NULL, 0);
    if (result.code != AT_RESULT_OK || mt == SMS_CNMI_MT_NONE || !is_at_channel)
        return;
    g_autofree char *urc = g_strdup_printf("+CMTI: \"%s\",%zu", sms_storage_names[storage], index);
    at_server_send_urc(&channel->at, urc);
}

void gsm_modem_sms_deliver(void *opaque, const uint8_t *smsc, size_t smsc_length, const uint8_t *tpdu, size_t length) {
    GsmModem *s = opaque;
    SmsDelivery *delivery;

    if (1 + smsc_length + length > GSM_MODEM_SMS_PDU_MAX) {
        gsm_ms_sms_report(s->ms, GSM_MS_RP_CAUSE_MEMORY_CAPACITY_EXCEEDED, NULL, 0);
        return;
    }
    delivery = g_new0(SmsDelivery, 1);
    delivery->s = s;
    delivery->sms.is_used = true;
    delivery->sms.status = GSM_MODEM_SMS_REC_UNREAD;
    delivery->sms.pdu[0] = smsc_length;
    memcpy(&delivery->sms.pdu[1], smsc, smsc_length);
    memcpy(&delivery->sms.pdu[1 + smsc_length], tpdu, length);
    delivery->sms.pdu_size = 1 + smsc_length + length;
    qemu_coroutine_enter(qemu_coroutine_create(sms_run_delivery, delivery));
}

/* 3GPP TS 27.005 sections 3.5.3 and 4.4: the message comes after the prompt; +CMGW answers with its index. */
static AtResult coroutine_fn sms_handle_cmgw(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    GsmModem *s = channel->modem;
    g_autoptr(GString) text = g_string_new(NULL);
    GsmModemSms sms = { .is_used = true, .status = GSM_MODEM_SMS_STO_UNSENT };
    AtArgs args = { 0 };
    size_t index;

    if (command->form == AT_FORM_TEST)
        return at_ok();
    if (command->form == AT_FORM_SET && !at_args_parse(&args, command->args))
        return at_cms_error(GSM_MODEM_CMS_OPERATION_NOT_SUPPORTED);

    size_t status_index = channel->is_sms_text_mode ? 2 : 1;
    if (at_args_has(&args, status_index) &&
        !sms_parse_status(channel, at_args_get_string(&args, status_index), &sms.status))
        return at_cms_error(GSM_MODEM_CMS_OPERATION_NOT_SUPPORTED);
    if (!at_server_read_text(&channel->at, text))
        return at_ok();

    if (channel->is_sms_text_mode) {
        const char *address = at_args_get_string(&args, 0);
        long type;
        if (!address)
            address = "";
        if (!at_args_get_optional_number(&args, 1, address[0] == '+' ? SMS_TYPE_INTERNATIONAL : SMS_TYPE_UNKNOWN, 128,
            255, &type))
            return at_cms_error(GSM_MODEM_CMS_INVALID_TEXT_PARAMETER);
        g_strdelimit(text->str, "\r", '\n');
        if (!sms_build_submit(channel, address, type, text->str, &sms))
            return at_cms_error(GSM_MODEM_CMS_INVALID_TEXT_PARAMETER);
    } else {
        long length;
        SmsTpdu tpdu;
        size_t tpdu_length;
        g_strstrip(text->str);
        int size = charset_parse_hex(text->str, sms.pdu, sizeof(sms.pdu));
        if (!at_args_get_number(&args, 0, 1, GSM_MODEM_SMS_PDU_MAX, &length) || size <= 0)
            return at_cms_error(GSM_MODEM_CMS_INVALID_PDU_PARAMETER);
        sms.pdu_size = size;
        if (size != 1 + sms.pdu[0] + length || !sms_get_tpdu(&sms, &tpdu, &tpdu_length) || tpdu_length != length)
            return at_cms_error(GSM_MODEM_CMS_INVALID_PDU_PARAMETER);
    }

    enum GsmModemSmsStorage storage = channel->sms_storages[1];
    AtResult result = sms_find_free(s, storage, &index);
    if (result.code != AT_RESULT_OK)
        return result;
    result = sms_write(s, storage, index, &sms);
    if (result.code == AT_RESULT_OK)
        g_string_append_printf(response, "+CMGW: %zu\r\n", index);
    return result;
}

/* 3GPP TS 27.005 section 3.5.4: <delflag> 1 to 4 deletes all read, read and sent, all but unread, or everything. */
static AtResult coroutine_fn sms_handle_cmgd(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    GsmModem *s = channel->modem;
    enum GsmModemSmsStorage storage = channel->sms_storages[0];
    GsmModemSms empty = { 0 };
    GsmModemSms sms;
    AtArgs args;
    long index, flag;
    size_t total;

    if (command->form == AT_FORM_TEST) {
        g_string_append(response, "+CMGD: (1-255),(0-4)\r\n");
        return at_ok();
    }
    if (command->form != AT_FORM_SET || !at_args_parse(&args, command->args) ||
        !at_args_get_optional_number(&args, 0, 0, 0, 0xFFFF, &index) ||
        !at_args_get_optional_number(&args, 1, 0, 0, 4, &flag))
        return at_cms_error(GSM_MODEM_CMS_INVALID_INDEX);
    if (!flag)
        return index ? sms_write(s, storage, index, &empty) : at_cms_error(GSM_MODEM_CMS_INVALID_INDEX);

    AtResult result = sms_get_capacity(s, storage, &total);
    for (size_t i = 1; i <= total && result.code == AT_RESULT_OK; i++) {
        result = sms_read(s, storage, i, &sms);
        if (result.code != AT_RESULT_OK || !sms.is_used)
            continue;
        bool is_deleted = flag == 4 || (flag == 3 && sms.status != GSM_MODEM_SMS_REC_UNREAD) ||
            (flag == 2 && (sms.status == GSM_MODEM_SMS_REC_READ || sms.status == GSM_MODEM_SMS_STO_SENT)) ||
            (flag == 1 && sms.status == GSM_MODEM_SMS_REC_READ);
        if (is_deleted)
            result = sms_write(s, storage, i, &empty);
    }
    return result;
}

/* GSM 11.11 section 10.5.7: b1 of byte 2 of EF SMSS is 0 when the SIM memory is full. */
bool coroutine_fn gsm_modem_sms_is_memory_full(GsmModem *s) {
    uint8_t smss[2];
    uint16_t sw = sim_access_read_binary(&s->sim, SMS_EF_SMSS, 0, smss, sizeof(smss));

    return sw == GSM11_STATUS_SUCCESS && !(smss[1] & SMS_SMSS_MEMORY_AVAILABLE);
}

/* 3GPP TS 27.005 section 3.2.4: the modem offers no block mode. */
static AtResult coroutine_fn sms_handle_cesp(GsmModemChannel *_channel, const AtCommand *_command, GString *_response) {
    return at_cms_error(GSM_MODEM_CMS_OPERATION_NOT_SUPPORTED);
}

const GsmModemCommand gsm_modem_sms_commands[] = {
    { "+CSMS", sms_handle_csms, .is_sms = true },
    { "+CPMS", sms_handle_cpms, .is_sms = true },
    { "+CMGF", sms_handle_cmgf, true, .is_sms = true },
    { "+CSCA", sms_handle_csca, .is_sms = true },
    { "+CSMP", sms_handle_csmp, true, .is_sms = true },
    { "+CSDH", sms_handle_csdh, true, .is_sms = true },
    { "+CSCB", sms_handle_cscb, .is_sms = true },
    { "+CSAS", sms_handle_settings, true, .is_sms = true },
    { "+CRES", sms_handle_settings, true, .is_sms = true },
    { "+CNMI", sms_handle_cnmi, true, .is_sms = true },
    { "+CMGL", sms_handle_cmgl, .is_sms = true },
    { "+CMGR", sms_handle_cmgr, .is_sms = true },
    { "+CNMA", sms_handle_cnma, .is_sms = true },
    { "+CMGS", sms_handle_send, .is_sms = true },
    { "+CMSS", sms_handle_send, .is_sms = true },
    { "+CMGC", sms_handle_send, .is_sms = true },
    { "+CMMS", sms_handle_cmms, true, .is_sms = true },
    { "+CMGW", sms_handle_cmgw, .is_sms = true },
    { "+CMGD", sms_handle_cmgd, .is_sms = true },
    { "+CESP", sms_handle_cesp, true, .is_sms = true },
};

const size_t gsm_modem_sms_commands_count = ARRAY_SIZE(gsm_modem_sms_commands);
