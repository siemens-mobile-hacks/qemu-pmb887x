/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/cutils.h"

#include "sx1-modem.h"

/*
 * The Siemens commands of "AT Command set for Master BenQ mobile phones and modems", A30880-A10-A001-75-D376
 * (Master R75), section 2.9.
 */
#define SX1_AT_PLMN_SIZE 3
#define SX1_AT_ACM_SIZE 3
#define SX1_AT_EF_ACM 0x6F39
#define SX1_AT_EF_ACMMAX 0x6F37
#define SX1_AT_EF_PLMNSEL 0x6F30
#define SX1_AT_PLMN_TEXT_SIZE 7
/* The ME locks keep no count of wrong codes; AT^SPIC reports the attempts of a SIM, 3 and 10 (GSM 11.11 9.3). */
#define SX1_AT_ME_LOCK_PIN_ATTEMPTS 3
#define SX1_AT_ME_LOCK_PUK_ATTEMPTS 10
/* GSM 11.14 section 13.2: the BER-TLV tags of ENVELOPE start at 0xD1; a TERMINAL RESPONSE starts with a simple TLV. */
#define SX1_AT_ENVELOPE_TAG_MIN 0xD1
#define SX1_AT_ENVELOPE_TAG_MAX 0xD9

/* R75 AT^SNFV: volume 0 to 4; the default is not documented. */
#define SX1_AT_SNFV_MAX 4
#define SX1_AT_SNFV_DEFAULT 2
/*
 * R75 AT^SACD: modes 0 to 2. The SX1 software also sets mode 3 and takes the accessory notifications as
 * "^SACD: 3,<accessory>,<state>".
 */
#define SX1_AT_SACD_NOTIFICATIONS 3
/* R75 AT+CIND: the battery at the 80 % of +CBC, and the signal of a cell in service. */
#define SX1_AT_CIND_BATTERY 4
#define SX1_AT_CIND_SIGNAL 4
/* R75 AT+CIND: <call status> is an event followed by the digit of the call number. */
#define SX1_AT_CALL_STATUS_RADIX 10

typedef struct Sx1AtSetting Sx1AtSetting;

/* R75 AT+CIND: the events of <call status>. */
enum Sx1AtCallEvent {
    SX1_AT_CALL_RELEASED = 10,
    SX1_AT_CALL_DIALING = 11,
    SX1_AT_CALL_ALERTING = 12,
    SX1_AT_CALL_INCOMING = 13,
    SX1_AT_CALL_ESTABLISHED = 14,
};

/* A command of sx1_at_handle_setting and what its read command answers before the first write. */
struct Sx1AtSetting {
    const char *name;
    const char *initial;
};

/* The commands of sx1_at_handle_setting, in the order of Sx1At.settings. */
static const Sx1AtSetting sx1_at_settings[SX1_AT_SETTINGS] = {
    { "^SCUG" }, { "^SCBS" }, { "^SALB", "0,\"\"" }, { "^SCII" }, { "^SISS" }, { "^SSEP" },
    { "^SSAS" }, { "^SSPR" }, { "^SSGP" }, { "^SMCA" }, { "^SWDT" },
};

/* R75 AT^SPBS: the books that +CPBS does not know. */
enum Sx1AtPhonebook {
    SX1_AT_PB_BL,
    SX1_AT_PB_CD,
    SX1_AT_PB_MD,
    SX1_AT_PB_MS,
    SX1_AT_PB_OW,
    SX1_AT_PB_BD,
    SX1_AT_PB_MB,
};

const char *const sx1_at_phonebooks[] = {
    [SX1_AT_PB_BL] = "BL",
    [SX1_AT_PB_CD] = "CD",
    [SX1_AT_PB_MD] = "MD",
    [SX1_AT_PB_MS] = "MS",
    [SX1_AT_PB_OW] = "OW",
    [SX1_AT_PB_BD] = "BD",
    [SX1_AT_PB_MB] = "MB",
};

const size_t sx1_at_phonebooks_count = ARRAY_SIZE(sx1_at_phonebooks);

/* R75 AT^SNFS: <dev>, the audio hardware. */
enum Sx1AtAudioDevice {
    SX1_AT_AUDIO_PHONE = 0,
    SX1_AT_AUDIO_HANDSFREE = 1,
    SX1_AT_AUDIO_BLUETOOTH = 2,
    SX1_AT_AUDIO_STREAM = 3,
};

/* R75 AT^SCKA and AT^SCKS: AT^SCKA reports a card as 2, AT^SCKS and its URC as 1. */
enum Sx1AtCardStatus {
    SX1_AT_CARD_ABSENT = 0,
    SX1_AT_CARD_PRESENT = 1,
    SX1_AT_CARD_IN_READER = 2,
};

static Sx1AtChannel *sx1_at_get_channel(GsmModemChannel *channel) {
    return &SX1_MODEM(channel->modem)->at.channels[channel->dlci];
}

static bool sx1_at_is_card_present(GsmModem *s) {
    return s->sim.state != SIM_STATE_ABSENT;
}

/* R75 AT^SPIC: the attempts left for a PIN and its PUK. */
static AtResult coroutine_fn sx1_at_handle_spic(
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
    if (!sx1_at_is_card_present(channel->modem))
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
            g_string_append_printf(response, "^SPIC: %u,%u\r\n", SX1_AT_ME_LOCK_PIN_ATTEMPTS,
                SX1_AT_ME_LOCK_PUK_ATTEMPTS);
            return at_ok();
        }
    }
    return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
}

static AtResult coroutine_fn sx1_at_handle_slck(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    return gsm_modem_handle_lock(channel, command, response, "^SLCK");
}

static AtResult coroutine_fn sx1_at_handle_spwd(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    return gsm_modem_handle_password(channel, command, response, "^SPWD");
}

static AtResult coroutine_fn sx1_at_handle_scka(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    if (command->form == AT_FORM_READ) {
        g_string_append_printf(response, "^SCKA: %d\r\n", sx1_at_is_card_present(channel->modem) ?
            SX1_AT_CARD_IN_READER : SX1_AT_CARD_ABSENT);
    }
    return at_ok();
}

/* R75 AT^SCKS: <n> turns the ^SCKS URC on card insertion and removal on. */
static AtResult coroutine_fn sx1_at_handle_scks(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "^SCKS: (0,1)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "^SCKS: %d,%d\r\n", sx1_at_get_channel(channel)->is_card_status_reporting,
                sx1_at_is_card_present(channel->modem) ? SX1_AT_CARD_PRESENT : SX1_AT_CARD_ABSENT);
            return at_ok();
        default:
            if (strcmp(command->args, "0") && strcmp(command->args, "1"))
                return at_error();
            sx1_at_get_channel(channel)->is_card_status_reporting = !strcmp(command->args, "1");
            return at_ok();
    }
}

void sx1_at_report_card(Sx1At *s, enum SimAccessState state) {
    bool is_present = state != SIM_STATE_ABSENT;

    if (state == SIM_STATE_INITIALIZING || is_present == s->is_card_reported_present)
        return;
    s->is_card_reported_present = is_present;
    g_autofree char *urc = g_strdup_printf("^SCKS: %d", is_present ? SX1_AT_CARD_PRESENT : SX1_AT_CARD_ABSENT);
    for (int i = 0; i < CMUX_DLCIS; i++) {
        if (s->channels[i].is_card_status_reporting && gsm_modem_is_at_channel(s->modem, i))
            at_server_send_urc(&s->modem->channels[i].at, urc);
    }
}

/*
 * R75 AT+CIND without the tenth indicator, "callsetup", which the SX1 modem does not have. The write command selects
 * the indicators for AT+CMER=<mode>,,,1, where 0 stands for reported.
 */
static AtResult coroutine_fn sx1_at_handle_cind(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    GsmModem *modem = channel->modem;
    bool is_registered = gsm_modem_is_registered(modem);
    bool is_roaming = modem->reported_registration == GSM_MS_REGISTRATION_ROAMING;
    bool has_gprs = modem->reported_gprs_registration == GSM_MS_REGISTRATION_HOME ||
        modem->reported_gprs_registration == GSM_MS_REGISTRATION_ROAMING;
    uint32_t hidden_indicators = channel->hidden_indicators;
    AtArgs args;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CIND: (\"battchg\",(0-5)),(\"signal\",(0-5)),(\"service\",(0,1)),"
                "(\"message\",(0,1)),(\"call\",(0,1)),(\"roam\",(0,1)),(\"smsfull\",(0,1)),"
                "(\"call status\",(10x-20x,31x,33x,34x,51x,53x,54x)),(\"GPRS coverage\",(0,1))\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "+CIND: %u,%u,%u,0,%u,%u,0,%u,%u\r\n", SX1_AT_CIND_BATTERY,
                is_registered ? SX1_AT_CIND_SIGNAL : 0, is_registered, modem->is_in_call, is_roaming,
                SX1_MODEM(modem)->at.call_status, has_gprs);
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args))
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            for (unsigned indicator = 1; indicator <= SX1_INDICATORS; indicator++) {
                long is_hidden;
                bool was_hidden = hidden_indicators & BIT(indicator);
                if (!at_args_get_optional_number(&args, indicator - 1, was_hidden, 0, 1, &is_hidden))
                    return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
                hidden_indicators = deposit32(hidden_indicators, indicator, 1, is_hidden);
            }
            channel->hidden_indicators = hidden_indicators;
            return at_ok();
    }
}

/* A change of the call also lets go of the key of AT^SDPC. */
void sx1_at_report_call(Sx1At *s, const GSMMsCall *call) {
    static const enum Sx1AtCallEvent events[] = {
        [GSM_MS_CALL_NONE] = SX1_AT_CALL_RELEASED,
        [GSM_MS_CALL_DIALING] = SX1_AT_CALL_DIALING,
        [GSM_MS_CALL_ALERTING] = SX1_AT_CALL_ALERTING,
        [GSM_MS_CALL_INCOMING] = SX1_AT_CALL_INCOMING,
        [GSM_MS_CALL_ACTIVE] = SX1_AT_CALL_ESTABLISHED,
    };

    s->dtmf_digit = 0;
    s->call_status = (events[call->state] * SX1_AT_CALL_STATUS_RADIX) + GSM_MODEM_CALL_ID;
    gsm_modem_send_indicator(s->modem, SX1_INDICATOR_CALL_STATUS, s->call_status);
}

static AtResult coroutine_fn sx1_at_handle_scid(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    char iccid[SIM_ACCESS_ICCID_SIZE * 2 + 1];

    if (command->form == AT_FORM_TEST)
        return at_ok();
    if (!sx1_at_is_card_present(channel->modem))
        return at_cme_error(AT_CME_SIM_NOT_INSERTED);
    sim_access_get_iccid_digits(&channel->modem->sim, iccid, sizeof(iccid));
    g_string_append_printf(response, "^SCID: %s\r\n", iccid);
    return at_ok();
}

/* R75 AT^SPBS: AT+CPBS with the Siemens books. */
static AtResult coroutine_fn sx1_at_handle_spbs(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    GsmModem *s = channel->modem;
    size_t storage, total, used, text_max;
    AtArgs args;

    if (command->form == AT_FORM_TEST) {
        size_t count = GSM_MODEM_PB_COUNT + sx1_at_phonebooks_count;
        g_string_append(response, "^SPBS: (");
        for (size_t i = 0; i < count; i++)
            g_string_append_printf(response, "%s\"%s\"", i ? "," : "", gsm_modem_phonebook_get_name(s, i));
        g_string_append(response, ")\r\n");
        return at_ok();
    }
    if (command->form == AT_FORM_READ) {
        AtResult result = gsm_modem_phonebook_get_size(s, channel->phonebook, &total, &used, &text_max);
        if (result.code != AT_RESULT_OK)
            return result;
        g_string_append_printf(response, "^SPBS: \"%s\",%zu,%zu\r\n",
            gsm_modem_phonebook_get_name(s, channel->phonebook), used, total);
        return at_ok();
    }
    if (!at_args_parse(&args, command->args) || !at_args_has(&args, 0) ||
        !gsm_modem_phonebook_find(s, at_args_get_string(&args, 0), &storage))
        return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
    return gsm_modem_phonebook_select(channel, storage, NULL);
}

/* R75 AT^SPBA: the default book is the phonebook. */
static AtResult coroutine_fn sx1_at_handle_spba(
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

static int sx1_at_compare_entries(const void *a, const void *b) {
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
static AtResult coroutine_fn sx1_at_read_sorted_book(GsmModem *s, GArray *book) {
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
    g_array_sort(book, sx1_at_compare_entries);
    return at_ok();
}

/* R75 AT^SPBC: the index of the first sorted entry that begins with the letter. */
static AtResult coroutine_fn sx1_at_handle_spbc(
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
    AtResult result = sx1_at_read_sorted_book(channel->modem, book);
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
static AtResult coroutine_fn sx1_at_handle_spbg(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    g_autoptr(GArray) book = g_array_new(false, true, sizeof(GsmModemPhonebookEntry));
    AtArgs args;
    long first, last;

    AtResult result = sx1_at_read_sorted_book(channel->modem, book);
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

static AtResult coroutine_fn sx1_at_handle_smgl(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    return gsm_modem_sms_list(channel, command, response, "^SMGL", true);
}

static AtResult coroutine_fn sx1_at_handle_smgr(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    return gsm_modem_sms_read(channel, command, response, "^SMGR", true);
}

/* R75 AT^SMGO: <mode> 1 when the SM and ME storages are full. */
static AtResult coroutine_fn sx1_at_handle_smgo(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "^SMGO: (0,1)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "^SMGO: %d,%d\r\n",
                sx1_at_get_channel(channel)->is_sms_overflow_reporting, gsm_modem_sms_is_memory_full(channel->modem));
            return at_ok();
        default:
            if (strcmp(command->args, "0") && strcmp(command->args, "1"))
                return at_cms_error(GSM_MODEM_CMS_OPERATION_NOT_SUPPORTED);
            sx1_at_get_channel(channel)->is_sms_overflow_reporting = !strcmp(command->args, "1");
            return at_ok();
    }
}

/* R75 AT^SPLM: the operators the ME knows, numeric and long name; this one knows the home operator. */
static AtResult coroutine_fn sx1_at_handle_splm(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    if (command->form != AT_FORM_TEST)
        gsm_modem_append_operator_list(channel, response, "^SPLM");
    return at_ok();
}

/* R75 AT^SPLR and AT^SPLW: the entries of EF PLMNsel by index, in numeric form. */
static AtResult coroutine_fn sx1_at_handle_splr(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    uint8_t list[ISO7816_MAX_DATA_SIZE];
    size_t count;
    AtArgs args;
    long first, last;
    char oper[SX1_AT_PLMN_TEXT_SIZE];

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
        if (gsm_modem_decode_plmn(&list[(i - 1) * SX1_AT_PLMN_SIZE], oper))
            g_string_append_printf(response, "^SPLR: %ld,\"%s\"\r\n", i, oper);
    }
    return at_ok();
}

static AtResult coroutine_fn sx1_at_handle_splw(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    SimAccess *sim = &channel->modem->sim;
    uint8_t list[ISO7816_MAX_DATA_SIZE];
    uint8_t plmn[SX1_AT_PLMN_SIZE] = { 0xFF, 0xFF, 0xFF };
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
    uint16_t offset = (index - 1) * SX1_AT_PLMN_SIZE;
    return gsm_modem_sw_to_result(sim_access_update_binary(sim, SX1_AT_EF_PLMNSEL, offset, plmn, sizeof(plmn)));
}

/* R75 AT^SACM: ACM and ACMmax of the SIM; <n> turns the ^SACM URC on. */
static AtResult coroutine_fn sx1_at_handle_sacm(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    SimAccess *sim = &channel->modem->sim;
    uint8_t acm[SX1_AT_ACM_SIZE] = { 0 };
    uint8_t acm_max[SX1_AT_ACM_SIZE] = { 0 };

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "^SACM: (0,1)\r\n");
            return at_ok();
        case AT_FORM_SET:
            if (strcmp(command->args, "0") && strcmp(command->args, "1"))
                return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
            sx1_at_get_channel(channel)->is_acm_reporting = !strcmp(command->args, "1");
            return at_ok();
        default:
            break;
    }
    uint16_t sw = sim_access_read_record(sim, SX1_AT_EF_ACM, 1, acm, sizeof(acm));
    if (sw == GSM11_STATUS_SUCCESS)
        sw = sim_access_read_binary(sim, SX1_AT_EF_ACMMAX, 0, acm_max, sizeof(acm_max));
    if (sw != GSM11_STATUS_SUCCESS)
        return gsm_modem_sw_to_result(sw);
    g_string_append_printf(response, "^SACM: %d,\"%02X%02X%02X\",\"%02X%02X%02X\"\r\n",
        sx1_at_get_channel(channel)->is_acm_reporting, acm[0], acm[1], acm[2], acm_max[0], acm_max[1], acm_max[2]);
    return at_ok();
}

/* R75 AT^SSTK: the PDU after the prompt is an ENVELOPE (BER-TLV tag D1 to D9) or a TERMINAL RESPONSE. */
static AtResult coroutine_fn sx1_at_handle_sstk(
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

    bool is_envelope = data[0] >= SX1_AT_ENVELOPE_TAG_MIN && data[0] <= SX1_AT_ENVELOPE_TAG_MAX;
    uint16_t sw = is_envelope ? sim_access_envelope(&s->sim, data, size, reply, &reply_size) :
        sim_access_terminal_response(&s->sim, data, size);
    gsm_modem_poll_proactive(s);
    return gsm_modem_sw_to_result(sw);
}

/* TC35i AT^SALS: <view> turns the ^SALS URC of the called line on; <line> is the line of outgoing calls. */
static AtResult coroutine_fn sx1_at_handle_sals(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    Sx1At *s = &SX1_MODEM(channel->modem)->at;
    AtArgs args;
    long view, line;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "^SALS: (0,1),(1,2)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "^SALS: %d,%u\r\n", sx1_at_get_channel(channel)->is_als_reporting,
                s->als_line);
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args) || !at_args_get_number(&args, 0, 0, 1, &view) ||
                !at_args_get_optional_number(&args, 1, s->als_line, 1, 2, &line))
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            sx1_at_get_channel(channel)->is_als_reporting = view;
            s->als_line = line;
            return at_ok();
    }
}

/*
 * R75 AT^SNFS: handsfree and Bluetooth need a wired or Bluetooth connection. The model has no such accessory; the
 * document does not say whether a headset counts as one.
 */
static AtResult coroutine_fn sx1_at_handle_snfs(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    Sx1At *s = &SX1_MODEM(channel->modem)->at;
    AtArgs args;
    long device;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "^SNFS: (0-3)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "^SNFS: %u\r\n", s->audio_device);
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args) || !at_args_get_number(&args, 0, 0, SX1_AT_AUDIO_STREAM, &device))
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            if (device == SX1_AT_AUDIO_HANDSFREE || device == SX1_AT_AUDIO_BLUETOOTH)
                return at_cme_error(AT_CME_OPERATION_NOT_ALLOWED);
            s->audio_device = device;
            return at_ok();
    }
}

static AtResult coroutine_fn sx1_at_handle_snfv(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    Sx1At *s = &SX1_MODEM(channel->modem)->at;
    AtArgs args;
    long volume;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "^SNFV: (0-4)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "^SNFV: %u\r\n", s->audio_volume);
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args) || !at_args_get_number(&args, 0, 0, SX1_AT_SNFV_MAX, &volume))
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            s->audio_volume = volume;
            return at_ok();
    }
}

/* R75 AT^SBLK: clears the black list. */
static AtResult coroutine_fn sx1_at_handle_sblk(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *_response
) {
    if (command->form == AT_FORM_ACTION)
        gsm_modem_phonebook_clear_vendor(channel->modem, SX1_AT_PB_BL);
    return at_ok();
}

static char *sx1_at_format_accessory(enum Sx1Accessory accessory, bool is_connected) {
    return g_strdup_printf("^SACD: %d,%d,%d", SX1_AT_SACD_NOTIFICATIONS, accessory, is_connected);
}

/*
 * R75 AT^SACD: the mode of the accessory notifications and data transfer. The write command may answer with
 * "^SACD: <data>"; in mode 3 it reports the accessories that are already plugged in, which the SX1 software
 * otherwise would not see after it starts. No accessory sends data to the modem.
 */
static AtResult coroutine_fn sx1_at_handle_sacd(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    Sx1At *s = &SX1_MODEM(channel->modem)->at;
    AtArgs args;
    long mode;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append_printf(response, "^SACD: (0-%d)\r\n", SX1_AT_SACD_NOTIFICATIONS);
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "^SACD: %u\r\n", sx1_at_get_channel(channel)->accessory_mode);
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args))
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            if (!at_args_get_number(&args, 0, 0, SX1_AT_SACD_NOTIFICATIONS, &mode))
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            sx1_at_get_channel(channel)->accessory_mode = mode;
            if (mode != SX1_AT_SACD_NOTIFICATIONS)
                return at_ok();
            for (int accessory = 0; accessory < SX1_ACCESSORIES; accessory++) {
                if (s->connected_accessories & BIT(accessory)) {
                    g_autofree char *notification = sx1_at_format_accessory(accessory, true);
                    g_string_append_printf(response, "%s\r\n", notification);
                }
            }
            return at_ok();
    }
}

void sx1_at_report_accessory(Sx1At *s, enum Sx1Accessory accessory, bool is_connected) {
    bool was_connected = s->connected_accessories & BIT(accessory);

    if (is_connected == was_connected)
        return;
    s->connected_accessories ^= BIT(accessory);
    g_autofree char *urc = sx1_at_format_accessory(accessory, is_connected);
    for (int i = 0; i < CMUX_DLCIS; i++) {
        if (s->channels[i].accessory_mode == SX1_AT_SACD_NOTIFICATIONS && gsm_modem_is_at_channel(s->modem, i))
            at_server_send_urc(&s->modem->channels[i].at, urc);
    }
}

/* R75 AT^SGDCONT: context 0 is the default context; there is no compression, reported as 0. */
static AtResult coroutine_fn sx1_at_handle_sgdcont(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    return gsm_modem_handle_pdp_context(channel, command, response, 0, 0, 0);
}

/* R75 AT^SGDV: the data volume of every defined context; nothing is transferred without the network. */
static AtResult coroutine_fn sx1_at_handle_sgdv(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    GsmModem *s = channel->modem;
    AtArgs args;
    long mode;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "^SGDV: (0,1)\r\n");
            return at_ok();
        case AT_FORM_READ:
            for (size_t i = 0; i < GSM_MODEM_PDP_CONTEXTS; i++) {
                if (s->pdp_contexts[i].is_defined)
                    g_string_append_printf(response, "^SGDV: %zu,0,0\r\n", i);
            }
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args) || !at_args_get_number(&args, 0, 0, 1, &mode))
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            return at_ok();
    }
}

/* The SX1 software sends AT^SHLD=5 among the call holding commands; the modem has no second call to act on. */
static AtResult coroutine_fn sx1_at_handle_shld(
    GsmModemChannel *_channel,
    const AtCommand *command,
    GString *_response
) {
    return command->form == AT_FORM_TEST ? at_ok() : at_cme_error(AT_CME_OPERATION_NOT_ALLOWED);
}

/*
 * No document describes this command. "1,<digit>" presses a key and "0" releases it; the DTMF tone lasts as long as
 * the key is down.
 */
static AtResult coroutine_fn sx1_at_handle_sdpc(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    GSMMs *ms = channel->modem->ms;
    Sx1At *s = &SX1_MODEM(channel->modem)->at;
    AtArgs args;
    long is_pressed;

    if (command->form == AT_FORM_TEST) {
        g_string_append(response, "^SDPC: (0,1),(0-9,#,*,A-D)\r\n");
        return at_ok();
    }
    if (command->form == AT_FORM_READ) {
        if (s->dtmf_digit)
            g_string_append_printf(response, "^SDPC: %c\r\n", s->dtmf_digit);
        return at_ok();
    }
    if (!at_args_parse(&args, command->args) || !at_args_get_number(&args, 0, 0, 1, &is_pressed) ||
        at_args_has(&args, 1) != is_pressed) {
        return at_cme_error(AT_CME_INVALID_INDEX);
    }
    if (!is_pressed) {
        if (s->dtmf_digit)
            gsm_ms_call_release_dtmf(ms);
        s->dtmf_digit = 0;
        return at_ok();
    }
    const char *key = at_args_get_string(&args, 1);
    char digit = g_ascii_toupper(key[0]);
    if (strlen(key) != 1 || !strchr(GSM_MS_DTMF_DIGITS, digit))
        return at_cme_error(AT_CME_INVALID_INDEX);
    if (s->dtmf_digit)
        return at_cme_error(AT_CME_OPERATION_TEMPORARILY_NOT_ALLOWED);
    if (!ms || !gsm_ms_call_hold_dtmf(ms, digit))
        return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
    s->dtmf_digit = digit;
    return at_ok();
}

/*
 * The SX1 software sends these commands, but no document describes them: the modem keeps the parameters of the last
 * write command and the read command returns them.
 */
static AtResult coroutine_fn sx1_at_handle_setting(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    size_t index = 0;
    while (strcmp(sx1_at_settings[index].name, command->name))
        index++;
    char *setting = SX1_MODEM(channel->modem)->at.settings[index];

    switch (command->form) {
        case AT_FORM_READ:
            if (*setting) {
                g_string_append_printf(response, "%s: %s\r\n", command->name, setting);
            } else if (sx1_at_settings[index].initial) {
                g_string_append_printf(response, "%s: %s\r\n", command->name, sx1_at_settings[index].initial);
            }
            return at_ok();
        case AT_FORM_SET:
            if (strlen(command->args) > SX1_AT_SETTING_MAX)
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            pstrcpy(setting, SX1_AT_SETTING_MAX + 1, command->args);
            return at_ok();
        default:
            return at_ok();
    }
}

/* The SX1 software sends these queries, but no document describes their answer: the modem reports nothing. */
static AtResult coroutine_fn sx1_at_handle_query(
    GsmModemChannel *_channel,
    const AtCommand *_command,
    GString *_response
) {
    return at_ok();
}

const GsmModemCommand sx1_at_commands[] = {
    { "^SPIC", sx1_at_handle_spic, true },
    { "^SLCK", sx1_at_handle_slck, true },
    { "^SPWD", sx1_at_handle_spwd, true },
    { "^SCKA", sx1_at_handle_scka, true },
    { "^SCKS", sx1_at_handle_scks, true },
    { "^SCID", sx1_at_handle_scid },
    { "^SPBS", sx1_at_handle_spbs },
    { "^SPBA", sx1_at_handle_spba },
    { "^SPBC", sx1_at_handle_spbc },
    { "^SPBG", sx1_at_handle_spbg },
    { "^SMGL", sx1_at_handle_smgl, .is_sms = true },
    { "^SMGR", sx1_at_handle_smgr, .is_sms = true },
    { "^SMGO", sx1_at_handle_smgo, .is_sms = true },
    { "^SPLM", sx1_at_handle_splm },
    { "^SPLR", sx1_at_handle_splr },
    { "^SPLW", sx1_at_handle_splw },
    { "^SACM", sx1_at_handle_sacm },
    { "^SSTK", sx1_at_handle_sstk },
    { "^SALS", sx1_at_handle_sals },
    { "^SNFS", sx1_at_handle_snfs, true },
    { "^SNFV", sx1_at_handle_snfv, true },
    { "^SBLK", sx1_at_handle_sblk },
    { "^SACD", sx1_at_handle_sacd, true },
    { "^SGDCONT", sx1_at_handle_sgdcont },
    { "^SGDV", sx1_at_handle_sgdv },
    { "^SHLD", sx1_at_handle_shld },
    { "+CIND", sx1_at_handle_cind, true },
    { "^SCUG", sx1_at_handle_setting },
    { "^SDPC", sx1_at_handle_sdpc },
    { "^SCBS", sx1_at_handle_setting },
    { "^SALB", sx1_at_handle_setting },
    { "^SCII", sx1_at_handle_setting },
    { "^SISS", sx1_at_handle_setting },
    { "^SSEP", sx1_at_handle_setting },
    { "^SSAS", sx1_at_handle_setting },
    { "^SSPR", sx1_at_handle_setting },
    { "^SSGP", sx1_at_handle_setting },
    { "^SMCA", sx1_at_handle_setting },
    { "^SWDT", sx1_at_handle_setting },
    { "^SCDI", sx1_at_handle_query },
    { "^SSPI", sx1_at_handle_query },
    { "^SSAI", sx1_at_handle_query },
};

const size_t sx1_at_commands_count = ARRAY_SIZE(sx1_at_commands);

/* The settings that the modem does not keep across a reset. */
void sx1_at_reset(Sx1At *s) {
    s->audio_device = SX1_AT_AUDIO_PHONE;
    s->call_status = 0;
    s->dtmf_digit = 0;
    memset(s->settings, 0, sizeof(s->settings));
}

void sx1_at_reset_channel(Sx1At *s, uint8_t dlci) {
    s->channels[dlci] = (Sx1AtChannel) { 0 };
}

void sx1_at_init(Sx1At *s, GsmModem *modem) {
    s->modem = modem;
    s->als_line = SX1_AT_ALS_LINE_DEFAULT;
    s->audio_volume = SX1_AT_SNFV_DEFAULT;
}
