/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/modem/gsm-modem.h"

extern const GsmModemCommand gsm_modem_general_commands[];
extern const size_t gsm_modem_general_commands_count;
extern const GsmModemCommand gsm_modem_sim_commands[];
extern const size_t gsm_modem_sim_commands_count;
extern const GsmModemCommand gsm_modem_phonebook_commands[];
extern const size_t gsm_modem_phonebook_commands_count;
extern const GsmModemCommand gsm_modem_sms_commands[];
extern const size_t gsm_modem_sms_commands_count;
extern const GsmModemCommand gsm_modem_call_commands[];
extern const size_t gsm_modem_call_commands_count;
extern const GsmModemCommand gsm_modem_voice_commands[];
extern const size_t gsm_modem_voice_commands_count;
extern const GsmModemCommand gsm_modem_gprs_commands[];
extern const size_t gsm_modem_gprs_commands_count;

void coroutine_fn gsm_modem_waiters_wait(GsmModemWaiters *waiters);
void gsm_modem_waiters_wake(GsmModemWaiters *waiters);
void gsm_modem_schedule_mux_start(GsmModem *s);
const GsmModemCommand *gsm_modem_find_command(const GsmModemCommand *commands, size_t count, const char *name);
AtResult gsm_modem_get_sim_error(GsmModem *s);
AtResult gsm_modem_get_sms_sim_error(GsmModem *s);
void gsm_modem_append_quoted_text(GsmModemChannel *channel, GString *response, const gunichar *chars, size_t count);
void gsm_modem_reset_channel_settings(GsmModemChannel *channel);
void gsm_modem_update_registration(GsmModem *s);
uint32_t gsm_modem_get_location(GsmModem *s);
void gsm_modem_report_gprs_registration(GsmModem *s);
const char *gsm_modem_get_imei(GsmModem *s);
void gsm_modem_network_init(GsmModem *s);
void gsm_modem_network_finalize(GsmModem *s);
void gsm_modem_update_radio(GsmModem *s);
void gsm_modem_finish_sim_stop(GsmModem *s);
void gsm_modem_cancel_plmn_wait(GsmModem *s);
void gsm_modem_gprs_handle_registration(void *opaque, GSMMsRegistration state);
AtResult coroutine_fn gsm_modem_gprs_handle_dial(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
);
AtResult coroutine_fn gsm_modem_gprs_handle_online(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
);
AtResult coroutine_fn gsm_modem_gprs_handle_hook(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response
);
void gsm_modem_voice_init(GsmModem *s);
void gsm_modem_voice_finalize(GsmModem *s);
void gsm_modem_voice_reset(GsmModem *s);
void gsm_modem_voice_handle_call(void *opaque, const GSMMsCall *call);
void gsm_modem_voice_handle_channel(void *opaque, bool is_on);
void gsm_modem_voice_handle_requested(void *opaque, GSMFrFrame *frame);
void gsm_modem_voice_handle_received(void *opaque, const GSMFrFrame *frame);
void gsm_modem_gprs_init(GsmModem *s);
void gsm_modem_gprs_finalize(GsmModem *s);
void gsm_modem_gprs_hang_up(GsmModem *s);
void gsm_modem_gprs_end_call(GsmModem *s);
void gsm_modem_handle_ussd(void *opaque, GSMMsUssdResult result, uint8_t dcs, const uint8_t *string, size_t length);
void gsm_modem_gprs_handle_pdp_context(
    void *opaque,
    uint8_t nsapi,
    bool is_active,
    const uint8_t address[GSM_MS_IPV4_BYTES],
    const uint8_t dns[GSM_MS_DNS_SERVERS][GSM_MS_IPV4_BYTES]
);
void gsm_modem_gprs_handle_packet(void *opaque, uint8_t nsapi, const uint8_t *packet, size_t length);
void gsm_modem_gprs_reset(GsmModem *s);
void gsm_modem_plmn_to_text(const uint8_t *plmn, char *text);
bool gsm_modem_plmn_from_text(const char *text, uint8_t *plmn);
void gsm_modem_sms_handle_sent(void *opaque, uint8_t cause);
void gsm_modem_sms_handle_cnma_timeout(void *opaque);
void gsm_modem_sms_deliver(void *opaque, const uint8_t *smsc, size_t smsc_length, const uint8_t *tpdu, size_t length);
void coroutine_fn gsm_modem_get_home_plmn(GsmModem *s, char *plmn);
