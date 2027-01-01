/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "system/runstate.h"

#include "sx1-modem.h"

/* The channel profiles AT&F1 to AT&F3; R75 documents only AT&F0. */
enum Sx1ModemProfile {
    SX1_MODEM_PROFILE_DATA = 1,
    SX1_MODEM_PROFILE_CALLS = 2,
    SX1_MODEM_PROFILE_SIM = 3,
};

/*
 * The SX1 IPC daemon (/sbin/SX1Ipc) sends its requests on DLCI 4 and confirms the modem messages of DLCI 5; it
 * opens them as /dev/ttyS12 and /dev/ttyS13.
 */
#define SX1_MODEM_IPC_REQUEST_DLCI 4
#define SX1_MODEM_IPC_INDICATION_DLCI 5

/*
 * linux-on-sx1 doc/sx1.ipc.ods: the sound driver sends [0, group, command, 0, length low, length high] and its data
 * on DLCI 6 and takes [1, group, command, 0, 0, 0] as the reply.
 */
#define SX1_MODEM_SOUND_DLCI 6
#define SX1_MODEM_SOUND_TYPE_REQUEST 0
#define SX1_MODEM_SOUND_STATUS_OK 0
/* PlayTone plays the same system tone for the arguments 0 and 1; the modem firmware ignores the others. */
#define SX1_MODEM_SOUND_TONE_ARGUMENT_MAX 1

/*
 * An IPC message starts with [destination, group, command, status, length low, length high] and carries length
 * octets (linux-on-sx1, include/arch/sx1/ipc_dsy.h and doc/sx1.ipc.ods, which records the traffic of a real SX1).
 * The application processor sends requests with status 0xFF and gets replies with status 0x30; the modem sends
 * indications to the DSY with status 0xFF, which the application processor confirms with status 0x30.
 */
#define SX1_MODEM_IPC_HEADER_SIZE 6
#define SX1_MODEM_IPC_MAX_DATA 60
#define SX1_MODEM_IPC_STATUS_REPLY 0x30
#define SX1_MODEM_IPC_STATUS_INDICATION 0xFF

/* doc/sx1.ipc.ods, RtcTransfer and RtcSetup: the time as 16-bit words in this order. */
enum Sx1ModemRtcField {
    SX1_MODEM_RTC_SECOND,
    SX1_MODEM_RTC_MINUTE,
    SX1_MODEM_RTC_HOUR,
    SX1_MODEM_RTC_DAY,
    SX1_MODEM_RTC_MONTH,
    SX1_MODEM_RTC_YEAR,
    SX1_MODEM_RTC_WEEKDAY,
    SX1_MODEM_RTC_FIELDS,
};

#define SX1_MODEM_RTC_SIZE (SX1_MODEM_RTC_FIELDS * sizeof(uint16_t))

enum Sx1ModemIpcDestination {
    SX1_MODEM_IPC_DEST_MODEM = 0,
    SX1_MODEM_IPC_DEST_OMAP = 1,
    SX1_MODEM_IPC_DEST_DSY = 2,
    SX1_MODEM_IPC_DEST_ACCESS = 3,
};

enum Sx1ModemSoundGroup {
    SX1_MODEM_SOUND_GROUP_DAC = 0,
    SX1_MODEM_SOUND_GROUP_PCM = 1,
};

/* linux-on-sx1 include/arch/sx1/ipc_sound.h: the commands of each sound group, named after the Symbian Mda calls. */
enum Sx1ModemSoundDacCommand {
    SX1_MODEM_SOUND_DAC_VOLUME_UPDATE = 0,
    SX1_MODEM_SOUND_DAC_SET_AUDIO_DEVICE = 1,
    SX1_MODEM_SOUND_DAC_OPEN_RING = 2,
    SX1_MODEM_SOUND_DAC_OPEN_DEFAULT = 3,
    SX1_MODEM_SOUND_DAC_CLOSE = 4,
    SX1_MODEM_SOUND_DAC_FM_RADIO_OPEN = 5,
    SX1_MODEM_SOUND_DAC_FM_RADIO_CLOSE = 6,
    SX1_MODEM_SOUND_DAC_PLAY_TONE = 7,
};

static const char *const sx1_modem_sound_dac_commands[] = {
    "VolumeUpdate", "SetAudioDevice", "DacOpenRing", "DacOpenDefault", "DacClose", "FMRadioOpen", "FMRadioClose",
    "PlayTone",
};

enum Sx1ModemSoundPcmCommand {
    SX1_MODEM_SOUND_PCM_PLAY = 0,
    SX1_MODEM_SOUND_PCM_RECORD = 1,
    SX1_MODEM_SOUND_PCM_CLOSE = 2,
};

static const char *const sx1_modem_sound_pcm_commands[] = { "PcmPlay", "PcmRecord", "PcmClose" };

enum Sx1ModemIpcGroup {
    SX1_MODEM_IPC_GROUP_RAGBAG = 2,
    SX1_MODEM_IPC_GROUP_SIM = 3,
    SX1_MODEM_IPC_GROUP_BAT = 4,
    SX1_MODEM_IPC_GROUP_DEVMENU = 6,
    SX1_MODEM_IPC_GROUP_RSSI = 7,
    SX1_MODEM_IPC_GROUP_BTBD = 8,
    SX1_MODEM_IPC_GROUP_POWERUP = 9,
    SX1_MODEM_IPC_GROUP_POWEROFF = 10,
};

enum Sx1ModemIpcPoweroffCommand {
    SX1_MODEM_IPC_POWEROFF_SWITCH_OFF = 0x01,
    SX1_MODEM_IPC_POWEROFF_HIDDEN_RESET = 0x02,
    SX1_MODEM_IPC_POWEROFF_SET_SW_STARTUP_REASON = 0x04,
    SX1_MODEM_IPC_POWEROFF_SET_OFFLINE_MODE_STATE = 0x05,
};

enum Sx1ModemIpcRagbagCommand {
    SX1_MODEM_IPC_RAGBAG_GET_DISPLAY_CONTRAST = 0x0C,
};

enum Sx1ModemIpcSimCommand {
    SX1_MODEM_IPC_SIM_STATE_RES = 0x00,
    SX1_MODEM_IPC_SIM_GET_LANGUAGE = 0x01,
    SX1_MODEM_IPC_SIM_CURRENT_SIM_OWNED_STATUS_RES = 0x03,
    SX1_MODEM_IPC_SIM_ACTIVE_PENDING_LOCK_TYPE = 0x04,
    SX1_MODEM_IPC_SIM_GET_DOMESTIC_LANGUAGE = 0x06,
    SX1_MODEM_IPC_SIM_SET_DOMESTIC_LANGUAGE = 0x07,
    SX1_MODEM_IPC_SIM_GET_SIMLOCK_STATUS = 0x08,
};

enum Sx1ModemIpcDevmenuCommand {
    SX1_MODEM_IPC_DEVMENU_ENABLED = 0x00,
    SX1_MODEM_IPC_DEVMENU_RESET_EXITS = 0x1C,
};

enum Sx1ModemIpcBtbdCommand {
    SX1_MODEM_IPC_BTBD_DATA_FROM_EELITE = 0x00,
};

enum Sx1ModemIpcBatCommand {
    SX1_MODEM_IPC_BAT_CHARGING_STATE_RES = 0x00,
    SX1_MODEM_IPC_BAT_STATUS_RES = 0x01,
    SX1_MODEM_IPC_BAT_BARS_RES = 0x02,
};

enum Sx1ModemIpcRssiCommand {
    SX1_MODEM_IPC_RSSI_NETWORK_BARS = 0x00,
};

enum Sx1ModemIpcPowerupCommand {
    SX1_MODEM_IPC_POWERUP_PING_REQ = 0x00,
    SX1_MODEM_IPC_POWERUP_PING_RES = 0x01,
    SX1_MODEM_IPC_POWERUP_RTC_CHECK = 0x02,
    SX1_MODEM_IPC_POWERUP_RTC_TRANSFER = 0x03,
    SX1_MODEM_IPC_POWERUP_STARTUP_REASON = 0x04,
    SX1_MODEM_IPC_POWERUP_HIDDEN_RESET = 0x06,
    SX1_MODEM_IPC_POWERUP_GET_SW_STARTUP_REASON = 0x08,
    SX1_MODEM_IPC_POWERUP_RTC_SETUP = 0x09,
    SX1_MODEM_IPC_POWERUP_INDICATION_OBSERVER_OK = 0x0B,
    SX1_MODEM_IPC_POWERUP_GET_OFFLINE_MODE_STATE = 0x0C,
};

typedef struct Sx1ModemIpcMessage Sx1ModemIpcMessage;

struct Sx1ModemIpcMessage {
    uint8_t group;
    uint8_t command;
    uint8_t size;
    uint8_t data[SX1_MODEM_IPC_MAX_DATA];
};

/* The reply data that doc/sx1.ipc.ods records; every other request gets a reply without data. */
static const Sx1ModemIpcMessage sx1_modem_ipc_replies[] = {
    { SX1_MODEM_IPC_GROUP_RAGBAG, SX1_MODEM_IPC_RAGBAG_GET_DISPLAY_CONTRAST, 2, { 0x00, 0x52 } },
    { SX1_MODEM_IPC_GROUP_SIM, SX1_MODEM_IPC_SIM_GET_LANGUAGE, 1, { 0x01 } },
    { SX1_MODEM_IPC_GROUP_POWERUP, SX1_MODEM_IPC_POWERUP_RTC_CHECK, 1, { 0x00 } },
    { SX1_MODEM_IPC_GROUP_POWERUP, SX1_MODEM_IPC_POWERUP_STARTUP_REASON, 2, { 0x00, 0x00 } },
    { SX1_MODEM_IPC_GROUP_POWERUP, SX1_MODEM_IPC_POWERUP_HIDDEN_RESET, 1, { 0x00 } },
    /* The data of these replies are not recorded, only their lengths; the modem returns zeros. */
    { SX1_MODEM_IPC_GROUP_SIM, SX1_MODEM_IPC_SIM_ACTIVE_PENDING_LOCK_TYPE, 2 },
    { SX1_MODEM_IPC_GROUP_SIM, SX1_MODEM_IPC_SIM_GET_SIMLOCK_STATUS, 2 },
    { SX1_MODEM_IPC_GROUP_DEVMENU, SX1_MODEM_IPC_DEVMENU_ENABLED, 1 },
    { SX1_MODEM_IPC_GROUP_DEVMENU, SX1_MODEM_IPC_DEVMENU_RESET_EXITS, 1 },
    { SX1_MODEM_IPC_GROUP_BTBD, SX1_MODEM_IPC_BTBD_DATA_FROM_EELITE, 60 },
};

/* doc/sx1.ipc.ods: the software startup reason and the domestic language a real SX1 reports. */
#define SX1_MODEM_IPC_DEFAULT_SW_STARTUP_REASON 0x64
#define SX1_MODEM_IPC_DEFAULT_DOMESTIC_LANGUAGE 0x10

/*
 * TDosSimState of SimStateRes. doc/sx1.ipc.ods records 7 for a ready SIM; the SX1 Symbian image shows the notes of the
 * other values: 1 "Phone permanently blocked", 2 "PIN code", 3 "Phone is blocked. Please enter Phone Code.", 4 "Insert
 * SIM card", 5 "SIM card rejected", 6 "PIN code blocked. Enter PUK code".
 */
enum Sx1ModemDosSimState {
    SX1_MODEM_DOS_SIM_PIN_REQUIRED = 2,
    SX1_MODEM_DOS_SIM_ABSENT = 4,
    SX1_MODEM_DOS_SIM_REJECTED = 5,
    SX1_MODEM_DOS_SIM_PUK_REQUIRED = 6,
    SX1_MODEM_DOS_SIM_READY = 7,
};

/* doc/sx1.ipc.ods: a ready SIM is owned by the user. */
static const Sx1ModemIpcMessage sx1_modem_ipc_sim_owned = {
    SX1_MODEM_IPC_GROUP_SIM, SX1_MODEM_IPC_SIM_CURRENT_SIM_OWNED_STATUS_RES, 1, { 0x01 }
};

/* doc/sx1.ipc.ods: battery power without charging and 4 battery bars. */
static const Sx1ModemIpcMessage sx1_modem_ipc_indications[] = {
    { SX1_MODEM_IPC_GROUP_BAT, SX1_MODEM_IPC_BAT_CHARGING_STATE_RES, 2, { 0x00, 0x00 } },
    { SX1_MODEM_IPC_GROUP_BAT, SX1_MODEM_IPC_BAT_STATUS_RES, 2, { 0x00, 0x00 } },
    { SX1_MODEM_IPC_GROUP_BAT, SX1_MODEM_IPC_BAT_BARS_RES, 1, { 0x04 } },
};

/* doc/sx1.ipc.ods: 4 network bars in the recorded traffic; the model has no signal strength, so 4 while registered. */
#define SX1_MODEM_IPC_REGISTERED_BARS 4

static void sx1_modem_send_ipc(
    GsmModem *s,
    uint8_t dlci,
    enum Sx1ModemIpcDestination destination,
    uint8_t status,
    const Sx1ModemIpcMessage *message
) {
    uint8_t frame[SX1_MODEM_IPC_HEADER_SIZE + SX1_MODEM_IPC_MAX_DATA] = {
        destination, message->group, message->command, status, message->size, 0,
    };

    memcpy(&frame[SX1_MODEM_IPC_HEADER_SIZE], message->data, message->size);
    gsm_modem_send(s, dlci, frame, SX1_MODEM_IPC_HEADER_SIZE + message->size);
}

static size_t sx1_modem_encode_rtc(GsmModem *s, uint8_t *data) {
    struct tm tm;

    gsm_modem_get_local_time(s, &tm);
    uint16_t fields[SX1_MODEM_RTC_FIELDS] = {
        [SX1_MODEM_RTC_SECOND] = tm.tm_sec,
        [SX1_MODEM_RTC_MINUTE] = tm.tm_min,
        [SX1_MODEM_RTC_HOUR] = tm.tm_hour,
        [SX1_MODEM_RTC_DAY] = tm.tm_mday,
        [SX1_MODEM_RTC_MONTH] = tm.tm_mon + 1,
        [SX1_MODEM_RTC_YEAR] = tm.tm_year + 1900,
        [SX1_MODEM_RTC_WEEKDAY] = tm.tm_wday,
    };
    for (size_t i = 0; i < SX1_MODEM_RTC_FIELDS; i++)
        stw_le_p(&data[i * sizeof(uint16_t)], fields[i]);
    return SX1_MODEM_RTC_SIZE;
}

/*
 * doc/sx1.ipc.ods, RtcSetup: the fields of RtcTransfer and one more octet, which the SX1 Symbian image sets to 0x0C;
 * its meaning is not known. The day of the week follows from the date.
 */
static void sx1_modem_handle_rtc_setup(GsmModem *s, const uint8_t *data, size_t size) {
    if (size < SX1_MODEM_RTC_SIZE) {
        DEBUG_GUEST_ERROR(&s->dbg, "RTC setup of %zu octets\n", size);
        return;
    }

    unsigned second = lduw_le_p(&data[SX1_MODEM_RTC_SECOND * sizeof(uint16_t)]);
    unsigned minute = lduw_le_p(&data[SX1_MODEM_RTC_MINUTE * sizeof(uint16_t)]);
    unsigned hour = lduw_le_p(&data[SX1_MODEM_RTC_HOUR * sizeof(uint16_t)]);
    unsigned day = lduw_le_p(&data[SX1_MODEM_RTC_DAY * sizeof(uint16_t)]);
    unsigned month = lduw_le_p(&data[SX1_MODEM_RTC_MONTH * sizeof(uint16_t)]);
    unsigned year = lduw_le_p(&data[SX1_MODEM_RTC_YEAR * sizeof(uint16_t)]);
    bool is_date_valid = second <= 59 && minute <= 59 && hour <= 23 && day >= 1 && day <= 31 && month >= 1 &&
        month <= 12 && year >= 1900;
    if (!is_date_valid) {
        DEBUG_GUEST_ERROR(&s->dbg, "RTC setup %u-%u-%u %u:%u:%u\n", year, month, day, hour, minute, second);
        return;
    }

    struct tm tm = {
        .tm_sec = second,
        .tm_min = minute,
        .tm_hour = hour,
        .tm_mday = day,
        .tm_mon = month - 1,
        .tm_year = year - 1900,
    };
    gsm_modem_set_local_time(s, &tm);
    if (size > SX1_MODEM_RTC_SIZE)
        DEBUG_LOG(&s->dbg, "RTC setup octet %02x\n", data[SX1_MODEM_RTC_SIZE]);
}

static Sx1ModemIpcMessage sx1_modem_get_ipc_reply(GsmModem *s, uint8_t group, uint8_t command) {
    Sx1ModemIpcMessage reply = { group, command };

    if (group == SX1_MODEM_IPC_GROUP_POWERUP && command == SX1_MODEM_IPC_POWERUP_RTC_TRANSFER) {
        reply.size = sx1_modem_encode_rtc(s, reply.data);
        return reply;
    }
    if (group == SX1_MODEM_IPC_GROUP_POWERUP && command == SX1_MODEM_IPC_POWERUP_GET_SW_STARTUP_REASON) {
        reply.size = sizeof(uint16_t);
        stw_le_p(reply.data, SX1_MODEM(s)->sw_startup_reason);
        return reply;
    }
    if (group == SX1_MODEM_IPC_GROUP_POWERUP && command == SX1_MODEM_IPC_POWERUP_GET_OFFLINE_MODE_STATE) {
        reply.size = 1;
        reply.data[0] = SX1_MODEM(s)->offline_mode_state;
        return reply;
    }
    if (group == SX1_MODEM_IPC_GROUP_SIM && command == SX1_MODEM_IPC_SIM_GET_DOMESTIC_LANGUAGE) {
        reply.size = 1;
        reply.data[0] = SX1_MODEM(s)->domestic_language;
        return reply;
    }
    for (size_t i = 0; i < ARRAY_SIZE(sx1_modem_ipc_replies); i++) {
        if (sx1_modem_ipc_replies[i].group == group && sx1_modem_ipc_replies[i].command == command)
            return sx1_modem_ipc_replies[i];
    }
    return reply;
}

static void sx1_modem_send_indication(GsmModem *s, const Sx1ModemIpcMessage *indication) {
    sx1_modem_send_ipc(s, SX1_MODEM_IPC_INDICATION_DLCI, SX1_MODEM_IPC_DEST_DSY, SX1_MODEM_IPC_STATUS_INDICATION,
        indication);
}

static void sx1_modem_report_network_bars(GsmModem *s, bool is_registered) {
    uint8_t count = is_registered ? SX1_MODEM_IPC_REGISTERED_BARS : 0;
    Sx1ModemIpcMessage bars = { SX1_MODEM_IPC_GROUP_RSSI, SX1_MODEM_IPC_RSSI_NETWORK_BARS, 2, { count } };

    sx1_modem_send_indication(s, &bars);
}

/* A SIM still initializing has no TDosSimState yet; a permanently blocked SIM is reported as rejected. */
static bool sx1_modem_get_dos_sim_state(enum SimAccessState state, enum Sx1ModemDosSimState *dos_state) {
    switch (state) {
        case SIM_STATE_ABSENT:
            *dos_state = SX1_MODEM_DOS_SIM_ABSENT;
            return true;
        case SIM_STATE_PIN_REQUIRED:
            *dos_state = SX1_MODEM_DOS_SIM_PIN_REQUIRED;
            return true;
        case SIM_STATE_PUK_REQUIRED:
            *dos_state = SX1_MODEM_DOS_SIM_PUK_REQUIRED;
            return true;
        case SIM_STATE_READY:
            *dos_state = SX1_MODEM_DOS_SIM_READY;
            return true;
        case SIM_STATE_BLOCKED:
        case SIM_STATE_FAILURE:
            *dos_state = SX1_MODEM_DOS_SIM_REJECTED;
            return true;
        case SIM_STATE_INITIALIZING:
            break;
    }
    return false;
}

static void sx1_modem_report_sim(GsmModem *s) {
    enum Sx1ModemDosSimState dos_state;

    if (!SX1_MODEM(s)->is_observer_ready || !sx1_modem_get_dos_sim_state(s->sim.state, &dos_state))
        return;

    Sx1ModemIpcMessage state = { SX1_MODEM_IPC_GROUP_SIM, SX1_MODEM_IPC_SIM_STATE_RES, 2, { dos_state, 0x00 } };
    sx1_modem_send_indication(s, &state);
    if (dos_state == SX1_MODEM_DOS_SIM_READY)
        sx1_modem_send_indication(s, &sx1_modem_ipc_sim_owned);
}

static bool sx1_modem_has_ipc_data(GsmModem *s, uint8_t group, uint8_t command, size_t size, size_t needed) {
    if (size >= needed)
        return true;
    DEBUG_GUEST_ERROR(&s->dbg, "IPC group %02x command %02x with %zu octets\n", group, command, size);
    return false;
}

/* The settings a request writes; the modem applies them before it replies. */
static void sx1_modem_apply_request(GsmModem *s, uint8_t group, uint8_t command, const uint8_t *data, size_t size) {
    Sx1Modem *modem = SX1_MODEM(s);

    switch (group) {
        case SX1_MODEM_IPC_GROUP_POWERUP:
            if (command == SX1_MODEM_IPC_POWERUP_RTC_SETUP)
                sx1_modem_handle_rtc_setup(s, data, size);
            break;
        case SX1_MODEM_IPC_GROUP_POWEROFF:
            if (command == SX1_MODEM_IPC_POWEROFF_SET_SW_STARTUP_REASON &&
                sx1_modem_has_ipc_data(s, group, command, size, sizeof(uint16_t))) {
                modem->sw_startup_reason = lduw_le_p(data);
            }
            if (command == SX1_MODEM_IPC_POWEROFF_SET_OFFLINE_MODE_STATE &&
                sx1_modem_has_ipc_data(s, group, command, size, 1)) {
                modem->offline_mode_state = data[0];
            }
            break;
        case SX1_MODEM_IPC_GROUP_SIM:
            if (command == SX1_MODEM_IPC_SIM_SET_DOMESTIC_LANGUAGE &&
                sx1_modem_has_ipc_data(s, group, command, size, 1)) {
                modem->domestic_language = data[0];
            }
            break;
    }
}

/*
 * The actions that follow the reply to a request. doc/sx1.ipc.ods, Startup: the modem answers a ping request and then
 * sends its ping response as an indication; the other indications follow once the DSY reports its indication observer
 * ready.
 */
static void sx1_modem_finish_request(GsmModem *s, uint8_t group, uint8_t command) {
    if (group == SX1_MODEM_IPC_GROUP_POWERUP && command == SX1_MODEM_IPC_POWERUP_PING_REQ) {
        Sx1ModemIpcMessage ping = { group, SX1_MODEM_IPC_POWERUP_PING_RES };
        sx1_modem_send_indication(s, &ping);
    }
    /* The power supply of the modem powers and resets the application processor, so the modem carries these out. */
    if (group == SX1_MODEM_IPC_GROUP_POWEROFF && command == SX1_MODEM_IPC_POWEROFF_SWITCH_OFF)
        qemu_system_shutdown_request(SHUTDOWN_CAUSE_GUEST_SHUTDOWN);
    if (group == SX1_MODEM_IPC_GROUP_POWEROFF && command == SX1_MODEM_IPC_POWEROFF_HIDDEN_RESET)
        qemu_system_reset_request(SHUTDOWN_CAUSE_GUEST_RESET);
    if (group == SX1_MODEM_IPC_GROUP_POWERUP && command == SX1_MODEM_IPC_POWERUP_INDICATION_OBSERVER_OK) {
        SX1_MODEM(s)->is_observer_ready = true;
        sx1_modem_report_sim(s);
        for (size_t i = 0; i < ARRAY_SIZE(sx1_modem_ipc_indications); i++)
            sx1_modem_send_indication(s, &sx1_modem_ipc_indications[i]);
        sx1_modem_report_network_bars(s, gsm_modem_is_registered(s));
    }
}

static void sx1_modem_handle_ipc_request(GsmModem *s, const uint8_t *message, size_t size) {
    uint8_t group = message[1];
    uint8_t command = message[2];

    DEBUG_LOG(&s->dbg, "IPC destination %02x group %02x command %02x, %zu octets\n", message[0], group, command,
        size - SX1_MODEM_IPC_HEADER_SIZE);
    if (message[0] != SX1_MODEM_IPC_DEST_MODEM) {
        DEBUG_UNIMP(&s->dbg, "IPC message to %02x\n", message[0]);
        return;
    }

    sx1_modem_apply_request(s, group, command, &message[SX1_MODEM_IPC_HEADER_SIZE], size - SX1_MODEM_IPC_HEADER_SIZE);
    Sx1ModemIpcMessage reply = sx1_modem_get_ipc_reply(s, group, command);
    sx1_modem_send_ipc(s, SX1_MODEM_IPC_REQUEST_DLCI, SX1_MODEM_IPC_DEST_OMAP, SX1_MODEM_IPC_STATUS_REPLY, &reply);
    sx1_modem_finish_request(s, group, command);
}

static const char *sx1_modem_get_sound_command_name(uint8_t group, uint8_t command) {
    switch (group) {
        case SX1_MODEM_SOUND_GROUP_DAC:
            return command < ARRAY_SIZE(sx1_modem_sound_dac_commands) ? sx1_modem_sound_dac_commands[command] : NULL;
        case SX1_MODEM_SOUND_GROUP_PCM:
            return command < ARRAY_SIZE(sx1_modem_sound_pcm_commands) ? sx1_modem_sound_pcm_commands[command] : NULL;
    }
    return NULL;
}

/* The arguments are 16-bit words of which the modem firmware takes the low octet. */
static uint8_t sx1_modem_get_sound_argument(const uint8_t *message, size_t size, unsigned index) {
    size_t offset = SX1_MODEM_IPC_HEADER_SIZE + (index * sizeof(uint16_t));

    return offset < size ? message[offset] : 0;
}

static void sx1_modem_apply_sound_command(
    Sx1Modem *s,
    enum Sx1ModemSoundDacCommand command,
    uint8_t first,
    uint8_t second
) {
    switch (command) {
        case SX1_MODEM_SOUND_DAC_VOLUME_UPDATE:
            sx1_sound_set_volume(&s->sound, first);
            break;
        case SX1_MODEM_SOUND_DAC_SET_AUDIO_DEVICE:
            sx1_sound_set_device(&s->sound, first);
            break;
        case SX1_MODEM_SOUND_DAC_OPEN_RING:
            sx1_sound_open_dac(&s->sound, first, second, true);
            break;
        case SX1_MODEM_SOUND_DAC_OPEN_DEFAULT:
            sx1_sound_open_dac(&s->sound, first, second, false);
            break;
        case SX1_MODEM_SOUND_DAC_CLOSE:
            sx1_sound_close_dac(&s->sound);
            break;
        case SX1_MODEM_SOUND_DAC_FM_RADIO_OPEN:
            sx1_sound_open_radio(&s->sound, first);
            break;
        case SX1_MODEM_SOUND_DAC_FM_RADIO_CLOSE:
            sx1_sound_close_radio(&s->sound);
            break;
        case SX1_MODEM_SOUND_DAC_PLAY_TONE:
            if (first <= SX1_MODEM_SOUND_TONE_ARGUMENT_MAX)
                sx1_sound_play_tone(&s->sound);
            break;
    }
}

static void sx1_modem_send_sound_reply(GsmModem *s, uint8_t group, uint8_t command) {
    Sx1ModemIpcMessage reply = { group, command };
    sx1_modem_send_ipc(s, SX1_MODEM_SOUND_DLCI, SX1_MODEM_IPC_DEST_OMAP, SX1_MODEM_SOUND_STATUS_OK, &reply);
}

/* The voice path of the audio ASIC serves the call and the PCM stream. */
static void sx1_modem_update_voice_path(Sx1Modem *s) {
    bool is_needed = s->pcm.is_call_on || s->pcm.state != SX1_PCM_STATE_IDLE;

    if (is_needed == s->sound.is_voice_on)
        return;
    if (is_needed) {
        sx1_sound_open_voice(&s->sound);
    } else {
        sx1_sound_close_voice(&s->sound);
    }
}

static void sx1_modem_set_voice(GsmModem *s, bool is_on) {
    sx1_pcm_set_call(&SX1_MODEM(s)->pcm, is_on);
    sx1_modem_update_voice_path(SX1_MODEM(s));
}

static void sx1_modem_read_voice(GsmModem *s, int16_t samples[GSM_FR_FRAME_SAMPLES]) {
    sx1_pcm_run_dsp(&SX1_MODEM(s)->pcm, samples);
}

static void sx1_modem_write_voice(GsmModem *s, const int16_t samples[GSM_FR_FRAME_SAMPLES]) {
    sx1_pcm_write_downlink(&SX1_MODEM(s)->pcm, samples);
}

static void sx1_modem_handle_pcm_closed(void *opaque) {
    sx1_modem_update_voice_path(SX1_MODEM(opaque));
    sx1_modem_send_sound_reply(opaque, SX1_MODEM_SOUND_GROUP_PCM, SX1_MODEM_SOUND_PCM_CLOSE);
}

/* PcmClose is answered when the stream has ended. */
static void sx1_modem_handle_pcm_command(Sx1Modem *s, uint8_t command, uint8_t route) {
    if (command == SX1_MODEM_SOUND_PCM_CLOSE) {
        sx1_pcm_close(&s->pcm);
        return;
    }
    if (command == SX1_MODEM_SOUND_PCM_PLAY) {
        sx1_pcm_play(&s->pcm, route);
    } else if (command == SX1_MODEM_SOUND_PCM_RECORD) {
        sx1_pcm_record(&s->pcm);
    }
    sx1_modem_update_voice_path(s);
    sx1_modem_send_sound_reply(GSM_MODEM(s), SX1_MODEM_SOUND_GROUP_PCM, command);
}

static void sx1_modem_handle_sound_request(GsmModem *s, const uint8_t *message, size_t size) {
    uint8_t group = message[1];
    uint8_t command = message[2];

    if (message[0] != SX1_MODEM_SOUND_TYPE_REQUEST) {
        DEBUG_UNIMP(&s->dbg, "Sound message of type %02x\n", message[0]);
        return;
    }

    uint8_t first = sx1_modem_get_sound_argument(message, size, 0);
    uint8_t second = sx1_modem_get_sound_argument(message, size, 1);
    const char *name = sx1_modem_get_sound_command_name(group, command);
    if (name) {
        DEBUG_LOG(&s->dbg, "Sound %s %u %u\n", name, first, second);
    } else {
        DEBUG_UNIMP(&s->dbg, "Sound group %02x command %02x\n", group, command);
    }
    if (group == SX1_MODEM_SOUND_GROUP_PCM) {
        sx1_modem_handle_pcm_command(SX1_MODEM(s), command, first);
        return;
    }
    if (group == SX1_MODEM_SOUND_GROUP_DAC)
        sx1_modem_apply_sound_command(SX1_MODEM(s), command, first, second);
    sx1_modem_send_sound_reply(s, group, command);
}

static void sx1_modem_receive_messages(
    GsmModem *s,
    const uint8_t *data,
    size_t size,
    void (*handle_message)(GsmModem *s, const uint8_t *message, size_t size)
) {
    while (size >= SX1_MODEM_IPC_HEADER_SIZE) {
        size_t message_size = SX1_MODEM_IPC_HEADER_SIZE + lduw_le_p(&data[4]);

        if (message_size > size) {
            DEBUG_GUEST_ERROR(&s->dbg, "IPC message of %zu octets in a frame of %zu\n", message_size, size);
            return;
        }
        handle_message(s, data, message_size);
        data += message_size;
        size -= message_size;
    }
}

static void sx1_modem_receive_data(GsmModem *s, uint8_t dlci, const uint8_t *data, size_t size) {
    switch (dlci) {
        case SX1_MODEM_IPC_REQUEST_DLCI:
            sx1_modem_receive_messages(s, data, size, sx1_modem_handle_ipc_request);
            break;
        case SX1_MODEM_SOUND_DLCI:
            sx1_modem_receive_messages(s, data, size, sx1_modem_handle_sound_request);
            break;
        default:
            DEBUG_LOG(&s->dbg, "IPC confirmation of %zu octets\n", size);
            break;
    }
}

static void sx1_modem_handle_sim_state(GsmModem *s, enum SimAccessState state) {
    sx1_at_report_card(&SX1_MODEM(s)->at, state);
    sx1_modem_report_sim(s);
}

static void sx1_modem_handle_registration(GsmModem *s, bool is_registered) {
    if (SX1_MODEM(s)->is_observer_ready)
        sx1_modem_report_network_bars(s, is_registered);
}

static void sx1_modem_handle_call(GsmModem *s, const GSMMsCall *call) {
    sx1_at_report_call(&SX1_MODEM(s)->at, call);
}

static void sx1_modem_reset(GsmModem *s) {
    SX1_MODEM(s)->is_observer_ready = false;
    sx1_at_reset(&SX1_MODEM(s)->at);
    sx1_sound_reset(&SX1_MODEM(s)->sound);
    sx1_pcm_reset(&SX1_MODEM(s)->pcm);
}

static void sx1_modem_reset_channel(GsmModemChannel *channel) {
    sx1_at_reset_channel(&SX1_MODEM(channel->modem)->at, channel->dlci);
}

/* VDD_CHARGE is the charger input of the modem power supply; 3.6 to 5.4 V stand for a USB host, not a charger. */
static const PowerInputSpec sx1_modem_vdd_charge = {
    .name = "VDD_CHARGE",
    .min_mv = 3600,
    .max_mv = 5400,
};

static void sx1_modem_handle_vdd_charge(PowerInput *input) {
    sx1_at_report_accessory(&SX1_MODEM(input->dev)->at, SX1_ACCESSORY_USB_CABLE, power_input_is_on(input));
}

/* How the modem recognises a headset is not known, so HEADSET stands for the result of its detection. */
static void sx1_modem_handle_headset(void *opaque, int _id, int level) {
    SX1_MODEM(opaque)->sound.is_headset_connected = level;
    sx1_at_report_accessory(&SX1_MODEM(opaque)->at, SX1_ACCESSORY_HEADSET, level);
}

/*
 * Every channel profile selects ATE0, AT+CMEE=1 and AT+CRC=1, the ones for calls and for the SIM the UCS2 TE character
 * set, the one for calls the supplementary service notifications. With UCS2 the USSD-String of +CUSD shows as its
 * octets in hexadecimal. Every profile and ATZ select the default ALS line.
 */
static void sx1_modem_apply_profile(GsmModemChannel *channel, unsigned profile) {
    SX1_MODEM(channel->modem)->at.als_line = SX1_AT_ALS_LINE_DEFAULT;
    if (!profile || profile > SX1_MODEM_PROFILE_SIM)
        return;
    channel->at.is_echo = false;
    channel->at.cmee = 1;
    channel->is_cring = true;
    if (profile == SX1_MODEM_PROFILE_DATA)
        return;
    channel->charset = CHARSET_UCS2;
    channel->is_ussd_hex = true;
    if (profile == SX1_MODEM_PROFILE_CALLS) {
        channel->presentation[GSM_MODEM_CLIP] = 1;
        channel->presentation[GSM_MODEM_COLP] = 1;
        channel->presentation[GSM_MODEM_CCWA] = 1;
        channel->presentation[GSM_MODEM_CSSN] = 1;
    }
}

static uint32_t sx1_modem_transfer_ssc_word(SSITarget *target, uint32_t value) {
    return sx1_pcm_transfer(&SX1_MODEM(target)->pcm, value);
}

static void sx1_modem_init(Object *obj) {
    SX1_MODEM(obj)->sw_startup_reason = SX1_MODEM_IPC_DEFAULT_SW_STARTUP_REASON;
    SX1_MODEM(obj)->domestic_language = SX1_MODEM_IPC_DEFAULT_DOMESTIC_LANGUAGE;
    power_input_init(&SX1_MODEM(obj)->vdd_charge, DEVICE(obj), &sx1_modem_vdd_charge, sx1_modem_handle_vdd_charge);
    qdev_init_gpio_in_named(DEVICE(obj), sx1_modem_handle_headset, "HEADSET", 1);
    sx1_at_init(&SX1_MODEM(obj)->at, GSM_MODEM(obj));
    sx1_sound_init(&SX1_MODEM(obj)->sound, DEVICE(obj), &GSM_MODEM(obj)->dbg);
    sx1_pcm_init(&SX1_MODEM(obj)->pcm, DEVICE(obj), &GSM_MODEM(obj)->dbg, sx1_modem_handle_pcm_closed, obj);
}

static void sx1_modem_finalize(Object *obj) {
    sx1_sound_finalize(&SX1_MODEM(obj)->sound);
    sx1_pcm_finalize(&SX1_MODEM(obj)->pcm);
}

/*
 * The E-GOLD+ modem of the SX1 at its interface to the application processor: a UART with RTS/CTS that carries a
 * 3GPP TS 27.010 multiplexer from the start. The modem firmware is not available, so the model answers the
 * multiplexer, the IPC channels and the AT channels itself, with the Siemens AT commands.
 */
static void sx1_modem_class_init(ObjectClass *klass, const void *_data) {
    GsmModemClass *mc = GSM_MODEM_CLASS(klass);

    mc->manufacturer = "SIEMENS";
    mc->model = "SX1";
    mc->vendor_commands = sx1_at_commands;
    mc->vendor_commands_count = sx1_at_commands_count;
    mc->vendor_phonebooks = sx1_at_phonebooks;
    mc->vendor_phonebooks_count = sx1_at_phonebooks_count;
    mc->is_mux_at_start = true;
    mc->data_dlcis = BIT_ULL(SX1_MODEM_IPC_REQUEST_DLCI) | BIT_ULL(SX1_MODEM_IPC_INDICATION_DLCI) |
        BIT_ULL(SX1_MODEM_SOUND_DLCI);
    mc->receive_data = sx1_modem_receive_data;
    mc->handle_sim_state = sx1_modem_handle_sim_state;
    mc->handle_registration = sx1_modem_handle_registration;
    mc->handle_call = sx1_modem_handle_call;
    mc->call_indicator = SX1_INDICATOR_CALL;
    mc->voice_cring = "+CRING: VOICE,1";
    mc->set_voice = sx1_modem_set_voice;
    mc->read_voice = sx1_modem_read_voice;
    mc->write_voice = sx1_modem_write_voice;
    mc->reset = sx1_modem_reset;
    mc->reset_channel = sx1_modem_reset_channel;
    mc->apply_profile = sx1_modem_apply_profile;
    SSI_TARGET_CLASS(klass)->transfer = sx1_modem_transfer_ssc_word;
}

static const TypeInfo sx1_modem_types[] = {
    {
        .name = TYPE_SX1_MODEM,
        .parent = TYPE_GSM_MODEM,
        .instance_size = sizeof(Sx1Modem),
        .instance_init = sx1_modem_init,
        .instance_finalize = sx1_modem_finalize,
        .class_init = sx1_modem_class_init,
        .interfaces = (const InterfaceInfo[]) {
            { TYPE_SSI_TARGET },
            { },
        },
    },
};

DEFINE_TYPES(sx1_modem_types)
