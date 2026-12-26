/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/cutils.h"

#include "gsm-modem.h"

/* 3GPP TS 27.007 section 10.1.1: +CGDCONT reaches the contexts after the Siemens default context 0. */
#define GSM_CGDCONT_FIRST_CID 1
#define GSM_CGDCONT_D_COMP_MAX 2
#define GSM_CGDCONT_H_COMP_MAX 3
/* 3GPP TS 27.007 section 10.1.19: <mode> 0 to 2 and <bfr> 0 to 1 of +CGEREP. */
#define GSM_CGEREP_MODE_MAX 2
/* 3GPP TS 27.007 section 10.1.20: <n> 2 adds the location to the +CGREG URC; the model has none to add. */
#define GSM_CGREG_MAX 2
/* 3GPP TS 27.007 section 10.1.21: <service> 0 to 3 of +CGSMS; 1 is circuit switched. */
#define GSM_CGSMS_MAX 3

/* 3GPP TS 27.007 section 10.1.20: <stat> of +CGREG. */
enum GsmGprsRegistration {
    GSM_GPRS_NOT_REGISTERED = 0,
    GSM_GPRS_REGISTERED_HOME = 1,
};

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

static enum GsmGprsRegistration gsm_modem_get_gprs_registration(GsmModem *s) {
    return s->is_gprs_attached && gsm_modem_is_registered(s) ? GSM_GPRS_REGISTERED_HOME : GSM_GPRS_NOT_REGISTERED;
}

/* 3GPP TS 27.007 section 10.1.20: the channels with <n> 1 or 2 hear about a change of the registration. */
static void gsm_modem_report_gprs_registration(GsmModem *s) {
    g_autofree char *urc = g_strdup_printf("+CGREG: %u", gsm_modem_get_gprs_registration(s));

    for (size_t i = 0; i < ARRAY_SIZE(s->channels); i++) {
        if (s->channels[i].cgreg && gsm_modem_is_at_channel(s, i))
            at_server_send_urc(&s->channels[i].at, urc);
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

/* 3GPP TS 27.007 section 10.1.9: the ME attaches while it is registered; the network is not modelled beyond that. */
static AtResult coroutine_fn gsm_handle_cgatt(GsmModemChannel *channel, const AtCommand *command, GString *response) {
    GsmModem *s = channel->modem;
    AtArgs args;
    long state;

    switch (command->form) {
        case AT_FORM_TEST:
            g_string_append(response, "+CGATT: (0,1)\r\n");
            return at_ok();
        case AT_FORM_READ:
            g_string_append_printf(response, "+CGATT: %d\r\n", s->is_gprs_attached && gsm_modem_is_registered(s));
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args) || !at_args_get_optional_number(&args, 0, 0, 0, 1, &state))
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            if (state && !gsm_modem_is_registered(s))
                return at_cme_error(AT_CME_NO_NETWORK_SERVICE);
            if (s->is_gprs_attached == state)
                return at_ok();
            s->is_gprs_attached = state;
            gsm_modem_report_gprs_registration(s);
            return at_ok();
    }
}

/* 3GPP TS 27.007 section 10.1.10: no context is ever active, since activation needs the network. */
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
                    g_string_append_printf(response, "+CGACT: %zu,0\r\n", i);
            }
            return at_ok();
        default:
            if (!at_args_parse(&args, command->args) || !at_args_get_optional_number(&args, 0, 0, 0, 1, &state))
                return at_cme_error(AT_CME_OPERATION_NOT_SUPPORTED);
            return state ? at_cme_error(AT_CME_NO_NETWORK_SERVICE) : at_ok();
    }
}

/* 3GPP TS 27.007 section 10.1.12: entering the data state activates a context. */
static AtResult coroutine_fn gsm_handle_cgdata(GsmModemChannel *_channel, const AtCommand *command, GString *response) {
    if (command->form != AT_FORM_TEST)
        return at_cme_error(AT_CME_NO_NETWORK_SERVICE);
    g_string_append(response, "+CGDATA: (\"PPP\")\r\n");
    return at_ok();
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
            g_string_append_printf(response, "+CGREG: %u,%u\r\n", channel->cgreg,
                gsm_modem_get_gprs_registration(channel->modem));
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
    { "+CGDATA", gsm_handle_cgdata },
    { "+CGANS", gsm_handle_cgans },
    { "+CGCLASS", gsm_handle_cgclass },
    { "+CGEREP", gsm_handle_cgerep },
    { "+CGREG", gsm_handle_cgreg },
    { "+CGSMS", gsm_handle_cgsms },
};

const size_t gsm_modem_gprs_commands_count = ARRAY_SIZE(gsm_modem_gprs_commands);
