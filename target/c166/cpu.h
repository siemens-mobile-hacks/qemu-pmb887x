/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef C166_CPU_H
#define C166_CPU_H

#include "cpu-qom.h"
#include "exec/cpu-common.h"
#include "exec/cpu-interrupt.h"
#include "hw/core/irq.h"
#include "system/debug-channel.h"
#include "system/memory.h"
#include "regs.h"

#define CPU_RESOLVING_TYPE TYPE_C166_CPU

/* The code space starts here in the physical address space of the CPU. */
#define C166_CODE_SPACE_BASE 0x1000000
#define C166_ADDR_MASK 0xFFFFFF

#define C166_ESFR_BASE 0xF000
#define C166_SFR_BASE 0xFE00
#define C166_SFR_AREA_SIZE 0x200
#define C166_BIT_RAM_BASE 0xFD00

#define C166_IRAM_BASE 0xF600
#define C166_IRAM_END 0xFE00
#define C166_IRAM_MIRROR_BASE 0xF200
#define C166_IRAM_MIRROR_SIZE 0x400

#define C166_GPR_COUNT 16
#define C166_LOCAL_BANK_COUNT 2

#define C166_PSW_FLAGS (C166_PSW_N | C166_PSW_C | C166_PSW_V | C166_PSW_Z | C166_PSW_E)

enum C166MmuIndex {
    MMU_CODE_IDX,
    MMU_DATA_IDX,
};

enum C166Exception {
    C166_EXCP_TRAP = 1,
};

enum C166Vector {
    C166_VECTOR_RESET = 0x00,
    C166_VECTOR_NMI = 0x02,
    C166_VECTOR_STACK_OVERFLOW = 0x04,
    C166_VECTOR_STACK_UNDERFLOW = 0x06,
    C166_VECTOR_DEBUG = 0x08,
    C166_VECTOR_CLASS_B = 0x0A,
};

enum C166MuldivOp {
    C166_MUL,
    C166_MULU,
    C166_DIV,
    C166_DIVU,
    C166_DIVL,
    C166_DIVLU,
};

/* In ascending priority: a trap interrupts only the service of lower classes. */
enum C166TrapClass {
    C166_TRAP_CLASS_NONE,
    C166_TRAP_CLASS_B,
    C166_TRAP_CLASS_A,
    C166_TRAP_CLASS_DEBUG,
    C166_TRAP_CLASS_COUNT,
};

enum C166PowerState {
    C166_POWER_RUN,
    C166_POWER_IDLE,
    C166_POWER_OFF,
};

/* Addressing override of an ATOMIC/EXT sequence. */
enum C166ExtMode {
    C166_EXT_NONE,
    C166_EXT_PAGE,
    C166_EXT_SEGMENT,
};

/* Packed state of an ATOMIC/EXT sequence, also a part of the TB flags. */
#define C166_EXT_COUNT 0x07
#define C166_EXT_MODE 0x18
#define C166_EXT_MODE_SHIFT 3
#define C166_EXT_ESFR 0x20
#define C166_EXT_STATE 0x3F
#define C166_TB_IDLE 0x40
/* Runs one instruction again after an access to a word at an odd address. */
#define C166_TB_ODD_WORD 0x80
/* SGTDIS fixes the code segment. */
#define C166_TB_UNSEGMENTED 0x200
/* The code has run past the end of its segment, so CSP can differ from the segment of pc. */
#define C166_TB_CROSSED 0x400
/* The block has one instruction, which counts for the delays of the requests. */
#define C166_TB_COUNTED 0x800
/* The previous block ended with a DIV or DIVL of a core with corrupts_division_overflow. */
#define C166_TB_AFTER_DIVISION 0x1000
/* The next instruction uses the bank before the last write of CP. */
#define C166_TB_OLD_BANK 0x2000
/* The next instruction reads its source registers from the old bank and uses the new one for the destination. */
#define C166_TB_OLD_BANK_READS 0x4000
/* The previous block ended with a write of the DPP with this index. */
#define C166_TB_OLD_DPP 0x8000
#define C166_TB_OLD_DPP_INDEX 0x30000
#define C166_TB_OLD_DPP_INDEX_SHIFT 16
/* A jump has extended a sequence after its last instruction, which does not hold the requests any longer. */
#define C166_TB_UNLOCKED 0x40000
/* The effects of the last instructions, which a service does not see. */
#define C166_TB_PIPELINE \
    (C166_TB_AFTER_DIVISION | C166_TB_OLD_BANK | C166_TB_OLD_BANK_READS | C166_TB_OLD_DPP | C166_TB_OLD_DPP_INDEX | \
        C166_TB_UNLOCKED)

typedef struct C166IrqController C166IrqController;
typedef struct C166IrqControllerClass C166IrqControllerClass;
typedef struct C166IrqRequest C166IrqRequest;
typedef struct C166Model C166Model;
typedef struct C166Mac C166Mac;

struct C166IrqRequest {
    bool is_pending;
    bool is_pec;
    uint8_t level;
    uint8_t vector;
    uint8_t bank;
    uint8_t pec_channel;
};

#define TYPE_C166_IRQ_CONTROLLER "c166-irq-controller"
DECLARE_CLASS_CHECKERS(C166IrqControllerClass, C166_IRQ_CONTROLLER, TYPE_C166_IRQ_CONTROLLER)
#define C166_IRQ_CONTROLLER(obj) INTERFACE_CHECK(C166IrqController, (obj), TYPE_C166_IRQ_CONTROLLER)

/*
 * The controller announces its winning request with c166_cpu_set_irq_request(),
 * or with c166_cpu_write_irq_request() when software has written a control register.
 * The CPU calls one of these when it accepts the request, and the controller
 * announces the next winner before it returns.
 */
struct C166IrqControllerClass {
    InterfaceClass parent_class;

    void (*acknowledge)(C166IrqController *controller, const C166IrqRequest *request);
    /* Returns false for a word transfer with an odd pointer. */
    bool (*transfer)(C166IrqController *controller, const C166IrqRequest *request);
};

struct C166Model {
    const char *name;
    bool has_mac;
    /* A byte result of an ALU operation or a byte write to memory clears the other byte of an SFR. */
    bool clears_sfr_byte;
    /* EXTR also moves the bit-addressable RAM to the ESFR area. */
    bool extends_bit_ram;
    /* BFLDL and BFLDH ignore the data bits outside of the mask. */
    bool masks_field_data;
    /* A division by zero or with an overflow stores the result of its steps, otherwise it leaves MD unchanged. */
    bool stores_invalid_quotient;
    /* MOV [Rn+], [Rm] writes the pointer before the data, which can replace it in the register bank. */
    bool advances_pointer_first;
    /* Otherwise only the hardware and RETI change PSW.MULIP. */
    bool has_writable_mulip;
    /* A taken JB, JNB, JBC, JNBS, CALLA or CALLI does not count in an ATOMIC or EXT sequence. */
    bool skips_taken_jumps;
    /* A stack overflow in a call traps after the jump, otherwise it cancels the call. */
    bool jumps_before_overflow_trap;
    /* An arithmetic change of SP traps after two more instructions, otherwise after one. */
    bool delays_sp_trap;
    /* A write to TFR traps after two more instructions, otherwise at once. */
    bool delays_requested_trap;
    /* A word access to an odd address completes before the trap, otherwise it cancels the instruction. */
    bool completes_odd_words;
    /* An interrupt that a write or RETI allows comes some instructions later, otherwise at once. */
    bool delays_allowed_irq;
    /* Some instructions after a write of CP or DPPn still use the old value, otherwise it is valid at once. */
    bool delays_pointers;
    /* The cycles follow the state times of the instruction set manual, otherwise every instruction takes one. */
    bool has_state_times;
    /* A taken JB, JBC, JNB or JNBS takes this many cycles more than one that is not taken. */
    uint8_t bit_jump_cycles;
    /* EINIT with wrong bytes ends the initialization before the trap, otherwise it has no effect. */
    bool accepts_invalid_einit;
    /* An instruction with the operand reg = MDL finds V set right after a DIV or DIVL with a negative quotient. */
    bool corrupts_division_overflow;
    /* The upper half of the IRAM repeats at C166_IRAM_MIRROR_BASE. */
    bool mirrors_iram;
    /* The code after the end of a segment goes on in the next one, otherwise at the start of the same segment. */
    bool crosses_segments;
    /* Zero without the register CPUID. */
    uint16_t cpuid;
};

/* The function byte of a CoXXX instruction other than a multiplication. */
enum C166MacFunction {
    C166_MAC_ADD = 0x02,
    C166_MAC_SUB = 0x0A,
    C166_MAC_SUBR = 0x12,
    C166_MAC_ABS_ACC = 0x1A,
    C166_MAC_LOAD = 0x22,
    C166_MAC_LOAD_NEG = 0x2A,
    C166_MAC_NEG = 0x32,
    C166_MAC_MAX = 0x3A,
    C166_MAC_ADD2 = 0x42,
    C166_MAC_SUB2 = 0x4A,
    C166_MAC_SUB2R = 0x52,
    C166_MAC_NOP = 0x5A,
    C166_MAC_LOAD2 = 0x62,
    C166_MAC_LOAD2_NEG = 0x6A,
    C166_MAC_NEG_ROUND = 0x72,
    C166_MAC_MIN = 0x7A,
    C166_MAC_SHL_I = 0x82,
    C166_MAC_SHL_R = 0x8A,
    C166_MAC_SHR_I = 0x92,
    C166_MAC_SHR_R = 0x9A,
    C166_MAC_ASHR_I = 0xA2,
    C166_MAC_ASHR_R = 0xAA,
    C166_MAC_ASHR_ROUND_I = 0xB2,
    C166_MAC_ASHR_ROUND_R = 0xBA,
    C166_MAC_CMP = 0xC2,
    C166_MAC_ABS = 0xCA,
};

/* The function byte of a multiplication: bits 2:1 are zero. */
#define C166_MAC_ROUND (1 << 0)
/* Negates the product, or adds a parallel move to an accumulation. */
#define C166_MAC_ALTERNATE (1 << 3)
#define C166_MAC_ACCUMULATE_SHIFT 4
#define C166_MAC_SIGNED_OP1 (1 << 6)
#define C166_MAC_SIGNED_OP2 (1 << 7)

enum C166MacAccumulate {
    C166_MAC_PRODUCT,
    C166_MAC_ADD_PRODUCT,
    C166_MAC_SUB_PRODUCT,
    C166_MAC_SUB_FROM_PRODUCT,
};

struct C166Mac {
    /* The accumulator is MSW.MAE:MAH:MAL. */
    uint16_t mal;
    uint16_t mah;
    uint16_t msw;
    uint16_t mcw;
    uint16_t mrw;
    uint16_t idx[2];
    uint16_t qx[2];
    uint16_t qr[2];
};

typedef struct CPUArchState {
    uint32_t pc;
    uint32_t sp;

    /*
     * Lazy flags: N and V are bit 15, C is 0 or 1, Z and E are set when their
     * value is zero.
     */
    uint32_t cc_n;
    uint32_t cc_c;
    uint32_t cc_v;
    uint32_t cc_z;
    uint32_t cc_e;
    uint32_t psw_control;

    /* The register bank: a part of the IRAM, a local bank or detached_bank. */
    uint8_t *gpr;
    uint8_t *old_gpr;

    uint32_t dpp_base[4];
    uint32_t old_dpp_base;
    uint32_t ext_base;
    uint32_t ext_state;
    uint32_t stack_base;
    uint32_t stack_mask;

    /* The value of the CSP register. Software can change it, pc keeps the executed segment. */
    uint32_t csp;
    uint32_t cp;
    uint32_t old_cp;
    uint32_t stkov;
    uint32_t stkun;
    uint32_t mdh;
    uint32_t mdl;
    uint32_t mdc;
    uint32_t tfr;
    uint32_t syscon;
    uint32_t cpucon1;
    uint32_t cpucon2;
    C166Mac mac;

    uint8_t local_banks[C166_LOCAL_BANK_COUNT][C166_GPR_COUNT * 2];
    uint8_t detached_bank[C166_GPR_COUNT * 2];

    uint8_t power_state;
    bool is_config_locked;
    bool is_muldiv_active;
    uint8_t insn_length;

    /* Traps and interrupts wait for the given number of instructions. An explicit SP change sets its flags after them. */
    uint32_t delayed_tfr;
    uint32_t trap_delay;
    uint32_t irq_delay;

    /* C166_TB_ODD_WORD of the next block, the others of every block. */
    uint32_t block_flags;
    /* The instruction of this block has to end with an illegal operand trap. */
    bool is_operand_illegal;

    /* A PSW write through memory takes effect after the flags of its instruction. */
    bool is_psw_pending;
    uint32_t pending_psw;

    /* Nesting depth of traps and interrupts and the depth of each trap class. */
    uint32_t nesting;
    uint32_t class_nesting[C166_TRAP_CLASS_COUNT];

    C166IrqRequest irq;
    /* Just before the end of irq_delay the core takes the request, and software cannot cancel it any more. */
    C166IrqRequest accepted_irq;

    struct {} end_reset_fields;

    const C166Model *model;
} CPUC166State;

struct ArchCPU {
    CPUState parent_obj;

    CPUC166State env;

    /* Internal memory and core registers, mapped by the SoC into the data space. */
    MemoryRegion internal;
    MemoryRegion iram_backing;
    MemoryRegion iram;
    MemoryRegion iram_mirror;
    MemoryRegion *csfr;
    DebugChannel dbg;

    C166IrqController *irq_controller;
    /* Memory outside of the core that transfers whole words like the IRAM, or NULL. */
    MemoryRegion *local_memory;
    /* RAM on the X-Bus, or NULL. */
    MemoryRegion *xbus_ram;
    bool has_power_down;
    bool is_nmi_active;

    qemu_irq software_reset;
    qemu_irq watchdog_service;
    qemu_irq watchdog_disable;
    qemu_irq init_end;
    qemu_irq power_down;
    qemu_irq rom_enable;
    qemu_irq rom_segment;
    qemu_irq segmentation_disable;
};

struct C166CPUClass {
    CPUClass parent_class;

    DeviceRealize parent_realize;
    ResettablePhases parent_phases;
    const C166Model *model;
};

extern const VMStateDescription vmstate_c166_cpu;

void c166_cpu_set_irq_request(C166CPU *cpu, const C166IrqRequest *request);
void c166_cpu_write_irq_request(C166CPU *cpu, const C166IrqRequest *request);

/* cpu.c */
void c166_cpu_select_bank(CPUC166State *env);
void c166_cpu_restore_banks(CPUC166State *env);
bool c166_is_sfr(uint32_t addr);
/* The internal memory and the X-Bus RAM store the whole word of an odd address, the external bus only its high byte. */
bool c166_cpu_is_internal(const C166CPU *cpu, uint32_t addr);
bool c166_cpu_is_xbus_ram(const C166CPU *cpu, uint32_t addr);

/* csfr.c */
bool c166_has_csfr(const C166Model *model, uint32_t reg);
uint32_t c166_read_csfr(CPUC166State *env, uint32_t reg);
void c166_write_csfr(CPUC166State *env, uint32_t reg, uint32_t value);
void c166_cpu_init_csfr(C166CPU *cpu);
uint32_t c166_get_psw(const CPUC166State *env);
void c166_set_psw(CPUC166State *env, uint32_t value);
void c166_commit_pending_psw(CPUC166State *env);
void c166_set_psw_flags(CPUC166State *env, uint32_t value);
void c166_update_stack_window(CPUC166State *env);
void c166_update_rom_location(CPUC166State *env);
void c166_set_cp(CPUC166State *env, uint32_t value);
void c166_write_cp(CPUC166State *env, uint32_t value);

/* interrupt.c */
void c166_cpu_do_interrupt(CPUState *cs);
bool c166_cpu_exec_interrupt(CPUState *cs, int interrupt_request);
void c166_update_interrupt(CPUC166State *env);
void c166_write_psw(CPUC166State *env, uint32_t value);
void c166_request_traps(CPUC166State *env, uint32_t tfr);
G_NORETURN void c166_cpu_do_unaligned_access(
    CPUState *cs,
    vaddr addr,
    MMUAccessType access_type,
    int mmu_idx,
    uintptr_t retaddr
);

/* mac.c */
uint32_t c166_mac_read(CPUC166State *env, uint32_t reg);
void c166_mac_write(CPUC166State *env, uint32_t reg, uint32_t value);

/* gdbstub.c */
int c166_cpu_gdb_read_register(CPUState *cs, GByteArray *buf, int n);
int c166_cpu_gdb_write_register(CPUState *cs, uint8_t *buf, int n);
void c166_cpu_register_gdb_regs(C166CPU *cpu);

/* translate.c */
void c166_cpu_tcg_init(void);
void c166_cpu_translate_code(CPUState *cs, TranslationBlock *tb, int *max_insns, vaddr pc, void *host_pc);

static inline uint32_t c166_make_pc(uint32_t segment, uint32_t ip) {
    return ((segment & 0xFF) << 16) | (ip & 0xFFFF);
}

static inline uint32_t c166_advance_pc(const C166Model *model, uint32_t pc, uint32_t length) {
    if (model->crosses_segments)
        return (pc + length) & C166_ADDR_MASK;
    return c166_make_pc(pc >> 16, pc + length);
}

static inline bool c166_is_mac_multiply(uint32_t function) {
    return (function & 0x06) == 0;
}

/* SP and the stack limits have fixed high bits and no bit 0. */
static inline uint32_t c166_make_stack_pointer(uint32_t value) {
    return (value & 0x0FFE) | 0xF000;
}

#endif
