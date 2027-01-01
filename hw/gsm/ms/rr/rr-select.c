/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/gsm/ms/ms.h"

/*
 * The network gives no received level, so every carrier is taken as received at RXLEV 50 (-61 dBm), a good
 * level in 45.008 8.1.4 terms.
 */
#define GSM_MS_RR_RXLEV 50
#define GSM_MS_RR_IMSI_MODULUS 1000
#define GSM_MS_RR_IMSI_TAIL_DIGITS 3
#define GSM_MS_RR_CCCH_BLOCKS_COMBINED 3
#define GSM_MS_RR_CCCH_BLOCKS 9

static uint32_t gsm_ms_rr_ccch_blocks(const GSMMsRrCell *cell) {
    return cell->is_combined ? GSM_MS_RR_CCCH_BLOCKS_COMBINED : GSM_MS_RR_CCCH_BLOCKS;
}

/*
 * 43.022 3.2.1 and 45.008 6.4: a cell is suitable when it is not barred and its path loss criterion C1 is above 0.
 * 44.018 10.5.2.11: BS_AG_BLKS_RES leaves at least one CCCH block for paging.
 */
bool gsm_ms_rr_is_suitable(GSMMs *ms) {
    GSMMsRrCell *cell = &ms->rr.cell;

    if (cell->ag_blocks_reserved >= gsm_ms_rr_ccch_blocks(cell))
        return false;
    return !cell->is_barred && GSM_MS_RR_RXLEV > cell->rxlev_access_min;
}

/*
 * 45.002 6.5.2: CCCH_GROUP = ((IMSI mod 1000) mod (BS_CC_CHANS * N)) div N and PAGING_GROUP = the same mod N, with N
 * the paging blocks of BS_PA_MFRMS multiframes on one CCCH.
 */
GSMMsL1Paging gsm_ms_rr_get_paging(GSMMs *ms) {
    GSMMsRrCell *cell = &ms->rr.cell;
    const char *imsi = ms->subscriber.imsi;
    size_t digits = strlen(imsi);
    uint32_t tail = 0;

    for (size_t i = digits > GSM_MS_RR_IMSI_TAIL_DIGITS ? digits - GSM_MS_RR_IMSI_TAIL_DIGITS : 0; i < digits; i++)
        tail = tail * 10 + (imsi[i] - '0');

    uint32_t paging_blocks = (gsm_ms_rr_ccch_blocks(cell) - cell->ag_blocks_reserved) * cell->pa_multiframes;
    uint32_t index = tail % GSM_MS_RR_IMSI_MODULUS % (cell->ccch_timeslots * paging_blocks);
    return (GSMMsL1Paging) {
        .timeslot = GSM_CCCH_TIMESLOT_SPACING * (index / paging_blocks),
        .group = index % paging_blocks,
    };
}
