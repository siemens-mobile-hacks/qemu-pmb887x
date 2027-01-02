/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

/* The proxies and MMS centers of real operators, sorted for a binary search, with addresses in host byte order. */
extern const uint32_t GSM_BTS_PROXY_ADDRESSES[];
extern const size_t GSM_BTS_PROXY_ADDRESSES_COUNT;
extern const char *const GSM_BTS_PROXY_NAMES[];
extern const size_t GSM_BTS_PROXY_NAMES_COUNT;
extern const uint32_t GSM_BTS_MMSC_ADDRESSES[];
extern const size_t GSM_BTS_MMSC_ADDRESSES_COUNT;
extern const char *const GSM_BTS_MMSC_NAMES[];
extern const size_t GSM_BTS_MMSC_NAMES_COUNT;

/* The settings for Internet and MMS in this cell, a WBXML document of OMA Client Provisioning. */
extern const uint8_t GSM_BTS_PROVISIONING[];
extern const size_t GSM_BTS_PROVISIONING_COUNT;
