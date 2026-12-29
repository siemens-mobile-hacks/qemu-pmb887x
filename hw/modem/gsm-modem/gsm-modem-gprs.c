/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/aio.h"
#include "qemu/cutils.h"
#include "qemu/main-loop.h"

#include "hw/modem/gsm-modem.h"

/* 3GPP TS 27.007 section 10.1.1: +CGDCONT reaches the contexts after the Siemens default context 0. */
#define GSM_CGDCONT_FIRST_CID 1
#define GSM_CGDCONT_D_COMP_MAX 2
#define GSM_CGDCONT_H_COMP_MAX 3
/* 3GPP TS 27.007 section 10.1.19: <mode> 0 to 2 and <bfr> 0 to 1 of +CGEREP. */
#define GSM_CGEREP_MODE_MAX 2
/* 3GPP TS 27.007 section 10.1.20: <n> 0 to 2 of +CGREG; 2 adds the location. */
#define GSM_CGREG_MAX 2
#define GSM_CGREG_LOCATION 2
/* 3GPP TS 27.007 section 10.1.21: <service> 0 to 3 of +CGSMS; 1 is circuit switched. */
#define GSM_CGSMS_MAX 3

/* The NSAPI of the PDP context of a <cid> from 1: NSAPIs 0 to 4 are reserved (24.008 10.5.6.2). */
#define GSM_CID_NSAPI_OFFSET 4
/* 3GPP TS 27.007 section 10.2.1.1: the GPRS service code, three fields after it, and L2P 1 for PPP. */
#define GSM_GPRS_DIAL_PREFIX "*99"
#define GSM_GPRS_DIAL_FIELDS 4
#define GSM_GPRS_L2P_PPP "1"

static const char *const gsm_pdp_type_names[] = {
    [GSM_MODEM_PDP_IP] = "IP",
    [GSM_MODEM_PDP_PPP] = "PPP",
};

static const char *const gsm_gprs_class_names[] = {
    [GSM_MODEM_GPRS_CLASS_B] = "B",
    [GSM_MODEM_GPRS_CLASS_CG] = "CG",
    [GSM_MODEM_GPRS_CLASS_CC] = "CC",
};

/* 3GPP TS 24.008 section 10.5.6.5 and 3GPP TS 27.007 section 10.1.4: the largest class of each QoS parameter. */
static const long gsm_qos_maximums[GSM_MODEM_QOS_PARAMETERS] = { 3, 4, 5, 9, 31 };
/* 3GPP TS 24.008 section 10.5.6.5: mean throughput classes 1 to 18, and 31 for best effort. */
#define GSM_QOS_MEAN 4
#define GSM_QOS_MEAN_CLASS_MAX 18
#define GSM_QOS_MEAN_BEST_EFFORT 31

static bool gsm_modem_find_name(const char *const *names, size_t count, const char *name, size_t *index) {
    for (size_t i = 0; i < count; i++) {
        if (!g_ascii_strcasecmp(names[i], name)) {
            *index = i;
            return true;
        }
    }
    return false;
}

/* 3GPP TS 27.007 section 10.1.20: <stat> of +CGREG, in the values the stack reports. */
static GSMMsRegistration gsm_modem_get_gprs_registration(GsmModem *s) {
    if (s->ms)
        return s->is_radio_on ? s->gprs_registration : GSM_MS_REGISTRATION_IDLE;
    return s->is_gprs_attached && gsm_modem_is_registered(s) ? GSM_MS_REGISTRATION_HOME : GSM_MS_REGISTRATION_IDLE;
}

static bool gsm_modem_is_gprs_attached(GsmModem *s) {
    GSMMsRegistration registration = gsm_modem_get_gprs_registration(s);

    return registration == GSM_MS_REGISTRATION_HOME || registration == GSM_MS_REGISTRATION_ROAMING;
}

/* 3GPP TS 27.007 section 10.1.20: <n> 2 adds the LAC and cell identity while the mobile is attached. */
static void gsm_modem_append_gprs_registration(GsmModem *s, GString *text, uint8_t mode) {
    uint32_t location = gsm_modem_is_gprs_attached(s) ? gsm_modem_get_location(s) : 0;

    g_string_append_printf(text, "%u", gsm_modem_get_gprs_registration(s));
    if (mode == GSM_CGREG_LOCATION && location)
        g_string_append_printf(text, ",\"%04X\",\"%04X\"", location >> 16, location & 0xFFFF);
}

/*
 * 3GPP TS 27.007 section 10.1.20: the channels with <n> 1 hear about a change of the registration, those with <n> 2
 * also about a change of the location.
 */
void gsm_modem_report_gprs_registration(GsmModem *s) {
    GSMMsRegistration registration = gsm_modem_get_gprs_registration(s);
    uint32_t location = gsm_modem_is_gprs_attached(s) ? gsm_modem_get_location(s) : 0;
    bool is_registration_changed = registration != s->reported_gprs_registration;
    bool is_location_changed = location != s->reported_gprs_location;

    s->reported_gprs_registration = registration;
    s->reported_gprs_location = location;
    for (size_t i = 0; i < ARRAY_SIZE(s->channels); i++) {
        uint8_t mode = s->channels[i].cgreg;
        bool is_reported = is_registration_changed || (mode == GSM_CGREG_LOCATION && is_location_changed);
        if (!mode || !is_reported || !gsm_modem_is_at_channel(s, i))
            continue;
        g_autoptr(GString) urc = g_string_new("+CGREG: ");
        gsm_modem_append_gprs_registration(s, urc, mode);
        at_server_send_urc(&s->channels[i].at, urc->str);
    }
}

/*
 * 3GPP TS 27.007 section 10.1.1 and R75 AT^SGDCONT: a <cid> alone undefines the context; R75 AT^SGDCONT has no
 * compression and reports 0 for it.
 */
AtResult coroutine_fn gsm_modem_handle_pdp_context(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response,
    size_t first_cid
) {
    GsmModem *s = channel->modem;
    bool is_siemens = first_cid < GSM_CGDCONT_FIRST_CID;
    long d_comp_max = is_siemens ? 0 : GSM_CGDCONT_D_COMP_MAX;
    long h_comp_max = is_siemens ? 0 : GSM_CGDCONT_H_COMP_MAX;
    AtArgs args;
    long cid, d_comp, h_comp;
    size_t type;

    switch (command->form) {
        case AT_FORM_TEST:
            for (size_t i = 0; i < ARRAY_SIZE(gsm_pdp_type_names); i++) {
                g_string_append_printf(response, "%s: (%zu-%d),\"%s\",,,(0-%ld),(0-%ld)\r\n", command->name, first_cid,
                    GSM_MODEM_PDP_CONTEXTS - 1, gsm_pdp_type_names[i], d_comp_max, h_comp_max);
            }
            return at_ok();
        case AT_FORM_READ:
            for (size_t i = first_cid; i < GSM_MODEM_PDP_CONTEXTS; i++) {
                const GsmModemPdpContext *context = &s->pdp_contexts[i];
                if (context->is_defined)
                    g_string_append_printf(response, "%s: %zu,\"%s\",\"%s\",\"%s\",%u,%u\r\n", command->name, i,
                        gsm_pdp_type_names[context->type], context->apn, context->address, context->data_compression,
                        context->header_compression);
            }
            return at_ok();
        default:
            break;
    }

    if (!at_args_parse(&args, command->args) ||
        !at_args_get_number(&args, 0, first_cid, GSM_MODEM_PDP_CONTEXTS - 1, &cid))
        return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
    GsmModemPdpContext *context = &s->pdp_contexts[cid];
    if (!at_args_has(&args, 1)) {
        context->is_defined = false;
        return at_ok();
    }
    const char *apn = at_args_get_string(&args, 2) ?: "";
    const char *address = at_args_get_string(&args, 3) ?: "";
    if (!gsm_modem_find_name(gsm_pdp_type_names, ARRAY_SIZE(gsm_pdp_type_names), at_args_get_string(&args, 1), &type) ||
        strlen(apn) > GSM_MODEM_APN_MAX || strlen(address) > GSM_MODEM_PDP_ADDRESS_MAX ||
        !at_args_get_optional_number(&args, 4, 0, 0, d_comp_max, &d_comp) ||
        !at_args_get_optional_number(&args, 5, 0, 0, h_comp_max, &h_comp))
        return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);

    context->type = type;
    pstrcpy(context->apn, sizeof(context->apn), apn);
    pstrcpy(context->address, sizeof(context->address), address);
    context->data_compression = d_comp;
    context->header_compression = h_comp;
    context->is_defined = true;
    return at_ok();
}

static AtResult coroutine_fn gsm_handle_cgdcont(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    return gsm_modem_handle_pdp_context(channel, command, response, GSM_CGDCONT_FIRST_CID);
}

/* 3GPP TS 27.007 sections 10.1.4 and 10.1.5: a <cid> alone undefines the profile; omitted classes are 0, subscribed. */
static AtResult coroutine_fn gsm_handle_qos(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *response,
    bool is_requested
) {
    GsmModem *s = channel->modem;
    long values[GSM_MODEM_QOS_PARAMETERS];
    AtArgs args;
    long cid;

    switch (command->form) {
        case AT_FORM_TEST:
            for (size_t i = 0; i < ARRAY_SIZE(gsm_pdp_type_names); i++) {
                g_string_append_printf(response, "%s: \"%s\",(0-3),(0-4),(0-5),(0-9),(0-18,31)\r\n", command->name,
                    gsm_pdp_type_names[i]);
            }
            return at_ok();
        case AT_FORM_READ:
            for (size_t i = GSM_CGDCONT_FIRST_CID; i < GSM_MODEM_PDP_CONTEXTS; i++) {
                const GsmModemPdpContext *context = &s->pdp_contexts[i];
                bool is_defined = is_requested ? context->is_qos_requested_defined : context->is_qos_min_defined;
                const uint8_t *qos = is_requested ? context->qos_requested : context->qos_min;
                if (is_defined)
                    g_string_append_printf(response, "%s: %zu,%u,%u,%u,%u,%u\r\n", command->name, i, qos[0], qos[1],
                        qos[2], qos[3], qos[4]);
            }
            return at_ok();
        default:
            break;
    }

    if (!at_args_parse(&args, command->args) ||
        !at_args_get_number(&args, 0, GSM_CGDCONT_FIRST_CID, GSM_MODEM_PDP_CONTEXTS - 1, &cid))
        return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
    for (size_t i = 0; i < ARRAY_SIZE(values); i++) {
        if (!at_args_get_optional_number(&args, i + 1, 0, 0, gsm_qos_maximums[i], &values[i]))
            return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
    }
    if (values[GSM_QOS_MEAN] > GSM_QOS_MEAN_CLASS_MAX && values[GSM_QOS_MEAN] != GSM_QOS_MEAN_BEST_EFFORT)
        return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);

    GsmModemPdpContext *context = &s->pdp_contexts[cid];
    bool is_defined = args.count > 1;
    uint8_t *qos = is_requested ? context->qos_requested : context->qos_min;
    for (size_t i = 0; i < ARRAY_SIZE(values); i++)
        qos[i] = values[i];
    if (is_requested) {
        context->is_qos_requested_defined = is_defined;
    } else {
        context->is_qos_min_defined = is_defined;
    }
    return at_ok();
}

static AtResult coroutine_fn gsm_handle_cgqmin(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    return gsm_handle_qos(channel, command, response, false);
}

static AtResult coroutine_fn gsm_handle_cgqreq(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    return gsm_handle_qos(channel, command, response, true);
}

void gsm_modem_gprs_handle_registration(void *opaque, GSMMsRegistration state) {
    GsmModem *s = opaque;

    s->gprs_registration = state;
    gsm_modem_report_gprs_registration(s);
    gsm_modem_waiters_wake(&s->gprs_waiters);
}

/* A PPP link ends when the network deactivates its context. */
void gsm_modem_gprs_handle_pdp_context(
    void *opaque,
    uint8_t nsapi,
    bool is_active,
    const uint8_t address[GSM_MS_IPV4_BYTES],
    const uint8_t dns[GSM_MS_DNS_SERVERS][GSM_MS_IPV4_BYTES]
) {
    GsmModem *s = opaque;
    size_t cid = nsapi - GSM_CID_NSAPI_OFFSET;

    if (cid >= GSM_MODEM_PDP_CONTEXTS)
        return;
    GsmModemPdpContext *context = &s->pdp_contexts[cid];
    bool was_active = context->is_active;
    context->is_active = is_active;
    context->is_activating = false;
    context->is_deactivating = false;
    memcpy(context->active_address, address, GSM_MS_IPV4_BYTES);
    memcpy(context->active_dns, dns, sizeof(context->active_dns));
    gsm_modem_waiters_wake(&s->gprs_waiters);
    if (was_active && !is_active && s->ppp_channel && cid == s->ppp_cid)
        ppp_server_close(&s->ppp);
}

void gsm_modem_gprs_handle_packet(void *opaque, uint8_t nsapi, const uint8_t *packet, size_t length) {
    GsmModem *s = opaque;

    if (s->ppp_channel && nsapi == s->ppp_cid + GSM_CID_NSAPI_OFFSET)
        ppp_server_send_packet(&s->ppp, packet, length);
}

/* 24.008 4.7.3: the attach of the stack ends registered, rejected or given up. */
static AtResult coroutine_fn gsm_modem_attach_gprs(GsmModem *s) {
    if (!gsm_ms_gprs_attach(s->ms))
        return at_cme_error(AT_CME_NO_NETWORK_SERVICE);
    while (!gsm_modem_is_gprs_attached(s)) {
        gsm_modem_waiters_wait(&s->gprs_waiters);
        GSMMsRegistration registration = gsm_modem_get_gprs_registration(s);
        if (registration == GSM_MS_REGISTRATION_DENIED || registration == GSM_MS_REGISTRATION_IDLE)
            return at_cme_error(AT_CME_NO_NETWORK_SERVICE);
    }
    return at_ok();
}

/* 24.008 4.7.4.1: the detach ends when the network accepts it or the stack gives up. */
static AtResult coroutine_fn gsm_modem_detach_gprs(GsmModem *s) {
    if (!gsm_ms_gprs_detach(s->ms))
        return at_ok();
    while (gsm_modem_get_gprs_registration(s) != GSM_MS_REGISTRATION_IDLE)
        gsm_modem_waiters_wait(&s->gprs_waiters);
    return at_ok();
}

/* 3GPP TS 27.007 section 10.1.9: without a network the ME attaches while it is registered. */
static AtResult coroutine_fn gsm_handle_cgatt(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    GsmModem *s = channel->modem;
    AtArgs args;
    long state;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CGATT: (0,1)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "+CGATT: %d\r\n", gsm_modem_is_gprs_attached(s));
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args) || !at_args_get_optional_number(&args, 0, 0, 0, 1, &state))
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            if (state && !gsm_modem_is_registered(s))
                return at_cme_error(AT_CME_NO_NETWORK_SERVICE);
            if (s->ms && state)
                return gsm_modem_attach_gprs(s);
            if (s->ms)
                return gsm_modem_detach_gprs(s);
            if (s->is_gprs_attached == state)
                return at_ok();
            s->is_gprs_attached = state;
            gsm_modem_report_gprs_registration(s);
            return at_ok();
    }
}

/* The NSAPI of a context being deactivated is taken until the network confirms it. */
static void coroutine_fn gsm_modem_wait_deactivation(GsmModem *s, GsmModemPdpContext *context) {
    while (context->is_deactivating)
        gsm_modem_waiters_wait(&s->gprs_waiters);
}

/* A command that finds the context being activated waits for the same activation. */
static bool coroutine_fn gsm_modem_start_activation(GsmModem *s, size_t cid, const char *user, const char *password) {
    GsmModemPdpContext *context = &s->pdp_contexts[cid];

    if (!context->is_activating) {
        if (!gsm_ms_pdp_activate(s->ms, cid + GSM_CID_NSAPI_OFFSET, context->apn, user, password))
            return false;
        context->is_activating = true;
    }
    while (context->is_activating)
        gsm_modem_waiters_wait(&s->gprs_waiters);
    return true;
}

/* 3GPP TS 27.007 section 10.1.10: an activation attaches first if needed, then waits for the network. */
static AtResult coroutine_fn gsm_modem_activate_context(GsmModem *s, size_t cid) {
    GsmModemPdpContext *context = &s->pdp_contexts[cid];

    gsm_modem_wait_deactivation(s, context);
    if (context->is_active)
        return at_ok();
    if (!gsm_modem_is_gprs_attached(s)) {
        AtResult result = gsm_modem_attach_gprs(s);
        if (result.code != AT_RESULT_OK)
            return result;
    }
    if (context->type != GSM_MODEM_PDP_IP)
        return at_cme_error(AT_CME_OPERATION_NOT_ALLOWED);
    if (!gsm_modem_start_activation(s, cid, "", ""))
        return at_cme_error(AT_CME_OPERATION_NOT_ALLOWED);
    return context->is_active ? at_ok() : at_cme_error(AT_CME_NO_NETWORK_SERVICE);
}

/* 3GPP TS 27.007 section 10.1.10: a deactivation waits for the network to confirm it. */
static AtResult coroutine_fn gsm_modem_deactivate_context(GsmModem *s, size_t cid) {
    GsmModemPdpContext *context = &s->pdp_contexts[cid];

    if (!context->is_active)
        return at_ok();
    if (!context->is_deactivating) {
        gsm_ms_pdp_deactivate(s->ms, cid + GSM_CID_NSAPI_OFFSET);
        context->is_deactivating = true;
    }
    gsm_modem_wait_deactivation(s, context);
    return at_ok();
}

/* 3GPP TS 27.007 section 10.1.10: without <cid> the command acts on every defined context. */
static AtResult coroutine_fn gsm_handle_cgact(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    GsmModem *s = channel->modem;
    AtArgs args;
    long state;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CGACT: (0,1)\r\n");
            return at_ok();
        case AT_FORM_READ:
            for (size_t i = GSM_CGDCONT_FIRST_CID; i < GSM_MODEM_PDP_CONTEXTS; i++) {
                if (s->pdp_contexts[i].is_defined)
                    g_string_append_printf(response, "+CGACT: %zu,%u\r\n", i, s->pdp_contexts[i].is_active);
            }
            return at_ok();
        default:
            break;
    }
    if (!at_args_parse(&args, command->args) || !at_args_get_optional_number(&args, 0, 0, 0, 1, &state))
        return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
    if (!s->ms)
        return state ? at_cme_error(AT_CME_NO_NETWORK_SERVICE) : at_ok();
    for (size_t i = 1; at_args_has(&args, i); i++) {
        long selected;
        if (!at_args_get_number(&args, i, GSM_CGDCONT_FIRST_CID, GSM_MODEM_PDP_CONTEXTS - 1, &selected))
            return at_cme_error(AT_CME_INVALID_INDEX);
    }
    for (size_t cid = GSM_CGDCONT_FIRST_CID; cid < GSM_MODEM_PDP_CONTEXTS; cid++) {
        bool is_selected = !at_args_has(&args, 1);
        for (size_t i = 1; at_args_has(&args, i); i++) {
            long selected;
            at_args_get_number(&args, i, GSM_CGDCONT_FIRST_CID, GSM_MODEM_PDP_CONTEXTS - 1, &selected);
            is_selected |= (size_t) selected == cid;
        }
        if (!is_selected || !s->pdp_contexts[cid].is_defined)
            continue;
        AtResult result = state ? gsm_modem_activate_context(s, cid) : gsm_modem_deactivate_context(s, cid);
        if (result.code != AT_RESULT_OK)
            return result;
    }
    return at_ok();
}

/* 3GPP TS 27.007 section 10.1.14: the address of each defined context, the one the network gave when active. */
static AtResult coroutine_fn gsm_handle_cgpaddr(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    GsmModem *s = channel->modem;

    if (command->form == AT_FORM_TEST) {
        g_string_append_printf(response, "+CGPADDR: (%d-%d)\r\n", GSM_CGDCONT_FIRST_CID, GSM_MODEM_PDP_CONTEXTS - 1);
        return at_ok();
    }
    for (size_t cid = GSM_CGDCONT_FIRST_CID; cid < GSM_MODEM_PDP_CONTEXTS; cid++) {
        const GsmModemPdpContext *context = &s->pdp_contexts[cid];
        const uint8_t *address = context->active_address;
        if (!context->is_defined)
            continue;
        if (context->is_active) {
            g_string_append_printf(response, "+CGPADDR: %zu,\"%u.%u.%u.%u\"\r\n", cid, address[0], address[1],
                address[2], address[3]);
        } else {
            g_string_append_printf(response, "+CGPADDR: %zu,\"%s\"\r\n", cid, context->address);
        }
    }
    return at_ok();
}

/* ITU-T V.250 section 5.7.1: leaving the online data state reports NO CARRIER on the channel of the call. */
static void gsm_modem_end_ppp(GsmModem *s) {
    GsmModemChannel *channel = s->ppp_channel;

    s->ppp_channel = NULL;
    s->is_online_command = false;
    at_server_send_urc(&channel->at, "NO CARRIER");
}

void gsm_modem_gprs_reset(GsmModem *s) {
    if (s->ppp_channel) {
        ppp_server_stop(&s->ppp);
        gsm_modem_end_ppp(s);
    }
    s->gprs_registration = GSM_MS_REGISTRATION_IDLE;
    for (size_t cid = 0; cid < GSM_MODEM_PDP_CONTEXTS; cid++) {
        s->pdp_contexts[cid].is_active = false;
        s->pdp_contexts[cid].is_activating = false;
        s->pdp_contexts[cid].is_deactivating = false;
    }
    gsm_modem_report_gprs_registration(s);
    gsm_modem_waiters_wake(&s->gprs_waiters);
}

/* ITU-T V.250 section 3.1.2: data from the network may be discarded in the online command state. */
static void gsm_modem_ppp_transmit(void *opaque, const uint8_t *data, size_t size) {
    GsmModem *s = opaque;

    if (s->is_online_command)
        return;
    gsm_modem_send(s, s->ppp_channel->dlci, data, size);
}

typedef struct GsmModemPppLogin GsmModemPppLogin;

struct GsmModemPppLogin {
    GsmModem *s;
    char user[PPP_CREDENTIAL_MAX + 1];
    char password[PPP_CREDENTIAL_MAX + 1];
};

/* 3GPP TS 27.007 section 10.2.1.1: the context is activated with the credentials the TE gave in PAP. */
static void coroutine_fn gsm_modem_run_ppp_login(void *opaque) {
    g_autofree GsmModemPppLogin *login = opaque;
    GsmModem *s = login->s;
    size_t cid = s->ppp_cid;
    GsmModemPdpContext *context = &s->pdp_contexts[cid];

    if (!context->is_active && !gsm_modem_start_activation(s, cid, login->user, login->password)) {
        ppp_server_close(&s->ppp);
        return;
    }
    if (!s->ppp_channel || cid != s->ppp_cid)
        return;
    if (!context->is_active) {
        ppp_server_close(&s->ppp);
        return;
    }
    ppp_server_set_network(&s->ppp, context->active_address, context->active_dns);
}

static void gsm_modem_ppp_open_network(void *opaque, const char *user, const char *password) {
    GsmModemPppLogin *login = g_new(GsmModemPppLogin, 1);

    login->s = opaque;
    pstrcpy(login->user, sizeof(login->user), user);
    pstrcpy(login->password, sizeof(login->password), password);
    qemu_coroutine_enter(qemu_coroutine_create(gsm_modem_run_ppp_login, login));
}

static void gsm_modem_ppp_receive_packet(void *opaque, const uint8_t *packet, size_t length) {
    GsmModem *s = opaque;

    gsm_ms_gprs_send(s->ms, s->ppp_cid + GSM_CID_NSAPI_OFFSET, packet, length);
}

static void gsm_modem_ppp_release_context(GsmModem *s) {
    GsmModemPdpContext *context = &s->pdp_contexts[s->ppp_cid];

    if (!s->ms || context->is_deactivating || !(context->is_active || context->is_activating))
        return;
    gsm_ms_pdp_deactivate(s->ms, s->ppp_cid + GSM_CID_NSAPI_OFFSET);
    context->is_deactivating = true;
}

static void gsm_modem_ppp_closed(void *opaque) {
    GsmModem *s = opaque;

    gsm_modem_ppp_release_context(s);
    gsm_modem_end_ppp(s);
}

static const PppServerOps gsm_modem_ppp_ops = {
    .transmit = gsm_modem_ppp_transmit,
    .open_network = gsm_modem_ppp_open_network,
    .receive_packet = gsm_modem_ppp_receive_packet,
    .closed = gsm_modem_ppp_closed,
};

/*
 * 3GPP TS 27.007 sections 10.1.12 and 10.2.1.1: the TE enters the online data state on the channel and runs PPP;
 * the context is activated once the TE asks IPCP for its address. A <cid> without a definition is an IP context
 * with the APN the network chooses.
 */
static AtResult coroutine_fn gsm_modem_start_ppp(GsmModemChannel *channel, size_t cid) {
    GsmModem *s = channel->modem;
    GsmModemPdpContext *context = &s->pdp_contexts[cid];

    if (!s->ms)
        return (AtResult) { AT_RESULT_NO_CARRIER, 0 };
    if (s->ppp_channel)
        return at_cme_error(AT_CME_OPERATION_NOT_ALLOWED);
    gsm_modem_wait_deactivation(s, context);
    if (!context->is_defined)
        *context = (GsmModemPdpContext) { .is_defined = true, .type = GSM_MODEM_PDP_IP };
    if (context->type != GSM_MODEM_PDP_IP)
        return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
    if (!gsm_modem_is_gprs_attached(s)) {
        AtResult result = gsm_modem_attach_gprs(s);
        if (result.code != AT_RESULT_OK)
            return result;
    }
    if (s->ppp_channel)
        return at_cme_error(AT_CME_OPERATION_NOT_ALLOWED);
    s->ppp_channel = channel;
    s->ppp_cid = cid;
    s->escape_count = 0;
    ppp_server_start(&s->ppp);
    return (AtResult) { AT_RESULT_CONNECT, 0 };
}

/*
 * 3GPP TS 27.007 section 10.2.1.1: D*99[*[<called_address>][*[<L2P>][*[<cid>]]]]# requests packet data; the model
 * places no circuit switched call, so any other number gets NO CARRIER. ITU-T V.250 section 6.3.1: the T and P
 * modifiers may precede the number.
 */
AtResult coroutine_fn gsm_modem_gprs_handle_dial(
    GsmModemChannel *channel,
    const AtCommand *command,
    GString *_response
) {
    const char *dial = command->args + strspn(command->args, "TtPp ");
    size_t length = strlen(dial);
    size_t prefix_length = strlen(GSM_GPRS_DIAL_PREFIX);

    if (!g_str_has_prefix(dial, GSM_GPRS_DIAL_PREFIX) || length <= prefix_length || dial[length - 1] != '#')
        return (AtResult) { AT_RESULT_NO_CARRIER, 0 };
    g_autofree char *fields_text = g_strndup(&dial[prefix_length], length - prefix_length - 1);
    g_auto(GStrv) fields = g_strsplit(fields_text, "*", -1);
    size_t count = g_strv_length(fields);
    if (count > GSM_GPRS_DIAL_FIELDS || (count > 0 && fields[0][0]))
        return at_cme_error(AT_CME_INVALID_CHARACTERS_IN_DIAL_STRING);
    const char *l2p = count > 2 ? fields[2] : "";
    if (*l2p && strcmp(l2p, GSM_GPRS_L2P_PPP) && g_ascii_strcasecmp(l2p, "PPP"))
        return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
    uint64_t cid = GSM_CGDCONT_FIRST_CID;
    bool has_cid = count > 3 && fields[3][0];
    if (has_cid && (qemu_strtou64(fields[3], NULL, 10, &cid) || cid < GSM_CGDCONT_FIRST_CID ||
        cid >= GSM_MODEM_PDP_CONTEXTS)) {
        return at_cme_error(AT_CME_INVALID_INDEX);
    }
    return gsm_modem_start_ppp(channel, cid);
}

/* ITU-T V.250 section 6.3.7: O returns from the online command state to the data call. */
AtResult coroutine_fn gsm_modem_gprs_handle_online(
    GsmModemChannel *channel,
    const AtCommand *_command,
    GString *_response
) {
    GsmModem *s = channel->modem;

    if (s->ppp_channel != channel || !s->is_online_command)
        return (AtResult) { AT_RESULT_NO_CARRIER, 0 };
    s->is_online_command = false;
    s->escape_count = 0;
    return (AtResult) { AT_RESULT_CONNECT, 0 };
}

/* ITU-T V.250 section 6.3.6: H in the online command state clears the data call. */
AtResult coroutine_fn gsm_modem_gprs_handle_hook(
    GsmModemChannel *channel,
    const AtCommand *_command,
    GString *_response
) {
    GsmModem *s = channel->modem;

    if (s->ppp_channel == channel)
        gsm_modem_gprs_hang_up(s);
    return at_ok();
}

/* 3GPP TS 27.007 section 10.1.12: +CGDATA="PPP",<cid> enters the data state like D*99***<cid>#. */
static AtResult coroutine_fn gsm_handle_cgdata(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    AtArgs args;
    long cid;

    if (command->form == AT_FORM_TEST) {
        g_string_append(response, "+CGDATA: (\"PPP\")\r\n");
        return at_ok();
    }
    if (command->form != AT_FORM_SET || !at_args_parse(&args, command->args))
        return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
    const char *l2p = at_args_has(&args, 0) ? at_args_get_string(&args, 0) : "PPP";
    if (!l2p || g_ascii_strcasecmp(l2p, "PPP"))
        return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
    if (!at_args_get_optional_number(&args, 1, GSM_CGDCONT_FIRST_CID, GSM_CGDCONT_FIRST_CID,
        GSM_MODEM_PDP_CONTEXTS - 1, &cid)) {
        return at_cme_error(AT_CME_INVALID_INDEX);
    }
    return gsm_modem_start_ppp(channel, cid);
}

/* 3GPP TS 27.010 section 5.8.2: closing the multiplexer ends the data call on its channel. */
void gsm_modem_gprs_hang_up(GsmModem *s) {
    if (!s->ppp_channel)
        return;
    ppp_server_stop(&s->ppp);
    s->ppp_channel = NULL;
    s->is_online_command = false;
    gsm_modem_ppp_release_context(s);
}

/* ITU-T V.250 section 6.2.9 and Table 1: a call the TE clears with DTR ends with NO CARRIER. */
void gsm_modem_gprs_end_call(GsmModem *s) {
    if (!s->ppp_channel)
        return;
    ppp_server_stop(&s->ppp);
    gsm_modem_ppp_release_context(s);
    gsm_modem_end_ppp(s);
}

void gsm_modem_gprs_init(GsmModem *s) {
    ppp_server_init(&s->ppp, &gsm_modem_ppp_ops, s);
}

void gsm_modem_gprs_finalize(GsmModem *s) {
    ppp_server_finalize(&s->ppp);
}

/* 3GPP TS 27.007 section 10.1.16: without the network no activation request waits for an answer. */
static AtResult coroutine_fn gsm_handle_cgans(GsmModemChannel *_channel, const AtCommand *command, GString *response) {
    if (command->form != AT_FORM_TEST)
        return at_cme_error(AT_CME_OPERATION_NOT_ALLOWED);
    g_string_append(response, "+CGANS: (0,1),(\"PPP\")\r\n");
    return at_ok();
}

static AtResult coroutine_fn gsm_handle_cgclass(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    GsmModem *s = channel->modem;
    AtArgs args;
    size_t gprs_class;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CGCLASS: (\"B\",\"CG\",\"CC\")\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "+CGCLASS: \"%s\"\r\n", gsm_gprs_class_names[s->gprs_class]);
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args) || !at_args_has(&args, 0) || !gsm_modem_find_name(
                gsm_gprs_class_names, ARRAY_SIZE(gsm_gprs_class_names), at_args_get_string(&args, 0), &gprs_class))
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            s->gprs_class = gprs_class;
            return at_ok();
    }
}

/* 3GPP TS 27.007 section 10.1.19: the TA keeps <mode> and <bfr>; no GPRS event happens without the network. */
static AtResult coroutine_fn gsm_handle_cgerep(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    AtArgs args;
    long mode, buffering;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CGEREP: (0-2),(0,1)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "+CGEREP: %u,%u\r\n", channel->cgerep[0], channel->cgerep[1]);
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args) ||
                !at_args_get_optional_number(&args, 0, 0, 0, GSM_CGEREP_MODE_MAX, &mode) ||
                !at_args_get_optional_number(&args, 1, 0, 0, 1, &buffering))
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            channel->cgerep[0] = mode;
            channel->cgerep[1] = buffering;
            return at_ok();
    }
}

static AtResult coroutine_fn gsm_handle_cgreg(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    AtArgs args;
    long mode;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CGREG: (0-2)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "+CGREG: %u,", channel->cgreg);
            gsm_modem_append_gprs_registration(channel->modem, response, channel->cgreg);
            g_string_append(response, "\r\n");
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args) ||
                !at_args_get_optional_number(&args, 0, 0, 0, GSM_CGREG_MAX, &mode))
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            channel->cgreg = mode;
            return at_ok();
    }
}

static AtResult coroutine_fn gsm_handle_cgsms(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    GsmModem *s = channel->modem;
    AtArgs args;
    long service;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CGSMS: (0-3)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "+CGSMS: %u\r\n", s->mo_sms_service);
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args) ||
                !at_args_get_optional_number(&args, 0, s->mo_sms_service, 0, GSM_CGSMS_MAX, &service))
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            s->mo_sms_service = service;
            return at_ok();
    }
}

const GsmModemCommand gsm_modem_gprs_commands[] = {
    { "+CGDCONT", gsm_handle_cgdcont },
    { "+CGQMIN", gsm_handle_cgqmin },
    { "+CGQREQ", gsm_handle_cgqreq },
    { "+CGATT", gsm_handle_cgatt },
    { "+CGACT", gsm_handle_cgact },
    { "+CGPADDR", gsm_handle_cgpaddr },
    { "+CGDATA", gsm_handle_cgdata },
    { "+CGANS", gsm_handle_cgans },
    { "+CGCLASS", gsm_handle_cgclass },
    { "+CGEREP", gsm_handle_cgerep },
    { "+CGREG", gsm_handle_cgreg },
    { "+CGSMS", gsm_handle_cgsms },
};

const size_t gsm_modem_gprs_commands_count = ARRAY_SIZE(gsm_modem_gprs_commands);
