/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"

#include "hw/modem/cmux.h"

/* 3GPP TS 27.010 section 5.2: basic option frame fields. */
#define CMUX_FLAG 0xF9
#define CMUX_EA BIT(0)
#define CMUX_CR BIT(1)
#define CMUX_PF BIT(4)
#define CMUX_DLCI_SHIFT 2
/* 3GPP TS 27.010 section 5.2.1.6: the receiver gets this remainder over the checked fields and the FCS. */
#define CMUX_FCS_GOOD 0xCF
#define CMUX_FCS_INIT 0xFF
#define CMUX_FCS_POLY_REVERSED 0xE0
#define CMUX_CONTROL_DLCI 0
/* Address, control and one length octet; a second length octet follows when its EA bit is 0. */
#define CMUX_SHORT_HEADER_SIZE 3

/* 3GPP TS 27.010 Table 2: the frame types. */
enum CmuxFrameType {
    CMUX_SABM = 0x2F,
    CMUX_UA = 0x63,
    CMUX_DM = 0x0F,
    CMUX_DISC = 0x43,
    CMUX_UIH = 0xEF,
    CMUX_UI = 0x03,
};

/* 3GPP TS 27.010 section 5.4.6.3: the control channel message types, without the C/R and EA bits. */
enum CmuxControlType {
    CMUX_MSC = 0xE0,
    CMUX_CLD = 0xC0,
};

/* 3GPP TS 27.010 section 5.4.6.3.7: the type and length octets, the DLCI and the V.24 signals of an MSC. */
#define CMUX_MSC_DLCI 2
#define CMUX_MSC_SIGNALS 3
#define CMUX_MSC_RTC BIT(2)

static uint8_t cmux_fcs_update(uint8_t crc, const uint8_t *data, size_t size) {
    for (size_t i = 0; i < size; i++) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; bit++)
            crc = (crc & 1) ? (crc >> 1) ^ CMUX_FCS_POLY_REVERSED : crc >> 1;
    }
    return crc;
}

static void cmux_server_transmit_frame(
    CmuxServer *s,
    uint8_t address,
    uint8_t control,
    const uint8_t *info,
    size_t size
) {
    uint8_t frame[1 + CMUX_SHORT_HEADER_SIZE + CMUX_DEFAULT_N1 + 2];
    uint8_t *header = &frame[1];
    size_t fcs_index = 1 + CMUX_SHORT_HEADER_SIZE + size;

    frame[0] = CMUX_FLAG;
    header[0] = address;
    header[1] = control;
    header[2] = (size << 1) | CMUX_EA;
    if (size)
        memcpy(&header[CMUX_SHORT_HEADER_SIZE], info, size);
    bool is_uih = (control & ~CMUX_PF) == CMUX_UIH;
    size_t checked = is_uih ? CMUX_SHORT_HEADER_SIZE : CMUX_SHORT_HEADER_SIZE + size;
    frame[fcs_index] = CMUX_FCS_INIT - cmux_fcs_update(CMUX_FCS_INIT, header, checked);
    frame[fcs_index + 1] = CMUX_FLAG;
    s->ops->transmit(s->opaque, frame, fcs_index + 2);
}

/* 3GPP TS 27.010 Table 1: the responder sets C/R in its responses and clears it in its commands. */
static uint8_t cmux_address(uint8_t dlci, bool is_response) {
    return (dlci << CMUX_DLCI_SHIFT) | (is_response ? CMUX_CR : 0) | CMUX_EA;
}

static void cmux_server_close_all(CmuxServer *s) {
    memset(s->is_open, 0, sizeof(s->is_open));
}

/*
 * 3GPP TS 27.010 sections 5.4.6.2 and 5.4.6.3.3: a response message has the T bits of its command; the model echoes
 * the values too. CLD closes the multiplexer.
 */
static void cmux_server_handle_control(CmuxServer *s, const uint8_t *info, size_t size) {
    if (!size || !(info[0] & CMUX_CR))
        return;

    uint8_t response[CMUX_DEFAULT_N1];
    size_t response_size = MIN(size, sizeof(response));
    memcpy(response, info, response_size);
    response[0] &= ~CMUX_CR;
    cmux_server_send(s, CMUX_CONTROL_DLCI, response, response_size);
    switch (info[0] & ~(CMUX_CR | CMUX_EA)) {
        case CMUX_CLD:
            cmux_server_close_all(s);
            s->ops->close(s->opaque);
            break;
        case CMUX_MSC:
            if (size > CMUX_MSC_SIGNALS) {
                uint8_t dlci = info[CMUX_MSC_DLCI] >> CMUX_DLCI_SHIFT;
                s->ops->set_ready(s->opaque, dlci, info[CMUX_MSC_SIGNALS] & CMUX_MSC_RTC);
            }
            break;
    }
}

static void cmux_server_handle_frame(
    CmuxServer *s,
    uint8_t address,
    uint8_t control,
    const uint8_t *info,
    size_t size
) {
    uint8_t dlci = address >> CMUX_DLCI_SHIFT;
    uint8_t type = control & ~CMUX_PF;
    uint8_t pf = control & CMUX_PF;

    switch (type) {
        case CMUX_SABM:
            s->is_open[dlci] = true;
            cmux_server_transmit_frame(s, cmux_address(dlci, true), CMUX_UA | pf, NULL, 0);
            break;
        case CMUX_DISC: {
            bool was_open = s->is_open[dlci];
            s->is_open[dlci] = false;
            cmux_server_transmit_frame(s, cmux_address(dlci, true), (was_open ? CMUX_UA : CMUX_DM) | pf, NULL, 0);
            if (dlci == CMUX_CONTROL_DLCI) {
                cmux_server_close_all(s);
                s->ops->close(s->opaque);
            } else if (was_open) {
                s->ops->close_channel(s->opaque, dlci);
            }
            break;
        }
        case CMUX_UIH:
        case CMUX_UI:
            if (!s->is_open[dlci])
                break;
            if (dlci == CMUX_CONTROL_DLCI) {
                cmux_server_handle_control(s, info, size);
            } else {
                s->ops->receive(s->opaque, dlci, info, size);
            }
            break;
        default:
            break;
    }
}

/* 3GPP TS 27.010 section 5.2.1.5: a length octet with EA = 0 is followed by a second one. */
static size_t cmux_frame_header_size(CmuxServer *s) {
    if (s->frame_size < CMUX_SHORT_HEADER_SIZE)
        return 0;
    return (s->frame[2] & CMUX_EA) ? CMUX_SHORT_HEADER_SIZE : CMUX_SHORT_HEADER_SIZE + 1;
}

static size_t cmux_frame_info_size(CmuxServer *s) {
    size_t info_size = s->frame[2] >> 1;

    if (!(s->frame[2] & CMUX_EA))
        info_size |= (size_t) s->frame[3] << 7;
    return info_size;
}

static void cmux_server_finish_frame(CmuxServer *s) {
    size_t header = cmux_frame_header_size(s);
    size_t info_size = cmux_frame_info_size(s);
    uint8_t type = s->frame[1] & ~CMUX_PF;
    size_t checked = type == CMUX_UIH ? header : header + info_size;
    uint8_t crc = cmux_fcs_update(CMUX_FCS_INIT, s->frame, checked);

    s->is_in_frame = false;
    if (cmux_fcs_update(crc, &s->frame[header + info_size], 1) != CMUX_FCS_GOOD)
        return;
    cmux_server_handle_frame(s, s->frame[0], s->frame[1], &s->frame[header], info_size);
}

/*
 * 3GPP TS 27.010 section 5.2.6: in basic option the length field, not the flags, delimits a frame, so the
 * information field may carry flag octets.
 */
void cmux_server_receive_byte(CmuxServer *s, uint8_t byte) {
    if (!s->is_in_frame) {
        if (byte == CMUX_FLAG) {
            s->is_in_frame = true;
            s->frame_size = 0;
        }
        return;
    }
    if (s->frame_size == 0 && byte == CMUX_FLAG)
        return;

    s->frame[s->frame_size++] = byte;
    size_t header = cmux_frame_header_size(s);
    if (!header || s->frame_size < header)
        return;
    size_t info_size = cmux_frame_info_size(s);
    if (info_size > CMUX_INFO_MAX) {
        s->is_in_frame = false;
        return;
    }
    if (s->frame_size == header + info_size + 1)
        cmux_server_finish_frame(s);
}

/* The responder sends its data as UIH commands of at most N1 octets. */
void cmux_server_send(CmuxServer *s, uint8_t dlci, const uint8_t *data, size_t size) {
    while (size) {
        size_t chunk = MIN(size, CMUX_DEFAULT_N1);

        cmux_server_transmit_frame(s, cmux_address(dlci, false), CMUX_UIH, data, chunk);
        data += chunk;
        size -= chunk;
    }
}

void cmux_server_reset(CmuxServer *s) {
    s->frame_size = 0;
    s->is_in_frame = false;
    cmux_server_close_all(s);
}

void cmux_server_init(CmuxServer *s, const CmuxServerOps *ops, void *opaque) {
    s->ops = ops;
    s->opaque = opaque;
    cmux_server_reset(s);
}
