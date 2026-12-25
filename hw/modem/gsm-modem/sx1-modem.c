/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/fifo8.h"
#include "qemu/timer.h"
#include "hw/char/uart-bus.h"
#include "hw/core/irq.h"
#include "hw/core/qdev.h"
#include "system/debug-channel.h"
#include "system/reset.h"
#include "system/rtc.h"

#include "at.h"
#include "cmux.h"

#define TYPE_SX1_MODEM "sx1-modem"
OBJECT_DECLARE_SIMPLE_TYPE(Sx1Modem, SX1_MODEM)

#define SX1_MODEM_TX_FIFO_SIZE 4096
/* One start bit, eight data bits and one stop bit. */
#define SX1_MODEM_FRAME_BITS 10

/*
 * The SX1 IPC daemon (/sbin/SX1Ipc) sends its requests on DLCI 4 and confirms the modem messages of DLCI 5; it
 * opens them as /dev/ttyS12 and /dev/ttyS13.
 */
#define SX1_MODEM_IPC_REQUEST_DLCI 4
#define SX1_MODEM_IPC_INDICATION_DLCI 5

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
 * The indications that doc/sx1.ipc.ods records: a ready SIM (state 7) owned by the user, battery power without
 * charging, 4 battery bars and 4 network bars.
 */
static const Sx1ModemIpcMessage sx1_modem_ipc_indications[] = {
    { SX1_MODEM_IPC_GROUP_SIM, SX1_MODEM_IPC_SIM_STATE_RES, 2, { 0x07, 0x00 } },
    { SX1_MODEM_IPC_GROUP_SIM, SX1_MODEM_IPC_SIM_CURRENT_SIM_OWNED_STATUS_RES, 1, { 0x01 } },
    { SX1_MODEM_IPC_GROUP_BAT, SX1_MODEM_IPC_BAT_CHARGING_STATE_RES, 2, { 0x00, 0x00 } },
    { SX1_MODEM_IPC_GROUP_BAT, SX1_MODEM_IPC_BAT_STATUS_RES, 2, { 0x00, 0x00 } },
    { SX1_MODEM_IPC_GROUP_BAT, SX1_MODEM_IPC_BAT_BARS_RES, 1, { 0x04 } },
    { SX1_MODEM_IPC_GROUP_RSSI, SX1_MODEM_IPC_RSSI_NETWORK_BARS, 2, { 0x04, 0x00 } },
};

typedef struct Sx1ModemAtChannel Sx1ModemAtChannel;
typedef struct Sx1ModemAtReply Sx1ModemAtReply;

struct Sx1ModemAtReply {
    const char *command;
    const char *response;
};

/* 3GPP TS 27.007 answers to the commands Qtopia sends while it starts: a ready SIM in a registered phone. */
static const Sx1ModemAtReply sx1_modem_at_replies[] = {
    { "", "" },
    { "+CGMI", "SIEMENS" },
    { "+CFUN?", "+CFUN: 1" },
    { "+CPIN?", "+CPIN: READY" },
    { "+CSQ", "+CSQ: 20,99" },
    { "+CBC", "+CBC: 0,80" },
    { "+CREG?", "+CREG: 0,1" },
    { "+CREG=1", "" },
    { "+COPS=3,0", "" },
    { "+CMGF=0", "" },
    { "+CLIP=1", "" },
    { "+CCWA=1", "" },
    { "+CPAS", "+CPAS: 0" },
    { "+CLCC", "" },
    { "+CPBS=\"SM\"", "" },
};

struct Sx1ModemAtChannel {
    Sx1Modem *modem;
    uint8_t dlci;
    AtServer at;
};

/*
 * The E-GOLD+ modem of the SX1 at its interface to the application processor: a UART with RTS/CTS that carries a
 * 3GPP TS 27.010 multiplexer. The modem firmware is not available, so the model answers the multiplexer, the IPC
 * channels and the AT channels itself.
 */
struct Sx1Modem {
    DeviceState parent_obj;
    DebugChannel dbg;
    UARTPort uart;
    qemu_irq txd;
    qemu_irq rts;

    CmuxServer cmux;
    Sx1ModemAtChannel at_channels[CMUX_DLCIS];

    Fifo8 tx_fifo;
    QEMUTimer tx_timer;
    int64_t tx_frame_end_ns;
    bool is_tx_busy;
    bool is_cts_active;
    uint32_t baud;
};

static void sx1_modem_start_frame(Sx1Modem *s, int64_t start_ns) {
    if (s->is_tx_busy || !s->is_cts_active || !s->baud || fifo8_is_empty(&s->tx_fifo))
        return;
    s->is_tx_busy = true;
    s->tx_frame_end_ns = start_ns + muldiv64(SX1_MODEM_FRAME_BITS, NANOSECONDS_PER_SECOND, s->baud);
    uart_port_start_frame(&s->uart);
    timer_mod_ns(&s->tx_timer, s->tx_frame_end_ns);
}

/* The characters whose time has come leave in one pass, each at the end of its own frame. */
static void sx1_modem_handle_tx_timer(void *opaque) {
    Sx1Modem *s = opaque;
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    while (s->is_tx_busy && s->tx_frame_end_ns <= now_ns) {
        int64_t end_ns = s->tx_frame_end_ns;

        uart_port_send(&s->uart, fifo8_pop(&s->tx_fifo), s->baud, end_ns);
        s->is_tx_busy = false;
        sx1_modem_start_frame(s, end_ns);
    }
}

static void sx1_modem_cmux_transmit(void *opaque, const uint8_t *data, size_t size) {
    Sx1Modem *s = opaque;

    if (fifo8_num_free(&s->tx_fifo) < size) {
        DEBUG_GUEST_ERROR(&s->dbg, "transmit queue full, %zu octets dropped\n", size);
        return;
    }
    fifo8_push_all(&s->tx_fifo, data, size);
    sx1_modem_start_frame(s, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static void sx1_modem_send_ipc(
    Sx1Modem *s,
    uint8_t dlci,
    enum Sx1ModemIpcDestination destination,
    uint8_t status,
    const Sx1ModemIpcMessage *message
) {
    uint8_t frame[SX1_MODEM_IPC_HEADER_SIZE + SX1_MODEM_IPC_MAX_DATA] = {
        destination, message->group, message->command, status, message->size, 0,
    };

    memcpy(&frame[SX1_MODEM_IPC_HEADER_SIZE], message->data, message->size);
    cmux_server_send(&s->cmux, dlci, frame, SX1_MODEM_IPC_HEADER_SIZE + message->size);
}

/* doc/sx1.ipc.ods, RtcTransfer: second, minute, hour, day, month, year and day of the week as 16-bit words. */
static size_t sx1_modem_encode_rtc(uint8_t *data) {
    struct tm tm;

    qemu_get_timedate(&tm, 0);
    uint16_t fields[] = { tm.tm_sec, tm.tm_min, tm.tm_hour, tm.tm_mday, tm.tm_mon + 1, tm.tm_year + 1900, tm.tm_wday };
    for (size_t i = 0; i < ARRAY_SIZE(fields); i++)
        stw_le_p(&data[i * sizeof(uint16_t)], fields[i]);
    return sizeof(fields);
}

static Sx1ModemIpcMessage sx1_modem_get_ipc_reply(uint8_t group, uint8_t command) {
    Sx1ModemIpcMessage reply = { group, command };

    if (group == SX1_MODEM_IPC_GROUP_POWERUP && command == SX1_MODEM_IPC_POWERUP_RTC_TRANSFER) {
        reply.size = sx1_modem_encode_rtc(reply.data);
        return reply;
    }
    for (size_t i = 0; i < ARRAY_SIZE(sx1_modem_ipc_replies); i++) {
        if (sx1_modem_ipc_replies[i].group == group && sx1_modem_ipc_replies[i].command == command)
            return sx1_modem_ipc_replies[i];
    }
    return reply;
}

static void sx1_modem_send_indication(Sx1Modem *s, const Sx1ModemIpcMessage *indication) {
    sx1_modem_send_ipc(s, SX1_MODEM_IPC_INDICATION_DLCI, SX1_MODEM_IPC_DEST_DSY, SX1_MODEM_IPC_STATUS_INDICATION,
        indication);
}

/*
 * doc/sx1.ipc.ods, Startup: the modem answers a ping request and then sends its ping response as an indication;
 * the other indications follow once the DSY reports its indication observer ready.
 */
static void sx1_modem_handle_ipc_request(Sx1Modem *s, const uint8_t *message, size_t size) {
    uint8_t group = message[1];
    uint8_t command = message[2];

    DEBUG_LOG(&s->dbg, "IPC destination %02x group %02x command %02x, %zu octets\n", message[0], group, command,
        size - SX1_MODEM_IPC_HEADER_SIZE);
    if (message[0] != SX1_MODEM_IPC_DEST_MODEM) {
        DEBUG_UNIMP(&s->dbg, "IPC message to %02x\n", message[0]);
        return;
    }

    Sx1ModemIpcMessage reply = sx1_modem_get_ipc_reply(group, command);
    sx1_modem_send_ipc(s, SX1_MODEM_IPC_REQUEST_DLCI, SX1_MODEM_IPC_DEST_OMAP, SX1_MODEM_IPC_STATUS_REPLY, &reply);

    if (group == SX1_MODEM_IPC_GROUP_POWERUP && command == SX1_MODEM_IPC_POWERUP_PING_REQ) {
        Sx1ModemIpcMessage ping = { group, SX1_MODEM_IPC_POWERUP_PING_RES };
        sx1_modem_send_indication(s, &ping);
    }
    if (group == SX1_MODEM_IPC_GROUP_POWERUP && command == SX1_MODEM_IPC_POWERUP_INDICATION_OBSERVER_OK) {
        for (size_t i = 0; i < ARRAY_SIZE(sx1_modem_ipc_indications); i++)
            sx1_modem_send_indication(s, &sx1_modem_ipc_indications[i]);
    }
}

static void sx1_modem_receive_ipc(Sx1Modem *s, const uint8_t *data, size_t size) {
    while (size >= SX1_MODEM_IPC_HEADER_SIZE) {
        size_t message_size = SX1_MODEM_IPC_HEADER_SIZE + lduw_le_p(&data[4]);

        if (message_size > size) {
            DEBUG_GUEST_ERROR(&s->dbg, "IPC message of %zu octets in a frame of %zu\n", message_size, size);
            return;
        }
        sx1_modem_handle_ipc_request(s, data, message_size);
        data += message_size;
        size -= message_size;
    }
}

static void sx1_modem_cmux_receive(void *opaque, uint8_t dlci, const uint8_t *data, size_t size) {
    Sx1Modem *s = opaque;

    switch (dlci) {
        case SX1_MODEM_IPC_REQUEST_DLCI:
            sx1_modem_receive_ipc(s, data, size);
            break;
        case SX1_MODEM_IPC_INDICATION_DLCI:
            DEBUG_LOG(&s->dbg, "IPC confirmation of %zu octets\n", size);
            break;
        default:
            at_server_receive(&s->at_channels[dlci].at, data, size);
            break;
    }
}

static const CmuxServerOps sx1_modem_cmux_ops = {
    .transmit = sx1_modem_cmux_transmit,
    .receive = sx1_modem_cmux_receive,
};

static void sx1_modem_at_transmit(void *opaque, const uint8_t *data, size_t size) {
    Sx1ModemAtChannel *channel = opaque;

    cmux_server_send(&channel->modem->cmux, channel->dlci, data, size);
}

/* The commands the SX1 software needs; every other command fails. */
static bool sx1_modem_at_execute(void *opaque, AtServer *at, const char *command, GString *response) {
    Sx1ModemAtChannel *channel = opaque;

    DEBUG_LOG(&channel->modem->dbg, "DLCI %u: AT%s\n", channel->dlci, command);
    if (!g_ascii_strcasecmp(command, "E0") || !g_ascii_strcasecmp(command, "E1")) {
        at->is_echo = command[1] == '1';
        return true;
    }
    for (size_t i = 0; i < ARRAY_SIZE(sx1_modem_at_replies); i++) {
        if (!g_ascii_strcasecmp(command, sx1_modem_at_replies[i].command)) {
            g_string_append(response, sx1_modem_at_replies[i].response);
            return true;
        }
    }
    DEBUG_UNIMP(&channel->modem->dbg, "DLCI %u: AT%s\n", channel->dlci, command);
    return false;
}

static const AtServerOps sx1_modem_at_ops = {
    .transmit = sx1_modem_at_transmit,
    .execute = sx1_modem_at_execute,
};

/* The modem sends at the rate of the last character it received. */
static void sx1_modem_receive(UARTPort *port, uint8_t byte, uint32_t baud, int64_t _frame_end_ns) {
    Sx1Modem *s = container_of(port, Sx1Modem, uart);

    if (baud != UART_BAUD_AUTO)
        s->baud = baud;
    cmux_server_receive_byte(&s->cmux, byte);
}

static const UARTPortOps sx1_modem_uart_ops = {
    .receive = sx1_modem_receive,
};

static void sx1_modem_handle_cts(void *opaque, int _n, int level) {
    Sx1Modem *s = opaque;

    s->is_cts_active = !level;
    sx1_modem_start_frame(s, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

/* The serial data travels as UART bus transactions; the RXD line only routes the bus through the board. */
static void sx1_modem_handle_rxd(void *_opaque, int _n, int _level) {
}

/* The modem is always ready to receive: its RTS stays active. */
static void sx1_modem_reset(void *opaque) {
    Sx1Modem *s = opaque;

    timer_del(&s->tx_timer);
    fifo8_reset(&s->tx_fifo);
    s->is_tx_busy = false;
    cmux_server_reset(&s->cmux);
    for (int i = 0; i < CMUX_DLCIS; i++)
        at_server_reset(&s->at_channels[i].at);
    qemu_set_irq(s->txd, 1);
    qemu_set_irq(s->rts, 0);
}

static void sx1_modem_init(Object *obj) {
    static const char *const uart_lines[UART_PINS] = {
        [UART_PIN_TXD] = "TXD",
        [UART_PIN_RXD] = "RXD",
        [UART_PIN_RTS] = "RTS",
        [UART_PIN_CTS] = "CTS",
    };
    Sx1Modem *s = SX1_MODEM(obj);
    DeviceState *dev = DEVICE(obj);

    qdev_init_gpio_out_named(dev, &s->txd, "TXD", 1);
    qdev_init_gpio_in_named(dev, sx1_modem_handle_rxd, "RXD", 1);
    qdev_init_gpio_out_named(dev, &s->rts, "RTS", 1);
    qdev_init_gpio_in_named(dev, sx1_modem_handle_cts, "CTS", 1);
    uart_port_init(dev, &s->uart, "UART", &sx1_modem_uart_ops);
    pin_group_add_port(dev, "UART", &uart_pin_protocol, uart_lines, "UART");

    fifo8_create(&s->tx_fifo, SX1_MODEM_TX_FIFO_SIZE);
    timer_init_ns(&s->tx_timer, QEMU_CLOCK_VIRTUAL, sx1_modem_handle_tx_timer, s);
    cmux_server_init(&s->cmux, &sx1_modem_cmux_ops, s);
    for (int i = 0; i < CMUX_DLCIS; i++) {
        s->at_channels[i].modem = s;
        s->at_channels[i].dlci = i;
        at_server_init(&s->at_channels[i].at, &sx1_modem_at_ops, &s->at_channels[i]);
    }
}

static void sx1_modem_realize(DeviceState *dev, Error **_errp) {
    Sx1Modem *s = SX1_MODEM(dev);

    debug_channel_init_device(&s->dbg, dev);
    qemu_register_reset(sx1_modem_reset, s);
    sx1_modem_reset(s);
}

static void sx1_modem_unrealize(DeviceState *dev) {
    Sx1Modem *s = SX1_MODEM(dev);

    qemu_unregister_reset(sx1_modem_reset, s);
    debug_channel_cleanup(&s->dbg);
}

static void sx1_modem_finalize(Object *obj) {
    Sx1Modem *s = SX1_MODEM(obj);

    timer_deinit(&s->tx_timer);
    fifo8_destroy(&s->tx_fifo);
}

static void sx1_modem_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = sx1_modem_realize;
    dc->unrealize = sx1_modem_unrealize;
}

static const TypeInfo sx1_modem_type = {
    .name = TYPE_SX1_MODEM,
    .parent = TYPE_DEVICE,
    .instance_size = sizeof(Sx1Modem),
    .instance_init = sx1_modem_init,
    .instance_finalize = sx1_modem_finalize,
    .class_init = sx1_modem_class_init,
};

static void sx1_modem_register_types(void) {
    type_register_static(&sx1_modem_type);
}

type_init(sx1_modem_register_types)
