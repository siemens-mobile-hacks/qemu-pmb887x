/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef TARGET_TEAK_CPU_H
#define TARGET_TEAK_CPU_H

#include "hw/core/cpu.h"
#include "hw/core/registerfields.h"
#include "system/memory.h"

#include "target/teak/decode.h"

#define TYPE_TEAK_CPU   "teak-cpu"

#define TEAK_BLOCK_REPEAT_LEVELS    4
#define TEAK_BLOCK_REPEAT_COUNTER_MASK  7U
#define TEAK_PROGRAM_SPACE_WORDS    0x10000U
#define TEAK_PROGRAM_SPACE_BYTES    (TEAK_PROGRAM_SPACE_WORDS * sizeof(uint16_t))
#define TEAK_MODULO_REGISTERS   6
#define TEAK_MODULO_STEP_MODES  3
#define TEAK_DATA_ADDRESS_SPACE_WORDS   0x10000U
#define TEAK_DATA_PAGE_SHIFT    8
#define TEAK_DATA_PAGE_WORDS    (1U << TEAK_DATA_PAGE_SHIFT)
#define TEAK_DATA_PAGE_COUNT    (TEAK_DATA_ADDRESS_SPACE_WORDS / TEAK_DATA_PAGE_WORDS)
#define TEAK_DATA_SPACES    3
#define TEAK_INTERRUPT_NMI  3

/* Code continues past the last program word into the same bank, so a bank takes two address spaces. */
#define TEAK_CODE_BANK_SHIFT    18

FIELD(TEAK_TB_FLAGS, PRODUCT_SHIFT, 0, 2)
FIELD(TEAK_TB_FLAGS, MODULO_ENABLE, 2, 6)
FIELD(TEAK_TB_FLAGS, SAT, 8, 1)
FIELD(TEAK_TB_FLAGS, SATA, 9, 1)
FIELD(TEAK_TB_FLAGS, LP, 10, 1)
FIELD(TEAK_TB_FLAGS, BCN, 11, 3)
FIELD(TEAK_TB_FLAGS, REPEAT_ACTIVE, 14, 1)
FIELD(TEAK_TB_FLAGS, FETCH_SPLIT, 15, 1)
FIELD(TEAK_TB_FLAGS, BLOCK_REPEAT_IN_BANK, 16, 1)

FIELD(TEAK_TB_CS_BASE, BLOCK_REPEAT_END, 0, 16)
FIELD(TEAK_TB_CS_BASE, BLOCK_REPEAT_START, 16, 16)
FIELD(TEAK_TB_CS_BASE, SPLIT_TARGET, 32, 16)
FIELD(TEAK_TB_CS_BASE, SPLIT_WORD, 48, 16)

typedef struct CPUArchState CPUTeakState;
typedef struct ArchCPU TeakCPU;
typedef struct TeakDataMap TeakDataMap;
typedef struct TeakMemory TeakMemory;
typedef struct TeakMemorySpace TeakMemorySpace;
typedef struct TeakModuloStep TeakModuloStep;
typedef struct TeakState TeakState;

typedef enum TeakDataSpace TeakDataSpace;
typedef enum TeakStop TeakStop;
typedef enum TeakTranslationError TeakTranslationError;

typedef void teak_write_fn(void *opaque, uint32_t address, uint16_t value);
typedef void teak_advance_cycles_fn(void *opaque, size_t cycles);

enum TeakDataSpace {
    TEAK_DATA_SPACE_ALL,
    TEAK_DATA_SPACE_XZ,
    TEAK_DATA_SPACE_Y,
};

enum TeakStop {
    TEAK_STOP_BUDGET,
    TEAK_STOP_LIMIT,
    TEAK_STOP_RETRY,
    TEAK_STOP_INVALID,
};

enum TeakTranslationError {
    TEAK_TRANSLATION_ERROR_NONE,
    TEAK_TRANSLATION_ERROR_DECODE,
    TEAK_TRANSLATION_ERROR_BLOCK_REPEAT_BODY,
    TEAK_TRANSLATION_ERROR_REPEAT,
    TEAK_TRANSLATION_ERROR_BLOCK_REPEAT_SETUP,
    TEAK_TRANSLATION_ERROR_DELAY_SLOT,
};

struct TeakMemorySpace {
    void *opaque;
    teak_read_fn *read;
    teak_write_fn *write;
};

#define TEAK_WAIT_PAGE_WORDS 0x100
#define TEAK_WAIT_PAGE_COUNT (0x10000 / TEAK_WAIT_PAGE_WORDS)

struct TeakMemory {
    uint32_t program_rom_base;
    uint32_t program_bank_base;
    uint32_t program_bank_count;
    TeakMemorySpace data;
    TeakMemorySpace external;
    void *cycle_opaque;
    teak_advance_cycles_fn *advance_cycles;
    uint32_t cycle_sensitive_base;
    uint32_t cycle_sensitive_size;
    /* The additional cycles of a data access that no direct mapping covers. */
    uint8_t wait_cycles[TEAK_WAIT_PAGE_COUNT];
    uint16_t y_space_base;
};

struct TeakModuloStep {
    uint32_t mask;
    uint32_t boundary;
    uint32_t wrap_target;
};

struct TeakState {
    uint64_t a[2];
    uint64_t b[2];
    uint32_t p[2];
    uint32_t pc;
    uint32_t trace_pc;
    uint32_t pending_interrupts;
    uint32_t interrupt_lines;
    uint32_t block_repeat_start[TEAK_BLOCK_REPEAT_LEVELS];
    uint32_t block_repeat_end[TEAK_BLOCK_REPEAT_LEVELS];
    uint32_t block_repeat_banks[TEAK_BLOCK_REPEAT_LEVELS];
    uint32_t suspended_repeat_pc;
    uint16_t r[8];
    uint16_t x[2];
    uint16_t y[2];
    uint16_t sp;
    uint16_t repc;
    uint16_t suspended_repc;
    uint16_t shift_value;
    uint16_t mixp;
    uint16_t dvm;
    uint16_t block_repeat_lc[TEAK_BLOCK_REPEAT_LEVELS];
    uint16_t modi;
    uint16_t modj;
    uint16_t r0b;
    uint16_t r1b;
    uint16_t r4b;
    uint16_t modib;
    TeakModuloStep modulo_steps[TEAK_MODULO_REGISTERS][TEAK_MODULO_STEP_MODES];
    uint16_t shadow_st0;
    uint16_t shadow_st1;
    uint16_t shadow_st2;
    uint16_t extension[4];
    uint8_t fz;
    uint8_t fm;
    uint8_t fn;
    uint8_t fv;
    uint8_t fe;
    uint8_t fc0;
    uint8_t fc1;
    uint8_t flm;
    uint8_t fvl;
    uint8_t fr;
    uint8_t ie;
    uint8_t sat;
    uint8_t sata;
    uint8_t s;
    uint8_t page;
    uint8_t alternate_page;
    uint8_t product_shift;
    uint8_t product_extension[2];
    uint8_t interrupt_mask;
    uint8_t interrupt_context;
    uint8_t maskable_interrupt_active;
    uint8_t nonmaskable_context;
    uint8_t stepi;
    uint8_t stepj;
    uint8_t stepib;
    uint8_t modulo_enable;
    uint8_t cpc;
    uint8_t repeat_active;
    uint8_t repeat_suspended;
    uint8_t lp;
    uint8_t bcn;
    uint8_t fetch_split_pending;
    uint32_t fetch_split_target;
    uint8_t iu[2];
    uint8_t ou[2];
    uint8_t trap_active;
    uint8_t nmi_active;
};

struct TeakDataMap {
    const uint16_t *read_pages[TEAK_DATA_SPACES][TEAK_DATA_PAGE_COUNT];
    uint16_t *write_pages[TEAK_DATA_PAGE_COUNT];
};

struct CPUArchState {
    TeakState state;
    uint8_t *program;
    uint32_t program_bank;
    uint32_t advanced_cycles;
    uint32_t repeat_stop_repc;
    uint32_t repeat_iteration_cycles;
    uint32_t translation_error_address;
    TeakTranslationError translation_error;
    TeakMemory memory;
    TeakDataMap data_map;
};

struct ArchCPU {
    CPUState parent_obj;
    CPUTeakState env;

    MemoryRegion program;
};

DECLARE_INSTANCE_CHECKER(TeakCPU, TEAK_CPU, TYPE_TEAK_CPU)

/* Program words are little endian; the banks follow the first one, which is part of the address space. */
TeakCPU *teak_cpu_create(Object *parent, CPUState *runner, const TeakMemory *memory, Error **errp);
void teak_cpu_reset(TeakCPU *cpu, uint16_t pc);
/*
 * Runs at least target_cycles unless the CPU has to stop earlier. The last block may run past them, but not past
 * max_cycles: there the CPU stops before the block with TEAK_STOP_LIMIT, or, with exact, goes on by instructions and
 * only the last one may run past.
 */
TeakStop teak_cpu_run(TeakCPU *cpu, uint32_t target_cycles, uint32_t max_cycles, bool exact, uint32_t *cycles);
void teak_cpu_request_exit(TeakCPU *cpu);
void teak_cpu_request_interrupt(TeakCPU *cpu, uint8_t interrupt);
void teak_cpu_set_interrupt_lines(TeakCPU *cpu, uint8_t lines);
void teak_cpu_set_program_bank(TeakCPU *cpu, uint32_t bank);
void teak_cpu_map_data_read(TeakCPU *cpu, uint32_t address, uint32_t words, const uint16_t *host);
void teak_cpu_map_data_write(TeakCPU *cpu, uint32_t address, uint32_t words, uint16_t *host);

void teak_translate_init(void);
void teak_translate_code(CPUState *cs, TranslationBlock *tb, int *max_insns, vaddr pc, void *host_pc);
void teak_update_modulo_steps(TeakState *state);
bool teak_service_interrupt(CPUTeakState *env);
uint16_t teak_program_read(const CPUTeakState *env, uint16_t address);
void teak_program_write(CPUTeakState *env, uint16_t address, uint16_t value);
uint16_t teak_data_read(CPUTeakState *env, uint32_t address);
void teak_data_write(CPUTeakState *env, uint32_t address, uint16_t value);

static inline vaddr teak_code_address(uint32_t program_bank, uint16_t pc) {
    return ((vaddr) program_bank << TEAK_CODE_BANK_SHIFT) | ((vaddr) pc << 1);
}

/*
 * BC0-BC2 count bkrep levels modulo 8, but only four levels are stored (TeakLite 4.41, 3.5.1, bkrep <1>). Hardware
 * keeps the level 4 addresses for BC values 5-7 and the level 1 addresses for a wrapped BC value 0, and replaces
 * only the lc of that slot.
 */
static inline uint8_t teak_block_repeat_slot(uint8_t bcn) {
    return bcn == 0 ? 0 : MIN(bcn, TEAK_BLOCK_REPEAT_LEVELS) - 1;
}

#endif
