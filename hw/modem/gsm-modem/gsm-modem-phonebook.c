/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/cutils.h"

#include "gsm-modem-internal.h"

/* GSM 11.11 section 10.5.1: an ADN record ends with 14 bytes after the alpha identifier. */
#define PB_RECORD_TAIL 14
#define PB_BCD_SIZE 10
#define PB_NUMBER_DIGITS (PB_BCD_SIZE * 2)
#define PB_RECORD_MAX 255
#define PB_UNUSED 0xFF
/* 3GPP TS 24.008 section 10.5.4.7: type of number 1 (international) with numbering plan 1 is 145, unknown is 129. */
#define PB_TYPE_UNKNOWN 129
#define PB_TYPE_INTERNATIONAL 145
#define PB_TON_MASK 0x70
#define PB_TON_INTERNATIONAL 0x10
#define PB_ECC_SIZE 3
#define PB_ECC_MAX 5

enum GsmModemPhonebookKind {
    PB_KIND_SIM,
    PB_KIND_SIM_ECC,
    PB_KIND_ME,
};

typedef struct GsmModemPhonebookInfo GsmModemPhonebookInfo;

struct GsmModemPhonebookInfo {
    const char *name;
    enum GsmModemPhonebookKind kind;
    uint16_t ef;
    bool is_read_only;
    bool is_cyclic;
    bool needs_pin2;
};

/* GSM 11.11 section 10.5: EF ADN, FDN, MSISDN, LND (cyclic), SDN and ECC; the ME books live in the modem. */
static const GsmModemPhonebookInfo gsm_modem_phonebooks[GSM_MODEM_PB_COUNT] = {
    [GSM_MODEM_PB_SM] = { "SM", PB_KIND_SIM, 0x6F3A },
    [GSM_MODEM_PB_FD] = { "FD", PB_KIND_SIM, 0x6F3B, .needs_pin2 = true },
    [GSM_MODEM_PB_ON] = { "ON", PB_KIND_SIM, 0x6F40 },
    [GSM_MODEM_PB_LD] = { "LD", PB_KIND_SIM, 0x6F44, .is_cyclic = true },
    [GSM_MODEM_PB_SD] = { "SD", PB_KIND_SIM, 0x6F49, .is_read_only = true },
    [GSM_MODEM_PB_EN] = { "EN", PB_KIND_SIM_ECC, 0x6FB7, .is_read_only = true },
    [GSM_MODEM_PB_ME] = { "ME", PB_KIND_ME },
    [GSM_MODEM_PB_DC] = { "DC", PB_KIND_ME },
    [GSM_MODEM_PB_MC] = { "MC", PB_KIND_ME },
    [GSM_MODEM_PB_RC] = { "RC", PB_KIND_ME },
};

/*
 * GSM 11.11 section 10.5.1: the BCD digits; A and B are * and #, C is the DTMF pause, D (wild value) and E (expansion)
 * have no dial string character, and F ends the number.
 */
static const char gsm_modem_bcd_digits[] = "0123456789*#p??";

const char *gsm_modem_phonebook_get_name(GsmModem *s, size_t storage) {
    if (storage < GSM_MODEM_PB_COUNT)
        return gsm_modem_phonebooks[storage].name;
    return GSM_MODEM_GET_CLASS(s)->vendor_phonebooks[storage - GSM_MODEM_PB_COUNT];
}

bool gsm_modem_phonebook_find(GsmModem *s, const char *name, size_t *storage) {
    size_t count = GSM_MODEM_PB_COUNT + GSM_MODEM_GET_CLASS(s)->vendor_phonebooks_count;

    for (size_t i = 0; i < count; i++) {
        if (!g_ascii_strcasecmp(name, gsm_modem_phonebook_get_name(s, i))) {
            *storage = i;
            return true;
        }
    }
    return false;
}

/* NULL for a book of the SIM. */
static GsmModemPhonebook *gsm_modem_get_me_phonebook(GsmModem *s, size_t storage) {
    if (storage >= GSM_MODEM_PB_COUNT)
        return &s->vendor_phonebooks[storage - GSM_MODEM_PB_COUNT];
    return gsm_modem_phonebooks[storage].kind == PB_KIND_ME ? &s->me_phonebooks[storage] : NULL;
}

void gsm_modem_phonebook_clear_vendor(GsmModem *s, size_t index) {
    s->vendor_phonebooks[index] = (GsmModemPhonebook) { 0 };
}

static void gsm_modem_decode_adn(const uint8_t *record, size_t record_size, GsmModemPhonebookEntry *entry) {
    size_t alpha_size = record_size - PB_RECORD_TAIL;
    const uint8_t *tail = &record[alpha_size];
    size_t bcd_size = MIN(tail[0] ? tail[0] - 1 : 0, PB_BCD_SIZE);

    *entry = (GsmModemPhonebookEntry) { 0 };
    entry->text_size = charset_decode_sim_alpha(record, alpha_size, entry->text, GSM_MODEM_PHONEBOOK_TEXT_MAX);
    if (tail[0] == PB_UNUSED || tail[0] < 2) {
        entry->is_used = entry->text_size != 0;
        entry->type = PB_TYPE_UNKNOWN;
        return;
    }

    char *number = entry->number;
    entry->is_used = true;
    entry->type = tail[1];
    if ((entry->type & PB_TON_MASK) == PB_TON_INTERNATIONAL)
        *number++ = '+';
    for (size_t i = 0; i < bcd_size * 2; i++) {
        uint8_t digit = (i & 1) ? tail[2 + i / 2] >> 4 : tail[2 + i / 2] & 0x0F;
        if (digit == 0x0F)
            break;
        *number++ = gsm_modem_bcd_digits[digit];
    }
    *number = '\0';
}

static bool gsm_modem_encode_adn(const GsmModemPhonebookEntry *entry, uint8_t *record, size_t record_size) {
    size_t alpha_size = record_size - PB_RECORD_TAIL;
    uint8_t *tail = &record[alpha_size];
    const char *number = entry->number;
    size_t digits = 0;

    memset(record, PB_UNUSED, record_size);
    if (!entry->is_used)
        return true;
    if (!charset_encode_sim_alpha(entry->text, entry->text_size, record, alpha_size))
        return false;
    if (*number == '+')
        number++;
    if (!*number)
        return true;

    for (; *number; number++, digits++) {
        const char *digit = strchr(gsm_modem_bcd_digits, g_ascii_tolower(*number));
        if (!digit || digits == PB_NUMBER_DIGITS)
            return false;
        uint8_t value = digit - gsm_modem_bcd_digits;
        uint8_t *byte = &tail[2 + digits / 2];
        *byte = (digits & 1) ? ((*byte & 0x0F) | (value << 4)) : (0xF0 | value);
    }
    tail[0] = 1 + DIV_ROUND_UP(digits, 2);
    tail[1] = entry->type;
    return true;
}

static AtResult coroutine_fn gsm_modem_select_phonebook_ef(GsmModem *s, uint16_t ef, SimAccessFile *file) {
    uint16_t sw;

    if (!sim_access_select(&s->sim, ef, file, &sw))
        return at_cme_error(AT_CME_SIM_FAILURE);
    if (sw != GSM11_STATUS_SUCCESS)
        return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
    return at_ok();
}

AtResult coroutine_fn gsm_modem_phonebook_get_size(
    GsmModem *s,
    size_t storage,
    size_t *total,
    size_t *used,
    size_t *text_max
) {
    SimAccessFile file;

    *text_max = GSM_MODEM_PHONEBOOK_TEXT_MAX;
    if (gsm_modem_get_me_phonebook(s, storage)) {
        *total = GSM_MODEM_PHONEBOOK_ENTRIES;
    } else {
        const GsmModemPhonebookInfo *info = &gsm_modem_phonebooks[storage];
        AtResult result = gsm_modem_select_phonebook_ef(s, info->ef, &file);
        if (result.code != AT_RESULT_OK)
            return result;
        if (info->kind == PB_KIND_SIM_ECC) {
            *total = MIN(file.size / PB_ECC_SIZE, PB_ECC_MAX);
            *text_max = 0;
        } else {
            *total = file.record_count;
            *text_max = file.record_size > PB_RECORD_TAIL ? file.record_size - PB_RECORD_TAIL : 0;
        }
    }
    if (!used)
        return at_ok();

    g_autofree GsmModemPhonebookEntry *entries = g_new0(GsmModemPhonebookEntry, *total);
    AtResult result = gsm_modem_phonebook_read(s, storage, 1, *total, entries);
    *used = 0;
    for (size_t i = 0; i < *total; i++)
        *used += entries[i].is_used;
    return result;
}

/* GSM 11.11 section 10.3.27: each emergency number takes 3 bytes of BCD. */
static AtResult coroutine_fn gsm_modem_read_ecc(
    GsmModem *s,
    size_t first,
    size_t count,
    GsmModemPhonebookEntry *entries
) {
    uint16_t ef = gsm_modem_phonebooks[GSM_MODEM_PB_EN].ef;
    uint8_t ecc[PB_ECC_SIZE * PB_ECC_MAX];
    SimAccessFile file;

    AtResult result = gsm_modem_select_phonebook_ef(s, ef, &file);
    if (result.code != AT_RESULT_OK)
        return result;
    size_t numbers = MIN(file.size / PB_ECC_SIZE, PB_ECC_MAX);
    uint16_t sw = sim_access_read_binary(&s->sim, ef, 0, ecc, numbers * PB_ECC_SIZE);
    if (sw != GSM11_STATUS_SUCCESS)
        return gsm_modem_sw_to_result(sw);
    for (size_t i = 0; i < count && first - 1 + i < numbers; i++) {
        const uint8_t *bcd = &ecc[(first - 1 + i) * PB_ECC_SIZE];
        GsmModemPhonebookEntry *entry = &entries[i];
        char *number = entry->number;

        *entry = (GsmModemPhonebookEntry) { .type = PB_TYPE_UNKNOWN };
        for (size_t j = 0; j < PB_ECC_SIZE * 2; j++) {
            uint8_t digit = (j & 1) ? bcd[j / 2] >> 4 : bcd[j / 2] & 0x0F;
            if (digit > 9)
                break;
            *number++ = '0' + digit;
        }
        *number = '\0';
        entry->is_used = entry->number[0] != '\0';
    }
    return at_ok();
}

AtResult coroutine_fn gsm_modem_phonebook_read(
    GsmModem *s,
    size_t storage,
    size_t first,
    size_t count,
    GsmModemPhonebookEntry *entries
) {
    const GsmModemPhonebook *me_phonebook = gsm_modem_get_me_phonebook(s, storage);
    SimAccessFile file;

    if (me_phonebook) {
        memcpy(entries, &me_phonebook->entries[first - 1], count * sizeof(*entries));
        return at_ok();
    }

    const GsmModemPhonebookInfo *info = &gsm_modem_phonebooks[storage];
    if (info->kind == PB_KIND_SIM_ECC)
        return gsm_modem_read_ecc(s, first, count, entries);

    AtResult result = gsm_modem_select_phonebook_ef(s, info->ef, &file);
    if (result.code != AT_RESULT_OK)
        return result;
    if (file.record_size < PB_RECORD_TAIL)
        return at_cme_error(AT_CME_SIM_FAILURE);
    g_autofree uint8_t *records = g_malloc(count * file.record_size);
    uint16_t sw = sim_access_read_records(&s->sim, info->ef, first, count, file.record_size, records);
    if (sw != GSM11_STATUS_SUCCESS)
        return gsm_modem_sw_to_result(sw);
    for (size_t i = 0; i < count; i++)
        gsm_modem_decode_adn(&records[i * file.record_size], file.record_size, &entries[i]);
    return at_ok();
}

static AtResult coroutine_fn gsm_modem_phonebook_write(
    GsmModem *s,
    size_t storage,
    size_t index,
    const GsmModemPhonebookEntry *entry
) {
    GsmModemPhonebook *me_phonebook = gsm_modem_get_me_phonebook(s, storage);
    uint8_t record[PB_RECORD_MAX];
    SimAccessFile file;

    if (me_phonebook) {
        me_phonebook->entries[index - 1] = *entry;
        return at_ok();
    }

    const GsmModemPhonebookInfo *info = &gsm_modem_phonebooks[storage];
    if (info->is_read_only)
        return at_cme_error(AT_CME_OPERATION_NOT_ALLOWED);
    AtResult result = gsm_modem_select_phonebook_ef(s, info->ef, &file);
    if (result.code != AT_RESULT_OK)
        return result;
    if (index > file.record_count)
        return at_cme_error(AT_CME_INVALID_INDEX);
    if (!gsm_modem_encode_adn(entry, record, file.record_size))
        return at_cme_error(AT_CME_TEXT_STRING_TOO_LONG);
    uint16_t sw = info->is_cyclic ? sim_access_update_previous_record(&s->sim, info->ef, record, file.record_size) :
        sim_access_update_record(&s->sim, info->ef, index, record, file.record_size);
    return gsm_modem_sw_to_result(sw);
}

/* 3GPP TS 27.007 section 8.12: "<index>,<number>,<type>,<text>" in the character set of +CSCS. */
void gsm_modem_phonebook_append_entry(
    GsmModemChannel *channel,
    GString *response,
    const char *prefix,
    size_t index,
    const GsmModemPhonebookEntry *entry
) {
    g_string_append_printf(response, "%s: %zu,\"%s\",%u,", prefix, index, entry->number, entry->type);
    gsm_modem_append_quoted_text(channel, response, entry->text, entry->text_size);
    g_string_append(response, "\r\n");
}

/* 3GPP TS 27.007 section 8.11: FD needs PIN2, which <passwd> gives. */
AtResult coroutine_fn gsm_modem_phonebook_select(
    GsmModemChannel *channel,
    size_t storage,
    const char *password
) {
    GsmModem *s = channel->modem;

    if (password && storage < GSM_MODEM_PB_COUNT && gsm_modem_phonebooks[storage].needs_pin2) {
        uint16_t sw = sim_access_verify_chv(&s->sim, SIM_CHV2, password);
        if (sw != GSM11_STATUS_SUCCESS)
            return at_cme_error(AT_CME_INCORRECT_PASSWORD);
    }
    channel->phonebook = storage;
    return at_ok();
}

static AtResult coroutine_fn gsm_modem_handle_cpbs(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    size_t storage, total, used, text_max;
    AtArgs args;

    if (command->form == AT_FORM_TEST) {
        g_string_append(response, "+CPBS: (\"SM\",\"FD\",\"ON\",\"LD\",\"SD\",\"EN\",\"ME\",\"DC\",\"MC\",\"RC\")\r\n");
        return at_ok();
    }
    if (command->form == AT_FORM_READ) {
        AtResult result = gsm_modem_phonebook_get_size(channel->modem, channel->phonebook, &total, &used, &text_max);
        if (result.code != AT_RESULT_OK)
            return result;
        g_string_append_printf(response, "+CPBS: \"%s\",%zu,%zu\r\n",
            gsm_modem_phonebook_get_name(channel->modem, channel->phonebook), used, total);
        return at_ok();
    }
    if (!at_args_parse(&args, command->args) || !at_args_has(&args, 0) ||
        !gsm_modem_phonebook_find(channel->modem, at_args_get_string(&args, 0), &storage) ||
        storage >= GSM_MODEM_PB_COUNT)
        return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
    return gsm_modem_phonebook_select(channel, storage, at_args_get_string(&args, 1));
}

static AtResult coroutine_fn gsm_modem_read_entries(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response,
    const char *prefix
) {
    size_t total, text_max;
    AtArgs args;
    long first, last;

    AtResult result = gsm_modem_phonebook_get_size(channel->modem, channel->phonebook, &total, NULL, &text_max);
    if (result.code != AT_RESULT_OK)
        return result;
    if (command->form == AT_FORM_TEST) {
        g_string_append_printf(response, "%s: (1-%zu),%u,%zu\r\n", prefix, total, PB_NUMBER_DIGITS, text_max);
        return at_ok();
    }
    if (command->form != AT_FORM_SET || !at_args_parse(&args, command->args) ||
        !at_args_get_number(&args, 0, 1, total, &first))
        return at_cme_error(AT_CME_INVALID_INDEX);
    if (!at_args_get_optional_number(&args, 1, first, first, total, &last))
        return at_cme_error(AT_CME_INVALID_INDEX);

    size_t count = last - first + 1;
    g_autofree GsmModemPhonebookEntry *entries = g_new0(GsmModemPhonebookEntry, count);
    result = gsm_modem_phonebook_read(channel->modem, channel->phonebook, first, count, entries);
    if (result.code != AT_RESULT_OK)
        return result;
    for (size_t i = 0; i < count; i++) {
        if (entries[i].is_used)
            gsm_modem_phonebook_append_entry(channel, response, prefix, first + i, &entries[i]);
    }
    return at_ok();
}

static AtResult coroutine_fn gsm_modem_handle_cpbr(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    return gsm_modem_read_entries(channel, command, response, "+CPBR");
}

static bool gsm_modem_text_starts_with(const GsmModemPhonebookEntry *entry, const gunichar *prefix, size_t size) {
    if (size > entry->text_size)
        return false;
    for (size_t i = 0; i < size; i++) {
        if (g_unichar_tolower(entry->text[i]) != g_unichar_tolower(prefix[i]))
            return false;
    }
    return true;
}

/* 3GPP TS 27.007 section 8.13: the entries whose text starts with <findtext>. */
static AtResult coroutine_fn gsm_modem_handle_cpbf(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    gunichar prefix[GSM_MODEM_PHONEBOOK_TEXT_MAX];
    size_t total, text_max;
    AtArgs args;

    AtResult result = gsm_modem_phonebook_get_size(channel->modem, channel->phonebook, &total, NULL, &text_max);
    if (result.code != AT_RESULT_OK)
        return result;
    if (command->form == AT_FORM_TEST) {
        g_string_append_printf(response, "+CPBF: %u,%zu\r\n", PB_NUMBER_DIGITS, text_max);
        return at_ok();
    }
    if (command->form != AT_FORM_SET || !at_args_parse(&args, command->args) || !at_args_has(&args, 0))
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
    int size = charset_te_to_unicode(channel->charset, at_args_get_string(&args, 0), prefix, ARRAY_SIZE(prefix));
    if (size < 0)
        return at_cme_error(AT_CME_INVALID_CHARACTERS_IN_TEXT);

    g_autofree GsmModemPhonebookEntry *entries = g_new0(GsmModemPhonebookEntry, total);
    result = gsm_modem_phonebook_read(channel->modem, channel->phonebook, 1, total, entries);
    if (result.code != AT_RESULT_OK)
        return result;
    bool is_found = false;
    for (size_t i = 0; i < total; i++) {
        if (entries[i].is_used && gsm_modem_text_starts_with(&entries[i], prefix, size)) {
            gsm_modem_phonebook_append_entry(channel, response, "+CPBF", i + 1, &entries[i]);
            is_found = true;
        }
    }
    return is_found ? at_ok() : at_cme_error(AT_CME_NOT_FOUND);
}

static bool gsm_modem_is_dial_string(const char *number) {
    if (*number == '+')
        number++;
    for (; *number; number++) {
        if (!strchr(gsm_modem_bcd_digits, g_ascii_tolower(*number)) || *number == '?')
            return false;
    }
    return true;
}

/* 3GPP TS 27.007 section 8.14: an index alone deletes the entry, no index writes the first free one. */
static AtResult coroutine_fn gsm_modem_handle_cpbw(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    GsmModem *s = channel->modem;
    GsmModemPhonebookEntry entry = { 0 };
    size_t total, text_max;
    AtArgs args;
    long index, type;

    AtResult result = gsm_modem_phonebook_get_size(s, channel->phonebook, &total, NULL, &text_max);
    if (result.code != AT_RESULT_OK)
        return result;
    if (command->form == AT_FORM_TEST) {
        g_string_append_printf(response, "+CPBW: (1-%zu),%u,(129,145,161),%zu\r\n", total, PB_NUMBER_DIGITS, text_max);
        return at_ok();
    }
    if (command->form != AT_FORM_SET || !at_args_parse(&args, command->args) ||
        !at_args_get_optional_number(&args, 0, 0, 0, total, &index))
        return at_cme_error(AT_CME_INVALID_INDEX);

    const char *number = at_args_get_string(&args, 1);
    const char *text = at_args_get_string(&args, 3);
    if (number || text) {
        if (!number)
            number = "";
        if (strlen(number) > PB_NUMBER_DIGITS + 1)
            return at_cme_error(AT_CME_DIAL_STRING_TOO_LONG);
        if (!gsm_modem_is_dial_string(number))
            return at_cme_error(AT_CME_INVALID_CHARACTERS_IN_DIAL_STRING);
        long fallback_type = number[0] == '+' ? PB_TYPE_INTERNATIONAL : PB_TYPE_UNKNOWN;
        if (!at_args_get_optional_number(&args, 2, fallback_type, 128, 255, &type))
            return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
        int size = text ? charset_te_to_unicode(channel->charset, text, entry.text, ARRAY_SIZE(entry.text)) : 0;
        if (size < 0)
            return at_cme_error(AT_CME_INVALID_CHARACTERS_IN_TEXT);
        if (size > text_max)
            return at_cme_error(AT_CME_TEXT_STRING_TOO_LONG);
        entry.is_used = true;
        entry.type = type;
        entry.text_size = size;
        pstrcpy(entry.number, sizeof(entry.number), number);
    } else if (!index) {
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
    }

    if (!index) {
        g_autofree GsmModemPhonebookEntry *entries = g_new0(GsmModemPhonebookEntry, total);
        result = gsm_modem_phonebook_read(s, channel->phonebook, 1, total, entries);
        if (result.code != AT_RESULT_OK)
            return result;
        for (size_t i = 0; i < total && !index; i++) {
            if (!entries[i].is_used)
                index = i + 1;
        }
        if (!index)
            return at_cme_error(AT_CME_MEMORY_FULL);
    }
    return gsm_modem_phonebook_write(s, channel->phonebook, index, &entry);
}

/* 3GPP TS 27.007 section 7.1: the MSISDNs of EF MSISDN. */
static AtResult coroutine_fn gsm_modem_handle_cnum(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    size_t total, text_max;

    if (command->form == AT_FORM_TEST)
        return at_ok();
    AtResult result = gsm_modem_phonebook_get_size(channel->modem, GSM_MODEM_PB_ON, &total, NULL, &text_max);
    if (result.code != AT_RESULT_OK)
        return result;

    g_autofree GsmModemPhonebookEntry *entries = g_new0(GsmModemPhonebookEntry, total);
    result = gsm_modem_phonebook_read(channel->modem, GSM_MODEM_PB_ON, 1, total, entries);
    if (result.code != AT_RESULT_OK)
        return result;
    for (size_t i = 0; i < total; i++) {
        if (!entries[i].is_used || !entries[i].number[0])
            continue;
        g_string_append(response, "+CNUM: ");
        gsm_modem_append_quoted_text(channel, response, entries[i].text, entries[i].text_size);
        g_string_append_printf(response, ",\"%s\",%u\r\n", entries[i].number, entries[i].type);
    }
    return at_ok();
}

const GsmModemCommand gsm_modem_phonebook_commands[] = {
    { "+CPBS", gsm_modem_handle_cpbs },
    { "+CPBR", gsm_modem_handle_cpbr },
    { "+CPBF", gsm_modem_handle_cpbf },
    { "+CPBW", gsm_modem_handle_cpbw },
    { "+CNUM", gsm_modem_handle_cnum },
};

const size_t gsm_modem_phonebook_commands_count = ARRAY_SIZE(gsm_modem_phonebook_commands);
