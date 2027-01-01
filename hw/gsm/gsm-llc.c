/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "hw/gsm/gea.h"
#include "hw/gsm/gsm-llc.h"
#include "hw/gsm/kasumi.h"

/* 44.064 5.5: CRC-24 processed LSB first, preset to ones and sent inverted. */
#define GSM_LLC_FCS_POLYNOMIAL 0xAD85DDU
#define GSM_LLC_FCS_MASK 0xFFFFFFU

/* 44.064 6.3.5.5: N(U) counts modulo 512. */
#define GSM_LLC_NU_MODULUS 512U

/* 44.064 A.2.1: the SAPI term of the UI frame input; 55.216 4.4: the KGCORE input register of GEA3. */
#define LLC_SX_SAPI_SHIFT 27
#define LLC_SX_UI (1U << 31)
#define GEA3_CC_POSITION 32
#define GEA3_CD_POSITION 26
#define GEA3_CA_POSITION 16
#define GEA3_CA 0xFFULL

uint32_t gsm_llc_fcs(const uint8_t *data, size_t length) {
    uint32_t crc = GSM_LLC_FCS_MASK;

    for (size_t i = 0; i < length; i++) {
        crc ^= data[i];
        for (uint32_t bit = 0; bit < 8; bit++)
            crc = (crc & 1) ? ((crc >> 1) ^ GSM_LLC_FCS_POLYNOMIAL) : (crc >> 1);
    }
    return ~crc & GSM_LLC_FCS_MASK;
}

static void gsm_llc_cipher_gea3(
    const uint8_t kc[GSM_KC_BYTES],
    uint32_t input,
    bool is_downlink,
    uint8_t *data,
    size_t length
) {
    uint8_t key[KASUMI_KEY_BYTES];
    KGCore kgcore;

    memcpy(key, kc, GSM_KC_BYTES);
    memcpy(&key[GSM_KC_BYTES], kc, GSM_KC_BYTES);
    kgcore_start(&kgcore, ((uint64_t) input << GEA3_CC_POSITION) | ((uint64_t) is_downlink << GEA3_CD_POSITION) |
        (GEA3_CA << GEA3_CA_POSITION), key);
    for (size_t i = 0; i < length; i++)
        data[i] ^= kgcore_next_byte(&kgcore);
}

static void gsm_llc_cipher_gea12(
    GEAAlgorithm algorithm,
    const uint8_t kc[GSM_KC_BYTES],
    uint32_t input,
    bool is_downlink,
    uint8_t *data,
    size_t length
) {
    GEAKeystream keystream;

    gea_start(&keystream, algorithm, input, is_downlink, ldq_be_p(kc));
    for (size_t i = 0; i < length; i++)
        data[i] ^= gea_next_byte(&keystream);
}

void gsm_llc_cipher_ui(
    GSMLlcAlgorithm algorithm,
    const uint8_t kc[GSM_KC_BYTES],
    uint32_t iov_ui,
    uint8_t sapi,
    uint32_t count,
    bool is_downlink,
    uint8_t *data,
    size_t length
) {
    uint32_t sx = ((uint32_t) sapi << LLC_SX_SAPI_SHIFT) + LLC_SX_UI;
    uint32_t input = (iov_ui ^ sx) + count;

    switch (algorithm) {
        case GSM_LLC_NO_CIPHERING:
            break;
        case GSM_LLC_GEA1:
            gsm_llc_cipher_gea12(GEA_ALGORITHM_GEA1, kc, input, is_downlink, data, length);
            break;
        case GSM_LLC_GEA2:
            gsm_llc_cipher_gea12(GEA_ALGORITHM_GEA2, kc, input, is_downlink, data, length);
            break;
        case GSM_LLC_GEA3:
            gsm_llc_cipher_gea3(kc, input, is_downlink, data, length);
            break;
    }
}

uint32_t gsm_llc_receive_count(uint32_t last, uint16_t nu) {
    uint32_t ahead = (nu - last) % GSM_LLC_NU_MODULUS;

    return ahead < GSM_LLC_NU_MODULUS / 2 ? last + ahead : last + ahead - GSM_LLC_NU_MODULUS;
}
