/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/block/block-writeback.h"
#include "system/memory.h"
#include "hw/core/memory-bus.h"
#include "hw/core/sysbus.h"
#include "hw/power/power-pin.h"
#include "system/debug-channel.h"
#include "parts.h"

#define TYPE_CFI_FLASH "cfi-flash"

#define CFI_ADDR 0x10
#define CFI_INDEX_MASK 0xFFF
#define CFI_ERASE_SECTOR_UNIT 256

OBJECT_DECLARE_SIMPLE_TYPE(CFIFlashState, CFI_FLASH)

typedef enum CFICommandSet CFICommandSet;
typedef struct CFIFlashEraseRegion CFIFlashEraseRegion;
typedef struct CFIFlashChipPart CFIFlashChipPart;
typedef struct CFIFlashOtp CFIFlashOtp;
typedef struct CFIQueryReader CFIQueryReader;
typedef struct CFIFlashPart CFIFlashPart;
typedef struct CFIFlashBlock CFIFlashBlock;
typedef struct CFIFlashDirtyRange CFIFlashDirtyRange;
typedef struct CFIFlashCommandSet CFIFlashCommandSet;
typedef enum CFIFlashResult CFIFlashResult;
typedef enum CFIFlashOutcome CFIFlashOutcome;
typedef struct CFIFlashWord CFIFlashWord;
typedef struct CFIFlashOperation CFIFlashOperation;

enum CFICommandSet {
    P_ID_INTEL_EXT          = 0x0001,
    P_ID_AMD_STD            = 0x0002,
    P_ID_INTEL_STD          = 0x0003,
    P_ID_INTEL_PERFORMANCE  = 0x0200,
};

enum CFIFlashResult {
    CFI_FLASH_OK,
    CFI_FLASH_PROTECTED,
    CFI_FLASH_OUT_OF_RANGE,
};

enum CFIFlashOutcome {
    CFI_FLASH_OUTCOME_DONE,
    CFI_FLASH_OUTCOME_FAILED,
    CFI_FLASH_OUTCOME_HANG,
    CFI_FLASH_OUTCOME_POWER_CUT,
};

struct CFIFlashEraseRegion {
    uint32_t offset;
    uint32_t size;
    uint32_t sector;
};

struct CFIFlashChipPart {
    uint32_t offset;
    uint32_t size;
    const CFIFlashEraseRegion *erase_regions;
    uint32_t erase_regions_count;
};

struct CFIFlashOtp {
    uint32_t addr;
    uint32_t size;
    uint32_t lock_size;
    uint32_t factory_size;
};

struct CFIQueryReader {
    const uint8_t *data;
    uint32_t size;
    uint32_t pos;
    bool overrun;
};

struct CFIFlashBlock {
    uint32_t offset;
    uint32_t size;
    bool protected;
    bool is_bad;
    /* The erase was interrupted: the block may read as blank, but programs fail until it is erased again */
    bool is_weak;
};

struct CFIFlashDirtyRange {
    uint32_t start;
    uint32_t end;
};

struct CFIFlashWord {
    uint32_t offset;
    uint32_t value;
    uint32_t size;
};

struct CFIFlashOperation {
    GArray *words;
    GPtrArray *blocks;
    CFIFlashOutcome outcome;
    int64_t remaining_ns;
    uint32_t idle_suspends;
    bool is_suspended;
};

struct CFIFlashPart {
    CFIFlashState *flash;
    uint16_t n;
    uint32_t size;
    uint32_t offset;
    const CFIFlashChipPart *info;

    bool read_array;
    uint32_t mmio_array_reads;
    uint32_t romd_threshold;
    int64_t romd_since_ns;

    uint8_t *storage;
    BlockWritebackArea writeback_area;
    CFIFlashDirtyRange stale_code;

    uint32_t blocks_n;
    CFIFlashBlock *blocks;

    CFIFlashOperation program;
    CFIFlashOperation erase;
    CFIFlashOperation *active;
    bool is_suspending;
    int64_t operation_end_ns;
    QEMUTimer *operation_timer;

    MemoryRegion mem;
};

struct CFIFlashCommandSet {
    size_t part_size;
    int64_t suspend_min_ns;
    int64_t suspend_max_ns;
    /* A resumed operation makes no progress for this long */
    int64_t program_resume_ns;
    int64_t erase_resume_ns;
    bool (*decode_pri)(CFIFlashState *flash);
    void (*init)(CFIFlashState *flash);
    uint64_t (*read)(CFIFlashPart *p, uint32_t offset, uint32_t size);
    void (*write)(CFIFlashPart *p, uint32_t offset, uint64_t value, uint32_t size);
    void (*reset)(CFIFlashState *flash, bool is_power_loss);
    void (*operation_finished)(CFIFlashPart *p, const CFIFlashOperation *op, bool is_failed);
    void (*operation_suspended)(CFIFlashPart *p, const CFIFlashOperation *op);
};

struct CFIFlashState {
    SysBusDevice parent_obj;
    DebugChannel dbg;
    DeviceState *dev;
    MemoryRegion mmio;
    MemoryRegion unpowered_mmio;
    MemoryBusPort bus_port;
    PowerInputSpec vcc_spec;
    PowerInputSpec vccq_spec;
    PowerInput vcc;
    PowerInput vccq;
    bool is_powered;

    BlockBackend *blk;
    const CFIFlashChip *chip;
    const CFIFlashCommandSet *cmdset;
    void *cmdset_state;

    const char *name;
    char *otp0_file;
    char *otp1_file;
    char *efa_file;
    int otp0_fd;
    int otp1_fd;
    int efa_fd;
    CFIFlashDirtyRange otp0_dirty;
    CFIFlashDirtyRange otp1_dirty;
    CFIFlashDirtyRange efa_dirty;

    uint32_t unpowered_ms;
    QEMUTimer *power_on_timer;

    bool writable;
    BlockWriteback writeback;
    Notifier shutdown_notifier;

    GRand *random;
    uint32_t wear;
    uint32_t seed;
    uint32_t time_min;
    uint32_t time_max;
    uint32_t suspend_min_ns;
    uint32_t suspend_max_ns;
    uint32_t settle_ns;
    uint32_t fail_program;
    uint32_t fail_erase;
    uint32_t bad_block;
    uint32_t hang_operation;
    uint32_t power_cut_operations;
    uint32_t next_power_cut;
    char *hex_pri;
    uint32_t program_count;
    uint32_t erase_count;
    bool strict;

    uint16_t vid;
    uint16_t pid[CFI_FLASH_PID_WORDS];

    char *hex_otp0_data;
    char *hex_otp1_data;

    uint32_t offset;
    bool dyb_protected;
    OnOffAuto otp_locked;

    uint32_t size;
    uint32_t word_program_typical_us;
    uint32_t buffer_program_typical_us;
    uint32_t block_erase_typical_ms;
    uint32_t write_buffer_size;
    uint16_t algorithm;
    uint16_t pri_addr;
    uint32_t pri_features;
    uint32_t cfi_erase_regions_n;
    CFIFlashEraseRegion *cfi_erase_regions;
    uint32_t chip_parts_n;
    CFIFlashChipPart *chip_parts;
    uint32_t efa_erase_regions_n;
    CFIFlashEraseRegion *efa_erase_regions;
    CFIFlashOtp otp0;
    CFIFlashOtp otp1;

    uint16_t *otp0_data;
    uint16_t *otp1_data;
    uint8_t *efa_storage;
    uint32_t efa_size;
    uint32_t efa_blocks_n;
    CFIFlashBlock *efa_blocks;

    uint32_t parts_n;
    CFIFlashPart **parts;
};

void cfi_flash_error(CFIFlashState *flash, const char *format, ...) G_GNUC_PRINTF(2, 3);
uint32_t cfi_query_read_le(CFIQueryReader *r, uint32_t bytes);
void cfi_query_skip(CFIQueryReader *r, uint32_t bytes);

uint32_t cfi_flash_array_read(CFIFlashPart *p, uint32_t offset, uint32_t size);
void cfi_flash_part_leave_read_array(CFIFlashPart *p);
CFIFlashBlock *cfi_flash_part_find_block(CFIFlashPart *p, uint32_t offset);
uint32_t cfi_flash_find_sector_size(CFIFlashPart *p, uint32_t offset);
void cfi_flash_array_changed(CFIFlashPart *p, uint32_t storage_offset, uint32_t size);
void cfi_flash_array_program(CFIFlashPart *p, uint32_t offset, uint32_t value, uint32_t size);
void cfi_flash_reset_chip(CFIFlashState *flash, bool is_power_loss);
uint32_t cfi_flash_block_get_blank_size(CFIFlashPart *p, const CFIFlashBlock *blk);
bool cfi_flash_query_read(CFIFlashPart *p, uint16_t index, uint32_t *value);

CFIFlashBlock *cfi_flash_efa_find_block(CFIFlashState *flash, uint32_t efa_offset);
CFIFlashResult cfi_flash_efa_read(CFIFlashState *flash, uint32_t efa_offset, uint32_t size, uint32_t *value);
CFIFlashResult cfi_flash_efa_program(CFIFlashState *flash, uint32_t efa_offset, uint64_t value, uint32_t size);
CFIFlashResult cfi_flash_efa_erase_block(CFIFlashState *flash, CFIFlashBlock *blk);

void cfi_flash_otp_program(CFIFlashState *flash, uint16_t *otp_data, uint32_t data_index, uint16_t value);

void cfi_flash_violation(CFIFlashState *flash, const char *format, ...) G_GNUC_PRINTF(2, 3);
CFIFlashPart *cfi_flash_find_busy_part(CFIFlashState *flash);
bool cfi_flash_has_unfinished_operation(const CFIFlashPart *p);
int64_t cfi_flash_program_ns(CFIFlashState *flash, uint32_t words);
int64_t cfi_flash_erase_ns(CFIFlashState *flash, uint32_t blocks);
void cfi_flash_schedule_power_cut(CFIFlashState *flash);
void cfi_flash_part_init_operations(CFIFlashPart *p);
void cfi_flash_finish_operations(CFIFlashState *flash);
void cfi_flash_interrupt_operations(CFIFlashState *flash);
void cfi_flash_check_read(CFIFlashPart *p, uint32_t offset);

void cfi_operation_add_word(CFIFlashOperation *op, uint32_t offset, uint32_t value, uint32_t size);
void cfi_operation_add_block(CFIFlashOperation *op, CFIFlashBlock *blk);
bool cfi_operation_contains(const CFIFlashPart *p, const CFIFlashOperation *op, uint32_t offset);
void cfi_operation_start(CFIFlashPart *p, CFIFlashOperation *op, int64_t duration_ns);
void cfi_operation_extend(CFIFlashPart *p, int64_t duration_ns);
void cfi_operation_cancel(CFIFlashPart *p);
void cfi_operation_suspend(CFIFlashPart *p);
void cfi_operation_resume(CFIFlashPart *p, CFIFlashOperation *op);

extern const CFIFlashCommandSet cfi_flash_intel_cmdset;
extern const CFIFlashCommandSet cfi_flash_amd_cmdset;
