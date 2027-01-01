/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/cutils.h"

#include "gsm-modem-internal.h"

/* GSM 11.11 section 10: the EFs these commands use. */
#define SIM_EF_PLMNSEL 0x6F30
#define SIM_EF_ACMMAX 0x6F37
#define SIM_EF_ACM 0x6F39
#define SIM_EF_PUCT 0x6F41
#define SIM_EF_ADN 0x6F3A

#define SIM_PLMN_SIZE 3
#define SIM_ACM_SIZE 3
#define SIM_PUCT_SIZE 5
#define SIM_PUCT_CURRENCY_SIZE 3
#define SIM_PUCT_EPPU_MAX 0xFFF
#define SIM_PUCT_EXPONENT_MAX 7
#define SIM_CHV1_DEFAULT_ATTEMPTS 3
#define SIM_UNBLOCK_DEFAULT_ATTEMPTS 10
#define SIM_PATH_MAX 8
#define SIM_PLMN_TEXT_SIZE 7
/* 3GPP TS 24.008 section 10.5.4.7: an unknown type of number with the ISDN numbering plan. */
#define SIM_TYPE_UNKNOWN 129

/* 3GPP TS 27.007 section 8.18: the commands +CRSM passes on. */
enum GsmModemCrsmCommand {
    CRSM_READ_BINARY = 176,
    CRSM_READ_RECORD = 178,
    CRSM_GET_RESPONSE = 192,
    CRSM_UPDATE_BINARY = 214,
    CRSM_UPDATE_RECORD = 220,
    CRSM_STATUS = 242,
};

static const char *const gsm_modem_lock_names[GSM_MODEM_LOCK_COUNT] = {
    [GSM_MODEM_LOCK_PS] = "PS",
    [GSM_MODEM_LOCK_PF] = "PF",
    [GSM_MODEM_LOCK_PN] = "PN",
    [GSM_MODEM_LOCK_PU] = "PU",
    [GSM_MODEM_LOCK_PP] = "PP",
    [GSM_MODEM_LOCK_PC] = "PC",
};

/* 3GPP TS 27.007 section 7.4: the call barring facilities need the network. */
static const char *const gsm_modem_barring_facilities[] = { "AO", "OI", "OX", "AI", "IR", "AB", "AG", "AC" };

static bool gsm_modem_find_lock(const char *name, enum GsmModemLockFacility *facility) {
    for (size_t i = 0; i < GSM_MODEM_LOCK_COUNT; i++) {
        if (!g_ascii_strcasecmp(name, gsm_modem_lock_names[i])) {
            *facility = i;
            return true;
        }
    }
    return false;
}

static bool gsm_modem_is_barring_facility(const char *name) {
    for (size_t i = 0; i < ARRAY_SIZE(gsm_modem_barring_facilities); i++) {
        if (!g_ascii_strcasecmp(name, gsm_modem_barring_facilities[i]))
            return true;
    }
    return false;
}

/* GSM 11.11 section 9.4.5: a wrong secret code leaves 98 04, the last wrong one 98 40. */
static AtResult gsm_modem_chv_result(uint16_t sw) {
    switch (sw) {
        case GSM11_STATUS_SUCCESS:
            return at_ok();
        case GSM11_STATUS_ACCESS_DENIED:
        case GSM11_STATUS_CHV_BLOCKED:
        case GSM11_STATUS_WRONG_PARAMETERS:
            return at_cme_error(AT_CME_INCORRECT_PASSWORD);
        default:
            return gsm_modem_sw_to_result(sw);
    }
}

static AtResult coroutine_fn gsm_modem_handle_cpin(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    SimAccess *sim = &channel->modem->sim;
    AtArgs args;

    if (command->form == AT_FORM_TEST)
        return at_ok();
    if (command->form == AT_FORM_READ) {
        switch (sim->state) {
            case SIM_STATE_READY:
                g_string_append(response, "+CPIN: READY\r\n");
                return at_ok();
            case SIM_STATE_PIN_REQUIRED:
                g_string_append(response, "+CPIN: SIM PIN\r\n");
                return at_ok();
            case SIM_STATE_PUK_REQUIRED:
                g_string_append(response, "+CPIN: SIM PUK\r\n");
                return at_ok();
            default:
                return gsm_modem_get_sim_error(channel->modem);
        }
    }
    if (command->form != AT_FORM_SET || !at_args_parse(&args, command->args) || !at_args_has(&args, 0))
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);

    const char *pin = at_args_get_string(&args, 0);
    const char *new_pin = at_args_get_string(&args, 1);
    switch (sim->state) {
        case SIM_STATE_PIN_REQUIRED:
            return gsm_modem_chv_result(sim_access_verify_chv(sim, SIM_CHV1, pin));
        case SIM_STATE_PUK_REQUIRED:
            if (!new_pin)
                return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
            return gsm_modem_chv_result(sim_access_unblock_chv(sim, SIM_CHV1, pin, new_pin));
        case SIM_STATE_READY:
            return at_cme_error(AT_CME_OPERATION_NOT_ALLOWED);
        default:
            return gsm_modem_get_sim_error(channel->modem);
    }
}

static bool gsm_modem_is_card_usable(SimAccess *sim) {
    return sim->state != SIM_STATE_ABSENT && sim->state != SIM_STATE_INITIALIZING && sim->state != SIM_STATE_FAILURE;
}

/* 3GPP TS 27.007 section 8.65: one line per code, with the attempts the card reports. */
static AtResult coroutine_fn gsm_modem_handle_cpinr(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    SimAccess *sim = &channel->modem->sim;
    AtArgs args;
    const char *pattern = "*";

    if (command->form == AT_FORM_TEST)
        return at_ok();
    if (command->form == AT_FORM_SET) {
        if (!at_args_parse(&args, command->args) || !at_args_has(&args, 0))
            return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
        pattern = at_args_get_string(&args, 0);
    }
    if (!gsm_modem_is_card_usable(sim))
        return gsm_modem_get_sim_error(channel->modem);
    if (!sim_access_refresh_chv(sim))
        return at_cme_error(AT_CME_SIM_FAILURE);

    const struct {
        const char *code;
        uint8_t retries;
        uint8_t default_retries;
    } codes[] = {
        { "SIM PIN", sim->chv.chv1_attempts, SIM_CHV1_DEFAULT_ATTEMPTS },
        { "SIM PUK", sim->chv.unblock_chv1_attempts, SIM_UNBLOCK_DEFAULT_ATTEMPTS },
        { "SIM PIN2", sim->chv.chv2_attempts, SIM_CHV1_DEFAULT_ATTEMPTS },
        { "SIM PUK2", sim->chv.unblock_chv2_attempts, SIM_UNBLOCK_DEFAULT_ATTEMPTS },
    };
    for (size_t i = 0; i < ARRAY_SIZE(codes); i++) {
        if (g_pattern_match_simple(pattern, codes[i].code))
            g_string_append_printf(response, "+CPINR: %s,%u,%u\r\n", codes[i].code, codes[i].retries,
                codes[i].default_retries);
    }
    return at_ok();
}

static AtResult coroutine_fn gsm_modem_handle_me_lock(
    GsmModem *s,
    enum GsmModemLockFacility facility,
    long mode,
    const char *password,
    GString *response,
    const char *prefix
) {
    GsmModemLock *lock = &s->locks[facility];

    if (mode == 2) {
        g_string_append_printf(response, "%s: %d\r\n", prefix, lock->is_active);
        return at_ok();
    }
    if (!password || strlen(password) > GSM_MODEM_LOCK_CODE_MAX)
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
    if (lock->code[0] && strcmp(lock->code, password))
        return at_cme_error(AT_CME_INCORRECT_PASSWORD);
    if (!lock->code[0])
        pstrcpy(lock->code, sizeof(lock->code), password);
    lock->is_active = mode == 1;
    return at_ok();
}

/* GSM 11.11 section 11.5.1: FDN is enabled by invalidating EF ADN and disabled by rehabilitating it, after CHV2. */
static AtResult coroutine_fn gsm_modem_handle_fdn_lock(
    GsmModem *s,
    long mode,
    const char *password,
    GString *response,
    const char *prefix
) {
    SimAccessFile adn;
    uint16_t sw;

    if (mode == 2) {
        if (!sim_access_select(&s->sim, SIM_EF_ADN, &adn, &sw))
            return at_cme_error(AT_CME_SIM_FAILURE);
        g_string_append_printf(response, "%s: %d\r\n", prefix, sw == GSM11_STATUS_SUCCESS && adn.is_invalidated);
        return at_ok();
    }
    if (!password)
        return at_cme_error(AT_CME_SIM_PIN2_REQUIRED);
    sw = sim_access_verify_chv(&s->sim, SIM_CHV2, password);
    if (sw != GSM11_STATUS_SUCCESS)
        return gsm_modem_chv_result(sw);
    return gsm_modem_sw_to_result(sim_access_set_invalidated(&s->sim, SIM_EF_ADN, mode == 1));
}

AtResult coroutine_fn gsm_modem_handle_lock(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response,
    const char *prefix
) {
    GsmModem *s = channel->modem;
    enum GsmModemLockFacility facility;
    AtArgs args;
    long mode;

    if (command->form == AT_FORM_TEST) {
        g_string_append_printf(response,
            "%s: (\"SC\",\"FD\",\"PS\",\"PF\",\"PN\",\"PU\",\"PP\",\"PC\",\"AO\",\"OI\",\"OX\",\"AI\",\"IR\",\"AB\","
            "\"AG\",\"AC\")\r\n", prefix);
        return at_ok();
    }
    if (command->form != AT_FORM_SET || !at_args_parse(&args, command->args) || !at_args_has(&args, 0) ||
        !at_args_get_number(&args, 1, 0, 2, &mode))
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);

    const char *name = at_args_get_string(&args, 0);
    const char *password = at_args_get_string(&args, 2);
    if (gsm_modem_find_lock(name, &facility))
        return gsm_modem_handle_me_lock(s, facility, mode, password, response, prefix);
    if (gsm_modem_is_barring_facility(name))
        return at_cme_error(AT_CME_NO_NETWORK_SERVICE);
    if (s->sim.state != SIM_STATE_READY)
        return gsm_modem_get_sim_error(s);
    if (!g_ascii_strcasecmp(name, "FD"))
        return gsm_modem_handle_fdn_lock(s, mode, password, response, prefix);
    if (g_ascii_strcasecmp(name, "SC"))
        return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);

    if (mode == 2) {
        if (!sim_access_refresh_chv(&s->sim))
            return at_cme_error(AT_CME_SIM_FAILURE);
        g_string_append_printf(response, "%s: %d\r\n", prefix, s->sim.chv.is_chv1_enabled);
        return at_ok();
    }
    if (!password)
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
    return gsm_modem_chv_result(sim_access_set_chv1_enabled(&s->sim, mode == 1, password));
}

static AtResult coroutine_fn gsm_modem_handle_clck(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    return gsm_modem_handle_lock(channel, command, response, "+CLCK");
}

AtResult coroutine_fn gsm_modem_handle_password(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response,
    const char *prefix
) {
    GsmModem *s = channel->modem;
    enum GsmModemLockFacility facility;
    AtArgs args;

    if (command->form == AT_FORM_TEST) {
        g_string_append_printf(response, "%s: (\"SC\",8),(\"P2\",8),(\"PS\",8),(\"PF\",8),(\"PN\",8),(\"PU\",8),"
            "(\"PP\",8),(\"PC\",8),(\"AO\",4),(\"OI\",4),(\"OX\",4),(\"AI\",4),(\"IR\",4),(\"AB\",4),(\"AG\",4),"
            "(\"AC\",4)\r\n", prefix);
        return at_ok();
    }
    if (command->form != AT_FORM_SET || !at_args_parse(&args, command->args) || !at_args_has(&args, 0) ||
        !at_args_has(&args, 2))
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);

    const char *name = at_args_get_string(&args, 0);
    const char *old_password = at_args_get_string(&args, 1);
    const char *new_password = at_args_get_string(&args, 2);
    if (gsm_modem_find_lock(name, &facility)) {
        GsmModemLock *lock = &s->locks[facility];
        if (lock->code[0] && (!old_password || strcmp(lock->code, old_password)))
            return at_cme_error(AT_CME_INCORRECT_PASSWORD);
        if (strlen(new_password) > GSM_MODEM_LOCK_CODE_MAX)
            return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
        pstrcpy(lock->code, sizeof(lock->code), new_password);
        return at_ok();
    }
    if (gsm_modem_is_barring_facility(name))
        return at_cme_error(AT_CME_NO_NETWORK_SERVICE);
    if (!old_password)
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
    if (s->sim.state != SIM_STATE_READY)
        return gsm_modem_get_sim_error(s);
    if (!g_ascii_strcasecmp(name, "SC"))
        return gsm_modem_chv_result(sim_access_change_chv(&s->sim, SIM_CHV1, old_password, new_password));
    if (!g_ascii_strcasecmp(name, "P2"))
        return gsm_modem_chv_result(sim_access_change_chv(&s->sim, SIM_CHV2, old_password, new_password));
    return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
}

static AtResult coroutine_fn gsm_modem_handle_cpwd(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    return gsm_modem_handle_password(channel, command, response, "+CPWD");
}

static AtResult coroutine_fn gsm_modem_handle_cimi(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    char imsi[SIM_ACCESS_IMSI_SIZE * 2];

    if (command->form == AT_FORM_TEST)
        return at_ok();
    sim_access_get_imsi_digits(&channel->modem->sim, imsi, sizeof(imsi));
    g_string_append_printf(response, "%s\r\n", imsi);
    return at_ok();
}

static size_t gsm_modem_parse_path(const char *text, uint16_t *path) {
    uint8_t bytes[SIM_PATH_MAX * 2];
    int size = charset_parse_hex(text, bytes, sizeof(bytes));

    if (size <= 0 || size % 2)
        return 0;
    for (int i = 0; i < size; i += 2)
        path[i / 2] = lduw_be_p(&bytes[i]);
    return size / 2;
}

static void gsm_modem_build_crsm_header(SimHostApdu *apdu, long command, long p1, long p2, long p3) {
    apdu->header[ISO7816_OFFSET_CLA] = GSM11_CLASS;
    apdu->header[ISO7816_OFFSET_INS] = command;
    apdu->header[ISO7816_OFFSET_P1] = p1;
    apdu->header[ISO7816_OFFSET_P2] = p2;
    apdu->header[ISO7816_OFFSET_P3] = p3;
}

/* 3GPP TS 27.007 section 8.18: the ME selects the file itself; the path is relative to the MF. */
static AtResult coroutine_fn gsm_modem_handle_crsm(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    SimAccess *sim = &channel->modem->sim;
    uint8_t data[ISO7816_MAX_DATA_SIZE];
    uint16_t path[SIM_PATH_MAX + 1];
    SimHostApdu apdu = { 0 };
    long command_code, file_id = 0, p1 = 0, p2 = 0, p3 = 0;
    AtArgs args;

    if (command->form == AT_FORM_TEST)
        return at_ok();
    if (command->form != AT_FORM_SET || !at_args_parse(&args, command->args))
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
    if (!at_args_get_number(&args, 0, 0, 255, &command_code) ||
        !at_args_get_optional_number(&args, 1, 0, 0, 0xFFFF, &file_id) ||
        !at_args_get_optional_number(&args, 2, 0, 0, 255, &p1) ||
        !at_args_get_optional_number(&args, 3, 0, 0, 255, &p2) ||
        !at_args_get_optional_number(&args, 4, 0, 0, 255, &p3))
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);

    bool is_update = command_code == CRSM_UPDATE_BINARY || command_code == CRSM_UPDATE_RECORD;
    bool is_known = command_code == CRSM_READ_BINARY || command_code == CRSM_READ_RECORD ||
        command_code == CRSM_GET_RESPONSE || command_code == CRSM_STATUS || is_update;
    if (!is_known)
        return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
    if (command_code != CRSM_STATUS && !at_args_has(&args, 1))
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);

    if (is_update) {
        const char *text = at_args_get_string(&args, 5);
        int size = text ? charset_parse_hex(text, data, sizeof(data)) : -1;
        if (size < 0)
            return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
        p3 = size;
        apdu.data = data;
    }
    gsm_modem_build_crsm_header(&apdu, command_code, p1, p2, p3);

    size_t path_size;
    const char *path_text = at_args_get_string(&args, 6);
    if (command_code == CRSM_STATUS) {
        path_size = 0;
    } else if (path_text) {
        path_size = gsm_modem_parse_path(path_text, path);
        if (!path_size)
            return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
        path[path_size++] = file_id;
    } else {
        path_size = sim_access_get_default_path(file_id, path);
    }

    if (!sim_access_run_on_file(sim, path, path_size, &apdu))
        return at_cme_error(AT_CME_SIM_FAILURE);
    g_string_append_printf(response, "+CRSM: %u,%u", apdu.sw >> 8, apdu.sw & 0xFF);
    if (apdu.response_size) {
        g_string_append(response, ",\"");
        charset_append_hex(response, apdu.response, apdu.response_size);
        g_string_append_c(response, '"');
    }
    g_string_append(response, "\r\n");
    return at_ok();
}

/* 3GPP TS 27.007 section 8.17: <length> counts the hexadecimal characters of the command. */
static AtResult coroutine_fn gsm_modem_handle_csim(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    uint8_t bytes[ISO7816_MAX_COMMAND_SIZE];
    SimHostApdu apdu = { 0 };
    AtArgs args;
    long length;

    if (command->form == AT_FORM_TEST)
        return at_ok();
    if (command->form != AT_FORM_SET || !at_args_parse(&args, command->args) ||
        !at_args_get_number(&args, 0, 2 * ISO7816_HEADER_SIZE, 2 * ISO7816_MAX_COMMAND_SIZE, &length) ||
        !at_args_has(&args, 1))
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);

    const char *text = at_args_get_string(&args, 1);
    int size = charset_parse_hex(text, bytes, sizeof(bytes));
    if (size < ISO7816_HEADER_SIZE || size * 2 != length)
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
    memcpy(apdu.header, bytes, ISO7816_HEADER_SIZE);
    if (size > ISO7816_HEADER_SIZE) {
        if (size - ISO7816_HEADER_SIZE != bytes[ISO7816_OFFSET_P3])
            return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
        apdu.data = &bytes[ISO7816_HEADER_SIZE];
    }

    if (!sim_access_transceive(&channel->modem->sim, &apdu))
        return at_cme_error(AT_CME_SIM_FAILURE);
    g_string_append_printf(response, "+CSIM: %zu,\"", (apdu.response_size + 2) * 2);
    charset_append_hex(response, apdu.response, apdu.response_size);
    g_string_append_printf(response, "%04X\"\r\n", apdu.sw);
    return at_ok();
}

/* 3GPP TS 24.008 section 10.5.1.3: MCC and MNC as BCD digits; F in the third MNC digit marks a 2-digit MNC. */
bool gsm_modem_decode_plmn(const uint8_t *plmn, char *text) {
    uint8_t digits[6] = { plmn[0] & 0x0F, plmn[0] >> 4, plmn[1] & 0x0F, plmn[2] & 0x0F, plmn[2] >> 4, plmn[1] >> 4 };
    size_t count = digits[5] == 0x0F ? 5 : 6;

    for (size_t i = 0; i < count; i++) {
        if (digits[i] > 9)
            return false;
        text[i] = '0' + digits[i];
    }
    text[count] = '\0';
    return true;
}

bool gsm_modem_encode_plmn(const char *text, uint8_t *plmn) {
    size_t length = strlen(text);
    uint8_t d[6];

    if (length != 5 && length != 6)
        return false;
    for (size_t i = 0; i < length; i++) {
        if (!g_ascii_isdigit(text[i]))
            return false;
        d[i] = text[i] - '0';
    }
    uint8_t mnc3 = length == 6 ? d[5] : 0x0F;
    plmn[0] = (d[1] << 4) | d[0];
    plmn[1] = (mnc3 << 4) | d[2];
    plmn[2] = (d[4] << 4) | d[3];
    return true;
}

AtResult coroutine_fn gsm_modem_read_plmn_list(SimAccess *sim, uint8_t *list, size_t *count) {
    SimAccessFile file;
    uint16_t sw;

    if (!sim_access_select(sim, SIM_EF_PLMNSEL, &file, &sw))
        return at_cme_error(AT_CME_SIM_FAILURE);
    if (sw != GSM11_STATUS_SUCCESS)
        return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
    *count = MIN(file.size, ISO7816_MAX_DATA_SIZE) / SIM_PLMN_SIZE;
    return gsm_modem_sw_to_result(sim_access_read_binary(sim, SIM_EF_PLMNSEL, 0, list, *count * SIM_PLMN_SIZE));
}

/* 3GPP TS 27.007 section 7.19: the list of EF PLMNsel with numeric operators; an empty <oper> deletes. */
static AtResult coroutine_fn gsm_modem_handle_cpol(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    SimAccess *sim = &channel->modem->sim;
    uint8_t list[ISO7816_MAX_DATA_SIZE];
    size_t count;
    AtResult result = gsm_modem_read_plmn_list(sim, list, &count);
    AtArgs args;
    long index, format;
    char oper[SIM_PLMN_TEXT_SIZE];

    if (result.code != AT_RESULT_OK)
        return result;
    if (command->form == AT_FORM_TEST) {
        g_string_append_printf(response, "+CPOL: (1-%zu),(0-2)\r\n", count);
        return at_ok();
    }
    if (command->form == AT_FORM_READ) {
        for (size_t i = 0; i < count; i++) {
            if (gsm_modem_decode_plmn(&list[i * SIM_PLMN_SIZE], oper))
                g_string_append_printf(response, "+CPOL: %zu,2,\"%s\"\r\n", i + 1, oper);
        }
        return at_ok();
    }
    if (command->form != AT_FORM_SET || !at_args_parse(&args, command->args) ||
        !at_args_get_optional_number(&args, 0, 0, 0, count, &index) ||
        !at_args_get_optional_number(&args, 1, 2, 0, 2, &format))
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);

    const char *text = at_args_get_string(&args, 2);
    if (!text && !index)
        return at_ok();
    if (!index) {
        for (size_t i = 0; i < count && !index; i++) {
            if (!gsm_modem_decode_plmn(&list[i * SIM_PLMN_SIZE], oper))
                index = i + 1;
        }
        if (!index)
            return at_cme_error(AT_CME_MEMORY_FULL);
    }

    uint8_t plmn[SIM_PLMN_SIZE] = { 0xFF, 0xFF, 0xFF };
    if (text && (format != 2 || !gsm_modem_encode_plmn(text, plmn)))
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
    return gsm_modem_sw_to_result(sim_access_update_binary(sim, SIM_EF_PLMNSEL, (index - 1) * SIM_PLMN_SIZE, plmn,
        sizeof(plmn)));
}

/* 3GPP TS 27.007 section 7.20: a SIM has only the user controlled list. */
static AtResult coroutine_fn gsm_modem_handle_cpls(
    GsmModemChannel *_channel,
    const AtCommand *command,
    GString *response
) {
    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CPLS: (0)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append(response, "+CPLS: 0\r\n");
            return at_ok();
        default:
            return !*command->args || !strcmp(command->args, "0") ? at_ok() :
                at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
    }
}

static AtResult coroutine_fn gsm_modem_verify_optional_chv2(GsmModem *s, const char *password) {
    if (!password)
        return at_ok();
    return gsm_modem_chv_result(sim_access_verify_chv(&s->sim, SIM_CHV2, password));
}

/* 3GPP TS 27.007 section 8.25: ACM is the newest record of the cyclic EF ACM, as 6 hexadecimal digits. */
static AtResult coroutine_fn gsm_modem_handle_cacm(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    GsmModem *s = channel->modem;
    uint8_t acm[SIM_ACM_SIZE];
    AtArgs args;

    if (command->form == AT_FORM_TEST)
        return at_ok();
    if (command->form == AT_FORM_READ) {
        AtResult result = gsm_modem_sw_to_result(sim_access_read_record(&s->sim, SIM_EF_ACM, 1, acm, sizeof(acm)));
        if (result.code == AT_RESULT_OK)
            g_string_append_printf(response, "+CACM: \"%02X%02X%02X\"\r\n", acm[0], acm[1], acm[2]);
        return result;
    }
    if (!at_args_parse(&args, command->args))
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
    AtResult result = gsm_modem_verify_optional_chv2(s, at_args_get_string(&args, 0));
    if (result.code != AT_RESULT_OK)
        return result;
    memset(acm, 0, sizeof(acm));
    return gsm_modem_sw_to_result(sim_access_update_previous_record(&s->sim, SIM_EF_ACM, acm, sizeof(acm)));
}

static AtResult coroutine_fn gsm_modem_handle_camm(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    GsmModem *s = channel->modem;
    uint8_t acm_max[SIM_ACM_SIZE] = { 0 };
    AtArgs args;

    if (command->form == AT_FORM_TEST)
        return at_ok();
    if (command->form == AT_FORM_READ) {
        AtResult result = gsm_modem_sw_to_result(sim_access_read_binary(&s->sim, SIM_EF_ACMMAX, 0, acm_max,
            sizeof(acm_max)));
        if (result.code == AT_RESULT_OK)
            g_string_append_printf(response, "+CAMM: \"%02X%02X%02X\"\r\n", acm_max[0], acm_max[1], acm_max[2]);
        return result;
    }
    if (!at_args_parse(&args, command->args))
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
    const char *value = at_args_get_string(&args, 0);
    if (value) {
        char *end;
        unsigned long number = strtoul(value, &end, 16);
        if (*end || number > 0xFFFFFF)
            return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
        acm_max[0] = number >> 16;
        acm_max[1] = number >> 8;
        acm_max[2] = number;
    }
    AtResult result = gsm_modem_verify_optional_chv2(s, at_args_get_string(&args, 1));
    if (result.code != AT_RESULT_OK)
        return result;
    return gsm_modem_sw_to_result(sim_access_update_binary(&s->sim, SIM_EF_ACMMAX, 0, acm_max, sizeof(acm_max)));
}

/* GSM 11.11 section 10.3.12: price per unit = EPPU * 10^EX, EX in b8-b6 of byte 5 and its sign in b5. */
static void gsm_modem_format_ppu(const uint8_t *puct, GString *text) {
    unsigned eppu = (puct[3] << 4) | (puct[4] & 0x0F);
    bool is_negative = puct[4] & 0x10;
    unsigned exponent = puct[4] >> 5;

    if (!is_negative) {
        g_string_append_printf(text, "%u", eppu);
        for (unsigned i = 0; i < exponent; i++)
            g_string_append_c(text, '0');
        return;
    }
    g_autofree char *digits = g_strdup_printf("%0*u", exponent + 1, eppu);
    size_t length = strlen(digits);
    g_string_append_len(text, digits, length - exponent);
    if (exponent) {
        g_string_append_c(text, '.');
        g_string_append(text, &digits[length - exponent]);
    }
}

static bool gsm_modem_parse_ppu(const char *text, uint8_t *puct) {
    unsigned long eppu = 0;
    int exponent = 0;
    bool is_fraction = false;

    for (const char *p = text; *p; p++) {
        if (*p == '.' && !is_fraction) {
            is_fraction = true;
            continue;
        }
        if (!g_ascii_isdigit(*p))
            return false;
        eppu = eppu * 10 + (*p - '0');
        if (is_fraction)
            exponent--;
        if (eppu > 0xFFFFFFF)
            return false;
    }
    while (eppu > SIM_PUCT_EPPU_MAX) {
        eppu /= 10;
        exponent++;
    }
    if (exponent > SIM_PUCT_EXPONENT_MAX || exponent < -SIM_PUCT_EXPONENT_MAX)
        return false;
    puct[3] = eppu >> 4;
    puct[4] = (eppu & 0x0F) | (exponent < 0 ? 0x10 : 0) | (abs(exponent) << 5);
    return true;
}

static AtResult coroutine_fn gsm_modem_handle_cpuc(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    GsmModem *s = channel->modem;
    uint8_t puct[SIM_PUCT_SIZE];
    gunichar currency[SIM_PUCT_CURRENCY_SIZE];
    AtArgs args;

    if (command->form == AT_FORM_TEST)
        return at_ok();
    if (command->form == AT_FORM_READ) {
        AtResult result = gsm_modem_sw_to_result(sim_access_read_binary(&s->sim, SIM_EF_PUCT, 0, puct, sizeof(puct)));
        if (result.code != AT_RESULT_OK)
            return result;
        size_t size = charset_decode_sim_alpha(puct, SIM_PUCT_CURRENCY_SIZE, currency, ARRAY_SIZE(currency));
        g_string_append(response, "+CPUC: ");
        gsm_modem_append_quoted_text(channel, response, currency, size);
        g_string_append(response, ",\"");
        gsm_modem_format_ppu(puct, response);
        g_string_append(response, "\"\r\n");
        return at_ok();
    }
    if (command->form != AT_FORM_SET || !at_args_parse(&args, command->args) || !at_args_has(&args, 0) ||
        !at_args_has(&args, 1))
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);

    int count = charset_te_to_unicode(channel->charset, at_args_get_string(&args, 0), currency, ARRAY_SIZE(currency));
    memset(puct, 0xFF, SIM_PUCT_CURRENCY_SIZE);
    if (count < 0 || charset_unicode_to_gsm7(currency, count, puct, SIM_PUCT_CURRENCY_SIZE) < 0 ||
        !gsm_modem_parse_ppu(at_args_get_string(&args, 1), puct))
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
    AtResult result = gsm_modem_verify_optional_chv2(s, at_args_get_string(&args, 2));
    if (result.code != AT_RESULT_OK)
        return result;
    return gsm_modem_sw_to_result(sim_access_update_binary(&s->sim, SIM_EF_PUCT, 0, puct, sizeof(puct)));
}

/* 3GPP TS 27.007 section 7.16: mode 0 queries CCM, 1 and 2 turn the +CCCM reports off and on. */
static AtResult coroutine_fn gsm_modem_handle_caoc(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    AtArgs args;
    long mode = 0;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CAOC: (0-2)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "+CAOC: %d\r\n", channel->is_aoc_reporting ? 2 : 1);
            return at_ok();
        case AT_FORM_SET:
            if (!at_args_parse(&args, command->args) || !at_args_get_number(&args, 0, 0, 2, &mode))
                return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
            break;
        case AT_FORM_ACTION:
            break;
    }
    if (mode) {
        channel->is_aoc_reporting = mode == 2;
        return at_ok();
    }
    g_string_append_printf(response, "+CAOC: \"%06X\"\r\n", channel->modem->ccm);
    return at_ok();
}

static AtResult coroutine_fn gsm_modem_handle_ccwe(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    AtArgs args;
    long mode;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CCWE: (0,1)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "+CCWE: %d\r\n", channel->is_call_meter_warning);
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args) || !at_args_get_optional_number(&args, 0, 0, 0, 1, &mode))
                return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
            channel->is_call_meter_warning = mode;
            return at_ok();
    }
}

static AtResult gsm_modem_set_voice_mail(GsmModem *s, const char *args) {
    AtArgs parsed;
    long mode, type;

    if (!at_args_parse(&parsed, args) || !at_args_get_number(&parsed, 0, 0, 1, &mode) ||
        !at_args_get_optional_number(&parsed, 2, SIM_TYPE_UNKNOWN, 128, 255, &type))
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
    const char *number = at_args_get_string(&parsed, 1);
    if (number && strlen(number) >= sizeof(s->voice_mail_number))
        return at_cme_error(AT_CME_DIAL_STRING_TOO_LONG);
    s->is_voice_mail_enabled = mode;
    if (number)
        pstrcpy(s->voice_mail_number, sizeof(s->voice_mail_number), number);
    s->voice_mail_type = type;
    return at_ok();
}

/* 3GPP TS 27.007 section 8.33: the voice mail number is kept by the ME. */
static AtResult coroutine_fn gsm_modem_handle_csvm(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    GsmModem *s = channel->modem;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CSVM: (0,1),(128-255)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "+CSVM: %d,\"%s\",%u\r\n", s->is_voice_mail_enabled, s->voice_mail_number,
                s->voice_mail_type);
            return at_ok();
        default:
            return gsm_modem_set_voice_mail(s, command->args);
    }
}

/*
 * 3GPP TS 27.007 section 8.67 and TS 22.101 section 10.1.1: 112 and 911 are always emergency numbers; EF ECC of the
 * SIM adds its own.
 */
static AtResult coroutine_fn gsm_modem_handle_cen(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    GsmModem *s = channel->modem;
    size_t total, text_max;
    AtArgs args;
    long reporting;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CEN: (0,1)\r\n");
            return at_ok();
        case AT_FORM_SET:
        case AT_FORM_ACTION:
            if (!at_args_parse(&args, command->args) || !at_args_get_optional_number(&args, 0, 0, 0, 1, &reporting))
                return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
            channel->is_emergency_reporting = reporting;
            return at_ok();
        case AT_FORM_READ:
            break;
    }

    g_string_append_printf(response, "+CEN1: %d\r\n+CEN2: 0,\"112\"\r\n+CEN2: 0,\"911\"\r\n",
        channel->is_emergency_reporting);
    AtResult result = gsm_modem_phonebook_get_size(s, GSM_MODEM_PB_EN, &total, NULL, &text_max);
    if (result.code != AT_RESULT_OK)
        return at_ok();
    g_autofree GsmModemPhonebookEntry *numbers = g_new0(GsmModemPhonebookEntry, total);
    if (gsm_modem_phonebook_read(s, GSM_MODEM_PB_EN, 1, total, numbers).code != AT_RESULT_OK)
        return at_ok();
    for (size_t i = 0; i < total; i++) {
        if (numbers[i].is_used)
            g_string_append_printf(response, "+CEN2: 0,\"%s\"\r\n", numbers[i].number);
    }
    return at_ok();
}

/* 3GPP TS 27.007 sections 8.43 to 8.49: a GSM SIM has no applications and no logical channels. */
static AtResult coroutine_fn gsm_modem_handle_uicc_only(
    GsmModemChannel *_channel,
    const AtCommand *command,
    GString *_response
) {
    return command->form == AT_FORM_TEST ? at_ok() : at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
}

/* 3GPP TS 27.007 section 8.66: the modem has one card slot, number 0. */
static AtResult coroutine_fn gsm_modem_handle_csus(
    GsmModemChannel *_channel,
    const AtCommand *command,
    GString *response
) {
    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CSUS: 1\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append(response, "+CSUS: 0\r\n");
            return at_ok();
        default:
            return !*command->args || !strcmp(command->args, "0") ? at_ok() :
                at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
    }
}

/* 3GPP TS 27.007 section 12.2.1: <profile_storage> 0 is the TE profile, 1 the MT profile, 2 what the MT uses. */
static AtResult coroutine_fn gsm_modem_handle_cusatr(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    GsmModem *s = channel->modem;

    if (command->form == AT_FORM_TEST) {
        g_string_append(response, "+CUSATR: (0-2)\r\n");
        return at_ok();
    }
    for (int storage = 0; storage <= 2; storage++) {
        bool is_selected = command->form != AT_FORM_SET || atoi(command->args) == storage;
        bool has_profile = storage != 1;
        if (!is_selected)
            continue;
        g_string_append_printf(response, "+CUSATR: %d,\"", storage);
        if (has_profile)
            charset_append_hex(response, s->terminal_profile, s->terminal_profile_size);
        g_string_append(response, "\"\r\n");
    }
    return at_ok();
}

static AtResult coroutine_fn gsm_modem_handle_cusatw(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    GsmModem *s = channel->modem;
    AtArgs args;
    long storage;

    if (command->form == AT_FORM_TEST) {
        g_string_append(response, "+CUSATW: (0)\r\n");
        return at_ok();
    }
    if (command->form != AT_FORM_SET || !at_args_parse(&args, command->args) ||
        !at_args_get_number(&args, 0, 0, 0, &storage) || !at_args_has(&args, 1))
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
    int size = charset_parse_hex(at_args_get_string(&args, 1), s->terminal_profile, sizeof(s->terminal_profile));
    if (size < 0)
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
    s->terminal_profile_size = size;
    g_string_append(response, "+CUSATW: 0,0\r\n");
    return at_ok();
}

static AtResult coroutine_fn gsm_modem_handle_cusatd(
    GsmModemChannel *_channel,
    const AtCommand *command,
    GString *response
) {
    if (command->form == AT_FORM_TEST) {
        g_string_append(response, "+CUSATD: (0-2),(0,1)\r\n");
        return at_ok();
    }
    if (command->form == AT_FORM_READ) {
        g_string_append(response, "+CUSATD: 0,0\r\n");
        return at_ok();
    }
    return at_ok();
}

/* 3GPP TS 27.007 section 12.2.4: activation sends the TE profile to the card as TERMINAL PROFILE. */
static AtResult coroutine_fn gsm_modem_handle_cusata(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    GsmModem *s = channel->modem;
    AtArgs args;
    long activation;

    if (command->form == AT_FORM_TEST) {
        g_string_append(response, "+CUSATA: (0-2)\r\n");
        return at_ok();
    }
    if (command->form == AT_FORM_READ) {
        g_string_append_printf(response, "+CUSATA: %d\r\n", s->is_usat_active ? 1 : 0);
        return at_ok();
    }
    if (!at_args_parse(&args, command->args) || !at_args_get_optional_number(&args, 0, 0, 0, 2, &activation))
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
    if (activation == 0) {
        s->is_usat_active = false;
        return at_ok();
    }
    if (!s->terminal_profile_size)
        return at_cme_error(AT_CME_OPERATION_NOT_ALLOWED);
    uint16_t sw = sim_access_terminal_profile(&s->sim, s->terminal_profile, s->terminal_profile_size);
    if (sw != GSM11_STATUS_SUCCESS)
        return gsm_modem_sw_to_result(sw);
    s->is_usat_active = true;
    s->usat_dlci = channel->dlci;
    gsm_modem_poll_proactive(s);
    return at_ok();
}

static AtResult coroutine_fn gsm_modem_handle_cusatt(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *_response
) {
    GsmModem *s = channel->modem;
    uint8_t data[ISO7816_MAX_DATA_SIZE];
    AtArgs args;

    if (command->form == AT_FORM_TEST)
        return at_ok();
    if (command->form != AT_FORM_SET || !at_args_parse(&args, command->args) || !at_args_has(&args, 0))
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
    int size = charset_parse_hex(at_args_get_string(&args, 0), data, sizeof(data));
    if (size <= 0)
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
    uint16_t sw = sim_access_terminal_response(&s->sim, data, size);
    gsm_modem_poll_proactive(s);
    return gsm_modem_sw_to_result(sw);
}

/* 3GPP TS 27.007 section 12.2.6: +CUSATE returns the envelope response and +CUSATE2 the status words. */
static AtResult coroutine_fn gsm_modem_handle_cusate(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
) {
    GsmModem *s = channel->modem;
    uint8_t data[ISO7816_MAX_DATA_SIZE];
    uint8_t reply[ISO7816_MAX_DATA_SIZE];
    size_t reply_size = 0;
    AtArgs args;

    if (command->form == AT_FORM_TEST)
        return at_ok();
    if (command->form != AT_FORM_SET || !at_args_parse(&args, command->args) || !at_args_has(&args, 0))
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
    int size = charset_parse_hex(at_args_get_string(&args, 0), data, sizeof(data));
    if (size <= 0)
        return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
    uint16_t sw = sim_access_envelope(&s->sim, data, size, reply, &reply_size);
    if (!sw)
        return at_cme_error(AT_CME_SIM_FAILURE);
    g_string_append(response, "+CUSATE: \"");
    charset_append_hex(response, reply, reply_size);
    bool is_busy = sw == GSM11_STATUS_TOOLKIT_BUSY;
    g_string_append_printf(response, "\",%d\r\n+CUSATE2: %u,%u\r\n", is_busy, sw >> 8, sw & 0xFF);
    gsm_modem_poll_proactive(s);
    return at_ok();
}

/* 3GPP TS 27.007 section 12.2.4: a pending proactive command goes to the TE as +CUSATP. */
void coroutine_fn gsm_modem_poll_proactive(GsmModem *s) {
    uint8_t command[ISO7816_MAX_DATA_SIZE];
    uint8_t length = s->sim.proactive_length;

    if (!length || !s->is_usat_active)
        return;
    if (sim_access_fetch(&s->sim, length, command) != GSM11_STATUS_SUCCESS)
        return;
    g_autoptr(GString) urc = g_string_new("+CUSATP: \"");
    charset_append_hex(urc, command, length);
    g_string_append_c(urc, '"');
    if (gsm_modem_is_at_channel(s, s->usat_dlci))
        at_server_send_urc(&s->channels[s->usat_dlci].at, urc->str);
}

const GsmModemCommand gsm_modem_sim_commands[] = {
    { "+CPIN", gsm_modem_handle_cpin, true },
    { "+CPINR", gsm_modem_handle_cpinr, true },
    { "+CLCK", gsm_modem_handle_clck, true },
    { "+CPWD", gsm_modem_handle_cpwd, true },
    { "+CIMI", gsm_modem_handle_cimi },
    { "+CRSM", gsm_modem_handle_crsm },
    { "+CSIM", gsm_modem_handle_csim, true },
    { "+CPOL", gsm_modem_handle_cpol },
    { "+CPLS", gsm_modem_handle_cpls },
    { "+CACM", gsm_modem_handle_cacm },
    { "+CAMM", gsm_modem_handle_camm },
    { "+CPUC", gsm_modem_handle_cpuc },
    { "+CAOC", gsm_modem_handle_caoc },
    { "+CCWE", gsm_modem_handle_ccwe },
    { "+CSVM", gsm_modem_handle_csvm },
    { "+CEN", gsm_modem_handle_cen },
    { "+CUAD", gsm_modem_handle_uicc_only },
    { "+CCHO", gsm_modem_handle_uicc_only },
    { "+CCHC", gsm_modem_handle_uicc_only },
    { "+CGLA", gsm_modem_handle_uicc_only },
    { "+CRLA", gsm_modem_handle_uicc_only },
    { "+CSUS", gsm_modem_handle_csus, true },
    { "+CUSATR", gsm_modem_handle_cusatr },
    { "+CUSATW", gsm_modem_handle_cusatw },
    { "+CUSATD", gsm_modem_handle_cusatd },
    { "+CUSATA", gsm_modem_handle_cusata },
    { "+CUSATT", gsm_modem_handle_cusatt },
    { "+CUSATE", gsm_modem_handle_cusate },
};

const size_t gsm_modem_sim_commands_count = ARRAY_SIZE(gsm_modem_sim_commands);
