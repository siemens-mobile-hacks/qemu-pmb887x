/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_SD_SDMMC_STATE_H
#define HW_SD_SDMMC_STATE_H

#include "qemu/bitops.h"

#define SDMMC_PASSWORD_SIZE_MAX 16

#define SDMMC_CSD_FILE_FORMAT_GROUP     BIT(7)
#define SDMMC_CSD_COPY                  BIT(6)
#define SDMMC_CSD_PERM_WRITE_PROTECT    BIT(5)
#define SDMMC_CSD_TMP_WRITE_PROTECT     BIT(4)
#define SDMMC_CSD_FILE_FORMAT_SHIFT     2

typedef struct SdmmcSavedState SdmmcSavedState;

struct SdmmcSavedState {
    uint8_t csd_flags;
    uint8_t password[SDMMC_PASSWORD_SIZE_MAX];
    uint8_t password_size;
    unsigned long *protected_groups;
    uint32_t groups_count;
};

bool sdmmc_state_save(const SdmmcSavedState *state, const char *path, Error **errp);
bool sdmmc_state_load(SdmmcSavedState *state, const char *path, Error **errp);

#endif
