/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/gsm/lapdm.h"

typedef struct GSMMs GSMMs;
typedef struct GSMMsL2 GSMMsL2;

/*
 * GSMMsL2:
 * @is_report_due: the last SACCH block carried a SAPI 3 frame instead of a measurement report.
 */
struct GSMMsL2 {
    GSMLapdm lapdm;
    bool is_report_due;
};

void gsm_ms_l2_init(GSMMs *ms);
void gsm_ms_l2_reset(GSMMs *ms);
void gsm_ms_l2_reestablish(GSMMs *ms);
void gsm_ms_l2_receive_sacch(GSMMs *ms, const uint8_t *frame, size_t length);
void gsm_ms_l2_transmit_sacch(GSMMs *ms, uint32_t network_frame, uint8_t *frame, size_t length);
