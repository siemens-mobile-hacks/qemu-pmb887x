/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/ms/ms.h"

/* 24.011 8.2.5.4: the length octet of RP-Cause without a diagnostic field. */
#define RP_ERROR_CAUSE_LENGTH 1

/* 24.011 7.3.1.2: RP-DATA with no originator address, the service centre as destination and the TPDU. */
bool gsm_ms_sms_send(GSMMs *ms, const uint8_t *smsc, size_t smsc_length, const uint8_t *tpdu, size_t tpdu_length) {
    GSMMsSms *sms = &ms->sms;
    uint8_t rpdu[GSM_SMS_RPDU_MAX];
    size_t length = 0;

    if (!ms->is_started || GSM_SMS_RP_FIELDS + 1 + 1 + smsc_length + 1 + tpdu_length > sizeof(rpdu))
        return false;
    rpdu[length++] = GSM_RP_DATA_MS;
    rpdu[length++] = sms->rp_reference;
    rpdu[length++] = 0;
    rpdu[length++] = smsc_length;
    memcpy(&rpdu[length], smsc, smsc_length);
    length += smsc_length;
    rpdu[length++] = tpdu_length;
    memcpy(&rpdu[length], tpdu, tpdu_length);
    length += tpdu_length;

    if (!gsm_ms_cp_submit(ms, rpdu, length))
        return false;
    sms->rp_reference++;
    return true;
}

/* 24.011 7.3.3 and 7.3.4: RP-ACK or RP-ERROR with its cause, both optionally with the SMS-DELIVER-REPORT. */
void gsm_ms_sms_report(GSMMs *ms, uint8_t cause, const uint8_t *report, size_t report_length) {
    uint8_t rpdu[GSM_SMS_RPDU_MAX];
    size_t length = 0;

    if (GSM_SMS_RP_FIELDS + 1 + RP_ERROR_CAUSE_LENGTH + 2 + report_length > sizeof(rpdu))
        report_length = 0;
    rpdu[length++] = cause ? GSM_RP_ERROR_MS : GSM_RP_ACK_MS;
    rpdu[length++] = ms->sms.mt_reference;
    if (cause) {
        rpdu[length++] = RP_ERROR_CAUSE_LENGTH;
        rpdu[length++] = cause;
    }
    if (report_length) {
        rpdu[length++] = GSM_SMS_RP_USER_DATA_IEI;
        rpdu[length++] = report_length;
        memcpy(&rpdu[length], report, report_length);
        length += report_length;
    }
    gsm_ms_cp_answer(ms, rpdu, length);
}

/* 24.011 7.3.3 and 7.3.4: RP-ACK or RP-ERROR with the message reference of the RP-DATA answers it. */
void gsm_ms_rp_handle_answer(GSMMs *ms, const uint8_t *rpdu, size_t length) {
    uint8_t sent_reference = ms->sms.rp_reference - 1;
    uint8_t type = length >= GSM_SMS_RP_FIELDS ? rpdu[0] & GSM_SMS_RP_MTI_MASK : GSM_RP_ERROR_NETWORK;
    bool has_cause = length > GSM_SMS_RP_FIELDS + 1;

    if (length >= GSM_SMS_RP_FIELDS && rpdu[GSM_SMS_RP_REFERENCE] != sent_reference) {
        ms->ops->sms_sent(ms->opaque, GSM_RP_CAUSE_TEMPORARY_FAILURE);
        return;
    }
    if (type == GSM_RP_ACK_NETWORK) {
        ms->ops->sms_sent(ms->opaque, 0);
    } else if (has_cause) {
        ms->ops->sms_sent(ms->opaque, rpdu[GSM_SMS_RP_FIELDS + 1] & GSM_SMS_RP_CAUSE_VALUE_MASK);
    } else {
        ms->ops->sms_sent(ms->opaque, GSM_RP_CAUSE_TEMPORARY_FAILURE);
    }
}

/*
 * 24.011 7.3.1.1: RP-DATA to the mobile carries the service centre as originator, no destination and the TPDU. A
 * message without a reference cannot be answered; a malformed one gets RP-ERROR (8.2.5.4).
 */
bool gsm_ms_rp_handle_delivery(GSMMs *ms, const uint8_t *rpdu, size_t length) {
    size_t originator = GSM_SMS_RP_FIELDS;

    if (length < GSM_SMS_RP_FIELDS || (rpdu[0] & GSM_SMS_RP_MTI_MASK) != GSM_RP_DATA_NETWORK)
        return false;
    ms->sms.mt_reference = rpdu[GSM_SMS_RP_REFERENCE];
    bool is_address_valid = length > originator && rpdu[originator] >= GSM_SMS_RP_ADDRESS_MIN &&
        rpdu[originator] <= GSM_SMS_RP_ADDRESS_MAX;
    if (!is_address_valid || originator + 1 + rpdu[originator] >= length) {
        gsm_ms_sms_report(ms, GSM_RP_CAUSE_INVALID_MANDATORY_INFORMATION, NULL, 0);
        return true;
    }
    size_t destination = originator + 1 + rpdu[originator];
    size_t user_data = destination + 1 + rpdu[destination];
    if (user_data >= length || user_data + 1 + rpdu[user_data] > length) {
        gsm_ms_sms_report(ms, GSM_RP_CAUSE_INVALID_MANDATORY_INFORMATION, NULL, 0);
        return true;
    }

    ms->ops->sms_received(ms->opaque, &rpdu[originator + 1], rpdu[originator], &rpdu[user_data + 1],
        rpdu[user_data]);
    return true;
}
