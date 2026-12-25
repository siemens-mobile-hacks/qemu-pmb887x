/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "gsm-modem.h"

/*
 * The Siemens commands of "AT Command set for Master BenQ mobile phones and modems", A30880-A10-A001-75-D376
 * (Master R75), section 2.9.
 */
#define SIEMENS_PLMN_SIZE 3
#define SIEMENS_ACM_SIZE 3
#define SIEMENS_EF_ACM 0x6F39
#define SIEMENS_EF_ACMMAX 0x6F37
#define SIEMENS_EF_PLMNSEL 0x6F30
#define SIEMENS_PLMN_TEXT_SIZE 7
/* The ME locks keep no count of wrong codes; AT^SPIC reports the attempts of a SIM, 3 and 10 (GSM 11.11 9.3). */
#define SIEMENS_ME_LOCK_PIN_ATTEMPTS 3
#define SIEMENS_ME_LOCK_PUK_ATTEMPTS 10
/* GSM 11.14 section 13.2: the BER-TLV tags of ENVELOPE start at 0xD1; a TERMINAL RESPONSE starts with a simple TLV. */
#define SIEMENS_ENVELOPE_TAG_MIN 0xD1
#define SIEMENS_ENVELOPE_TAG_MAX 0xD9

/* R75 AT^SCKA and AT^SCKS: AT^SCKA reports a card as 2, AT^SCKS and its URC as 1. */
enum SiemensCardStatus {
    SIEMENS_CARD_ABSENT = 0,
    SIEMENS_CARD_PRESENT = 1,
    SIEMENS_CARD_IN_READER = 2,
};

static bool siemens_is_card_present(GsmModem *s) {
    return s->sim.state != SIM_STATE_ABSENT;
}

/* R75 AT^SPIC: the attempts left for a PIN and its PUK. */
static AtResult coroutine_fn siemens_handle_spic(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    static const char *const facilities[] = { "SC", "P2", "PS", "PF", "PN", "PC", "PP", "PU" };
    SimAccess *sim = &channel->modem->sim;
    AtArgs args;

    if (command->form == AT_FORM_TEST) {
        g_string_append(response, "^SPIC: (\"PS\",\"PF\",\"SC\",\"PN\",\"PC\",\"PP\",\"PU\",\"P2\")\r\n");
        return at_ok();
    }
    if (!siemens_is_card_present(channel->modem))
        return at_cme_error(AT_CME_SIM_NOT_INSERTED);
    if (!sim_access_refresh_chv(sim))
        return at_cme_error(AT_CME_SIM_FAILURE);

    if (command->form == AT_FORM_ACTION) {
        bool is_puk = sim->state == SIM_STATE_PUK_REQUIRED;
        g_string_append_printf(response, "^SPIC: %u\r\n", is_puk ? sim->chv.unblock_chv1_attempts :
            sim->chv.chv1_attempts);
        return at_ok();
    }
    if (command->form == AT_FORM_READ) {
        g_string_append_printf(response, "^SPIC: (\"SC\",%u,%u),(\"P2\",%u,%u)\r\n", sim->chv.chv1_attempts,
            sim->chv.unblock_chv1_attempts, sim->chv.chv2_attempts, sim->chv.unblock_chv2_attempts);
        return at_ok();
    }
    if (!at_args_parse(&args, command->args) || !at_args_has(&args, 0))
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);

    const char *name = at_args_get_string(&args, 0);
    if (!g_ascii_strcasecmp(name, "SC")) {
        g_string_append_printf(response, "^SPIC: %u,%u\r\n", sim->chv.chv1_attempts, sim->chv.unblock_chv1_attempts);
        return at_ok();
    }
    if (!g_ascii_strcasecmp(name, "P2")) {
        g_string_append_printf(response, "^SPIC: %u,%u\r\n", sim->chv.chv2_attempts, sim->chv.unblock_chv2_attempts);
        return at_ok();
    }
    for (size_t i = 0; i < ARRAY_SIZE(facilities); i++) {
        if (!g_ascii_strcasecmp(name, facilities[i])) {
            g_string_append_printf(response, "^SPIC: %u,%u\r\n", SIEMENS_ME_LOCK_PIN_ATTEMPTS,
                SIEMENS_ME_LOCK_PUK_ATTEMPTS);
            return at_ok();
        }
    }
    return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
}

static AtResult coroutine_fn siemens_handle_slck(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    return gsm_modem_handle_lock(channel, command, response, "^SLCK");
}

static AtResult coroutine_fn siemens_handle_spwd(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    return gsm_modem_handle_password(channel, command, response, "^SPWD");
}

static AtResult coroutine_fn siemens_handle_scka(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    if (command->form == AT_FORM_READ) {
        g_string_append_printf(response, "^SCKA: %d\r\n", siemens_is_card_present(channel->modem) ?
            SIEMENS_CARD_IN_READER : SIEMENS_CARD_ABSENT);
    }
    return at_ok();
}

/* R75 AT^SCKS: <n> turns the ^SCKS URC on card insertion and removal on. */
static AtResult coroutine_fn siemens_handle_scks(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "^SCKS: (0,1)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "^SCKS: %d,%d\r\n", channel->is_card_status_reporting,
                siemens_is_card_present(channel->modem) ? SIEMENS_CARD_PRESENT : SIEMENS_CARD_ABSENT);
            return at_ok();
        default:
            if (strcmp(command->args, "0") && strcmp(command->args, "1"))
                return at_error();
            channel->is_card_status_reporting = !strcmp(command->args, "1");
            return at_ok();
    }
}

void gsm_modem_siemens_report_card(GsmModem *s, enum SimAccessState state) {
    bool is_present = state != SIM_STATE_ABSENT;

    if (state == SIM_STATE_INITIALIZING || is_present == s->is_card_reported_present)
        return;
    s->is_card_reported_present = is_present;
    g_autofree char *urc = g_strdup_printf("^SCKS: %d", is_present ? SIEMENS_CARD_PRESENT : SIEMENS_CARD_ABSENT);
    for (int i = 0; i < CMUX_DLCIS; i++) {
        if (s->channels[i].is_card_status_reporting && gsm_modem_is_at_channel(s, i))
            at_server_send_urc(&s->channels[i].at, urc);
    }
}

static AtResult coroutine_fn siemens_handle_scid(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    char iccid[SIM_ACCESS_ICCID_SIZE * 2 + 1];

    if (command->form == AT_FORM_TEST)
        return at_ok();
    if (!siemens_is_card_present(channel->modem))
        return at_cme_error(AT_CME_SIM_NOT_INSERTED);
    sim_access_get_iccid_digits(&channel->modem->sim, iccid, sizeof(iccid));
    g_string_append_printf(response, "^SCID: %s\r\n", iccid);
    return at_ok();
}

/* R75 AT^SPBS: AT+CPBS with the Siemens books. */
static AtResult coroutine_fn siemens_handle_spbs(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    enum GsmModemPhonebookStorage storage;
    size_t total, used, text_max;
    AtArgs args;

    if (command->form == AT_FORM_TEST) {
        g_string_append(response, "^SPBS: (");
        for (int i = 0; i < GSM_MODEM_PB_COUNT; i++)
            g_string_append_printf(response, "%s\"%s\"", i ? "," : "", gsm_modem_phonebook_get_name(i));
        g_string_append(response, ")\r\n");
        return at_ok();
    }
    if (command->form == AT_FORM_READ) {
        AtResult result = gsm_modem_phonebook_get_size(channel->modem, channel->phonebook, &total, &used, &text_max);
        if (result.code != AT_RESULT_OK)
            return result;
        g_string_append_printf(response, "^SPBS: \"%s\",%zu,%zu\r\n", gsm_modem_phonebook_get_name(channel->phonebook),
            used, total);
        return at_ok();
    }
    if (!at_args_parse(&args, command->args) || !at_args_has(&args, 0) ||
        !gsm_modem_phonebook_find(at_args_get_string(&args, 0), &storage))
        return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
    return gsm_modem_phonebook_select(channel, storage, NULL);
}

/* R75 AT^SPBA: the default book is the phonebook. */
static AtResult coroutine_fn siemens_handle_spba(
    GsmModemChannel *_channel,
    const AtCommand *command,
    GString *response
) {
    if (command->form == AT_FORM_TEST)
        g_string_append(response, "^SPBA: (0,1)\r\n");
    if (command->form == AT_FORM_READ)
        g_string_append(response, "^SPBA: 0\r\n");
    return at_ok();
}

static int siemens_compare_entries(const void *a, const void *b) {
    const GsmModemPhonebookEntry *x = a;
    const GsmModemPhonebookEntry *y = b;

    for (size_t i = 0; i < x->text_size && i < y->text_size; i++) {
        gunichar cx = g_unichar_tolower(x->text[i]);
        gunichar cy = g_unichar_tolower(y->text[i]);
        if (cx != cy)
            return cx < cy ? -1 : 1;
    }
    return (int) x->text_size - (int) y->text_size;
}

/* R75 AT^SPBS: CS is the sorted combination of SM, ME and FD. */
static AtResult coroutine_fn siemens_read_sorted_book(GsmModem *s, GArray *book) {
    static const enum GsmModemPhonebookStorage sources[] = { GSM_MODEM_PB_SM, GSM_MODEM_PB_ME, GSM_MODEM_PB_FD };
    size_t total, text_max;

    for (size_t i = 0; i < ARRAY_SIZE(sources); i++) {
        AtResult result = gsm_modem_phonebook_get_size(s, sources[i], &total, NULL, &text_max);
        if (result.code != AT_RESULT_OK)
            continue;
        g_autofree GsmModemPhonebookEntry *entries = g_new0(GsmModemPhonebookEntry, total);
        result = gsm_modem_phonebook_read(s, sources[i], 1, total, entries);
        if (result.code != AT_RESULT_OK)
            return result;
        for (size_t j = 0; j < total; j++) {
            if (entries[j].is_used)
                g_array_append_val(book, entries[j]);
        }
    }
    g_array_sort(book, siemens_compare_entries);
    return at_ok();
}

/* R75 AT^SPBC: the index of the first sorted entry that begins with the letter. */
static AtResult coroutine_fn siemens_handle_spbc(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    g_autoptr(GArray) book = g_array_new(false, true, sizeof(GsmModemPhonebookEntry));
    AtArgs args;

    if (command->form == AT_FORM_TEST) {
        g_string_append(response, "^SPBC: (\"CS\")\r\n");
        return at_ok();
    }
    if (command->form != AT_FORM_SET || !at_args_parse(&args, command->args) || !at_args_has(&args, 0))
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
    AtResult result = siemens_read_sorted_book(channel->modem, book);
    if (result.code != AT_RESULT_OK)
        return result;

    gunichar letter = g_ascii_toupper(at_args_get_string(&args, 0)[0]);
    for (size_t i = 0; i < book->len; i++) {
        const GsmModemPhonebookEntry *entry = &g_array_index(book, GsmModemPhonebookEntry, i);
        if (entry->text_size && g_unichar_toupper(entry->text[0]) >= letter) {
            g_string_append_printf(response, "^SPBC: %zu\r\n", i + 1);
            return at_ok();
        }
    }
    g_string_append(response, "^SPBC: 0\r\n");
    return at_ok();
}

/* R75 AT^SPBG: reads the sorted book by its sorted index. */
static AtResult coroutine_fn siemens_handle_spbg(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    g_autoptr(GArray) book = g_array_new(false, true, sizeof(GsmModemPhonebookEntry));
    AtArgs args;
    long first, last;

    AtResult result = siemens_read_sorted_book(channel->modem, book);
    if (result.code != AT_RESULT_OK)
        return result;
    if (command->form == AT_FORM_TEST) {
        g_string_append_printf(response, "^SPBG: (1-%u),%u,%u\r\n", MAX(book->len, 1), GSM_MODEM_PHONEBOOK_NUMBER_MAX,
            GSM_MODEM_PHONEBOOK_TEXT_MAX);
        return at_ok();
    }
    if (command->form != AT_FORM_SET || !at_args_parse(&args, command->args) ||
        !at_args_get_number(&args, 0, 1, book->len, &first) ||
        !at_args_get_optional_number(&args, 1, first, first, book->len, &last))
        return at_cme_error(AT_CME_INVALID_INDEX);
    for (long i = first; i <= last; i++)
        gsm_modem_phonebook_append_entry(channel, response, "^SPBG", i,
            &g_array_index(book, GsmModemPhonebookEntry, i - 1));
    return at_ok();
}

static AtResult coroutine_fn siemens_handle_smgl(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    return gsm_modem_sms_list(channel, command, response, "^SMGL", true);
}

static AtResult coroutine_fn siemens_handle_smgr(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    return gsm_modem_sms_read(channel, command, response, "^SMGR", true);
}

/* R75 AT^SMGO: <mode> 1 when the SM and ME storages are full. */
static AtResult coroutine_fn siemens_handle_smgo(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "^SMGO: (0,1)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "^SMGO: %d,%d\r\n", channel->is_sms_overflow_reporting,
                gsm_modem_sms_is_memory_full(channel->modem));
            return at_ok();
        default:
            if (strcmp(command->args, "0") && strcmp(command->args, "1"))
                return at_cms_error(GSM_MODEM_CMS_OPERATION_NOT_SUPPORTED);
            channel->is_sms_overflow_reporting = !strcmp(command->args, "1");
            return at_ok();
    }
}

/* R75 AT^SPLM: the operators the ME knows, numeric and long name; this one knows the home operator. */
static AtResult coroutine_fn siemens_handle_splm(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    if (command->form != AT_FORM_TEST)
        gsm_modem_append_operator_list(channel, response, "^SPLM");
    return at_ok();
}

/* R75 AT^SPLR and AT^SPLW: the entries of EF PLMNsel by index, in numeric form. */
static AtResult coroutine_fn siemens_handle_splr(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    uint8_t list[ISO7816_MAX_DATA_SIZE];
    size_t count;
    AtArgs args;
    long first, last;
    char oper[SIEMENS_PLMN_TEXT_SIZE];

    AtResult result = gsm_modem_read_plmn_list(&channel->modem->sim, list, &count);
    if (result.code != AT_RESULT_OK)
        return result;
    if (command->form == AT_FORM_TEST) {
        g_string_append_printf(response, "^SPLR: (1-%zu)\r\n", count);
        return at_ok();
    }
    if (command->form != AT_FORM_SET || !at_args_parse(&args, command->args) ||
        !at_args_get_number(&args, 0, 1, count, &first) ||
        !at_args_get_optional_number(&args, 1, first, first, count, &last))
        return at_cme_error(AT_CME_INVALID_INDEX);
    for (long i = first; i <= last; i++) {
        if (gsm_modem_decode_plmn(&list[(i - 1) * SIEMENS_PLMN_SIZE], oper))
            g_string_append_printf(response, "^SPLR: %ld,\"%s\"\r\n", i, oper);
    }
    return at_ok();
}

static AtResult coroutine_fn siemens_handle_splw(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    SimAccess *sim = &channel->modem->sim;
    uint8_t list[ISO7816_MAX_DATA_SIZE];
    uint8_t plmn[SIEMENS_PLMN_SIZE] = { 0xFF, 0xFF, 0xFF };
    size_t count;
    AtArgs args;
    long index;

    AtResult result = gsm_modem_read_plmn_list(sim, list, &count);
    if (result.code != AT_RESULT_OK)
        return result;
    if (command->form == AT_FORM_TEST) {
        g_string_append_printf(response, "^SPLW: (1-%zu)\r\n", count);
        return at_ok();
    }
    if (command->form != AT_FORM_SET || !at_args_parse(&args, command->args) ||
        !at_args_get_number(&args, 0, 1, count, &index))
        return at_cme_error(AT_CME_INVALID_INDEX);
    const char *oper = at_args_get_string(&args, 1);
    if (oper && !gsm_modem_encode_plmn(oper, plmn))
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
    uint16_t offset = (index - 1) * SIEMENS_PLMN_SIZE;
    return gsm_modem_sw_to_result(sim_access_update_binary(sim, SIEMENS_EF_PLMNSEL, offset, plmn, sizeof(plmn)));
}

/* R75 AT^SACM: ACM and ACMmax of the SIM; <n> turns the ^SACM URC on. */
static AtResult coroutine_fn siemens_handle_sacm(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    SimAccess *sim = &channel->modem->sim;
    uint8_t acm[SIEMENS_ACM_SIZE] = { 0 };
    uint8_t acm_max[SIEMENS_ACM_SIZE] = { 0 };

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "^SACM: (0,1)\r\n");
            return at_ok();
        case AT_FORM_SET:
            if (strcmp(command->args, "0") && strcmp(command->args, "1"))
                return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
            channel->is_acm_reporting = !strcmp(command->args, "1");
            return at_ok();
        default:
            break;
    }
    uint16_t sw = sim_access_read_record(sim, SIEMENS_EF_ACM, 1, acm, sizeof(acm));
    if (sw == GSM11_STATUS_SUCCESS)
        sw = sim_access_read_binary(sim, SIEMENS_EF_ACMMAX, 0, acm_max, sizeof(acm_max));
    if (sw != GSM11_STATUS_SUCCESS)
        return gsm_modem_sw_to_result(sw);
    g_string_append_printf(response, "^SACM: %d,\"%02X%02X%02X\",\"%02X%02X%02X\"\r\n", channel->is_acm_reporting,
        acm[0], acm[1], acm[2], acm_max[0], acm_max[1], acm_max[2]);
    return at_ok();
}

/* R75 AT^SSTK: the PDU after the prompt is an ENVELOPE (BER-TLV tag D1 to D9) or a TERMINAL RESPONSE. */
static AtResult coroutine_fn siemens_handle_sstk(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    GsmModem *s = channel->modem;
    g_autoptr(GString) text = g_string_new(NULL);
    uint8_t data[ISO7816_MAX_DATA_SIZE];
    uint8_t reply[ISO7816_MAX_DATA_SIZE];
    size_t reply_size;
    AtArgs args;
    long length;

    if (command->form == AT_FORM_TEST) {
        g_string_append(response, "^SSTK: \"");
        charset_append_hex(response, s->terminal_profile, s->terminal_profile_size);
        g_string_append(response, "\"\r\n");
        return at_ok();
    }
    if (command->form != AT_FORM_SET || !at_args_parse(&args, command->args) ||
        !at_args_get_number(&args, 0, 1, sizeof(data), &length))
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
    if (!at_server_read_text(&channel->at, text))
        return at_ok();
    g_strstrip(text->str);
    int size = charset_parse_hex(text->str, data, sizeof(data));
    if (size != length)
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);

    bool is_envelope = data[0] >= SIEMENS_ENVELOPE_TAG_MIN && data[0] <= SIEMENS_ENVELOPE_TAG_MAX;
    uint16_t sw = is_envelope ? sim_access_envelope(&s->sim, data, size, reply, &reply_size) :
        sim_access_terminal_response(&s->sim, data, size);
    gsm_modem_poll_proactive(s);
    return gsm_modem_sw_to_result(sw);
}

const GsmModemCommand gsm_modem_siemens_commands[] = {
    { "^SPIC", siemens_handle_spic, true },
    { "^SLCK", siemens_handle_slck, true },
    { "^SPWD", siemens_handle_spwd, true },
    { "^SCKA", siemens_handle_scka, true },
    { "^SCKS", siemens_handle_scks, true },
    { "^SCID", siemens_handle_scid },
    { "^SPBS", siemens_handle_spbs },
    { "^SPBA", siemens_handle_spba },
    { "^SPBC", siemens_handle_spbc },
    { "^SPBG", siemens_handle_spbg },
    { "^SMGL", siemens_handle_smgl, .is_sms = true },
    { "^SMGR", siemens_handle_smgr, .is_sms = true },
    { "^SMGO", siemens_handle_smgo, .is_sms = true },
    { "^SPLM", siemens_handle_splm },
    { "^SPLR", siemens_handle_splr },
    { "^SPLW", siemens_handle_splw },
    { "^SACM", siemens_handle_sacm },
    { "^SSTK", siemens_handle_sstk },
};

const size_t gsm_modem_siemens_commands_count = ARRAY_SIZE(gsm_modem_siemens_commands);
