/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/aio.h"
#include "qemu/cutils.h"

#include "hw/modem/at.h"

/* ITU-T V.250 section 6.2: S3 terminates a command line, S5 deletes a character. */
#define AT_S3 3
#define AT_S4 4
#define AT_S5 5
#define AT_S_REGISTER_MAX 127
/* ITU-T V.250 section 6.1.2: &F 0 is the factory configuration, other values are manufacturer specific. */
#define AT_PROFILE_MAX 255
#define AT_S12_DEFAULT 50
/* 3GPP TS 27.005 section 3.5.1: CTRL-Z ends the text of a message, ESC cancels it. */
#define AT_CTRL_Z 0x1A
#define AT_ESC 0x1B
#define AT_EXTENDED_PREFIXES "+^$%!"

static const char *const at_result_texts[] = {
    [AT_RESULT_OK] = "OK",
    [AT_RESULT_CONNECT] = "CONNECT",
    [AT_RESULT_RING] = "RING",
    [AT_RESULT_NO_CARRIER] = "NO CARRIER",
    [AT_RESULT_ERROR] = "ERROR",
    [AT_RESULT_NO_DIALTONE] = "NO DIALTONE",
    [AT_RESULT_BUSY] = "BUSY",
    [AT_RESULT_NO_ANSWER] = "NO ANSWER",
};

/* 3GPP TS 27.007 section 9.2.1: the verbose texts of +CMEE=2. */
static const char *const at_cme_error_texts[] = {
    [AT_CME_PHONE_FAILURE] = "phone failure",
    [AT_CME_OPERATION_NOT_ALLOWED] = "operation not allowed",
    [AT_CME_OPERATION_NOT_SUPPORTED] = "operation not supported",
    [AT_CME_PH_SIM_PIN_REQUIRED] = "PH-SIM PIN required",
    [AT_CME_PH_FSIM_PIN_REQUIRED] = "PH-FSIM PIN required",
    [AT_CME_PH_FSIM_PUK_REQUIRED] = "PH-FSIM PUK required",
    [AT_CME_SIM_NOT_INSERTED] = "SIM not inserted",
    [AT_CME_SIM_PIN_REQUIRED] = "SIM PIN required",
    [AT_CME_SIM_PUK_REQUIRED] = "SIM PUK required",
    [AT_CME_SIM_FAILURE] = "SIM failure",
    [AT_CME_SIM_BUSY] = "SIM busy",
    [AT_CME_SIM_WRONG] = "SIM wrong",
    [AT_CME_INCORRECT_PASSWORD] = "incorrect password",
    [AT_CME_SIM_PIN2_REQUIRED] = "SIM PIN2 required",
    [AT_CME_SIM_PUK2_REQUIRED] = "SIM PUK2 required",
    [AT_CME_MEMORY_FULL] = "memory full",
    [AT_CME_INVALID_INDEX] = "invalid index",
    [AT_CME_NOT_FOUND] = "not found",
    [AT_CME_MEMORY_FAILURE] = "memory failure",
    [AT_CME_TEXT_STRING_TOO_LONG] = "text string too long",
    [AT_CME_INVALID_CHARACTERS_IN_TEXT] = "invalid characters in text string",
    [AT_CME_DIAL_STRING_TOO_LONG] = "dial string too long",
    [AT_CME_INVALID_CHARACTERS_IN_DIAL_STRING] = "invalid characters in dial string",
    [AT_CME_NO_NETWORK_SERVICE] = "no network service",
    [AT_CME_NETWORK_TIMEOUT] = "network timeout",
    [AT_CME_NETWORK_PIN_REQUIRED] = "network personalization PIN required",
    [AT_CME_NETWORK_PUK_REQUIRED] = "network personalization PUK required",
    [AT_CME_NETWORK_SUBSET_PIN_REQUIRED] = "network subset personalization PIN required",
    [AT_CME_NETWORK_SUBSET_PUK_REQUIRED] = "network subset personalization PUK required",
    [AT_CME_SERVICE_PROVIDER_PIN_REQUIRED] = "service provider personalization PIN required",
    [AT_CME_SERVICE_PROVIDER_PUK_REQUIRED] = "service provider personalization PUK required",
    [AT_CME_CORPORATE_PIN_REQUIRED] = "corporate personalization PIN required",
    [AT_CME_CORPORATE_PUK_REQUIRED] = "corporate personalization PUK required",
    [AT_CME_INCORRECT_PARAMETERS] = "Incorrect parameters",
    [AT_CME_UNKNOWN] = "unknown",
    [AT_CME_OPERATION_TEMPORARILY_NOT_ALLOWED] = "operation temporary not allowed",
};

AtResult at_ok(void) {
    return (AtResult) { AT_RESULT_OK, 0 };
}

AtResult at_error(void) {
    return (AtResult) { AT_RESULT_ERROR, 0 };
}

AtResult at_cme_error(int error) {
    return (AtResult) { AT_RESULT_CME_ERROR, error };
}

AtResult at_cms_error(int error) {
    return (AtResult) { AT_RESULT_CMS_ERROR, error };
}

/*
 * ITU-T V.250 section 5.4.2: parameters are separated by commas; a string constant is quoted, and inside it a
 * backslash and two hexadecimal digits stand for that character.
 */
bool at_args_parse(AtArgs *args, const char *text) {
    *args = (AtArgs) { 0 };
    char *out = args->buffer;
    while (true) {
        AtArg *arg = &args->items[args->count];

        if (args->count == AT_ARGS_MAX)
            return false;
        arg->text = out;
        if (*text == '"') {
            arg->is_present = true;
            arg->is_string = true;
            for (text++; *text && *text != '"'; text++) {
                int high = text[0] == '\\' ? g_ascii_xdigit_value(text[1]) : -1;
                int low = high >= 0 ? g_ascii_xdigit_value(text[2]) : -1;
                if (low >= 0) {
                    *out++ = (high << 4) | low;
                    text += 2;
                } else {
                    *out++ = *text;
                }
            }
            if (*text != '"')
                return false;
            text++;
        } else {
            while (*text && *text != ',')
                *out++ = *text++;
            arg->is_present = out != arg->text;
        }
        *out++ = '\0';
        args->count++;

        if (!*text)
            return true;
        if (*text != ',')
            return false;
        text++;
    }
}

bool at_args_has(const AtArgs *args, size_t index) {
    return index < args->count && args->items[index].is_present;
}

bool at_args_get_number(const AtArgs *args, size_t index, long min, long max, long *value) {
    char *end;

    if (!at_args_has(args, index) || args->items[index].is_string)
        return false;
    long number = strtol(args->items[index].text, &end, 10);
    if (*end || number < min || number > max)
        return false;
    *value = number;
    return true;
}

bool at_args_get_optional_number(const AtArgs *args, size_t index, long fallback, long min, long max, long *value) {
    if (!at_args_has(args, index)) {
        *value = fallback;
        return true;
    }
    return at_args_get_number(args, index, min, max, value);
}

const char *at_args_get_string(const AtArgs *args, size_t index) {
    return at_args_has(args, index) ? args->items[index].text : NULL;
}

static void at_server_transmit_text(AtServer *at, uint32_t generation, const char *text) {
    if (generation == at->generation)
        at->ops->transmit(at->opaque, (const uint8_t *) text, strlen(text));
}

/* ITU-T V.250 Table 3: V1 frames information text with a CR LF header, V0 sends it bare. */
static void at_server_transmit_information(AtServer *at, uint32_t generation, const char *text) {
    if (at->is_verbose)
        at_server_transmit_text(at, generation, "\r\n");
    at_server_transmit_text(at, generation, text);
}

static void at_server_format_error(AtServer *at, AtResult result, GString *text) {
    const char *prefix = result.code == AT_RESULT_CME_ERROR ? "+CME ERROR: " : "+CMS ERROR: ";
    bool has_text = result.code == AT_RESULT_CME_ERROR && result.error < ARRAY_SIZE(at_cme_error_texts) &&
        at_cme_error_texts[result.error];

    if (at->cmee == 2 && has_text) {
        g_string_append_printf(text, "%s%s", prefix, at_cme_error_texts[result.error]);
    } else {
        g_string_append_printf(text, "%s%d", prefix, result.error);
    }
}

/*
 * ITU-T V.250 Table 3 and section 6.2.5: V1 sends the verbose code between CR LF, V0 the number and CR; Q1 sends
 * nothing. 3GPP TS 27.007 section 9.1: +CMEE=0 reports every error as ERROR.
 */
static void at_server_transmit_result(AtServer *at, uint32_t generation, AtResult result) {
    g_autoptr(GString) text = g_string_new(NULL);
    bool is_extended_error = result.code == AT_RESULT_CME_ERROR || result.code == AT_RESULT_CMS_ERROR;

    if (at->is_quiet)
        return;
    if (is_extended_error && at->cmee == 0)
        result = at_error();

    if (result.code == AT_RESULT_CME_ERROR || result.code == AT_RESULT_CMS_ERROR) {
        at_server_format_error(at, result, text);
        at_server_transmit_information(at, generation, text->str);
        at_server_transmit_text(at, generation, "\r\n");
    } else if (at->is_verbose) {
        g_string_append_printf(text, "\r\n%s\r\n", at_result_texts[result.code]);
        at_server_transmit_text(at, generation, text->str);
    } else {
        g_string_append_printf(text, "%d\r", result.code);
        at_server_transmit_text(at, generation, text->str);
    }
}

/* ITU-T V.250 section 5.3: outside strings the DCE ignores spaces and the case of letters. */
static void at_server_normalize_line(const char *line, char *normalized) {
    bool is_in_string = false;

    for (; *line; line++) {
        if (*line == '"') {
            is_in_string = !is_in_string;
        } else if (!is_in_string && *line == ' ') {
            continue;
        }
        *normalized++ = is_in_string ? *line : g_ascii_toupper(*line);
    }
    *normalized = '\0';
}

static char *at_server_find_command_end(char *p) {
    bool is_in_string = false;

    for (; *p; p++) {
        if (*p == '"') {
            is_in_string = !is_in_string;
        } else if (*p == ';' && !is_in_string) {
            break;
        }
    }
    return p;
}

/* ITU-T V.250 section 6.2: E, Q and V; section 5.3.2 for S-parameters. */
static void at_server_reset_settings(AtServer *at) {
    at->is_echo = true;
    at->is_quiet = false;
    at->is_verbose = true;
    memset(at->s_registers, 0, sizeof(at->s_registers));
    at->s_registers[AT_S2] = '+';
    at->s_registers[AT_S3] = '\r';
    at->s_registers[AT_S4] = '\n';
    at->s_registers[AT_S5] = '\b';
    at->s_registers[AT_S12] = AT_S12_DEFAULT;
    at->cmee = 0;
}

static bool at_server_parse_number(const char *text, unsigned max, unsigned *value) {
    char *end;
    unsigned long number;

    if (!*text) {
        *value = 0;
        return true;
    }
    if (!g_ascii_isdigit(*text))
        return false;
    number = strtoul(text, &end, 10);
    if (*end || number > max)
        return false;
    *value = number;
    return true;
}

/* ITU-T V.250 section 5.3.2: ATSn? reports the value with three digits, ATSn=v sets it. */
static AtResult at_server_handle_s_parameter(AtServer *at, char *args, GString *response) {
    char *end;
    unsigned long index = strtoul(args, &end, 10);
    unsigned value;

    if (end == args || index >= AT_S_REGISTERS)
        return at_error();
    if (!strcmp(end, "?")) {
        g_string_append_printf(response, "%03u\r\n", at->s_registers[index]);
        return at_ok();
    }
    if (*end != '=' || !at_server_parse_number(end + 1, AT_S_REGISTER_MAX, &value))
        return at_error();
    at->s_registers[index] = value;
    return at_ok();
}

static AtResult at_server_handle_basic(AtServer *at, const AtCommand *command, bool *is_handled) {
    unsigned value;

    *is_handled = true;
    if (!strcmp(command->name, "E") || !strcmp(command->name, "Q") || !strcmp(command->name, "V")) {
        if (!at_server_parse_number(command->args, 1, &value))
            return at_error();
        if (command->name[0] == 'E') {
            at->is_echo = value;
        } else if (command->name[0] == 'Q') {
            at->is_quiet = value;
        } else {
            at->is_verbose = value;
        }
        return at_ok();
    }
    if (!strcmp(command->name, "Z") || !strcmp(command->name, "&F")) {
        unsigned profile = 0;
        if (!strcmp(command->name, "&F") && !at_server_parse_number(command->args, AT_PROFILE_MAX, &profile))
            return at_error();
        at_server_reset_settings(at);
        at->ops->reset_settings(at->opaque, at, profile);
        return at_ok();
    }
    *is_handled = false;
    return at_ok();
}

static AtResult coroutine_fn at_server_execute(
    AtServer *at,
    uint32_t generation,
    const AtCommand *command,
    bool is_basic
) {
    g_autoptr(GString) response = g_string_new(NULL);
    AtResult result;
    bool is_handled = false;

    if (is_basic)
        result = at_server_handle_basic(at, command, &is_handled);
    if (!is_handled)
        result = at->ops->execute(at->opaque, at, command, response);
    if (response->len)
        at_server_transmit_information(at, generation, response->str);
    return result;
}

/* ITU-T V.250 section 5.4.1: an extended command name ends before "=", "?" or ";". */
static AtResult coroutine_fn at_server_run_extended(AtServer *at, uint32_t generation, char **cursor) {
    char *name = *cursor;
    char *p = name + 1;
    AtCommand command = { .name = name, .args = "" };

    while (*p && *p != '=' && *p != '?' && *p != ';')
        p++;
    char *end = at_server_find_command_end(p);
    char separator = *p;
    *cursor = *end ? end + 1 : end;
    *end = '\0';

    if (separator == '=' && p[1] == '?') {
        command.form = AT_FORM_TEST;
    } else if (separator == '=') {
        command.form = AT_FORM_SET;
        command.args = p + 1;
    } else if (separator == '?') {
        command.form = AT_FORM_READ;
    } else {
        command.form = AT_FORM_ACTION;
    }
    *p = '\0';
    return at_server_execute(at, generation, &command, false);
}

/*
 * ITU-T V.250 sections 5.3.1 and 6.3.1: a basic command is a letter, or & and a letter, followed by a number; D takes
 * the rest of the line.
 */
static AtResult coroutine_fn at_server_run_basic(AtServer *at, uint32_t generation, char **cursor) {
    char name[3] = { 0 };
    char *p = *cursor;

    if (*p == '&' || *p == '\\')
        name[0] = *p++;
    name[strlen(name)] = *p++;

    if (!strcmp(name, "S")) {
        g_autoptr(GString) response = g_string_new(NULL);
        char *end = p;
        while (*end && *end != ';' && (g_ascii_isdigit(*end) || *end == '=' || *end == '?'))
            end++;
        char saved = *end;
        *end = '\0';
        AtResult result = at_server_handle_s_parameter(at, p, response);
        *end = saved;
        *cursor = end;
        if (response->len)
            at_server_transmit_information(at, generation, response->str);
        return result;
    }

    AtCommand command = { .name = name, .form = AT_FORM_ACTION };
    if (!strcmp(name, "D")) {
        command.args = p;
        *cursor = p + strlen(p);
        return at_server_execute(at, generation, &command, true);
    }

    char *end = p;
    while (g_ascii_isdigit(*end))
        end++;
    g_autofree char *number = g_strndup(p, end - p);
    command.args = number;
    if (*number)
        command.form = AT_FORM_SET;
    *cursor = end;
    return at_server_execute(at, generation, &command, true);
}

static void at_server_flush_urcs(AtServer *at) {
    if (!at->pending_urcs->len)
        return;
    at->ops->transmit(at->opaque, (const uint8_t *) at->pending_urcs->str, at->pending_urcs->len);
    g_string_truncate(at->pending_urcs, 0);
}

/* ITU-T V.250 section 5.6: the commands of a line run in order; the first failure ends the line. */
static void coroutine_fn at_server_run_line(void *opaque) {
    AtServer *at = opaque;
    uint32_t generation = at->generation;
    char line[AT_LINE_MAX];
    char *cursor = line;
    AtResult result = at_ok();

    pstrcpy(line, sizeof(line), at->last_line);
    while (*cursor && result.code == AT_RESULT_OK) {
        if (*cursor == ';') {
            cursor++;
        } else if (strchr(AT_EXTENDED_PREFIXES, *cursor)) {
            result = at_server_run_extended(at, generation, &cursor);
        } else if (g_ascii_isalpha(*cursor) || *cursor == '&' || *cursor == '\\') {
            result = at_server_run_basic(at, generation, &cursor);
        } else {
            result = at_error();
        }
    }
    if (generation != at->generation)
        return;

    at_server_transmit_result(at, generation, result);
    at->is_busy = false;
    at_server_flush_urcs(at);
}

static void at_server_start_line(AtServer *at) {
    at->is_busy = true;
    Coroutine *co = qemu_coroutine_create(at_server_run_line, at);
    qemu_coroutine_enter(co);
}

static void at_server_execute_line(AtServer *at) {
    at->line[at->line_size] = '\0';
    bool is_command = at->line_size >= 2 && g_ascii_strncasecmp(at->line, "AT", 2) == 0;
    at->line_size = 0;
    if (!is_command)
        return;

    at_server_normalize_line(at->line + 2, at->last_line);
    at_server_start_line(at);
}

static void at_server_finish_text(AtServer *at, bool is_accepted) {
    Coroutine *waiter = at->text_waiter;

    at->text_waiter = NULL;
    at->text = NULL;
    at->is_text_accepted = is_accepted;
    aio_co_wake(waiter);
}

/* 3GPP TS 27.005 section 3.5.1: each CR of the text gets a new prompt; CTRL-Z sends, ESC cancels. */
static void at_server_receive_text(AtServer *at, char c) {
    if (c == AT_CTRL_Z) {
        at_server_finish_text(at, true);
    } else if (c == AT_ESC) {
        at_server_finish_text(at, false);
    } else if (c == at->s_registers[AT_S5]) {
        if (at->text->len)
            g_string_truncate(at->text, at->text->len - 1);
    } else if (c == at->s_registers[AT_S3]) {
        g_string_append_c(at->text, c);
        at_server_transmit_text(at, at->generation, "\r\n> ");
    } else {
        g_string_append_c(at->text, c);
    }
}

/*
 * ITU-T V.250 sections 5.2.2 to 5.2.4: the DCE echoes characters while E1 is set, executes a line on S3, deletes a
 * character on S5, ignores the other control characters and repeats the last line on "A/". Characters that arrive
 * while a line runs are dropped. Section 5.2.1: a command line starts with its prefix; what comes before an "A" is
 * not part of it.
 */
void at_server_receive(AtServer *at, const uint8_t *data, size_t size) {
    for (size_t i = 0; i < size; i++) {
        char c = data[i];

        if (at->is_echo)
            at->ops->transmit(at->opaque, (const uint8_t *) &c, 1);
        if (at->text_waiter) {
            at_server_receive_text(at, c);
        } else if (at->is_busy) {
            continue;
        } else if (c == at->s_registers[AT_S3]) {
            at_server_execute_line(at);
        } else if (c == at->s_registers[AT_S5]) {
            if (at->line_size)
                at->line_size--;
        } else if (at->line_size == 0 && g_ascii_toupper(c) != 'A') {
            continue;
        } else if (!g_ascii_iscntrl(c) && at->line_size < AT_LINE_MAX - 1) {
            at->line[at->line_size++] = c;
            bool is_repeat = at->line_size == 2 && g_ascii_toupper(at->line[0]) == 'A' && at->line[1] == '/';
            if (is_repeat) {
                at->line_size = 0;
                at_server_start_line(at);
            }
        }
    }
}

/* 3GPP TS 27.005 section 3.5.1: the TA asks for the text with CR LF, ">" and a space. */
bool coroutine_fn at_server_read_text(AtServer *at, GString *text) {
    uint32_t generation = at->generation;

    at->text = text;
    at->text_waiter = qemu_coroutine_self();
    at_server_transmit_text(at, generation, "\r\n> ");
    qemu_coroutine_yield();
    return generation == at->generation && at->is_text_accepted;
}

/* 3GPP TS 27.007 section 4.1: the TA holds unsolicited result codes back while a command line runs. */
void at_server_send_urc(AtServer *at, const char *text) {
    g_autofree char *framed = at->is_verbose ? g_strdup_printf("\r\n%s\r\n", text) : g_strdup_printf("%s\r\n", text);

    if (at->is_busy) {
        g_string_append(at->pending_urcs, framed);
        return;
    }
    at->ops->transmit(at->opaque, (const uint8_t *) framed, strlen(framed));
}

void at_server_reset(AtServer *at) {
    at->generation++;
    at->line_size = 0;
    at->last_line[0] = '\0';
    at->is_busy = false;
    g_string_truncate(at->pending_urcs, 0);
    if (at->text_waiter)
        at_server_finish_text(at, false);
    at_server_reset_settings(at);
}

void at_server_init(AtServer *at, const AtServerOps *ops, void *opaque) {
    at->ops = ops;
    at->opaque = opaque;
    at->pending_urcs = g_string_new(NULL);
    at_server_reset(at);
}

void at_server_finalize(AtServer *at) {
    g_string_free(at->pending_urcs, true);
}
