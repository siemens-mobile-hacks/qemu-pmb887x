/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/coroutine.h"

#define AT_LINE_MAX 512
#define AT_S_REGISTERS 32
/* The Hayes escape: S2 holds the escape character, S12 the guard time in units of 1/50 s. */
#define AT_S2 2
#define AT_S12 12
#define AT_S12_UNIT_NS (NANOSECONDS_PER_SECOND / 50)
#define AT_ARGS_MAX 16

typedef struct AtServer AtServer;
typedef struct AtServerOps AtServerOps;
typedef struct AtCommand AtCommand;
typedef struct AtResult AtResult;
typedef struct AtArg AtArg;
typedef struct AtArgs AtArgs;

/* ITU-T V.250 section 5.4.2: an extended command is an action, a set, a read or a test command. */
enum AtCommandForm {
    AT_FORM_ACTION,
    AT_FORM_SET,
    AT_FORM_READ,
    AT_FORM_TEST,
};

/*
 * name is the command without "AT", for example "+CPIN", "^SPIC", "D" or "&F". args is the text after "=" of a set
 * command, the number of a basic command or the dial string of D.
 */
struct AtCommand {
    const char *name;
    enum AtCommandForm form;
    const char *args;
};

/* ITU-T V.250 section 5.7.1 numbers the result codes; 3GPP TS 27.007 section 9.2 and TS 27.005 3.2.5 add errors. */
enum AtResultCode {
    AT_RESULT_OK = 0,
    AT_RESULT_CONNECT = 1,
    AT_RESULT_RING = 2,
    AT_RESULT_NO_CARRIER = 3,
    AT_RESULT_ERROR = 4,
    AT_RESULT_NO_DIALTONE = 6,
    AT_RESULT_BUSY = 7,
    AT_RESULT_NO_ANSWER = 8,
    AT_RESULT_CME_ERROR,
    AT_RESULT_CMS_ERROR,
};

/* 3GPP TS 27.007 section 9.2.1: the +CME ERROR codes the modem reports. */
enum AtCmeError {
    AT_CME_PHONE_FAILURE = 0,
    AT_CME_OPERATION_NOT_ALLOWED = 3,
    AT_CME_OPERATION_NOT_SUPPORTED = 4,
    AT_CME_PH_SIM_PIN_REQUIRED = 5,
    AT_CME_PH_FSIM_PIN_REQUIRED = 6,
    AT_CME_PH_FSIM_PUK_REQUIRED = 7,
    AT_CME_SIM_NOT_INSERTED = 10,
    AT_CME_SIM_PIN_REQUIRED = 11,
    AT_CME_SIM_PUK_REQUIRED = 12,
    AT_CME_SIM_FAILURE = 13,
    AT_CME_SIM_BUSY = 14,
    AT_CME_SIM_WRONG = 15,
    AT_CME_INCORRECT_PASSWORD = 16,
    AT_CME_SIM_PIN2_REQUIRED = 17,
    AT_CME_SIM_PUK2_REQUIRED = 18,
    AT_CME_MEMORY_FULL = 20,
    AT_CME_INVALID_INDEX = 21,
    AT_CME_NOT_FOUND = 22,
    AT_CME_MEMORY_FAILURE = 23,
    AT_CME_TEXT_STRING_TOO_LONG = 24,
    AT_CME_INVALID_CHARACTERS_IN_TEXT = 25,
    AT_CME_DIAL_STRING_TOO_LONG = 26,
    AT_CME_INVALID_CHARACTERS_IN_DIAL_STRING = 27,
    AT_CME_NO_NETWORK_SERVICE = 30,
    AT_CME_NETWORK_TIMEOUT = 31,
    AT_CME_NETWORK_PIN_REQUIRED = 40,
    AT_CME_NETWORK_PUK_REQUIRED = 41,
    AT_CME_NETWORK_SUBSET_PIN_REQUIRED = 42,
    AT_CME_NETWORK_SUBSET_PUK_REQUIRED = 43,
    AT_CME_SERVICE_PROVIDER_PIN_REQUIRED = 44,
    AT_CME_SERVICE_PROVIDER_PUK_REQUIRED = 45,
    AT_CME_CORPORATE_PIN_REQUIRED = 46,
    AT_CME_CORPORATE_PUK_REQUIRED = 47,
    AT_CME_INCORRECT_PARAMETERS = 50,
    AT_CME_UNKNOWN = 100,
    AT_CME_OPERATION_TEMPORARILY_NOT_ALLOWED = 256,
};

struct AtResult {
    enum AtResultCode code;
    int error;
};

/* ITU-T V.250 section 5.4.2: a parameter is a number, a string constant or omitted. */
struct AtArg {
    bool is_present;
    bool is_string;
    char *text;
};

struct AtArgs {
    size_t count;
    AtArg items[AT_ARGS_MAX];
    char buffer[AT_LINE_MAX];
};

struct AtServerOps {
    void (*transmit)(void *opaque, const uint8_t *data, size_t size);
    /* Appends the information text lines of the command, each ended by CR LF, to response. */
    AtResult coroutine_fn (*execute)(void *opaque, AtServer *at, const AtCommand *command, GString *response);
    /* Restores the factory settings of the TA for Z and &F; @profile is the value of &F, 0 for Z. */
    void (*reset_settings)(void *opaque, AtServer *at, unsigned profile);
};

/* The DCE side of an ITU-T V.250 command line interface; each command line runs in its own coroutine. */
struct AtServer {
    const AtServerOps *ops;
    void *opaque;

    char line[AT_LINE_MAX];
    size_t line_size;
    char last_line[AT_LINE_MAX];

    bool is_echo;
    bool is_quiet;
    bool is_verbose;
    uint8_t s_registers[AT_S_REGISTERS];
    int cmee;

    bool is_busy;
    uint32_t generation;
    Coroutine *text_waiter;
    GString *text;
    bool is_text_accepted;
    GString *pending_urcs;
};

void at_server_init(AtServer *at, const AtServerOps *ops, void *opaque);
void at_server_finalize(AtServer *at);
void at_server_reset(AtServer *at);
void at_server_receive(AtServer *at, const uint8_t *data, size_t size);
void at_server_send_urc(AtServer *at, const char *text);
bool coroutine_fn at_server_read_text(AtServer *at, GString *text);

bool at_args_parse(AtArgs *args, const char *text);
bool at_args_get_number(const AtArgs *args, size_t index, long min, long max, long *value);
bool at_args_get_optional_number(const AtArgs *args, size_t index, long fallback, long min, long max, long *value);
const char *at_args_get_string(const AtArgs *args, size_t index);
bool at_args_has(const AtArgs *args, size_t index);

AtResult at_ok(void);
AtResult at_error(void);
AtResult at_cme_error(int error);
AtResult at_cms_error(int error);
