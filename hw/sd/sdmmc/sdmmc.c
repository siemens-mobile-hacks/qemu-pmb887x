/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitmap.h"
#include "qemu/bswap.h"
#include "qemu/timer.h"
#include "qemu/units.h"
#include "qapi/error.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/qdev-properties-system.h"
#include "hw/sd/sd.h"
#include "system/block-backend.h"
#include "system/blockdev.h"
#include "system/debug-channel.h"
#include "profiles.h"
#include "state.h"

#define TYPE_SDMMC_CARD "sdmmc-card"
OBJECT_DECLARE_SIMPLE_TYPE(SdmmcCard, SDMMC_CARD)

#define SDMMC_SECTOR_SIZE               512
#define SDMMC_BUFFER_SIZE               (32 * KiB)
#define SDMMC_COMMANDS                  64
#define SDMMC_SD_STATUS_SIZE            64
#define SDMMC_SWITCH_STATUS_SIZE        64
#define SDMMC_SWITCH_GROUPS             6
#define SDMMC_SWITCH_CURRENT_MA         100
#define SDMMC_SWITCH_KEEP_FUNCTION      0xF
#define SDMMC_ERASE_CHUNK_SIZE          (1 * MiB)
#define SDMMC_CSD_C_SIZE_MAX            4096
#define SDMMC_CSD_C_SIZE_MULTS          8
#define SDMMC_CSD_READ_BL_LEN_1K        10
#define SDMMC_CSD_HIGH_CAPACITY         1
#define SDMMC_HIGH_CAPACITY_UNIT        (512 * KiB)
#define SDMMC_HIGH_CAPACITY_MAX         (2 * TiB)
#define SDMMC_BYTE_ADDRESSED_MAX        (2 * GiB)
#define SDMMC_MMC_SPEC_4_0              4
#define SDMMC_MMC_POWER_CLASS_MAX       10
#define SDMMC_MMC_CARD_TYPE_52MHZ       BIT(1)
#define SDMMC_MMC_CLOCK_26MHZ_HZ        26000000
#define SDMMC_MMC_CLOCK_52MHZ_HZ        52000000
#define SDMMC_EXT_CSD_MODES_SIZE        192
#define SDMMC_SD_RCA_STEP               0x4567
#define SDMMC_MMC_DEFAULT_RCA           1
#define SDMMC_OCR_POWER_UP              BIT(31)
#define SDMMC_OCR_HIGH_CAPACITY         BIT(30)
#define SDMMC_OCR_VOLTAGES              MAKE_64BIT_MASK(0, 24)
#define SDMMC_IF_COND_VOLTAGE_2V7_3V6   1
#define SDMMC_SD_SPEC_2_00              2
#define SDMMC_SCR_SPEED_CLASS_CONTROL   BIT(0)
#define SDMMC_CURRENT_STATE_SHIFT       9
#define SDMMC_SWITCH_ERROR              BIT(7)
#define SDMMC_CSD_FLAGS_OFFSET          14
#define SDMMC_LOCK_HEADER_SIZE          2
#define SDMMC_LOCK_MODE_MASK            0xF
#define SDMMC_PROTECTION_STATUS_GROUPS  32

#define SDMMC_IDENTIFICATION_CLOCK_HZ   400000
#define SDMMC_INIT_NS                   (50 * SCALE_MS)
#define SDMMC_PROGRAM_LIMIT_NS          (250 * SCALE_MS)
#define SDMMC_DELAY_PERCENT_MIN         80
#define SDMMC_DELAY_PERCENT_SPREAD      41
#define SDMMC_RANDOM_HASH               2654435761U
#define SDMMC_OVERCLOCK_LOST_PERCENT    50

enum SdmmcState {
    SDMMC_STATE_IDLE,
    SDMMC_STATE_READY,
    SDMMC_STATE_IDENT,
    SDMMC_STATE_STANDBY,
    SDMMC_STATE_TRANSFER,
    SDMMC_STATE_DATA,
    SDMMC_STATE_RECEIVE,
    SDMMC_STATE_PROGRAM,
    SDMMC_STATE_DISCONNECT,
    SDMMC_STATE_INACTIVE,
};

enum SdmmcStateMask {
    SDMMC_IN_IDLE = BIT(SDMMC_STATE_IDLE),
    SDMMC_IN_READY = BIT(SDMMC_STATE_READY),
    SDMMC_IN_IDENT = BIT(SDMMC_STATE_IDENT),
    SDMMC_IN_STANDBY = BIT(SDMMC_STATE_STANDBY),
    SDMMC_IN_TRANSFER = BIT(SDMMC_STATE_TRANSFER),
    SDMMC_IN_DATA = BIT(SDMMC_STATE_DATA),
    SDMMC_IN_RECEIVE = BIT(SDMMC_STATE_RECEIVE),
    SDMMC_IN_PROGRAM = BIT(SDMMC_STATE_PROGRAM),
    SDMMC_IN_DISCONNECT = BIT(SDMMC_STATE_DISCONNECT),
    SDMMC_IN_ADDRESSED = SDMMC_IN_STANDBY | SDMMC_IN_TRANSFER | SDMMC_IN_DATA | SDMMC_IN_RECEIVE |
        SDMMC_IN_PROGRAM | SDMMC_IN_DISCONNECT,
    SDMMC_IN_IDENTIFICATION = SDMMC_IN_IDLE | SDMMC_IN_READY | SDMMC_IN_IDENT,
    SDMMC_IN_ANY = SDMMC_IN_IDENTIFICATION | SDMMC_IN_ADDRESSED,
};

enum SdmmcCommandClass {
    SDMMC_CLASS_BASIC = 0,
    SDMMC_CLASS_READ = 2,
    SDMMC_CLASS_WRITE = 4,
    SDMMC_CLASS_ERASE = 5,
    SDMMC_CLASS_WRITE_PROTECTION = 6,
    SDMMC_CLASS_LOCK = 7,
    SDMMC_CLASS_APPLICATION = 8,
    SDMMC_CLASS_SWITCH = 10,
};

enum SdmmcResponse {
    SDMMC_RESPONSE_NONE,
    SDMMC_RESPONSE_R1,
    SDMMC_RESPONSE_CID,
    SDMMC_RESPONSE_CSD,
    SDMMC_RESPONSE_R3,
    SDMMC_RESPONSE_R6,
    SDMMC_RESPONSE_R7,
};

enum SdmmcSwitchAccess {
    SDMMC_SWITCH_COMMAND_SET,
    SDMMC_SWITCH_SET_BITS,
    SDMMC_SWITCH_CLEAR_BITS,
    SDMMC_SWITCH_WRITE_BYTE,
};

enum SdmmcExtCsdField {
    SDMMC_EXT_CSD_BUS_WIDTH = 183,
    SDMMC_EXT_CSD_HS_TIMING = 185,
    SDMMC_EXT_CSD_POWER_CLASS = 187,
    SDMMC_EXT_CSD_CMD_SET = 191,
    SDMMC_EXT_CSD_CARD_TYPE = 196,
    SDMMC_EXT_CSD_SEC_COUNT = 212,
};

enum SdmmcEraseStep {
    SDMMC_ERASE_NONE,
    SDMMC_ERASE_HAS_START,
    SDMMC_ERASE_HAS_RANGE,
};

enum SdmmcLockMode {
    SDMMC_LOCK_UNLOCK = 0,
    SDMMC_LOCK_SET_PASSWORD = 1,
    SDMMC_LOCK_CLEAR_PASSWORD = 2,
    SDMMC_LOCK_LOCK = 4,
    SDMMC_LOCK_SET_PASSWORD_AND_LOCK = 5,
    SDMMC_LOCK_FORCE_ERASE = 8,
};

typedef struct SdmmcCommand SdmmcCommand;
typedef struct SdmmcAccessRules SdmmcAccessRules;
typedef struct SdmmcRequest SdmmcRequest;

struct SdmmcCommand {
    enum SdmmcResponse (*execute)(SdmmcCard *card, uint32_t argument);
    enum SdmmcCommandClass command_class;
    uint32_t states;
    bool is_addressed;
    bool keeps_erase_sequence;
    bool works_when_locked;
};

struct SdmmcAccessRules {
    uint32_t physical_block_size;
    bool can_be_partial;
    bool can_be_misaligned;
};

struct SdmmcRequest {
    SdmmcCard *card;
    QEMUIOVector qiov;
    uint64_t address;
    uint64_t end;
    uint8_t data[];
};

struct SdmmcCard {
    DeviceState parent_obj;
    DebugChannel dbg;
    BlockBackend *blk;
    char *profile_name;
    char *state_file;
    const SdmmcProfile *profile;
    const SdmmcCommand *commands;

    uint32_t ocr;
    uint8_t cid[SDMMC_REGISTER_SIZE];
    uint8_t csd[SDMMC_REGISTER_SIZE];
    uint8_t ext_csd[SDMMC_EXT_CSD_SIZE];

    uint64_t size;
    bool is_high_capacity;
    bool has_ext_csd;
    uint32_t command_classes;
    uint32_t default_block_size;
    uint32_t erase_unit_size;
    uint64_t write_protection_group_size;
    SdmmcAccessRules read_rules;
    SdmmcAccessRules write_rules;
    uint32_t max_clock_hz;
    uint8_t wired_dat_lines;
    bool has_medium;
    bool is_writable;

    SdmmcSavedState saved;
    bool is_locked;
    bool is_force_erasing;

    enum SdmmcState state;
    uint32_t errors;
    uint32_t next_response_errors;
    uint16_t rca;
    uint32_t block_size;
    uint32_t lock_block_size;
    uint8_t dat_lines;
    bool is_app_command_expected;
    bool response_has_crc;
    bool is_if_cond_accepted;
    bool is_init_started;
    int64_t init_end_ns;

    QEMUTimer *delay_timer;
    uint32_t random_step;
    SdmmcRequest *request;

    uint8_t data[SDMMC_BUFFER_SIZE];
    uint32_t data_size;
    uint32_t data_offset;
    bool is_memory_transfer;
    void (*handle_register_write)(SdmmcCard *card);
    uint64_t address;
    uint32_t preset_blocks;
    uint32_t remaining_blocks;
    uint32_t written_blocks;
    bool is_write_aborted;

    enum SdmmcEraseStep erase_step;
    uint64_t erase_start;
    uint64_t erase_end;
};

static const char *const SDMMC_STATE_NAMES[] = {
    [SDMMC_STATE_IDLE] = "idle",
    [SDMMC_STATE_READY] = "ready",
    [SDMMC_STATE_IDENT] = "ident",
    [SDMMC_STATE_STANDBY] = "standby",
    [SDMMC_STATE_TRANSFER] = "transfer",
    [SDMMC_STATE_DATA] = "data",
    [SDMMC_STATE_RECEIVE] = "receive",
    [SDMMC_STATE_PROGRAM] = "program",
    [SDMMC_STATE_DISCONNECT] = "disconnect",
    [SDMMC_STATE_INACTIVE] = "inactive",
};

static void sdmmc_handle_erase_complete(void *opaque, int result);

static uint8_t sdmmc_crc7(const uint8_t *data, size_t size) {
    uint8_t crc = 0;

    for (size_t i = 0; i < size; i++) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; bit++)
            crc = (crc & 0x80) != 0 ? (crc << 1) ^ (0x09 << 1) : crc << 1;
    }
    return crc >> 1;
}

static uint32_t sdmmc_register_get(const uint8_t *reg, unsigned high, unsigned low) {
    uint32_t value = 0;

    for (unsigned bit = high + 1; bit-- > low;)
        value = (value << 1) | extract32(reg[SDMMC_REGISTER_SIZE - 1 - bit / 8], bit % 8, 1);
    return value;
}

static void sdmmc_register_set(uint8_t *reg, unsigned high, unsigned low, uint32_t value) {
    for (unsigned bit = low; bit <= high; bit++) {
        uint8_t *byte = &reg[SDMMC_REGISTER_SIZE - 1 - bit / 8];
        *byte = deposit32(*byte, bit % 8, 1, value >> (bit - low));
    }
}

static void sdmmc_register_seal(uint8_t *reg) {
    reg[SDMMC_REGISTER_SIZE - 1] = (sdmmc_crc7(reg, SDMMC_REGISTER_SIZE - 1) << 1) | 1;
}

static bool sdmmc_csd_try_capacity(uint8_t *csd, uint64_t size, unsigned read_bl_len, unsigned c_size_mult) {
    unsigned unit_shift = read_bl_len + c_size_mult + 2;
    uint64_t units = size >> unit_shift;

    if (!QEMU_IS_ALIGNED(size, 1ULL << unit_shift) || units == 0 || units > SDMMC_CSD_C_SIZE_MAX)
        return false;

    if (read_bl_len != sdmmc_register_get(csd, 83, 80)) {
        sdmmc_register_set(csd, 83, 80, read_bl_len);
        sdmmc_register_set(csd, 25, 22, read_bl_len);
    }
    sdmmc_register_set(csd, 73, 62, units - 1);
    sdmmc_register_set(csd, 49, 47, c_size_mult);
    return true;
}

static bool sdmmc_csd_set_capacity(uint8_t *csd, uint64_t size) {
    unsigned profile_read_bl_len = sdmmc_register_get(csd, 83, 80);
    unsigned profile_c_size_mult = sdmmc_register_get(csd, 49, 47);

    if (sdmmc_csd_try_capacity(csd, size, profile_read_bl_len, profile_c_size_mult))
        return true;

    unsigned max_read_bl_len = MAX(profile_read_bl_len, SDMMC_CSD_READ_BL_LEN_1K);
    for (unsigned read_bl_len = profile_read_bl_len; read_bl_len <= max_read_bl_len; read_bl_len++) {
        for (unsigned c_size_mult = SDMMC_CSD_C_SIZE_MULTS; c_size_mult-- > 0;) {
            if (sdmmc_csd_try_capacity(csd, size, read_bl_len, c_size_mult))
                return true;
        }
    }
    return false;
}

static bool sdmmc_csd_set_high_capacity(uint8_t *csd, uint64_t size) {
    if (size == 0 || size > SDMMC_HIGH_CAPACITY_MAX || !QEMU_IS_ALIGNED(size, SDMMC_HIGH_CAPACITY_UNIT))
        return false;

    sdmmc_register_set(csd, 69, 48, size / SDMMC_HIGH_CAPACITY_UNIT - 1);
    return true;
}

static bool sdmmc_ext_csd_set_capacity(SdmmcCard *card, uint64_t size) {
    if (size / SDMMC_SECTOR_SIZE > UINT32_MAX || !QEMU_IS_ALIGNED(size, SDMMC_HIGH_CAPACITY_UNIT))
        return false;

    stl_le_p(&card->ext_csd[SDMMC_EXT_CSD_SEC_COUNT], size / SDMMC_SECTOR_SIZE);
    sdmmc_register_set(card->csd, 73, 62, SDMMC_CSD_C_SIZE_MAX - 1);
    return true;
}

static uint32_t sdmmc_csd_get_max_clock_hz(const uint8_t *csd) {
    static const uint8_t TENTHS[] = { 0, 10, 12, 13, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60, 70, 80 };
    static const uint32_t RATE_UNITS_HZ[] = { 100000, 1000000, 10000000, 100000000 };

    return RATE_UNITS_HZ[sdmmc_register_get(csd, 97, 96)] / 10 * TENTHS[sdmmc_register_get(csd, 102, 99)];
}

static void sdmmc_apply_csd(SdmmcCard *card) {
    const uint8_t *csd = card->csd;
    bool is_sd = card->profile->type == SDMMC_CARD_SD;
    bool has_write_protection_groups = sdmmc_register_get(csd, 31, 31);
    uint32_t read_block_size = 1U << sdmmc_register_get(csd, 83, 80);
    uint32_t write_block_size = 1U << sdmmc_register_get(csd, 25, 22);

    card->command_classes = sdmmc_register_get(csd, 95, 84);
    card->max_clock_hz = sdmmc_csd_get_max_clock_hz(csd);
    card->read_rules = (SdmmcAccessRules) {
        .physical_block_size = read_block_size,
        .can_be_partial = sdmmc_register_get(csd, 79, 79),
        .can_be_misaligned = sdmmc_register_get(csd, 77, 77),
    };
    card->write_rules = (SdmmcAccessRules) {
        .physical_block_size = is_sd ? SDMMC_SECTOR_SIZE : write_block_size,
        .can_be_partial = sdmmc_register_get(csd, 21, 21),
        .can_be_misaligned = sdmmc_register_get(csd, 78, 78),
    };

    if (is_sd) {
        bool can_erase_block = sdmmc_register_get(csd, 46, 46);
        uint32_t sector_size = (sdmmc_register_get(csd, 45, 39) + 1) * write_block_size;
        uint64_t group_sectors = sdmmc_register_get(csd, 38, 32) + 1;
        card->default_block_size = SDMMC_SECTOR_SIZE;
        card->erase_unit_size = can_erase_block ? SDMMC_SECTOR_SIZE : sector_size;
        card->write_protection_group_size = has_write_protection_groups ? group_sectors * sector_size : 0;
    } else {
        uint32_t group_size = sdmmc_register_get(csd, 46, 42) + 1;
        uint32_t group_mult = sdmmc_register_get(csd, 41, 37) + 1;
        card->default_block_size = read_block_size;
        card->erase_unit_size = group_size * group_mult * write_block_size;

        uint64_t group_erase_units = sdmmc_register_get(csd, 36, 32) + 1;
        card->write_protection_group_size = has_write_protection_groups ? group_erase_units * card->erase_unit_size : 0;
    }
}

static bool sdmmc_saved_state_init(SdmmcCard *card, Error **errp) {
    SdmmcSavedState *saved = &card->saved;

    if (card->write_protection_group_size != 0)
        saved->groups_count = DIV_ROUND_UP(card->size, card->write_protection_group_size);
    saved->protected_groups = bitmap_new(saved->groups_count);
    saved->csd_flags = card->csd[SDMMC_CSD_FLAGS_OFFSET];

    if (!card->has_medium || !card->state_file)
        return true;
    if (!g_file_test(card->state_file, G_FILE_TEST_EXISTS))
        return sdmmc_state_save(saved, card->state_file, errp);
    return sdmmc_state_load(saved, card->state_file, errp);
}

static void sdmmc_saved_state_commit(SdmmcCard *card) {
    Error *error = NULL;

    if (card->state_file && !sdmmc_state_save(&card->saved, card->state_file, &error))
        error_report_err(error);
}

static void sdmmc_csd_flags_write(SdmmcCard *card, uint8_t flags) {
    card->saved.csd_flags = flags;
    card->csd[SDMMC_CSD_FLAGS_OFFSET] = flags;
    sdmmc_register_seal(card->csd);
}

static bool sdmmc_is_write_protected(SdmmcCard *card) {
    uint8_t protection = SDMMC_CSD_PERM_WRITE_PROTECT | SDMMC_CSD_TMP_WRITE_PROTECT;
    return !card->is_writable || (card->saved.csd_flags & protection) != 0;
}

static bool sdmmc_is_group_protected(SdmmcCard *card, uint64_t address) {
    if (card->write_protection_group_size == 0)
        return false;

    return test_bit(address / card->write_protection_group_size, card->saved.protected_groups);
}

static uint64_t sdmmc_skip_groups(SdmmcCard *card, uint64_t address, uint64_t end, bool is_protected) {
    while (address < end && sdmmc_is_group_protected(card, address) == is_protected) {
        uint64_t group_size = card->write_protection_group_size;
        address = group_size != 0 ? QEMU_ALIGN_DOWN(address, group_size) + group_size : end;
    }
    return MIN(address, end);
}

static bool sdmmc_is_waiting(SdmmcCard *card) {
    return card->request || timer_pending(card->delay_timer);
}

static bool sdmmc_is_programming(SdmmcCard *card) {
    bool can_program = card->state == SDMMC_STATE_RECEIVE || card->state == SDMMC_STATE_PROGRAM ||
        card->state == SDMMC_STATE_DISCONNECT;
    return can_program && sdmmc_is_waiting(card);
}

static bool sdmmc_is_dat0_low(SdmmcCard *card) {
    return card->state != SDMMC_STATE_DISCONNECT && sdmmc_is_programming(card);
}

static void sdmmc_notify_ready(SdmmcCard *card) {
    sdbus_card_ready(SD_BUS(qdev_get_parent_bus(DEVICE(card))));
}

static uint32_t sdmmc_random_next(SdmmcCard *card, uint32_t values) {
    uint32_t hash = (card->random_step++ * SDMMC_RANDOM_HASH) >> 16;
    return (hash * values) >> 16;
}

static void sdmmc_delay_start(SdmmcCard *card, int64_t typical_ns) {
    uint32_t percent = SDMMC_DELAY_PERCENT_MIN + sdmmc_random_next(card, SDMMC_DELAY_PERCENT_SPREAD);
    int64_t delay_ns = typical_ns / 100 * percent;

    timer_mod_ns(card->delay_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + delay_ns);
}

static void sdmmc_password_clear(SdmmcCard *card) {
    card->is_locked = false;
    card->saved.password_size = 0;
    memset(card->saved.password, 0, sizeof(card->saved.password));
}

static void sdmmc_force_erase_end(SdmmcCard *card) {
    card->is_force_erasing = false;
    sdmmc_password_clear(card);
    if (card->saved.groups_count > 0)
        bitmap_zero(card->saved.protected_groups, card->saved.groups_count);
    sdmmc_csd_flags_write(card, card->saved.csd_flags & ~SDMMC_CSD_TMP_WRITE_PROTECT);
    sdmmc_saved_state_commit(card);
}

static void sdmmc_handle_wait_step(SdmmcCard *card) {
    if (sdmmc_is_waiting(card))
        return;

    if (card->is_force_erasing)
        sdmmc_force_erase_end(card);
    if (card->state == SDMMC_STATE_PROGRAM) {
        card->state = SDMMC_STATE_TRANSFER;
    } else if (card->state == SDMMC_STATE_DISCONNECT) {
        card->state = SDMMC_STATE_STANDBY;
    }
    sdmmc_notify_ready(card);
}

static void sdmmc_delay_timer(void *opaque) {
    sdmmc_handle_wait_step(opaque);
}

static SdmmcRequest *sdmmc_request_new(SdmmcCard *card, uint64_t address, uint32_t data_size) {
    SdmmcRequest *request = g_malloc(sizeof(*request) + data_size);

    request->card = card;
    request->address = address;
    qemu_iovec_init_buf(&request->qiov, request->data, data_size);
    card->request = request;
    return request;
}

static void sdmmc_request_end(SdmmcRequest *request) {
    SdmmcCard *card = request->card;

    g_free(request);
    if (card) {
        card->request = NULL;
        sdmmc_handle_wait_step(card);
    }
}

static void sdmmc_wait_abort(SdmmcCard *card) {
    timer_del(card->delay_timer);
    if (card->request) {
        card->request->card = NULL;
        card->request = NULL;
    }
}

static void sdmmc_handle_read_complete(void *opaque, int result) {
    SdmmcRequest *request = opaque;
    SdmmcCard *card = request->card;

    if (card && result < 0) {
        card->errors |= CARD_ECC_FAILED;
    } else if (card) {
        card->data_size = request->qiov.size;
        memcpy(card->data, request->data, card->data_size);
    }
    sdmmc_request_end(request);
}

static void sdmmc_handle_write_complete(void *opaque, int result) {
    SdmmcRequest *request = opaque;
    SdmmcCard *card = request->card;

    if (card && result < 0) {
        card->errors |= CC_ERROR;
        card->is_write_aborted = true;
    } else if (card) {
        card->written_blocks += request->qiov.size / card->block_size;
    }
    sdmmc_request_end(request);
}

static void sdmmc_program_start(SdmmcCard *card, uint64_t units) {
    card->state = SDMMC_STATE_PROGRAM;
    sdmmc_delay_start(card, MIN(card->profile->program_ns * units, SDMMC_PROGRAM_LIMIT_NS));
}

static enum SdmmcResponse sdmmc_reject_command(SdmmcCard *card) {
    card->errors |= ILLEGAL_COMMAND;
    return SDMMC_RESPONSE_NONE;
}

static enum SdmmcResponse sdmmc_register_read_start(SdmmcCard *card, uint32_t size) {
    card->state = SDMMC_STATE_DATA;
    card->is_memory_transfer = false;
    card->data_size = size;
    card->data_offset = 0;
    sdmmc_delay_start(card, card->profile->read_ns);
    return SDMMC_RESPONSE_R1;
}

static enum SdmmcResponse sdmmc_register_write_start(
    SdmmcCard *card,
    uint32_t size,
    void (*handle_register_write)(SdmmcCard *card)
) {
    card->state = SDMMC_STATE_RECEIVE;
    card->is_memory_transfer = false;
    card->handle_register_write = handle_register_write;
    card->data_size = size;
    card->data_offset = 0;
    return SDMMC_RESPONSE_R1;
}

static uint64_t sdmmc_argument_to_address(SdmmcCard *card, uint32_t argument) {
    return card->is_high_capacity ? (uint64_t) argument * SDMMC_SECTOR_SIZE : argument;
}

static bool sdmmc_check_access(SdmmcCard *card, uint64_t address, const SdmmcAccessRules *rules) {
    uint32_t physical_size = rules->physical_block_size;
    uint64_t last_address = address + card->block_size - 1;
    bool is_whole_block = card->block_size == physical_size || card->block_size == SDMMC_SECTOR_SIZE;

    if (card->block_size > physical_size || (!is_whole_block && !rules->can_be_partial)) {
        card->errors |= BLOCK_LEN_ERROR;
        return false;
    }
    if (last_address >= card->size) {
        card->errors |= OUT_OF_RANGE;
        return false;
    }
    if (address / physical_size != last_address / physical_size && !rules->can_be_misaligned) {
        card->errors |= ADDRESS_ERROR;
        return false;
    }
    return true;
}

static bool sdmmc_is_block_protected(SdmmcCard *card, uint64_t address) {
    return sdmmc_is_write_protected(card) || sdmmc_is_group_protected(card, address) ||
        sdmmc_is_group_protected(card, address + card->block_size - 1);
}

static bool sdmmc_check_write_access(SdmmcCard *card, uint64_t address) {
    if (!sdmmc_check_access(card, address, &card->write_rules))
        return false;
    if (sdmmc_is_block_protected(card, address)) {
        card->errors |= WP_VIOLATION;
        return false;
    }
    return true;
}

static uint32_t sdmmc_get_buffered_read_size(SdmmcCard *card) {
    if (!is_power_of_2(card->block_size) || !QEMU_IS_ALIGNED(card->address, card->block_size))
        return card->block_size;

    uint64_t blocks = MIN(SDMMC_BUFFER_SIZE, card->size - card->address) / card->block_size;
    if (card->remaining_blocks > 0)
        blocks = MIN(blocks, card->remaining_blocks);
    return blocks * card->block_size;
}

static void sdmmc_buffer_read_start(SdmmcCard *card) {
    card->data_size = 0;
    card->data_offset = 0;
    if (!sdmmc_check_access(card, card->address, &card->read_rules))
        return;

    SdmmcRequest *request = sdmmc_request_new(card, card->address, sdmmc_get_buffered_read_size(card));
    blk_aio_preadv(card->blk, request->address, &request->qiov, 0, sdmmc_handle_read_complete, request);
}

static void sdmmc_block_read_end(SdmmcCard *card) {
    card->address += card->block_size;
    if (card->remaining_blocks > 0 && --card->remaining_blocks == 0) {
        card->state = SDMMC_STATE_TRANSFER;
    } else if (card->data_offset == card->data_size) {
        sdmmc_buffer_read_start(card);
    }
}

static void sdmmc_buffer_write_start(SdmmcCard *card) {
    if (card->data_offset == 0)
        return;

    SdmmcRequest *request = sdmmc_request_new(card, card->address - card->data_offset, card->data_offset);
    memcpy(request->data, card->data, card->data_offset);
    blk_aio_pwritev(card->blk, request->address, &request->qiov, BDRV_REQ_SERIALISING,
        sdmmc_handle_write_complete, request);
    card->data_offset = 0;
}

static void sdmmc_block_write_end(SdmmcCard *card) {
    bool is_last_block = card->remaining_blocks == 1;

    if (!card->is_write_aborted && !sdmmc_check_write_access(card, card->address))
        card->is_write_aborted = true;
    if (card->is_write_aborted) {
        card->data_offset -= card->block_size;
    } else {
        card->address += card->block_size;
        card->remaining_blocks -= card->remaining_blocks > 0 ? 1 : 0;
    }

    if (is_last_block || card->data_offset + card->block_size > SDMMC_BUFFER_SIZE)
        sdmmc_buffer_write_start(card);
    if (is_last_block)
        sdmmc_program_start(card, 1);
}

static enum SdmmcResponse sdmmc_read_start(SdmmcCard *card, uint32_t argument, uint32_t blocks) {
    uint64_t address = sdmmc_argument_to_address(card, argument);
    if (!sdmmc_check_access(card, address, &card->read_rules))
        return SDMMC_RESPONSE_R1;

    card->state = SDMMC_STATE_DATA;
    card->is_memory_transfer = true;
    card->address = address;
    card->remaining_blocks = blocks;
    sdmmc_buffer_read_start(card);
    sdmmc_delay_start(card, card->profile->read_ns);
    return SDMMC_RESPONSE_R1;
}

static enum SdmmcResponse sdmmc_write_start(SdmmcCard *card, uint32_t argument, uint32_t blocks) {
    uint64_t address = sdmmc_argument_to_address(card, argument);
    if (!sdmmc_check_access(card, address, &card->write_rules))
        return SDMMC_RESPONSE_R1;

    card->state = SDMMC_STATE_RECEIVE;
    card->is_memory_transfer = true;
    card->address = address;
    card->remaining_blocks = blocks;
    card->written_blocks = 0;
    card->is_write_aborted = sdmmc_is_block_protected(card, address);
    card->next_response_errors = card->is_write_aborted ? WP_VIOLATION : 0;
    card->data_offset = 0;
    return SDMMC_RESPONSE_R1;
}

static void sdmmc_enter_idle(SdmmcCard *card) {
    sdmmc_wait_abort(card);
    card->state = SDMMC_STATE_IDLE;
    card->ocr &= ~(SDMMC_OCR_POWER_UP | SDMMC_OCR_HIGH_CAPACITY);
    card->is_if_cond_accepted = false;
    card->errors = 0;
    card->next_response_errors = 0;
    card->rca = card->profile->type == SDMMC_CARD_MMC ? SDMMC_MMC_DEFAULT_RCA : 0;
    card->block_size = card->default_block_size;
    card->lock_block_size = card->default_block_size;
    card->is_force_erasing = false;
    card->dat_lines = 0b0001;
    memcpy(card->ext_csd, card->profile->ext_csd, SDMMC_EXT_CSD_MODES_SIZE);
    card->is_app_command_expected = false;
    card->preset_blocks = 0;
    card->written_blocks = 0;
    card->erase_step = SDMMC_ERASE_NONE;
}

static enum SdmmcResponse sdmmc_go_idle_state(SdmmcCard *card, uint32_t _argument) {
    sdmmc_enter_idle(card);
    return SDMMC_RESPONSE_NONE;
}

static enum SdmmcResponse sdmmc_send_op_cond(SdmmcCard *card, uint32_t argument) {
    uint32_t host_voltages = argument & SDMMC_OCR_VOLTAGES;
    if (host_voltages == 0)
        return SDMMC_RESPONSE_R3;
    bool is_mmc = card->profile->type == SDMMC_CARD_MMC;
    bool is_host_high_capacity = (argument & SDMMC_OCR_HIGH_CAPACITY) != 0;
    bool is_addressing_mismatch = is_mmc && card->is_high_capacity && !is_host_high_capacity;
    if ((host_voltages & card->ocr) == 0 || is_addressing_mismatch) {
        card->state = SDMMC_STATE_INACTIVE;
        return SDMMC_RESPONSE_NONE;
    }

    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    if (!card->is_init_started) {
        card->is_init_started = true;
        card->init_end_ns = now_ns + SDMMC_INIT_NS;
    }
    bool can_host_use_card = !card->is_high_capacity ||
        (is_host_high_capacity && (is_mmc || card->is_if_cond_accepted));
    if (now_ns >= card->init_end_ns && can_host_use_card) {
        card->ocr |= SDMMC_OCR_POWER_UP | (card->is_high_capacity ? SDMMC_OCR_HIGH_CAPACITY : 0);
        card->state = SDMMC_STATE_READY;
    }
    return SDMMC_RESPONSE_R3;
}

static enum SdmmcResponse sdmmc_all_send_cid(SdmmcCard *card, uint32_t _argument) {
    card->state = SDMMC_STATE_IDENT;
    return SDMMC_RESPONSE_CID;
}

static enum SdmmcResponse sdmmc_sd_send_relative_addr(SdmmcCard *card, uint32_t _argument) {
    card->rca += SDMMC_SD_RCA_STEP;
    if (card->rca == 0)
        card->rca = SDMMC_SD_RCA_STEP;
    card->state = SDMMC_STATE_STANDBY;
    return SDMMC_RESPONSE_R6;
}

static enum SdmmcResponse sdmmc_mmc_set_relative_addr(SdmmcCard *card, uint32_t argument) {
    card->rca = argument >> 16;
    card->state = SDMMC_STATE_STANDBY;
    return SDMMC_RESPONSE_R1;
}

static void sdmmc_deselect(SdmmcCard *card) {
    if (card->state == SDMMC_STATE_PROGRAM) {
        card->state = SDMMC_STATE_DISCONNECT;
        return;
    }
    sdmmc_wait_abort(card);
    card->state = SDMMC_STATE_STANDBY;
}

static enum SdmmcResponse sdmmc_select_card(SdmmcCard *card, uint32_t argument) {
    bool is_addressed = card->rca != 0 && argument >> 16 == card->rca;
    bool is_selected = card->state != SDMMC_STATE_STANDBY && card->state != SDMMC_STATE_DISCONNECT;

    if (is_addressed && is_selected)
        return sdmmc_reject_command(card);
    if (is_addressed) {
        card->state = card->state == SDMMC_STATE_DISCONNECT ? SDMMC_STATE_PROGRAM : SDMMC_STATE_TRANSFER;
        return SDMMC_RESPONSE_R1;
    }
    if (is_selected)
        sdmmc_deselect(card);
    return SDMMC_RESPONSE_NONE;
}

static enum SdmmcResponse sdmmc_send_if_cond(SdmmcCard *card, uint32_t argument) {
    uint32_t sd_spec = card->profile->scr[0] & 0xF;
    if (sd_spec < SDMMC_SD_SPEC_2_00)
        return sdmmc_reject_command(card);
    if (extract32(argument, 8, 4) != SDMMC_IF_COND_VOLTAGE_2V7_3V6)
        return SDMMC_RESPONSE_NONE;
    card->is_if_cond_accepted = true;
    return SDMMC_RESPONSE_R7;
}

static enum SdmmcResponse sdmmc_send_csd(SdmmcCard *_card, uint32_t _argument) {
    return SDMMC_RESPONSE_CSD;
}

static enum SdmmcResponse sdmmc_send_cid(SdmmcCard *_card, uint32_t _argument) {
    return SDMMC_RESPONSE_CID;
}

static enum SdmmcResponse sdmmc_stop_transmission(SdmmcCard *card, uint32_t _argument) {
    if (card->state == SDMMC_STATE_RECEIVE && card->is_memory_transfer) {
        card->data_offset -= card->data_offset % card->block_size;
        sdmmc_buffer_write_start(card);
        sdmmc_program_start(card, 1);
    } else {
        sdmmc_wait_abort(card);
        card->state = SDMMC_STATE_TRANSFER;
    }
    return SDMMC_RESPONSE_R1;
}

static enum SdmmcResponse sdmmc_send_status(SdmmcCard *_card, uint32_t _argument) {
    return SDMMC_RESPONSE_R1;
}

static enum SdmmcResponse sdmmc_go_inactive_state(SdmmcCard *card, uint32_t _argument) {
    sdmmc_wait_abort(card);
    card->state = SDMMC_STATE_INACTIVE;
    return SDMMC_RESPONSE_NONE;
}

static enum SdmmcResponse sdmmc_set_blocklen(SdmmcCard *card, uint32_t argument) {
    if (argument == 0 || argument > card->default_block_size) {
        card->errors |= BLOCK_LEN_ERROR;
        return SDMMC_RESPONSE_R1;
    }

    card->lock_block_size = argument;
    if (!card->is_high_capacity)
        card->block_size = argument;
    return SDMMC_RESPONSE_R1;
}

static enum SdmmcResponse sdmmc_read_single_block(SdmmcCard *card, uint32_t argument) {
    return sdmmc_read_start(card, argument, 1);
}

static enum SdmmcResponse sdmmc_read_multiple_block(SdmmcCard *card, uint32_t argument) {
    return sdmmc_read_start(card, argument, card->preset_blocks);
}

static enum SdmmcResponse sdmmc_write_block(SdmmcCard *card, uint32_t argument) {
    return sdmmc_write_start(card, argument, 1);
}

static enum SdmmcResponse sdmmc_write_multiple_block(SdmmcCard *card, uint32_t argument) {
    return sdmmc_write_start(card, argument, card->preset_blocks);
}

static enum SdmmcResponse sdmmc_sd_speed_class_control(SdmmcCard *card, uint32_t _argument) {
    if ((card->profile->scr[3] & SDMMC_SCR_SPEED_CLASS_CONTROL) == 0)
        return sdmmc_reject_command(card);
    sdmmc_program_start(card, 1);
    return SDMMC_RESPONSE_R1;
}

static enum SdmmcResponse sdmmc_mmc_set_block_count(SdmmcCard *card, uint32_t argument) {
    card->preset_blocks = extract32(argument, 0, 16);
    return SDMMC_RESPONSE_R1;
}

static enum SdmmcResponse sdmmc_erase_set_start(SdmmcCard *card, uint32_t argument) {
    uint64_t address = sdmmc_argument_to_address(card, argument);

    if (address >= card->size) {
        card->errors |= OUT_OF_RANGE;
        card->erase_step = SDMMC_ERASE_NONE;
        return SDMMC_RESPONSE_R1;
    }
    card->erase_start = address;
    card->erase_step = SDMMC_ERASE_HAS_START;
    return SDMMC_RESPONSE_R1;
}

static enum SdmmcResponse sdmmc_erase_set_end(SdmmcCard *card, uint32_t argument) {
    uint64_t address = sdmmc_argument_to_address(card, argument);
    enum SdmmcEraseStep step = card->erase_step;

    card->erase_step = SDMMC_ERASE_NONE;
    if (step != SDMMC_ERASE_HAS_START) {
        card->errors |= ERASE_SEQ_ERROR;
        return SDMMC_RESPONSE_R1;
    }
    if (address >= card->size) {
        card->errors |= OUT_OF_RANGE;
        return SDMMC_RESPONSE_R1;
    }
    card->erase_end = address;
    card->erase_step = SDMMC_ERASE_HAS_RANGE;
    return SDMMC_RESPONSE_R1;
}

static void sdmmc_erase_chunk_start(SdmmcRequest *request) {
    SdmmcCard *card = request->card;
    uint64_t unprotected_end = request->end;

    if (!card->is_force_erasing) {
        request->address = sdmmc_skip_groups(card, request->address, request->end, true);
        unprotected_end = sdmmc_skip_groups(card, request->address, request->end, false);
    }
    if (request->address == request->end) {
        sdmmc_request_end(request);
        return;
    }

    uint64_t size = MIN(unprotected_end - request->address, SDMMC_ERASE_CHUNK_SIZE);
    qemu_iovec_init_buf(&request->qiov, request->data, size);
    blk_aio_pwritev(card->blk, request->address, &request->qiov, BDRV_REQ_SERIALISING,
        sdmmc_handle_erase_complete, request);
}

static void sdmmc_handle_erase_complete(void *opaque, int result) {
    SdmmcRequest *request = opaque;
    SdmmcCard *card = request->card;

    request->address += request->qiov.size;
    if (card && result < 0) {
        card->errors |= SD_ERROR;
        card->is_force_erasing = false;
    } else if (card && request->address < request->end) {
        sdmmc_erase_chunk_start(request);
        return;
    }
    sdmmc_request_end(request);
}

static void sdmmc_erase_range(SdmmcCard *card, uint64_t start, uint64_t end) {
    bool is_erased_to_zero = card->profile->type == SDMMC_CARD_SD && (card->profile->scr[1] & BIT(7)) == 0;
    uint32_t chunk_size = MIN(end - start, SDMMC_ERASE_CHUNK_SIZE);
    SdmmcRequest *request = sdmmc_request_new(card, start, chunk_size);

    request->end = end;
    memset(request->data, is_erased_to_zero ? 0x00 : 0xFF, chunk_size);
    sdmmc_erase_chunk_start(request);
}

static enum SdmmcResponse sdmmc_erase(SdmmcCard *card, uint32_t _argument) {
    enum SdmmcEraseStep step = card->erase_step;

    card->erase_step = SDMMC_ERASE_NONE;
    if (step != SDMMC_ERASE_HAS_RANGE) {
        card->errors |= ERASE_SEQ_ERROR;
        return SDMMC_RESPONSE_R1;
    }
    if (card->erase_start > card->erase_end) {
        card->errors |= ERASE_PARAM;
        return SDMMC_RESPONSE_R1;
    }
    if (sdmmc_is_write_protected(card)) {
        card->errors |= WP_ERASE_SKIP;
        return SDMMC_RESPONSE_R1;
    }

    uint64_t first_unit = card->erase_start / card->erase_unit_size;
    uint64_t end_unit = card->erase_end / card->erase_unit_size + 1;
    uint64_t start = first_unit * card->erase_unit_size;
    uint64_t end = MIN(end_unit * card->erase_unit_size, card->size);
    if (sdmmc_skip_groups(card, start, end, false) != end)
        card->errors |= WP_ERASE_SKIP;
    sdmmc_program_start(card, end_unit - first_unit);
    sdmmc_erase_range(card, start, end);
    return SDMMC_RESPONSE_R1;
}

static void sdmmc_csd_write(SdmmcCard *card) {
    uint8_t old_flags = card->saved.csd_flags;
    uint8_t new_flags = card->data[SDMMC_CSD_FLAGS_OFFSET];
    uint8_t cleared_flags = old_flags & ~new_flags;
    bool is_read_only_part_same = memcmp(card->data, card->csd, SDMMC_CSD_FLAGS_OFFSET) == 0;

    if (!is_read_only_part_same || (cleared_flags & (SDMMC_CSD_COPY | SDMMC_CSD_PERM_WRITE_PROTECT)) != 0) {
        card->errors |= CID_CSD_OVERWRITE;
        return;
    }
    sdmmc_csd_flags_write(card, new_flags);
    sdmmc_saved_state_commit(card);
}

static enum SdmmcResponse sdmmc_program_csd(SdmmcCard *card, uint32_t _argument) {
    return sdmmc_register_write_start(card, SDMMC_REGISTER_SIZE, sdmmc_csd_write);
}

static enum SdmmcResponse sdmmc_group_protection_write(SdmmcCard *card, uint32_t argument, bool is_protected) {
    uint64_t address = sdmmc_argument_to_address(card, argument);

    if (card->write_protection_group_size == 0)
        return sdmmc_reject_command(card);
    if (address >= card->size) {
        card->errors |= OUT_OF_RANGE;
        return SDMMC_RESPONSE_R1;
    }

    uint64_t group = address / card->write_protection_group_size;
    if (is_protected) {
        set_bit(group, card->saved.protected_groups);
    } else {
        clear_bit(group, card->saved.protected_groups);
    }
    sdmmc_saved_state_commit(card);
    sdmmc_program_start(card, 1);
    return SDMMC_RESPONSE_R1;
}

static enum SdmmcResponse sdmmc_set_write_prot(SdmmcCard *card, uint32_t argument) {
    return sdmmc_group_protection_write(card, argument, true);
}

static enum SdmmcResponse sdmmc_clr_write_prot(SdmmcCard *card, uint32_t argument) {
    return sdmmc_group_protection_write(card, argument, false);
}

static enum SdmmcResponse sdmmc_send_write_prot(SdmmcCard *card, uint32_t argument) {
    uint64_t address = sdmmc_argument_to_address(card, argument);
    uint32_t protection = 0;

    if (card->write_protection_group_size == 0)
        return sdmmc_reject_command(card);
    if (address >= card->size) {
        card->errors |= OUT_OF_RANGE;
        return SDMMC_RESPONSE_R1;
    }

    for (unsigned i = 0; i < SDMMC_PROTECTION_STATUS_GROUPS && address < card->size; i++) {
        protection |= sdmmc_is_group_protected(card, address) ? BIT(i) : 0;
        address += card->write_protection_group_size;
    }
    stl_be_p(card->data, protection);
    return sdmmc_register_read_start(card, sizeof(protection));
}

static bool sdmmc_force_erase_start(SdmmcCard *card) {
    bool is_permanently_protected = (card->saved.csd_flags & SDMMC_CSD_PERM_WRITE_PROTECT) != 0;

    if (!card->is_locked || !card->is_writable || is_permanently_protected)
        return false;

    card->is_force_erasing = true;
    sdmmc_program_start(card, DIV_ROUND_UP(card->size, card->erase_unit_size));
    sdmmc_erase_range(card, 0, card->size);
    return true;
}

static bool sdmmc_password_set(SdmmcCard *card, const uint8_t *passwords, uint32_t passwords_size) {
    SdmmcSavedState *saved = &card->saved;
    uint32_t old_size = saved->password_size;

    if (passwords_size <= old_size || passwords_size - old_size > SDMMC_PASSWORD_SIZE_MAX)
        return false;
    if (memcmp(passwords, saved->password, old_size) != 0)
        return false;

    saved->password_size = passwords_size - old_size;
    memcpy(saved->password, passwords + old_size, saved->password_size);
    sdmmc_saved_state_commit(card);
    return true;
}

static bool sdmmc_lock_execute(SdmmcCard *card) {
    SdmmcSavedState *saved = &card->saved;
    enum SdmmcLockMode mode = card->data[0] & SDMMC_LOCK_MODE_MASK;

    if (mode == SDMMC_LOCK_FORCE_ERASE)
        return sdmmc_force_erase_start(card);
    if (card->data_size < SDMMC_LOCK_HEADER_SIZE || card->data[1] > card->data_size - SDMMC_LOCK_HEADER_SIZE)
        return false;

    const uint8_t *password = &card->data[SDMMC_LOCK_HEADER_SIZE];
    uint32_t password_size = card->data[1];
    bool is_password_correct = password_size != 0 && password_size == saved->password_size &&
        memcmp(password, saved->password, password_size) == 0;

    switch (mode) {
        case SDMMC_LOCK_SET_PASSWORD:
        case SDMMC_LOCK_SET_PASSWORD_AND_LOCK:
            if (!sdmmc_password_set(card, password, password_size))
                return false;
            card->is_locked = mode == SDMMC_LOCK_SET_PASSWORD_AND_LOCK;
            return true;
        case SDMMC_LOCK_CLEAR_PASSWORD:
            if (!is_password_correct)
                return false;
            sdmmc_password_clear(card);
            sdmmc_saved_state_commit(card);
            return true;
        case SDMMC_LOCK_LOCK:
        case SDMMC_LOCK_UNLOCK: {
            bool is_lock = mode == SDMMC_LOCK_LOCK;
            if (!is_password_correct || card->is_locked == is_lock)
                return false;
            card->is_locked = is_lock;
            return true;
        }
        default:
            return false;
    }
}

static void sdmmc_lock_write(SdmmcCard *card) {
    if (!sdmmc_lock_execute(card))
        card->errors |= LOCK_UNLOCK_FAILED;
}

static enum SdmmcResponse sdmmc_lock_unlock(SdmmcCard *card, uint32_t _argument) {
    return sdmmc_register_write_start(card, card->lock_block_size, sdmmc_lock_write);
}

static enum SdmmcResponse sdmmc_sd_switch_function(SdmmcCard *card, uint32_t argument) {
    uint16_t current_ma = SDMMC_SWITCH_CURRENT_MA;

    memset(card->data, 0, SDMMC_SWITCH_STATUS_SIZE);
    for (unsigned group = 0; group < SDMMC_SWITCH_GROUPS; group++) {
        uint32_t function = extract32(argument, group * 4, 4);
        stw_be_p(&card->data[12 - group * 2], BIT(0));
        if (function != 0 && function != SDMMC_SWITCH_KEEP_FUNCTION) {
            card->data[16 - group / 2] |= 0xF << (group % 2 * 4);
            current_ma = 0;
        }
    }
    stw_be_p(&card->data[0], current_ma);
    return sdmmc_register_read_start(card, SDMMC_SWITCH_STATUS_SIZE);
}

static bool sdmmc_mmc_mode_write(SdmmcCard *card, unsigned index, uint8_t value) {
    static const uint8_t BUS_WIDTH_DAT_LINES[] = { 0b0001, 0b1111, 0b11111111 };

    switch (index) {
        case SDMMC_EXT_CSD_BUS_WIDTH:
            if (value >= ARRAY_SIZE(BUS_WIDTH_DAT_LINES))
                return false;
            card->dat_lines = BUS_WIDTH_DAT_LINES[value];
            break;
        case SDMMC_EXT_CSD_HS_TIMING:
            if (value > 1)
                return false;
            break;
        case SDMMC_EXT_CSD_POWER_CLASS:
            if (value > SDMMC_MMC_POWER_CLASS_MAX)
                return false;
            break;
        default:
            return false;
    }
    card->ext_csd[index] = value;
    return true;
}

static bool sdmmc_mmc_switch_execute(SdmmcCard *card, uint32_t argument) {
    unsigned index = extract32(argument, 16, 8);
    uint8_t value = extract32(argument, 8, 8);

    switch ((enum SdmmcSwitchAccess) extract32(argument, 24, 2)) {
        case SDMMC_SWITCH_COMMAND_SET:
            if (extract32(argument, 0, 3) != 0)
                return false;
            card->ext_csd[SDMMC_EXT_CSD_CMD_SET] = 1;
            return true;
        case SDMMC_SWITCH_SET_BITS:
            return sdmmc_mmc_mode_write(card, index, card->ext_csd[index] | value);
        case SDMMC_SWITCH_CLEAR_BITS:
            return sdmmc_mmc_mode_write(card, index, card->ext_csd[index] & ~value);
        case SDMMC_SWITCH_WRITE_BYTE:
            return sdmmc_mmc_mode_write(card, index, value);
    }
    g_assert_not_reached();
}

static enum SdmmcResponse sdmmc_mmc_switch(SdmmcCard *card, uint32_t argument) {
    if (!card->has_ext_csd)
        return sdmmc_reject_command(card);
    if (!sdmmc_mmc_switch_execute(card, argument))
        card->next_response_errors |= SDMMC_SWITCH_ERROR;
    sdmmc_program_start(card, 1);
    return SDMMC_RESPONSE_R1;
}

static enum SdmmcResponse sdmmc_mmc_send_ext_csd(SdmmcCard *card, uint32_t _argument) {
    if (!card->has_ext_csd)
        return sdmmc_reject_command(card);
    memcpy(card->data, card->ext_csd, SDMMC_EXT_CSD_SIZE);
    card->data[SDMMC_EXT_CSD_BUS_WIDTH] = 0;
    return sdmmc_register_read_start(card, SDMMC_EXT_CSD_SIZE);
}

static enum SdmmcResponse sdmmc_sd_app_cmd(SdmmcCard *card, uint32_t _argument) {
    card->is_app_command_expected = true;
    return SDMMC_RESPONSE_R1;
}

static enum SdmmcResponse sdmmc_sd_set_bus_width(SdmmcCard *card, uint32_t argument) {
    card->dat_lines = extract32(argument, 0, 2) == 2 ? 0b1111 : 0b0001;
    return SDMMC_RESPONSE_R1;
}

static enum SdmmcResponse sdmmc_sd_status(SdmmcCard *card, uint32_t _argument) {
    memset(card->data, 0, SDMMC_SD_STATUS_SIZE);
    card->data[0] = card->dat_lines == 0b1111 ? 2 << 6 : 0;
    return sdmmc_register_read_start(card, SDMMC_SD_STATUS_SIZE);
}

static enum SdmmcResponse sdmmc_sd_send_num_wr_blocks(SdmmcCard *card, uint32_t _argument) {
    stl_be_p(card->data, card->written_blocks);
    return sdmmc_register_read_start(card, sizeof(card->written_blocks));
}

static enum SdmmcResponse sdmmc_sd_set_wr_blk_erase_count(SdmmcCard *_card, uint32_t _argument) {
    return SDMMC_RESPONSE_R1;
}

static enum SdmmcResponse sdmmc_sd_set_clr_card_detect(SdmmcCard *_card, uint32_t _argument) {
    return SDMMC_RESPONSE_R1;
}

static enum SdmmcResponse sdmmc_sd_send_scr(SdmmcCard *card, uint32_t _argument) {
    memcpy(card->data, card->profile->scr, SDMMC_SCR_SIZE);
    return sdmmc_register_read_start(card, SDMMC_SCR_SIZE);
}

static const SdmmcCommand SDMMC_SD_COMMANDS[SDMMC_COMMANDS] = {
    [0] = { sdmmc_go_idle_state, SDMMC_CLASS_BASIC, SDMMC_IN_ANY },
    [2] = { sdmmc_all_send_cid, SDMMC_CLASS_BASIC, SDMMC_IN_READY },
    [3] = { sdmmc_sd_send_relative_addr, SDMMC_CLASS_BASIC, SDMMC_IN_IDENT | SDMMC_IN_STANDBY },
    [6] = { sdmmc_sd_switch_function, SDMMC_CLASS_SWITCH, SDMMC_IN_TRANSFER },
    [7] = { sdmmc_select_card, SDMMC_CLASS_BASIC, SDMMC_IN_ADDRESSED & ~SDMMC_IN_RECEIVE },
    [8] = { sdmmc_send_if_cond, SDMMC_CLASS_BASIC, SDMMC_IN_IDLE },
    [9] = { sdmmc_send_csd, SDMMC_CLASS_BASIC, SDMMC_IN_STANDBY, .is_addressed = true },
    [10] = { sdmmc_send_cid, SDMMC_CLASS_BASIC, SDMMC_IN_STANDBY, .is_addressed = true },
    [12] = { sdmmc_stop_transmission, SDMMC_CLASS_BASIC, SDMMC_IN_DATA | SDMMC_IN_RECEIVE },
    [13] = {
        sdmmc_send_status, SDMMC_CLASS_BASIC, SDMMC_IN_ADDRESSED,
        .is_addressed = true, .keeps_erase_sequence = true,
    },
    [15] = { sdmmc_go_inactive_state, SDMMC_CLASS_BASIC, SDMMC_IN_ADDRESSED, .is_addressed = true },
    [16] = { sdmmc_set_blocklen, SDMMC_CLASS_READ, SDMMC_IN_TRANSFER, .works_when_locked = true },
    [17] = { sdmmc_read_single_block, SDMMC_CLASS_READ, SDMMC_IN_TRANSFER },
    [18] = { sdmmc_read_multiple_block, SDMMC_CLASS_READ, SDMMC_IN_TRANSFER },
    [20] = { sdmmc_sd_speed_class_control, SDMMC_CLASS_WRITE, SDMMC_IN_TRANSFER },
    [24] = { sdmmc_write_block, SDMMC_CLASS_WRITE, SDMMC_IN_TRANSFER },
    [25] = { sdmmc_write_multiple_block, SDMMC_CLASS_WRITE, SDMMC_IN_TRANSFER },
    [27] = { sdmmc_program_csd, SDMMC_CLASS_WRITE, SDMMC_IN_TRANSFER },
    [28] = { sdmmc_set_write_prot, SDMMC_CLASS_WRITE_PROTECTION, SDMMC_IN_TRANSFER },
    [29] = { sdmmc_clr_write_prot, SDMMC_CLASS_WRITE_PROTECTION, SDMMC_IN_TRANSFER },
    [30] = { sdmmc_send_write_prot, SDMMC_CLASS_WRITE_PROTECTION, SDMMC_IN_TRANSFER },
    [32] = { sdmmc_erase_set_start, SDMMC_CLASS_ERASE, SDMMC_IN_TRANSFER, .keeps_erase_sequence = true },
    [33] = { sdmmc_erase_set_end, SDMMC_CLASS_ERASE, SDMMC_IN_TRANSFER, .keeps_erase_sequence = true },
    [38] = { sdmmc_erase, SDMMC_CLASS_ERASE, SDMMC_IN_TRANSFER, .keeps_erase_sequence = true },
    [42] = { sdmmc_lock_unlock, SDMMC_CLASS_LOCK, SDMMC_IN_TRANSFER },
    [55] = {
        sdmmc_sd_app_cmd, SDMMC_CLASS_APPLICATION, SDMMC_IN_IDLE | SDMMC_IN_ADDRESSED,
        .is_addressed = true, .works_when_locked = true,
    },
};

static const SdmmcCommand SDMMC_SD_APP_COMMANDS[SDMMC_COMMANDS] = {
    [6] = { sdmmc_sd_set_bus_width, SDMMC_CLASS_APPLICATION, SDMMC_IN_TRANSFER },
    [13] = { sdmmc_sd_status, SDMMC_CLASS_APPLICATION, SDMMC_IN_TRANSFER },
    [22] = { sdmmc_sd_send_num_wr_blocks, SDMMC_CLASS_APPLICATION, SDMMC_IN_TRANSFER },
    [23] = { sdmmc_sd_set_wr_blk_erase_count, SDMMC_CLASS_APPLICATION, SDMMC_IN_TRANSFER },
    [41] = { sdmmc_send_op_cond, SDMMC_CLASS_APPLICATION, SDMMC_IN_IDLE, .works_when_locked = true },
    [42] = { sdmmc_sd_set_clr_card_detect, SDMMC_CLASS_APPLICATION, SDMMC_IN_TRANSFER, .works_when_locked = true },
    [51] = { sdmmc_sd_send_scr, SDMMC_CLASS_APPLICATION, SDMMC_IN_TRANSFER },
};

static const SdmmcCommand SDMMC_MMC_COMMANDS[SDMMC_COMMANDS] = {
    [0] = { sdmmc_go_idle_state, SDMMC_CLASS_BASIC, SDMMC_IN_ANY },
    [1] = { sdmmc_send_op_cond, SDMMC_CLASS_BASIC, SDMMC_IN_IDLE },
    [2] = { sdmmc_all_send_cid, SDMMC_CLASS_BASIC, SDMMC_IN_READY },
    [3] = { sdmmc_mmc_set_relative_addr, SDMMC_CLASS_BASIC, SDMMC_IN_IDENT },
    [6] = { sdmmc_mmc_switch, SDMMC_CLASS_BASIC, SDMMC_IN_TRANSFER },
    [7] = { sdmmc_select_card, SDMMC_CLASS_BASIC, SDMMC_IN_ADDRESSED & ~SDMMC_IN_RECEIVE },
    [8] = { sdmmc_mmc_send_ext_csd, SDMMC_CLASS_BASIC, SDMMC_IN_TRANSFER },
    [9] = { sdmmc_send_csd, SDMMC_CLASS_BASIC, SDMMC_IN_STANDBY, .is_addressed = true },
    [10] = { sdmmc_send_cid, SDMMC_CLASS_BASIC, SDMMC_IN_STANDBY, .is_addressed = true },
    [12] = { sdmmc_stop_transmission, SDMMC_CLASS_BASIC, SDMMC_IN_DATA | SDMMC_IN_RECEIVE },
    [13] = {
        sdmmc_send_status, SDMMC_CLASS_BASIC, SDMMC_IN_ADDRESSED,
        .is_addressed = true, .keeps_erase_sequence = true,
    },
    [15] = { sdmmc_go_inactive_state, SDMMC_CLASS_BASIC, SDMMC_IN_ADDRESSED, .is_addressed = true },
    [16] = { sdmmc_set_blocklen, SDMMC_CLASS_READ, SDMMC_IN_TRANSFER, .works_when_locked = true },
    [17] = { sdmmc_read_single_block, SDMMC_CLASS_READ, SDMMC_IN_TRANSFER },
    [18] = { sdmmc_read_multiple_block, SDMMC_CLASS_READ, SDMMC_IN_TRANSFER },
    [23] = { sdmmc_mmc_set_block_count, SDMMC_CLASS_READ, SDMMC_IN_TRANSFER },
    [24] = { sdmmc_write_block, SDMMC_CLASS_WRITE, SDMMC_IN_TRANSFER },
    [25] = { sdmmc_write_multiple_block, SDMMC_CLASS_WRITE, SDMMC_IN_TRANSFER },
    [27] = { sdmmc_program_csd, SDMMC_CLASS_WRITE, SDMMC_IN_TRANSFER },
    [28] = { sdmmc_set_write_prot, SDMMC_CLASS_WRITE_PROTECTION, SDMMC_IN_TRANSFER },
    [29] = { sdmmc_clr_write_prot, SDMMC_CLASS_WRITE_PROTECTION, SDMMC_IN_TRANSFER },
    [30] = { sdmmc_send_write_prot, SDMMC_CLASS_WRITE_PROTECTION, SDMMC_IN_TRANSFER },
    [35] = { sdmmc_erase_set_start, SDMMC_CLASS_ERASE, SDMMC_IN_TRANSFER, .keeps_erase_sequence = true },
    [36] = { sdmmc_erase_set_end, SDMMC_CLASS_ERASE, SDMMC_IN_TRANSFER, .keeps_erase_sequence = true },
    [38] = { sdmmc_erase, SDMMC_CLASS_ERASE, SDMMC_IN_TRANSFER, .keeps_erase_sequence = true },
    [42] = { sdmmc_lock_unlock, SDMMC_CLASS_LOCK, SDMMC_IN_TRANSFER },
};

static bool sdmmc_is_command_legal(SdmmcCard *card, const SdmmcCommand *command) {
    return command->execute && (card->command_classes & BIT(command->command_class)) != 0 &&
        (command->states & BIT(card->state)) != 0;
}

static bool sdmmc_is_command_unlocked(SdmmcCard *card, const SdmmcCommand *command) {
    return !card->is_locked || command->works_when_locked || command->command_class == SDMMC_CLASS_BASIC ||
        command->command_class == SDMMC_CLASS_LOCK;
}

static uint32_t sdmmc_get_clock_limit_hz(SdmmcCard *card) {
    bool is_identification = (SDMMC_IN_IDENTIFICATION & BIT(card->state)) != 0;
    if (is_identification)
        return SDMMC_IDENTIFICATION_CLOCK_HZ;
    if (card->ext_csd[SDMMC_EXT_CSD_HS_TIMING] == 0)
        return card->max_clock_hz;
    bool is_52mhz_card = (card->ext_csd[SDMMC_EXT_CSD_CARD_TYPE] & SDMMC_MMC_CARD_TYPE_52MHZ) != 0;
    return is_52mhz_card ? SDMMC_MMC_CLOCK_52MHZ_HZ : SDMMC_MMC_CLOCK_26MHZ_HZ;
}

static bool sdmmc_receive_command(SdmmcCard *card, uint32_t index, uint32_t clock_hz) {
    uint32_t limit_hz = sdmmc_get_clock_limit_hz(card);
    if (clock_hz <= limit_hz)
        return true;

    bool is_far_above_limit = clock_hz / 2 >= limit_hz;
    if (!is_far_above_limit && sdmmc_random_next(card, 100) >= SDMMC_OVERCLOCK_LOST_PERCENT)
        return true;

    DEBUG_LOG(&card->dbg, "CMD%u lost: %u Hz is above %u Hz\n", index, clock_hz, limit_hz);
    card->errors |= COM_CRC_ERROR;
    return false;
}

static size_t sdmmc_encode_response(
    SdmmcCard *card,
    enum SdmmcResponse type,
    uint32_t argument,
    uint32_t status,
    uint8_t *response
) {
    card->response_has_crc = type != SDMMC_RESPONSE_R3;
    switch (type) {
        case SDMMC_RESPONSE_NONE:
            return 0;
        case SDMMC_RESPONSE_R1:
            stl_be_p(response, status | card->errors);
            card->errors = 0;
            return 4;
        case SDMMC_RESPONSE_CID:
            memcpy(response, card->cid, sizeof(card->cid));
            return sizeof(card->cid);
        case SDMMC_RESPONSE_CSD:
            memcpy(response, card->csd, sizeof(card->csd));
            return sizeof(card->csd);
        case SDMMC_RESPONSE_R3:
            stl_be_p(response, card->ocr);
            return 4;
        case SDMMC_RESPONSE_R6:
            status |= card->errors;
            stw_be_p(response, card->rca);
            stw_be_p(response + 2, (extract32(status, 22, 2) << 14) | (extract32(status, 19, 1) << 13) |
                extract32(status, 0, 13));
            card->errors &= ~(COM_CRC_ERROR | ILLEGAL_COMMAND | SD_ERROR);
            return 4;
        case SDMMC_RESPONSE_R7:
            stl_be_p(response, extract32(argument, 0, 12));
            return 4;
    }
    g_assert_not_reached();
}

static size_t sdmmc_do_command(SDState *sd, SDRequest *request, uint8_t *response, size_t response_size) {
    SdmmcCard *card = SDMMC_CARD(sd);

    assert(response_size >= SDMMC_REGISTER_SIZE);
    if (!card->has_medium || card->state == SDMMC_STATE_INACTIVE)
        return 0;

    uint32_t clock_hz = sdbus_get_clock_hz(SD_BUS(qdev_get_parent_bus(DEVICE(card))));
    unsigned index = request->cmd % SDMMC_COMMANDS;
    if (!sdmmc_receive_command(card, index, clock_hz))
        return 0;

    bool is_app_command = card->is_app_command_expected && SDMMC_SD_APP_COMMANDS[index].execute;
    const SdmmcCommand *command = is_app_command ? &SDMMC_SD_APP_COMMANDS[index] : &card->commands[index];

    if (command->is_addressed && request->arg >> 16 != card->rca)
        return 0;

    DEBUG_LOG(&card->dbg, "%s%u(%08X) in %s at %u Hz\n", is_app_command ? "ACMD" : "CMD", index,
        request->arg, SDMMC_STATE_NAMES[card->state], clock_hz);
    card->is_app_command_expected = false;
    if (!sdmmc_is_command_legal(card, command)) {
        DEBUG_LOG(&card->dbg, "illegal command\n");
        sdmmc_reject_command(card);
        return 0;
    }
    if (!sdmmc_is_command_unlocked(card, command)) {
        DEBUG_LOG(&card->dbg, "the card is locked\n");
        sdmmc_reject_command(card);
        return 0;
    }
    if (card->erase_step != SDMMC_ERASE_NONE && !command->keeps_erase_sequence) {
        card->erase_step = SDMMC_ERASE_NONE;
        card->errors |= ERASE_RESET;
    }

    bool was_dat0_low = sdmmc_is_dat0_low(card);
    uint32_t status = card->state << SDMMC_CURRENT_STATE_SHIFT;
    status |= sdmmc_is_programming(card) ? 0 : READY_FOR_DATA;
    status |= card->is_locked ? CARD_IS_LOCKED : 0;

    enum SdmmcResponse type = command->execute(card, request->arg);
    if (command->execute != sdmmc_mmc_set_block_count)
        card->preset_blocks = 0;
    if (is_app_command || card->is_app_command_expected)
        status |= APP_CMD;

    if (was_dat0_low && !sdmmc_is_dat0_low(card))
        sdmmc_notify_ready(card);

    size_t size = sdmmc_encode_response(card, type, request->arg, status, response);
    card->errors |= card->next_response_errors;
    card->next_response_errors = 0;
    return size;
}

static bool sdmmc_receive_ready(SDState *sd) {
    SdmmcCard *card = SDMMC_CARD(sd);
    return card->state == SDMMC_STATE_RECEIVE && !sdmmc_is_waiting(card);
}

static bool sdmmc_data_ready(SDState *sd) {
    SdmmcCard *card = SDMMC_CARD(sd);
    return card->state == SDMMC_STATE_DATA && card->data_size > 0 && !sdmmc_is_waiting(card);
}

static size_t sdmmc_write_data(SDState *sd, const void *buffer, size_t length) {
    SdmmcCard *card = SDMMC_CARD(sd);

    if (!sdmmc_receive_ready(sd))
        return length;

    uint32_t block_size = card->is_memory_transfer ? card->block_size : card->data_size;
    size_t size = MIN(length, block_size - card->data_offset % block_size);
    memcpy(card->data + card->data_offset, buffer, size);
    card->data_offset += size;
    if (card->data_offset % block_size != 0)
        return size;

    if (card->is_memory_transfer) {
        sdmmc_block_write_end(card);
    } else {
        sdmmc_program_start(card, 1);
        card->handle_register_write(card);
    }
    return size;
}

static size_t sdmmc_read_data(SDState *sd, void *buffer, size_t length) {
    SdmmcCard *card = SDMMC_CARD(sd);

    if (!sdmmc_data_ready(sd)) {
        memset(buffer, 0xFF, length);
        return length;
    }

    uint32_t block_size = card->is_memory_transfer ? card->block_size : card->data_size;
    size_t size = MIN(length, block_size - card->data_offset % block_size);
    memcpy(buffer, card->data + card->data_offset, size);
    card->data_offset += size;
    if (card->data_offset % block_size != 0)
        return size;

    if (card->is_memory_transfer) {
        sdmmc_block_read_end(card);
    } else {
        card->state = SDMMC_STATE_TRANSFER;
    }
    return size;
}

static uint8_t sdmmc_get_dat_lines(SDState *sd) {
    return sdmmc_is_dat0_low(SDMMC_CARD(sd)) ? 0b1110 : 0b1111;
}

static bool sdmmc_can_transfer_on(SDState *sd, uint8_t host_dat_lines) {
    SdmmcCard *card = SDMMC_CARD(sd);
    return host_dat_lines == card->dat_lines && (host_dat_lines & ~card->wired_dat_lines) == 0;
}

static void sdmmc_set_voltage(SDState *sd, uint16_t millivolts) {
    DEBUG_LOG(&SDMMC_CARD(sd)->dbg, "supply voltage %u mV\n", millivolts);
}

static bool sdmmc_get_inserted(SDState *sd) {
    return SDMMC_CARD(sd)->has_medium;
}

static bool sdmmc_get_readonly(SDState *sd) {
    return !SDMMC_CARD(sd)->is_writable;
}

static bool sdmmc_get_response_has_crc(SDState *sd) {
    return SDMMC_CARD(sd)->response_has_crc;
}

static void sdmmc_reset(DeviceState *dev) {
    SdmmcCard *card = SDMMC_CARD(dev);

    sdmmc_enter_idle(card);
    card->is_init_started = false;
    card->response_has_crc = true;
    card->random_step = 0;
    card->is_locked = card->saved.password_size != 0;
}

static bool sdmmc_open_image(SdmmcCard *card, Error **errp) {
    int64_t size = blk_getlength(card->blk);
    if (size < 0) {
        error_setg_errno(errp, -size, "cannot get the size of the card image");
        return false;
    }

    bool is_representable;
    if (card->has_ext_csd && size > SDMMC_BYTE_ADDRESSED_MAX) {
        card->is_high_capacity = true;
        is_representable = sdmmc_ext_csd_set_capacity(card, size);
    } else if (card->is_high_capacity) {
        is_representable = sdmmc_csd_set_high_capacity(card->csd, size);
    } else {
        is_representable = sdmmc_csd_set_capacity(card->csd, size);
    }
    if (!is_representable) {
        error_setg(errp, "card '%s' cannot have an image of %" PRId64 " bytes", card->profile->name, size);
        return false;
    }

    card->size = size;
    card->is_writable = blk_supports_write_perm(card->blk);
    uint64_t permissions = BLK_PERM_CONSISTENT_READ | (card->is_writable ? BLK_PERM_WRITE : 0);
    return blk_set_perm(card->blk, permissions, BLK_PERM_ALL, errp) == 0;
}

static void sdmmc_realize(DeviceState *dev, Error **errp) {
    SdmmcCard *card = SDMMC_CARD(dev);

    card->profile = card->profile_name ? sdmmc_find_profile(card->profile_name) : NULL;
    if (!card->profile) {
        error_setg(errp, "unknown card profile '%s'", card->profile_name ? card->profile_name : "");
        return;
    }

    card->commands = card->profile->type == SDMMC_CARD_SD ? SDMMC_SD_COMMANDS : SDMMC_MMC_COMMANDS;
    card->ocr = card->profile->ocr;
    memcpy(card->cid, card->profile->cid, sizeof(card->profile->cid));
    memcpy(card->csd, card->profile->csd, sizeof(card->profile->csd));
    memcpy(card->ext_csd, card->profile->ext_csd, sizeof(card->ext_csd));
    card->has_ext_csd = card->profile->type == SDMMC_CARD_MMC &&
        sdmmc_register_get(card->csd, 125, 122) >= SDMMC_MMC_SPEC_4_0;
    card->is_high_capacity = card->profile->type == SDMMC_CARD_SD &&
        sdmmc_register_get(card->csd, 127, 126) == SDMMC_CSD_HIGH_CAPACITY;
    card->has_medium = card->blk && blk_is_inserted(card->blk);
    if (card->has_medium && !sdmmc_open_image(card, errp))
        return;

    sdmmc_apply_csd(card);
    if (!sdmmc_saved_state_init(card, errp)) {
        g_free(card->saved.protected_groups);
        return;
    }

    sdmmc_register_seal(card->cid);
    sdmmc_csd_flags_write(card, card->saved.csd_flags);
    debug_channel_init_device(&card->dbg, dev);
    card->delay_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, sdmmc_delay_timer, card);
}

static void sdmmc_unrealize(DeviceState *dev) {
    SdmmcCard *card = SDMMC_CARD(dev);

    sdmmc_wait_abort(card);
    if (card->blk) {
        blk_drain(card->blk);
        /* The slot can reopen this drive before the removed card's RCU
         * callback runs. Release it here as release_drive() would at
         * finalization, so eject and immediate reinsertion are ordered. */
        blockdev_auto_del(card->blk);
        blk_detach_dev(card->blk, dev);
        card->blk = NULL;
    }
    timer_free(card->delay_timer);
    g_free(card->saved.protected_groups);
    debug_channel_cleanup(&card->dbg);
}

static const Property sdmmc_properties[] = {
    DEFINE_PROP_DRIVE("drive", SdmmcCard, blk),
    DEFINE_PROP_STRING("profile", SdmmcCard, profile_name),
    DEFINE_PROP_STRING("state-file", SdmmcCard, state_file),
    DEFINE_PROP_UINT8("wired-dat-lines", SdmmcCard, wired_dat_lines, 0b1111),
};

static void sdmmc_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    SDCardClass *sc = (SDCardClass *) klass;

    device_class_set_props(dc, sdmmc_properties);
    device_class_set_legacy_reset(dc, sdmmc_reset);
    dc->realize = sdmmc_realize;
    dc->unrealize = sdmmc_unrealize;
    dc->bus_type = TYPE_SD_BUS;
    set_bit(DEVICE_CATEGORY_STORAGE, dc->categories);

    sc->do_command = sdmmc_do_command;
    sc->write_data = sdmmc_write_data;
    sc->read_data = sdmmc_read_data;
    sc->receive_ready = sdmmc_receive_ready;
    sc->data_ready = sdmmc_data_ready;
    sc->set_voltage = sdmmc_set_voltage;
    sc->get_dat_lines = sdmmc_get_dat_lines;
    sc->can_transfer_on = sdmmc_can_transfer_on;
    sc->get_inserted = sdmmc_get_inserted;
    sc->get_readonly = sdmmc_get_readonly;
    sc->get_response_has_crc = sdmmc_get_response_has_crc;
}

static const TypeInfo sdmmc_info = {
    .name = TYPE_SDMMC_CARD,
    .parent = TYPE_DEVICE,
    .instance_size = sizeof(SdmmcCard),
    .class_size = sizeof(SDCardClass),
    .class_init = sdmmc_class_init,
};

static void sdmmc_register_types(void) {
    type_register_static(&sdmmc_info);
}
type_init(sdmmc_register_types)
