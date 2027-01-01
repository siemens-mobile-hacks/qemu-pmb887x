/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

/* 44.064 5.5: the frame check sequence closes every LLC frame, least significant octet first. */
#define GSM_LLC_FCS_BYTES 3

/**
 * gsm_llc_fcs: the 24-bit frame check sequence of 44.064 5.5 over @length octets of @data.
 */
uint32_t gsm_llc_fcs(const uint8_t *data, size_t length);
