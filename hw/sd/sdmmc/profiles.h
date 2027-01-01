/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_SD_SDMMC_PROFILES_H
#define HW_SD_SDMMC_PROFILES_H

#define SDMMC_REGISTER_SIZE 16
#define SDMMC_SCR_SIZE 8
#define SDMMC_EXT_CSD_SIZE 512

typedef enum SdmmcCardType SdmmcCardType;
typedef struct SdmmcProfile SdmmcProfile;

enum SdmmcCardType {
    SDMMC_CARD_SD,
    SDMMC_CARD_MMC,
};

struct SdmmcProfile {
    const char *name;
    SdmmcCardType type;
    uint32_t ocr;
    int64_t read_ns;
    int64_t program_ns;
    uint8_t cid[SDMMC_REGISTER_SIZE - 1];
    uint8_t csd[SDMMC_REGISTER_SIZE - 1];
    uint8_t scr[SDMMC_SCR_SIZE];
    uint8_t ext_csd[SDMMC_EXT_CSD_SIZE];
};

const SdmmcProfile *sdmmc_find_profile(const char *name);

#endif
