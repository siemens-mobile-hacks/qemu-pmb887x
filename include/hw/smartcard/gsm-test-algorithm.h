/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_SMARTCARD_GSM_TEST_ALGORITHM_H
#define HW_SMARTCARD_GSM_TEST_ALGORITHM_H

#define GSM_TEST_ALGORITHM_KI_SIZE 16
#define GSM_TEST_ALGORITHM_RAND_SIZE 16
#define GSM_TEST_ALGORITHM_SRES_SIZE 4
#define GSM_TEST_ALGORITHM_KC_SIZE 8
#define GSM_TEST_ALGORITHM_DEFAULT_KI "000102030405060708090A0B0C0D0E0F"

/**
 * gsm_test_algorithm_parse_ki: decode the 32 hex digits of @text; false when it is anything else.
 */
bool gsm_test_algorithm_parse_ki(const char *text,
                                 uint8_t ki[GSM_TEST_ALGORITHM_KI_SIZE]);

void gsm_test_algorithm_run(const uint8_t ki[GSM_TEST_ALGORITHM_KI_SIZE],
                            const uint8_t rand[GSM_TEST_ALGORITHM_RAND_SIZE],
                            uint8_t sres[GSM_TEST_ALGORITHM_SRES_SIZE],
                            uint8_t kc[GSM_TEST_ALGORITHM_KC_SIZE]);

#endif
