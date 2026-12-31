/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/main-loop.h"
#include "hw/core/irq.h"
#include "hw/core/pin-group.h"
#include "hw/core/qdev-properties.h"
#include "system/reset.h"

#include "gsm-modem-internal.h"

#define GSM_MODEM_TX_FIFO_SIZE 4096
/* One start bit, eight data bits and one stop bit. */
#define GSM_MODEM_FRAME_BITS 10
#define GSM_MODEM_PLAIN_CHANNEL 0
/*
 * ITU-T V.250 section 3.1.2 leaves the way into the online command state to the DCE: the Hayes escape, three S2
 * characters with the S12 guard time of silence before and after them.
 */
#define GSM_MODEM_ESCAPE_LENGTH 3
/* 3GPP TS 27.005 section 3.3.2: SMS-SUBMIT with a relative validity period of one day. */
#define GSM_MODEM_CSMP_FO 17
#define GSM_MODEM_CSMP_VP 167
/* R75 AT+CBST: auto bauding with the asynchronous modem, non-transparent. */
#define GSM_MODEM_CBST_SPEED 0
#define GSM_MODEM_CBST_NAME 0
#define GSM_MODEM_CBST_CE 1
/* 3GPP TS 27.007 section 10.1.21: mobile originated SMS use the circuit switched service. */
#define GSM_MODEM_MO_SMS_SERVICE 1
/* 3GPP TS 27.007 section 8.9: the place of "call" among the indicators of +CIND. */
#define GSM_MODEM_CIND_CALL 6
/* R75 AT+VTD: a tenth of a second; the default is not documented. */
#define GSM_MODEM_DTMF_DURATION 1

static void gsm_modem_start_frame(GsmModem *s, int64_t start_ns) {
    if (s->is_tx_busy || !s->is_cts_active || !s->baud || fifo8_is_empty(&s->tx_fifo))
        return;
    s->is_tx_busy = true;
    s->tx_frame_end_ns = start_ns + muldiv64(GSM_MODEM_FRAME_BITS, NANOSECONDS_PER_SECOND, s->baud);
    uart_port_start_frame(&s->uart, fifo8_peek(&s->tx_fifo), s->tx_frame_end_ns);
    timer_mod_ns(&s->tx_timer, s->tx_frame_end_ns);
}

/* The characters whose time has come leave in one pass, each at the end of its own frame. */
static void gsm_modem_handle_tx_timer(void *opaque) {
    GsmModem *s = opaque;
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    while (s->is_tx_busy && s->tx_frame_end_ns <= now_ns) {
        int64_t end_ns = s->tx_frame_end_ns;

        uart_port_send(&s->uart, fifo8_pop(&s->tx_fifo), s->baud, end_ns);
        s->is_tx_busy = false;
        gsm_modem_start_frame(s, end_ns);
    }
}

static void gsm_modem_transmit(GsmModem *s, const uint8_t *data, size_t size) {
    if (fifo8_num_free(&s->tx_fifo) < size) {
        DEBUG_GUEST_ERROR(&s->dbg, "transmit queue full, %zu octets dropped\n", size);
        return;
    }
    fifo8_push_all(&s->tx_fifo, data, size);
    gsm_modem_start_frame(s, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

void gsm_modem_send(GsmModem *s, uint8_t dlci, const uint8_t *data, size_t size) {
    if (s->is_mux) {
        cmux_server_send(&s->cmux, dlci, data, size);
    } else if (dlci == GSM_MODEM_PLAIN_CHANNEL) {
        gsm_modem_transmit(s, data, size);
    }
}

void coroutine_fn gsm_modem_waiters_wait(GsmModemWaiters *waiters) {
    GsmModemWaiter waiter = { .coroutine = qemu_coroutine_self() };

    QSLIST_INSERT_HEAD(&waiters->list, &waiter, next);
    qemu_coroutine_yield();
}

/* The waiters resume from the main loop, not from inside the stack that reports the change. */
void gsm_modem_waiters_wake(GsmModemWaiters *waiters) {
    while (!QSLIST_EMPTY(&waiters->list)) {
        GsmModemWaiter *waiter = QSLIST_FIRST(&waiters->list);
        QSLIST_REMOVE_HEAD(&waiters->list, next);
        aio_co_schedule(qemu_get_aio_context(), waiter->coroutine);
    }
}

static void gsm_modem_cmux_transmit(void *opaque, const uint8_t *data, size_t size) {
    gsm_modem_transmit(opaque, data, size);
}

/* ITU-T V.250 section 5.7.1: a channel in the online data state takes no result codes. */
bool gsm_modem_is_at_channel(GsmModem *s, uint8_t dlci) {
    GsmModemClass *klass = GSM_MODEM_GET_CLASS(s);

    if (s->ppp_channel && s->ppp_channel->dlci == dlci)
        return false;
    if (!s->is_mux)
        return dlci == GSM_MODEM_PLAIN_CHANNEL;
    return dlci != 0 && s->cmux.is_open[dlci] && !(klass->data_dlcis & BIT_ULL(dlci));
}

static void gsm_modem_cmux_receive(void *opaque, uint8_t dlci, const uint8_t *data, size_t size) {
    GsmModem *s = opaque;
    GsmModemClass *klass = GSM_MODEM_GET_CLASS(s);

    if (klass->data_dlcis & BIT_ULL(dlci)) {
        klass->receive_data(s, dlci, data, size);
        return;
    }
    if (s->ppp_channel == &s->channels[dlci]) {
        ppp_server_receive(&s->ppp, data, size);
        return;
    }
    at_server_receive(&s->channels[dlci].at, data, size);
}

/* 3GPP TS 27.010 section 5.8.2: after CLD the TE and the ME return to the AT command mode. */
static void gsm_modem_cmux_close(void *opaque) {
    GsmModem *s = opaque;

    s->is_mux = false;
    gsm_modem_gprs_hang_up(s);
    for (int i = 0; i < CMUX_DLCIS; i++) {
        at_server_reset(&s->channels[i].at);
        gsm_modem_reset_channel_settings(&s->channels[i]);
    }
}

/* 3GPP TS 27.010 section 5.8.2: closing the channel of a data call ends the call; a reopened channel starts afresh. */
static void gsm_modem_cmux_close_channel(void *opaque, uint8_t dlci) {
    GsmModem *s = opaque;

    if (s->ppp_channel == &s->channels[dlci])
        gsm_modem_gprs_hang_up(s);
    at_server_reset(&s->channels[dlci].at);
    gsm_modem_reset_channel_settings(&s->channels[dlci]);
}

/* ITU-T V.250 section 6.2.9 with the default &D2: the TE dropping DTR during a data call clears the call. */
static void gsm_modem_cmux_set_ready(void *opaque, uint8_t dlci, bool is_ready) {
    GsmModem *s = opaque;

    if (!is_ready && s->ppp_channel == &s->channels[dlci])
        gsm_modem_gprs_end_call(s);
}

static const CmuxServerOps gsm_modem_cmux_ops = {
    .transmit = gsm_modem_cmux_transmit,
    .receive = gsm_modem_cmux_receive,
    .close = gsm_modem_cmux_close,
    .close_channel = gsm_modem_cmux_close_channel,
    .set_ready = gsm_modem_cmux_set_ready,
};

static void gsm_modem_handle_mux_start(void *opaque) {
    GsmModem *s = opaque;

    s->is_mux = true;
    cmux_server_reset(&s->cmux);
}

/* 3GPP TS 27.007 section 5.7: the multiplexer starts once the OK of +CMUX has left. */
void gsm_modem_schedule_mux_start(GsmModem *s) {
    qemu_bh_schedule(s->mux_bh);
}

const GsmModemCommand *gsm_modem_find_command(const GsmModemCommand *commands, size_t count, const char *name) {
    for (size_t i = 0; i < count; i++) {
        if (!strcmp(commands[i].name, name))
            return &commands[i];
    }
    return NULL;
}

/* 3GPP TS 27.007 section 9.2.1: the error of a command that needs the SIM while it is not usable. */
AtResult gsm_modem_get_sim_error(GsmModem *s) {
    switch (s->sim.state) {
        case SIM_STATE_ABSENT:
            return at_cme_error(AT_CME_SIM_NOT_INSERTED);
        case SIM_STATE_INITIALIZING:
            return at_cme_error(AT_CME_SIM_BUSY);
        case SIM_STATE_PIN_REQUIRED:
            return at_cme_error(AT_CME_SIM_PIN_REQUIRED);
        case SIM_STATE_PUK_REQUIRED:
            return at_cme_error(AT_CME_SIM_PUK_REQUIRED);
        case SIM_STATE_READY:
            return at_ok();
        case SIM_STATE_BLOCKED:
        case SIM_STATE_FAILURE:
            break;
    }
    return at_cme_error(AT_CME_SIM_FAILURE);
}

/* 3GPP TS 27.005 section 3.2.5: the same conditions for the message service commands. */
AtResult gsm_modem_get_sms_sim_error(GsmModem *s) {
    switch (s->sim.state) {
        case SIM_STATE_ABSENT:
            return at_cms_error(GSM_MODEM_CMS_SIM_NOT_INSERTED);
        case SIM_STATE_INITIALIZING:
            return at_cms_error(GSM_MODEM_CMS_SIM_BUSY);
        case SIM_STATE_PIN_REQUIRED:
            return at_cms_error(GSM_MODEM_CMS_SIM_PIN_REQUIRED);
        case SIM_STATE_PUK_REQUIRED:
            return at_cms_error(GSM_MODEM_CMS_SIM_PUK_REQUIRED);
        case SIM_STATE_READY:
            return at_ok();
        case SIM_STATE_BLOCKED:
        case SIM_STATE_FAILURE:
            break;
    }
    return at_cms_error(GSM_MODEM_CMS_SIM_FAILURE);
}

/* GSM 11.11 section 9.4: the status words a command can end with, as 3GPP TS 27.007 errors. */
AtResult gsm_modem_sw_to_result(uint16_t sw) {
    switch (sw) {
        case GSM11_STATUS_SUCCESS:
            return at_ok();
        case GSM11_STATUS_OUT_OF_RANGE:
            return at_cme_error(AT_CME_INVALID_INDEX);
        case GSM11_STATUS_FILE_ID_NOT_FOUND:
            return at_cme_error(AT_CME_NOT_FOUND);
        case GSM11_STATUS_ACCESS_DENIED:
        case GSM11_STATUS_NO_CHV_INITIALISED:
            return at_cme_error(AT_CME_SIM_PIN2_REQUIRED);
        case GSM11_STATUS_CHV_BLOCKED:
            return at_cme_error(AT_CME_SIM_PUK_REQUIRED);
        case GSM11_STATUS_MAX_VALUE_REACHED:
            return at_cme_error(AT_CME_MEMORY_FULL);
        case GSM11_STATUS_WRONG_LENGTH:
        case GSM11_STATUS_WRONG_PARAMETERS:
            return at_cme_error(AT_CME_INCORRECT_PARAMETERS);
        case 0:
            return at_cme_error(AT_CME_SIM_FAILURE);
        default:
            return at_cme_error(AT_CME_OPERATION_NOT_ALLOWED);
    }
}

/* 3GPP TS 27.007 section 5.5: text parameters go to the TE in the character set of +CSCS. */
void gsm_modem_append_quoted_text(GsmModemChannel *channel, GString *response, const gunichar *chars, size_t count) {
    g_string_append_c(response, '"');
    charset_unicode_to_te(channel->charset, chars, count, response);
    g_string_append_c(response, '"');
}

static const GsmModemCommand *gsm_modem_lookup(GsmModem *s, const char *name) {
    GsmModemClass *klass = GSM_MODEM_GET_CLASS(s);
    const struct {
        const GsmModemCommand *commands;
        size_t count;
    } tables[] = {
        { klass->vendor_commands, klass->vendor_commands_count },
        { gsm_modem_general_commands, gsm_modem_general_commands_count },
        { gsm_modem_sim_commands, gsm_modem_sim_commands_count },
        { gsm_modem_phonebook_commands, gsm_modem_phonebook_commands_count },
        { gsm_modem_sms_commands, gsm_modem_sms_commands_count },
        { gsm_modem_call_commands, gsm_modem_call_commands_count },
        { gsm_modem_voice_commands, gsm_modem_voice_commands_count },
        { gsm_modem_gprs_commands, gsm_modem_gprs_commands_count },
    };

    for (size_t i = 0; i < ARRAY_SIZE(tables); i++) {
        const GsmModemCommand *command = gsm_modem_find_command(tables[i].commands, tables[i].count, name);
        if (command)
            return command;
    }
    return NULL;
}

static AtResult coroutine_fn gsm_modem_at_execute(
    void *opaque,
    AtServer *_at,
    const AtCommand *command,
    GString *response
) {
    GsmModemChannel *channel = opaque;
    GsmModem *s = channel->modem;
    const GsmModemCommand *entry = gsm_modem_lookup(s, command->name);

    DEBUG_LOG(&s->dbg, "DLCI %u: AT%s form %d \"%s\"\n", channel->dlci, command->name, command->form, command->args);
    if (!entry) {
        DEBUG_UNIMP(&s->dbg, "DLCI %u: AT%s\n", channel->dlci, command->name);
        return at_error();
    }
    if (!entry->is_allowed_without_pin && s->sim.state != SIM_STATE_READY)
        return entry->is_sms ? gsm_modem_get_sms_sim_error(s) : gsm_modem_get_sim_error(s);
    return entry->handler(channel, command, response);
}

static void gsm_modem_at_transmit(void *opaque, const uint8_t *data, size_t size) {
    GsmModemChannel *channel = opaque;

    gsm_modem_send(channel->modem, channel->dlci, data, size);
}

void gsm_modem_reset_channel_settings(GsmModemChannel *channel) {
    GsmModemClass *klass = GSM_MODEM_GET_CLASS(channel->modem);

    channel->charset = CHARSET_GSM;
    channel->phonebook = GSM_MODEM_PB_SM;
    channel->sms_storages[0] = GSM_MODEM_SMS_SM;
    channel->sms_storages[1] = GSM_MODEM_SMS_SM;
    channel->sms_storages[2] = GSM_MODEM_SMS_SM;
    channel->is_sms_text_mode = false;
    channel->is_sms_text_header_shown = false;
    channel->csmp[0] = GSM_MODEM_CSMP_FO;
    channel->csmp[1] = GSM_MODEM_CSMP_VP;
    channel->csmp[2] = 0;
    channel->csmp[3] = 0;
    channel->cbs_mode = 0;
    memset(channel->cnmi, 0, sizeof(channel->cnmi));
    channel->creg = 0;
    channel->cops_format = 0;
    memset(channel->presentation, 0, sizeof(channel->presentation));
    memset(channel->cmer, 0, sizeof(channel->cmer));
    channel->hidden_indicators = 0;
    channel->dtmf_duration = GSM_MODEM_DTMF_DURATION;
    channel->is_cring = false;
    channel->is_aoc_reporting = false;
    channel->is_call_meter_warning = false;
    channel->is_emergency_reporting = false;
    channel->cbst[0] = GSM_MODEM_CBST_SPEED;
    channel->cbst[1] = GSM_MODEM_CBST_NAME;
    channel->cbst[2] = GSM_MODEM_CBST_CE;
    channel->fclass = 0;
    channel->is_ussd_reporting = false;
    channel->is_ussd_hex = false;
    channel->is_time_zone_reporting = false;
    memset(channel->cgerep, 0, sizeof(channel->cgerep));
    channel->cgreg = 0;

    if (klass->reset_channel)
        klass->reset_channel(channel);
}

static void gsm_modem_at_reset_settings(void *opaque, AtServer *_at, unsigned profile) {
    GsmModemChannel *channel = opaque;
    GsmModemClass *klass = GSM_MODEM_GET_CLASS(channel->modem);

    gsm_modem_reset_channel_settings(channel);
    if (klass->apply_profile)
        klass->apply_profile(channel, profile);
}

static const AtServerOps gsm_modem_at_ops = {
    .transmit = gsm_modem_at_transmit,
    .execute = gsm_modem_at_execute,
    .reset_settings = gsm_modem_at_reset_settings,
};

static void gsm_modem_handle_sim_state(void *opaque, enum SimAccessState state) {
    GsmModem *s = opaque;
    GsmModemClass *klass = GSM_MODEM_GET_CLASS(s);

    DEBUG_LOG(&s->dbg, "SIM state %d\n", state);
    if (klass->handle_sim_state)
        klass->handle_sim_state(s, state);
    gsm_modem_update_radio(s);
    gsm_modem_update_registration(s);
}

static void gsm_modem_handle_escape(void *opaque) {
    GsmModem *s = opaque;

    if (!s->ppp_channel)
        return;
    s->is_online_command = true;
    at_server_send_urc(&s->channels[GSM_MODEM_PLAIN_CHANNEL].at, "OK");
}

/* The escape characters reach PPP like any data: HDLC ignores them outside a frame. */
static void gsm_modem_receive_data(GsmModem *s, uint8_t byte, int64_t frame_end_ns) {
    const uint8_t *s_registers = s->channels[GSM_MODEM_PLAIN_CHANNEL].at.s_registers;
    int64_t guard_ns = s_registers[AT_S12] * AT_S12_UNIT_NS;
    bool is_after_silence = frame_end_ns - s->escape_last_ns >= guard_ns;
    bool is_escape = byte == s_registers[AT_S2] && (s->escape_count ? !is_after_silence : is_after_silence);

    s->escape_last_ns = frame_end_ns;
    s->escape_count = is_escape ? s->escape_count + 1 : 0;
    if (s->escape_count == GSM_MODEM_ESCAPE_LENGTH) {
        s->escape_count = 0;
        timer_mod_ns(&s->escape_timer, frame_end_ns + guard_ns);
    } else {
        timer_del(&s->escape_timer);
    }
    ppp_server_receive(&s->ppp, &byte, 1);
}

/* The modem sends at the rate of the last character it received. */
static void gsm_modem_receive(UARTPort *port, uint8_t byte, uint32_t baud, int64_t frame_end_ns) {
    GsmModem *s = container_of(port, GsmModem, uart);
    bool is_plain_data = s->ppp_channel == &s->channels[GSM_MODEM_PLAIN_CHANNEL] && !s->is_online_command;

    if (baud != UART_BAUD_AUTO)
        s->baud = baud;
    if (s->is_mux) {
        cmux_server_receive_byte(&s->cmux, byte);
    } else if (is_plain_data) {
        gsm_modem_receive_data(s, byte, frame_end_ns);
    } else {
        at_server_receive(&s->channels[GSM_MODEM_PLAIN_CHANNEL].at, &byte, 1);
    }
}

static const UARTPortOps gsm_modem_uart_ops = {
    .receive = gsm_modem_receive,
};

static void gsm_modem_handle_cts(void *opaque, int _n, int level) {
    GsmModem *s = opaque;

    s->is_cts_active = !level;
    gsm_modem_start_frame(s, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

/* The serial data travels as UART bus transactions; the RXD line only routes the bus through the board. */
static void gsm_modem_handle_rxd(void *_opaque, int _n, int _level) {
}

/*
 * The modem is always ready to receive: its RTS stays active. The ME memories (phonebooks, messages, locks, voice
 * mail number, PDP contexts, clock, alarm and the ME settings) survive the reset like the flash of a real ME.
 */
static void gsm_modem_reset(void *opaque) {
    GsmModem *s = opaque;
    GsmModemClass *klass = GSM_MODEM_GET_CLASS(s);

    timer_del(&s->tx_timer);
    timer_del(&s->cnma_timer);
    timer_del(&s->escape_timer);
    qemu_bh_cancel(s->mux_bh);
    fifo8_reset(&s->tx_fifo);
    s->is_tx_busy = false;
    s->is_mux = klass->is_mux_at_start;
    cmux_server_reset(&s->cmux);
    for (int i = 0; i < CMUX_DLCIS; i++) {
        at_server_reset(&s->channels[i].at);
        gsm_modem_reset_channel_settings(&s->channels[i]);
    }
    s->ccm = 0;
    s->is_radio_on = false;
    s->is_sim_stop_pending = false;
    gsm_modem_gprs_hang_up(s);
    gsm_modem_voice_reset(s);
    if (s->ms) {
        gsm_ms_stop(s->ms);
        gsm_ms_select_plmn(s->ms, NULL);
    }
    s->call_cause = 0;
    s->functionality = 1;
    s->is_reported_registered = false;
    s->reported_registration = GSM_MS_REGISTRATION_IDLE;
    s->reported_location = 0;
    s->is_usat_active = false;
    s->is_gprs_attached = false;
    gsm_modem_gprs_reset(s);
    s->sms_service = 0;
    s->is_cnma_expected = false;
    s->network_full_name.length = 0;
    s->network_short_name.length = 0;
    s->cops_mode = GSM_COPS_AUTOMATIC;
    s->plmn_count = 0;
    gsm_modem_cancel_plmn_wait(s);
    if (klass->reset)
        klass->reset(s);
    qemu_set_irq(s->txd, 1);
    qemu_set_irq(s->rts, 0);
    sim_access_start(&s->sim);
}

static void gsm_modem_init(Object *obj) {
    static const char *const uart_lines[UART_PINS] = {
        [UART_PIN_TXD] = "TXD",
        [UART_PIN_RXD] = "RXD",
        [UART_PIN_RTS] = "RTS",
        [UART_PIN_CTS] = "CTS",
    };
    GsmModem *s = GSM_MODEM(obj);
    DeviceState *dev = DEVICE(obj);

    qdev_init_gpio_out_named(dev, &s->txd, "TXD", 1);
    qdev_init_gpio_in_named(dev, gsm_modem_handle_rxd, "RXD", 1);
    qdev_init_gpio_out_named(dev, &s->rts, "RTS", 1);
    qdev_init_gpio_in_named(dev, gsm_modem_handle_cts, "CTS", 1);
    uart_port_init(dev, &s->uart, "UART", &gsm_modem_uart_ops);
    pin_group_add_port(dev, "UART", &uart_pin_protocol, uart_lines, "UART");
    sim_access_init(&s->sim, dev, gsm_modem_handle_sim_state, s);

    fifo8_create(&s->tx_fifo, GSM_MODEM_TX_FIFO_SIZE);
    timer_init_ns(&s->tx_timer, QEMU_CLOCK_VIRTUAL, gsm_modem_handle_tx_timer, s);
    timer_init_ns(&s->cnma_timer, QEMU_CLOCK_VIRTUAL, gsm_modem_sms_handle_cnma_timeout, s);
    timer_init_ns(&s->escape_timer, QEMU_CLOCK_VIRTUAL, gsm_modem_handle_escape, s);
    s->mux_bh = qemu_bh_new(gsm_modem_handle_mux_start, s);
    cmux_server_init(&s->cmux, &gsm_modem_cmux_ops, s);
    for (int i = 0; i < CMUX_DLCIS; i++) {
        s->channels[i].modem = s;
        s->channels[i].dlci = i;
        at_server_init(&s->channels[i].at, &gsm_modem_at_ops, &s->channels[i]);
    }
    gsm_modem_gprs_init(s);
    gsm_modem_voice_init(s);
    s->mo_sms_service = GSM_MODEM_MO_SMS_SERVICE;
    s->vendor_phonebooks = g_new0(GsmModemPhonebook, GSM_MODEM_GET_CLASS(s)->vendor_phonebooks_count);
}

static void gsm_modem_realize(DeviceState *dev, Error **_errp) {
    GsmModem *s = GSM_MODEM(dev);

    debug_channel_init_device(&s->dbg, dev);
    gsm_modem_network_init(s);
    qemu_register_reset(gsm_modem_reset, s);
    gsm_modem_reset(s);
}

static void gsm_modem_unrealize(DeviceState *dev) {
    GsmModem *s = GSM_MODEM(dev);

    qemu_unregister_reset(gsm_modem_reset, s);
    gsm_modem_network_finalize(s);
    sim_access_stop(&s->sim);
    debug_channel_cleanup(&s->dbg);
}

static void gsm_modem_finalize(Object *obj) {
    GsmModem *s = GSM_MODEM(obj);

    timer_deinit(&s->tx_timer);
    qemu_bh_delete(s->mux_bh);
    fifo8_destroy(&s->tx_fifo);
    g_free(s->vendor_phonebooks);
    sim_access_finalize(&s->sim);
    gsm_modem_gprs_finalize(s);
    gsm_modem_voice_finalize(s);
    for (int i = 0; i < CMUX_DLCIS; i++)
        at_server_finalize(&s->channels[i].at);
}

static const Property gsm_modem_properties[] = {
    DEFINE_PROP_STRING("manufacturer", GsmModem, manufacturer),
    DEFINE_PROP_STRING("model", GsmModem, model),
    DEFINE_PROP_STRING("revision", GsmModem, revision),
    DEFINE_PROP_STRING("imei", GsmModem, imei),
    DEFINE_PROP_LINK("gsm-network", GsmModem, network, TYPE_GSM_NETWORK, GSMNetwork *),
};

static void gsm_modem_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    GsmModemClass *mc = GSM_MODEM_CLASS(klass);

    mc->manufacturer = "QEMU";
    mc->model = "GSM modem";
    mc->revision = "1.0";
    mc->call_indicator = GSM_MODEM_CIND_CALL;
    mc->voice_cring = "+CRING: VOICE";
    dc->realize = gsm_modem_realize;
    dc->unrealize = gsm_modem_unrealize;
    device_class_set_props(dc, gsm_modem_properties);
}

static const TypeInfo gsm_modem_types[] = {
    {
        .name = TYPE_GSM_MODEM,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(GsmModem),
        .instance_init = gsm_modem_init,
        .instance_finalize = gsm_modem_finalize,
        .class_size = sizeof(GsmModemClass),
        .class_init = gsm_modem_class_init,
    },
};

DEFINE_TYPES(gsm_modem_types)
