/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "gsm-modem.h"

#define TYPE_SX1_MODEM "sx1-modem"
OBJECT_DECLARE_SIMPLE_TYPE(Sx1Modem, SX1_MODEM)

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

/*
 * An IPC message starts with [destination, group, command, status, length low, length high] and carries length
 * octets (linux-on-sx1, include/arch/sx1/ipc_dsy.h and doc/sx1.ipc.ods, which records the traffic of a real SX1).
 * The application processor sends requests with status 0xFF and gets replies with status 0x30; the modem sends
 * indications to the DSY with status 0xFF, which the application processor confirms with status 0x30.
 */
#define SX1_MODEM_IPC_HEADER_SIZE 6
#define SX1_MODEM_IPC_MAX_DATA 14
#define SX1_MODEM_IPC_STATUS_REPLY 0x30
#define SX1_MODEM_IPC_STATUS_INDICATION 0xFF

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
static const char *const sx1_modem_sound_dac_commands[] = {
    "VolumeUpdate", "SetAudioDevice", "DacOpenRing", "DacOpenDefault", "DacClose", "FMRadioOpen", "FMRadioClose",
    "PlayTone",
};

static const char *const sx1_modem_sound_pcm_commands[] = { "PcmPlay", "PcmRecord", "PcmClose" };

enum Sx1ModemIpcGroup {
    SX1_MODEM_IPC_GROUP_RAGBAG = 2,
    SX1_MODEM_IPC_GROUP_SIM = 3,
    SX1_MODEM_IPC_GROUP_BAT = 4,
    SX1_MODEM_IPC_GROUP_RSSI = 7,
    SX1_MODEM_IPC_GROUP_POWERUP = 9,
};

enum Sx1ModemIpcRagbagCommand {
    SX1_MODEM_IPC_RAGBAG_GET_DISPLAY_CONTRAST = 0x0C,
};

enum Sx1ModemIpcSimCommand {
    SX1_MODEM_IPC_SIM_STATE_RES = 0x00,
    SX1_MODEM_IPC_SIM_GET_LANGUAGE = 0x01,
    SX1_MODEM_IPC_SIM_CURRENT_SIM_OWNED_STATUS_RES = 0x03,
    SX1_MODEM_IPC_SIM_GET_DOMESTIC_LANGUAGE = 0x06,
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
    SX1_MODEM_IPC_POWERUP_INDICATION_OBSERVER_OK = 0x0B,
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
    { SX1_MODEM_IPC_GROUP_SIM, SX1_MODEM_IPC_SIM_GET_DOMESTIC_LANGUAGE, 1, { 0x10 } },
    { SX1_MODEM_IPC_GROUP_POWERUP, SX1_MODEM_IPC_POWERUP_RTC_CHECK, 1, { 0x00 } },
    { SX1_MODEM_IPC_GROUP_POWERUP, SX1_MODEM_IPC_POWERUP_STARTUP_REASON, 2, { 0x00, 0x00 } },
    { SX1_MODEM_IPC_GROUP_POWERUP, SX1_MODEM_IPC_POWERUP_HIDDEN_RESET, 1, { 0x00 } },
    { SX1_MODEM_IPC_GROUP_POWERUP, SX1_MODEM_IPC_POWERUP_GET_SW_STARTUP_REASON, 2, { 0x64, 0x00 } },
};

/*
 * The indications that doc/sx1.ipc.ods records for a ready SIM: SIM state 7 and a SIM owned by the user. The other
 * values of TDosSimState are not known, so the modem reports only a ready SIM.
 */
static const Sx1ModemIpcMessage sx1_modem_ipc_sim_ready[] = {
    { SX1_MODEM_IPC_GROUP_SIM, SX1_MODEM_IPC_SIM_STATE_RES, 2, { 0x07, 0x00 } },
    { SX1_MODEM_IPC_GROUP_SIM, SX1_MODEM_IPC_SIM_CURRENT_SIM_OWNED_STATUS_RES, 1, { 0x01 } },
};

/* doc/sx1.ipc.ods: battery power without charging, 4 battery bars and 4 network bars. */
static const Sx1ModemIpcMessage sx1_modem_ipc_indications[] = {
    { SX1_MODEM_IPC_GROUP_BAT, SX1_MODEM_IPC_BAT_CHARGING_STATE_RES, 2, { 0x00, 0x00 } },
    { SX1_MODEM_IPC_GROUP_BAT, SX1_MODEM_IPC_BAT_STATUS_RES, 2, { 0x00, 0x00 } },
    { SX1_MODEM_IPC_GROUP_BAT, SX1_MODEM_IPC_BAT_BARS_RES, 1, { 0x04 } },
    { SX1_MODEM_IPC_GROUP_RSSI, SX1_MODEM_IPC_RSSI_NETWORK_BARS, 2, { 0x04, 0x00 } },
};

struct Sx1Modem {
    GsmModem parent_obj;
    bool is_observer_ready;
};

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

/* doc/sx1.ipc.ods, RtcTransfer: second, minute, hour, day, month, year and day of the week as 16-bit words. */
static size_t sx1_modem_encode_rtc(GsmModem *s, uint8_t *data) {
    struct tm tm;

    gsm_modem_get_local_time(s, &tm);
    uint16_t fields[] = { tm.tm_sec, tm.tm_min, tm.tm_hour, tm.tm_mday, tm.tm_mon + 1, tm.tm_year + 1900, tm.tm_wday };
    for (size_t i = 0; i < ARRAY_SIZE(fields); i++)
        stw_le_p(&data[i * sizeof(uint16_t)], fields[i]);
    return sizeof(fields);
}

static Sx1ModemIpcMessage sx1_modem_get_ipc_reply(GsmModem *s, uint8_t group, uint8_t command) {
    Sx1ModemIpcMessage reply = { group, command };

    if (group == SX1_MODEM_IPC_GROUP_POWERUP && command == SX1_MODEM_IPC_POWERUP_RTC_TRANSFER) {
        reply.size = sx1_modem_encode_rtc(s, reply.data);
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

static void sx1_modem_report_sim(GsmModem *s) {
    if (!SX1_MODEM(s)->is_observer_ready || s->sim.state != SIM_STATE_READY)
        return;
    for (size_t i = 0; i < ARRAY_SIZE(sx1_modem_ipc_sim_ready); i++)
        sx1_modem_send_indication(s, &sx1_modem_ipc_sim_ready[i]);
}

/*
 * doc/sx1.ipc.ods, Startup: the modem answers a ping request and then sends its ping response as an indication;
 * the other indications follow once the DSY reports its indication observer ready.
 */
static void sx1_modem_handle_ipc_request(GsmModem *s, const uint8_t *message, size_t size) {
    uint8_t group = message[1];
    uint8_t command = message[2];

    DEBUG_LOG(&s->dbg, "IPC destination %02x group %02x command %02x, %zu octets\n", message[0], group, command,
        size - SX1_MODEM_IPC_HEADER_SIZE);
    if (message[0] != SX1_MODEM_IPC_DEST_MODEM) {
        DEBUG_UNIMP(&s->dbg, "IPC message to %02x\n", message[0]);
        return;
    }

    Sx1ModemIpcMessage reply = sx1_modem_get_ipc_reply(s, group, command);
    sx1_modem_send_ipc(s, SX1_MODEM_IPC_REQUEST_DLCI, SX1_MODEM_IPC_DEST_OMAP, SX1_MODEM_IPC_STATUS_REPLY, &reply);

    if (group == SX1_MODEM_IPC_GROUP_POWERUP && command == SX1_MODEM_IPC_POWERUP_PING_REQ) {
        Sx1ModemIpcMessage ping = { group, SX1_MODEM_IPC_POWERUP_PING_RES };
        sx1_modem_send_indication(s, &ping);
    }
    if (group == SX1_MODEM_IPC_GROUP_POWERUP && command == SX1_MODEM_IPC_POWERUP_INDICATION_OBSERVER_OK) {
        SX1_MODEM(s)->is_observer_ready = true;
        sx1_modem_report_sim(s);
        for (size_t i = 0; i < ARRAY_SIZE(sx1_modem_ipc_indications); i++)
            sx1_modem_send_indication(s, &sx1_modem_ipc_indications[i]);
    }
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

/* The sound itself (the DAC of the modem power supply and its I2S input) is not modelled; every request succeeds. */
static void sx1_modem_handle_sound_request(GsmModem *s, const uint8_t *message, size_t size) {
    uint8_t group = message[1];
    uint8_t command = message[2];

    if (message[0] != SX1_MODEM_SOUND_TYPE_REQUEST) {
        DEBUG_UNIMP(&s->dbg, "Sound message of type %02x\n", message[0]);
        return;
    }

    const char *name = sx1_modem_get_sound_command_name(group, command);
    if (name) {
        DEBUG_LOG(&s->dbg, "Sound %s, %zu octets\n", name, size - SX1_MODEM_IPC_HEADER_SIZE);
    } else {
        DEBUG_UNIMP(&s->dbg, "Sound group %02x command %02x\n", group, command);
    }

    Sx1ModemIpcMessage reply = { group, command };
    sx1_modem_send_ipc(s, SX1_MODEM_SOUND_DLCI, SX1_MODEM_IPC_DEST_OMAP, SX1_MODEM_SOUND_STATUS_OK, &reply);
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
    gsm_modem_siemens_report_card(s, state);
    sx1_modem_report_sim(s);
}

static void sx1_modem_reset(GsmModem *s) {
    SX1_MODEM(s)->is_observer_ready = false;
}

/* VDD_CHARGE is the charger input of the modem power supply; a high level stands for a USB host, not a charger. */
static void sx1_modem_handle_vdd_charge(void *opaque, int _id, int level) {
    gsm_modem_siemens_report_usb_cable(opaque, level);
}

static void sx1_modem_init(Object *obj) {
    qdev_init_gpio_in_named(DEVICE(obj), sx1_modem_handle_vdd_charge, "VDD_CHARGE", 1);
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
    mc->vendor_commands = gsm_modem_siemens_commands;
    mc->vendor_commands_count = gsm_modem_siemens_commands_count;
    mc->is_mux_at_start = true;
    mc->data_dlcis = BIT_ULL(SX1_MODEM_IPC_REQUEST_DLCI) | BIT_ULL(SX1_MODEM_IPC_INDICATION_DLCI) |
        BIT_ULL(SX1_MODEM_SOUND_DLCI);
    mc->receive_data = sx1_modem_receive_data;
    mc->handle_sim_state = sx1_modem_handle_sim_state;
    mc->reset = sx1_modem_reset;
}

static const TypeInfo sx1_modem_types[] = {
    {
        .name = TYPE_SX1_MODEM,
        .parent = TYPE_GSM_MODEM,
        .instance_size = sizeof(Sx1Modem),
        .instance_init = sx1_modem_init,
        .class_init = sx1_modem_class_init,
    },
};

DEFINE_TYPES(sx1_modem_types)
