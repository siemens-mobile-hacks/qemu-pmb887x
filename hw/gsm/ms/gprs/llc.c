/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "hw/gsm/gsm-llc.h"
#include "hw/gsm/ms/ms.h"

/* 44.064 6.2 and 6.3.5.2: the address octet and the UI frame control field. */
#define LLC_SAPI_MASK 0x0F
#define LLC_CR 0x40
#define LLC_UI_HEADER_BYTES 3
#define LLC_UI_MASK 0xE0
#define LLC_UI 0xC0
#define LLC_UI_NU_HIGH_SHIFT 6
#define LLC_UI_NU_LOW_SHIFT 2
#define LLC_UI_NU_LOW_MASK 0xFC
#define LLC_UI_PM 0x01
#define LLC_UI_E 0x02
#define LLC_NU_MASK 0x1FF
#define LLC_DUMMY_MIN 6
#define LLC_DUMMY_FILL 0x2B
/* 44.064 8.9.5: N201 is at least 140 octets. */
#define LLC_N201_MIN 140
/* 44.064 5.5: without protected mode the FCS covers the header and the first N202 octets. */
#define LLC_N202 4

/* 44.064 6.4.2.1: the U frame control field with the P/F bit, and the XID command. */
#define LLC_U_HEADER_BYTES 2
#define LLC_U_MASK 0xE0
#define LLC_U 0xE0
#define LLC_U_PF 0x10
#define LLC_U_COMMAND_MASK 0x0F
#define LLC_U_XID 0x0B

/* 44.064 6.4.1.6 Figure 11: the type and length octets of an XID parameter. */
#define LLC_XID_XL 0x80
#define LLC_XID_TYPE_SHIFT 2
#define LLC_XID_TYPE_MASK 0x1F
#define LLC_XID_SHORT_LENGTH_MASK 0x03
#define LLC_XID_LONG_HIGH_SHIFT 6
#define LLC_XID_LONG_LOW_SHIFT 2

/* 44.064 Table 6: the XID parameters the mobile treats itself; the others it accepts as offered. */
enum LlcXidType {
    LLC_XID_IOV_UI = 1,
    LLC_XID_IOV_I = 2,
    LLC_XID_N201_U = 5,
    LLC_XID_N201_I = 6,
    LLC_XID_LAYER3 = 11,
    LLC_XID_RESET = 12,
    LLC_XID_I_IOV_UI = 13,
    LLC_XID_I_IOV_UI_COUNT = 14,
    LLC_XID_MAC_IOV_UI = 15,
};

void gsm_ms_llc_reset(GSMMs *ms) {
    memset(&ms->llc, 0, sizeof(ms->llc));
    for (size_t sapi = 0; sapi < GSM_MS_LLC_SAPIS; sapi++)
        ms->llc.n201_u[sapi] = GSM_MS_LLC_N201_U;
}

static void gsm_ms_llc_put_fcs(uint8_t *frame, size_t covered) {
    uint32_t fcs = gsm_llc_fcs(frame, covered);

    for (size_t i = 0; i < GSM_LLC_FCS_BYTES; i++)
        frame[covered + i] = fcs >> (8 * i);
}

/*
 * 44.064 6.3.5.2 and 8.4.1: a UI frame in protected mode; the mobile sends its commands with C/R 0. With ciphering
 * on, the information field and the FCS of a cipherable frame are ciphered.
 */
bool gsm_ms_llc_send(GSMMs *ms, uint8_t sapi, const uint8_t *info, size_t length, bool is_cipherable) {
    uint8_t frame[LLC_UI_HEADER_BYTES + GSM_MS_LLC_N201_U + GSM_LLC_FCS_BYTES];
    uint32_t count = ms->llc.send_count[sapi];
    uint16_t nu = count & LLC_NU_MASK;
    bool is_ciphered = is_cipherable && ms->llc.algorithm != GSM_LLC_NO_CIPHERING;

    if (length > ms->llc.n201_u[sapi])
        return false;
    frame[0] = sapi;
    frame[1] = LLC_UI | (nu >> LLC_UI_NU_HIGH_SHIFT);
    frame[2] = ((nu << LLC_UI_NU_LOW_SHIFT) & LLC_UI_NU_LOW_MASK) | LLC_UI_PM | (is_ciphered ? LLC_UI_E : 0);
    memcpy(&frame[LLC_UI_HEADER_BYTES], info, length);
    gsm_ms_llc_put_fcs(frame, LLC_UI_HEADER_BYTES + length);
    if (is_ciphered) {
        gsm_llc_cipher_ui(ms->llc.algorithm, ms->subscriber.gprs_kc, ms->llc.iov_ui, sapi, count, false,
            &frame[LLC_UI_HEADER_BYTES], length + GSM_LLC_FCS_BYTES);
    }
    if (!gsm_ms_rlcmac_send(ms, frame, LLC_UI_HEADER_BYTES + length + GSM_LLC_FCS_BYTES))
        return false;
    ms->llc.send_count[sapi]++;
    return true;
}

static bool gsm_ms_llc_is_fcs_valid(const uint8_t *frame, size_t length, size_t covered) {
    uint32_t fcs = gsm_llc_fcs(frame, MIN(covered, length - GSM_LLC_FCS_BYTES));

    for (size_t i = 0; i < GSM_LLC_FCS_BYTES; i++) {
        if (frame[length - GSM_LLC_FCS_BYTES + i] != ((fcs >> (8 * i)) & 0xFF))
            return false;
    }
    return true;
}

/* 44.064 8.4.2: a UI frame goes to GMM and SM on SAPI 1 and to SNDCP on the data SAPIs. */
static void gsm_ms_llc_handle_ui(GSMMs *ms, const uint8_t *received, size_t length) {
    uint8_t frame[LLC_UI_HEADER_BYTES + GSM_MS_LLC_N201_U + GSM_LLC_FCS_BYTES];
    uint8_t sapi = received[0] & LLC_SAPI_MASK;
    uint16_t nu = ((received[1] << LLC_UI_NU_HIGH_SHIFT) | (received[2] >> LLC_UI_NU_LOW_SHIFT)) & LLC_NU_MASK;
    bool is_protected = received[2] & LLC_UI_PM;

    if (length > sizeof(frame))
        return;
    memcpy(frame, received, length);
    uint32_t last = ms->llc.receive_count[sapi];
    uint32_t count = gsm_llc_receive_count(last, nu);
    if (frame[2] & LLC_UI_E) {
        if (ms->llc.algorithm == GSM_LLC_NO_CIPHERING) {
            DEBUG_LOG(&ms->dbg, "LLC: ciphered UI frame on SAPI %u dropped, no ciphering\n", sapi);
            return;
        }
        gsm_llc_cipher_ui(ms->llc.algorithm, ms->subscriber.gprs_kc, ms->llc.iov_ui, sapi, count, true,
            &frame[LLC_UI_HEADER_BYTES], length - LLC_UI_HEADER_BYTES);
    }
    size_t covered = is_protected ? length : LLC_UI_HEADER_BYTES + LLC_N202;
    if (!gsm_ms_llc_is_fcs_valid(frame, length, covered)) {
        DEBUG_LOG(&ms->dbg, "LLC: UI frame N(U) %u on SAPI %u dropped, FCS\n", nu, sapi);
        return;
    }
    if ((int32_t) (count - last) > 0)
        ms->llc.receive_count[sapi] = count;

    const uint8_t *info = &frame[LLC_UI_HEADER_BYTES];
    size_t info_length = length - LLC_UI_HEADER_BYTES - GSM_LLC_FCS_BYTES;
    if (sapi == GSM_MS_LLC_SAPI_GMM) {
        gsm_ms_gmm_handle_message(ms, info, info_length);
    } else {
        gsm_ms_sndcp_handle_pdu(ms, sapi, info, info_length);
    }
}

/*
 * 44.064 8.5.3: the mobile answers an XID command with the parameters it accepts. Reset restarts the
 * unacknowledged counters, IOV-UI sets the ciphering input; neither goes uplink. N201-U and N201-I go down to the
 * longest frame the mobile takes (sense of negotiation down). Layer-3 parameters get an empty answer: SNDCP takes no
 * compression.
 */
static void gsm_ms_llc_handle_xid(GSMMs *ms, uint8_t sapi, const uint8_t *xid, size_t length) {
    uint8_t response[LLC_U_HEADER_BYTES + GSM_MS_LLC_N201_U + GSM_LLC_FCS_BYTES] = {
        LLC_CR | sapi, LLC_U | LLC_U_PF | LLC_U_XID
    };
    size_t response_length = LLC_U_HEADER_BYTES;

    if (length > GSM_MS_LLC_N201_U)
        return;
    for (size_t offset = 0; offset < length;) {
        bool is_long = xid[offset] & LLC_XID_XL;
        size_t header_length = is_long ? 2 : 1;
        if (offset + header_length > length)
            return;
        uint8_t type = (xid[offset] >> LLC_XID_TYPE_SHIFT) & LLC_XID_TYPE_MASK;
        size_t value_length = xid[offset] & LLC_XID_SHORT_LENGTH_MASK;
        if (is_long)
            value_length = (value_length << LLC_XID_LONG_HIGH_SHIFT) | (xid[offset + 1] >> LLC_XID_LONG_LOW_SHIFT);
        size_t parameter_length = header_length + value_length;
        if (offset + parameter_length > length)
            return;

        switch (type) {
            case LLC_XID_RESET: {
                GSMLlcAlgorithm algorithm = ms->llc.algorithm;
                gsm_ms_llc_reset(ms);
                ms->llc.algorithm = algorithm;
                break;
            }
            case LLC_XID_IOV_UI:
                if (value_length == sizeof(uint32_t))
                    ms->llc.iov_ui = ldl_be_p(&xid[offset + header_length]);
                break;
            case LLC_XID_IOV_I:
            case LLC_XID_I_IOV_UI:
            case LLC_XID_I_IOV_UI_COUNT:
            case LLC_XID_MAC_IOV_UI:
                break;
            case LLC_XID_LAYER3:
                response[response_length++] = LLC_XID_LAYER3 << LLC_XID_TYPE_SHIFT;
                break;
            case LLC_XID_N201_U:
            case LLC_XID_N201_I:
                memcpy(&response[response_length], &xid[offset], parameter_length);
                if (value_length == sizeof(uint16_t)) {
                    uint8_t *value = &response[response_length + header_length];
                    uint16_t n201 = MIN(MAX(lduw_be_p(value), LLC_N201_MIN), GSM_MS_LLC_N201_U);
                    stw_be_p(value, n201);
                    if (type == LLC_XID_N201_U)
                        ms->llc.n201_u[sapi] = n201;
                }
                response_length += parameter_length;
                break;
            default:
                memcpy(&response[response_length], &xid[offset], parameter_length);
                response_length += parameter_length;
                break;
        }
        offset += parameter_length;
    }
    gsm_ms_llc_put_fcs(response, response_length);
    gsm_ms_rlcmac_send(ms, response, response_length + GSM_LLC_FCS_BYTES);
}

/* 44.064 6.4.2.2 Figure 11a: the UI Dummy command, a UI frame on SAPI 3 with N(U) 0 padded with 2B. */
static bool gsm_ms_llc_is_dummy(const uint8_t *frame, size_t length) {
    static const uint8_t header[] = { LLC_CR | GSM_MS_LLC_SAPI_DATA, LLC_UI, LLC_UI_PM };

    if (length < LLC_DUMMY_MIN || memcmp(frame, header, sizeof(header)) != 0)
        return false;
    for (size_t i = sizeof(header); i < length; i++) {
        if (frame[i] != LLC_DUMMY_FILL)
            return false;
    }
    return true;
}

/*
 * 44.064 8.5.4: in ADM the mobile takes UI and XID commands; other frames are not used here and are ignored.
 * 6.4.2.2: a UI Dummy command is discarded without any further action.
 */
void gsm_ms_llc_handle_frame(GSMMs *ms, const uint8_t *frame, size_t length) {
    if (length < LLC_U_HEADER_BYTES + GSM_LLC_FCS_BYTES || gsm_ms_llc_is_dummy(frame, length))
        return;
    if ((frame[1] & LLC_UI_MASK) == LLC_UI) {
        if (length >= LLC_UI_HEADER_BYTES + GSM_LLC_FCS_BYTES)
            gsm_ms_llc_handle_ui(ms, frame, length);
        return;
    }
    bool is_xid = (frame[1] & LLC_U_MASK) == LLC_U && (frame[1] & LLC_U_COMMAND_MASK) == LLC_U_XID;
    if (!is_xid || !gsm_ms_llc_is_fcs_valid(frame, length, length))
        return;
    gsm_ms_llc_handle_xid(ms, frame[0] & LLC_SAPI_MASK, &frame[LLC_U_HEADER_BYTES],
        length - LLC_U_HEADER_BYTES - GSM_LLC_FCS_BYTES);
}
