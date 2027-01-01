/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/bts/bts.h"

#define GSM48_MM_CAUSE_SERVICE_OPTION_NOT_SUPPORTED 0x20
#define GSM48_MM_CAUSE_MESSAGE_TYPE_UNKNOWN 0x61

/* 3GPP TS 24.008 9.2.13 and 9.2.14: a cell with a reject cause refuses every location update with it. */
static void gsm_bts_mm_handle_location_update(GSMBtsConnection *connection) {
    const GSMBts *bts = connection->bts;

    if (bts->lu_reject_cause) {
        uint8_t reject[] = { GSM48_PD_MM, GSM48_MT_MM_LOCATION_UPDATING_REJECT, bts->lu_reject_cause };
        gsm_bts_rr_send(connection, reject, sizeof(reject));
    } else {
        uint8_t accept[GSM48_L3_HEADER_BYTES + GSM48_LAI_BYTES] = {
            GSM48_PD_MM, GSM48_MT_MM_LOCATION_UPDATING_ACCEPT
        };
        memcpy(&accept[GSM48_L3_HEADER_BYTES], bts->lai, GSM48_LAI_BYTES);
        gsm_bts_rr_send(connection, accept, sizeof(accept));
    }
    gsm_bts_rr_release(connection);
}

/* 24.008 8.4: a message type the network does not know gets MM STATUS. */
void gsm_bts_mm_handle_message(GSMBtsConnection *connection, const uint8_t *message) {
    static const uint8_t reject[] = {
        GSM48_PD_MM, GSM48_MT_MM_CM_SERVICE_REJECT, GSM48_MM_CAUSE_SERVICE_OPTION_NOT_SUPPORTED
    };
    static const uint8_t status[] = { GSM48_PD_MM, GSM48_MT_MM_STATUS, GSM48_MM_CAUSE_MESSAGE_TYPE_UNKNOWN };

    switch (message[GSM48_MESSAGE_TYPE_OFFSET] & GSM48_MT_MASK) {
        case GSM48_MT_MM_LOCATION_UPDATING_REQUEST:
            gsm_bts_mm_handle_location_update(connection);
            break;
        case GSM48_MT_MM_CM_SERVICE_REQUEST:
            gsm_bts_rr_send(connection, reject, sizeof(reject));
            gsm_bts_rr_release(connection);
            break;
        case GSM48_MT_MM_IMSI_DETACH_INDICATION:
            gsm_bts_rr_release(connection);
            break;
        case GSM48_MT_MM_STATUS:
            break;
        default:
            gsm_bts_rr_send(connection, status, sizeof(status));
            break;
    }
}

/* 24.008 8.1: an initial message the network cannot handle releases the RR connection. */
void gsm_bts_mm_handle_initial(GSMBtsConnection *connection, const uint8_t *message, size_t length) {
    if (length < GSM48_L3_HEADER_BYTES || message[0] != GSM48_PD_MM) {
        gsm_bts_rr_release(connection);
        return;
    }
    switch (message[GSM48_MESSAGE_TYPE_OFFSET] & GSM48_MT_MASK) {
        case GSM48_MT_MM_LOCATION_UPDATING_REQUEST:
        case GSM48_MT_MM_CM_SERVICE_REQUEST:
        case GSM48_MT_MM_IMSI_DETACH_INDICATION:
            gsm_bts_mm_handle_message(connection, message);
            break;
        default:
            gsm_bts_rr_release(connection);
            break;
    }
}
