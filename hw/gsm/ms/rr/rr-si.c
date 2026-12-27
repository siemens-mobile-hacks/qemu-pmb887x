/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "hw/gsm/ms/ms.h"

/*
 * 44.018 9.1.35 and 9.1.36: SI3 and SI4 after the L2 pseudo length. Offsets count from the protocol discriminator.
 */
#define SI_HEADER_BYTES 2
#define SI3_CELL_IDENTITY 2
#define SI3_LAI 4
#define SI3_CONTROL_CHANNEL 9
#define SI3_CELL_OPTIONS 12
#define SI3_CELL_SELECTION 13
#define SI3_RACH_CONTROL 15
#define SI3_BYTES 18
#define SI4_LAI 2
#define SI4_CELL_SELECTION 7
#define SI4_RACH_CONTROL 9
#define SI4_BYTES 12

/* 44.018 10.5.2.11: Control Channel Description. */
#define CCD_MSCR 0x80
#define CCD_ATT 0x40
#define CCD_BS_AG_BLKS_RES_SHIFT 3
#define CCD_BS_AG_BLKS_RES_MASK 0x07
#define CCD_CCCH_CONF_MASK 0x07
#define CCD_CCCH_CONF_COMBINED 0x01
#define CCD_CCCH_CONF_TIMESLOTS_SHIFT 1
#define CCD_BS_PA_MFRMS_MASK 0x07
#define CCD_BS_PA_MFRMS_BASE 2

/* 44.018 10.5.2.3: RADIO-LINK-TIMEOUT counts SACCH blocks in steps of 4. */
#define CELL_OPTIONS_RADIO_LINK_TIMEOUT_MASK 0x0F
#define RADIO_LINK_TIMEOUT_STEP 4

/* 44.018 10.5.2.4 and 10.5.2.29: Cell Selection Parameters and RACH Control Parameters. */
#define CSP_NECI 0x40
#define CSP_RXLEV_ACCESS_MIN_MASK 0x3F
#define RACH_MAX_RETRANS_SHIFT 6
#define RACH_TX_INTEGER_SHIFT 2
#define RACH_TX_INTEGER_MASK 0x0F
#define RACH_CELL_BAR_ACCESS 0x02
static const uint8_t RACH_MAX_RETRANS[] = { 1, 2, 4, 7 };

static void gsm_ms_rr_parse_cell_selection(GSMMsRrCell *cell, const uint8_t *parameters) {
    cell->neci = parameters[1] & CSP_NECI;
    cell->rxlev_access_min = parameters[1] & CSP_RXLEV_ACCESS_MIN_MASK;
}

static void gsm_ms_rr_parse_rach_control(GSMMsRrCell *cell, const uint8_t *control) {
    cell->max_retransmissions = RACH_MAX_RETRANS[control[0] >> RACH_MAX_RETRANS_SHIFT];
    cell->tx_integer = (control[0] >> RACH_TX_INTEGER_SHIFT) & RACH_TX_INTEGER_MASK;
    cell->is_barred = control[0] & RACH_CELL_BAR_ACCESS;
}

static void gsm_ms_rr_parse_si3(GSMMsRrCell *cell, const uint8_t *message) {
    const uint8_t *ccd = &message[SI3_CONTROL_CHANNEL];

    cell->cell_identity = lduw_be_p(&message[SI3_CELL_IDENTITY]);
    memcpy(cell->lai, &message[SI3_LAI], GSM48_LAI_BYTES);
    cell->is_msc_r99 = ccd[0] & CCD_MSCR;
    cell->is_attach_allowed = ccd[0] & CCD_ATT;
    cell->ag_blocks_reserved = (ccd[0] >> CCD_BS_AG_BLKS_RES_SHIFT) & CCD_BS_AG_BLKS_RES_MASK;
    cell->is_combined = (ccd[0] & CCD_CCCH_CONF_MASK) == CCD_CCCH_CONF_COMBINED;
    cell->ccch_timeslots = cell->is_combined ? 1 : ((ccd[0] & CCD_CCCH_CONF_MASK) >> CCD_CCCH_CONF_TIMESLOTS_SHIFT) + 1;
    cell->pa_multiframes = (ccd[1] & CCD_BS_PA_MFRMS_MASK) + CCD_BS_PA_MFRMS_BASE;
    cell->t3212 = ccd[2];
    cell->radio_link_timeout = ((message[SI3_CELL_OPTIONS] & CELL_OPTIONS_RADIO_LINK_TIMEOUT_MASK) + 1) *
        RADIO_LINK_TIMEOUT_STEP;
    gsm_ms_rr_parse_cell_selection(cell, &message[SI3_CELL_SELECTION]);
    gsm_ms_rr_parse_rach_control(cell, &message[SI3_RACH_CONTROL]);
    cell->has_si3 = true;
}

static void gsm_ms_rr_parse_si4(GSMMsRrCell *cell, const uint8_t *message) {
    memcpy(cell->lai, &message[SI4_LAI], GSM48_LAI_BYTES);
    gsm_ms_rr_parse_cell_selection(cell, &message[SI4_CELL_SELECTION]);
    gsm_ms_rr_parse_rach_control(cell, &message[SI4_RACH_CONTROL]);
}

/* @message starts at the protocol discriminator. SI4 refreshes SI3 data but cannot replace the CCCH configuration. */
void gsm_ms_rr_parse_system_information(GSMMs *ms, const uint8_t *message, size_t length) {
    GSMMsRrCell *cell = &ms->rr.cell;

    if (length < SI_HEADER_BYTES || (message[0] & GSM48_PD_MASK) != GSM48_PD_RR)
        return;
    switch (message[1]) {
        case GSM48_MT_RR_SYSINFO_3:
            if (length >= SI3_BYTES)
                gsm_ms_rr_parse_si3(cell, message);
            break;
        case GSM48_MT_RR_SYSINFO_4:
            if (length >= SI4_BYTES)
                gsm_ms_rr_parse_si4(cell, message);
            break;
    }
}
