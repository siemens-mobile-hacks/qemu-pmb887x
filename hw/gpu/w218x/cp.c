/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "qemu/bswap.h"

#include "regs.h"
#include "w218x.h"

/*
 * The command processor reads PM4 packets from the ring or an indirect buffer and runs a routine of its
 * microcode for each of them. The instruction set has no public description; it was measured on a W2182.
 * All fields of an instruction work with the registers from before it.
 */

#define INSN_ADDRESS(lo) extract32(lo, 0, 12)
#define INSN_IREQ BIT(12)
#define INSN_OREQ BIT(13)
#define INSN_ORDY BIT(14)
#define INSN_ALU(lo) extract32(lo, 15, 6)
#define INSN_INDEX(lo) extract32(lo, 21, 5)
#define INSN_ODATA(lo) extract32(lo, 26, 3)
#define INSN_OADDR_BASE BIT(29)
#define INSN_ODST_RAM BIT(30)
#define INSN_WRITE_IF_BIT BIT(31)
#define INSN_WRITE_IF_INDEX BIT(0)
#define INSN_FLOW(hi) extract32(hi, 1, 5)

#define RAM_HI_MASK 0x3F
#define BASE_MASK 0xFFF
#define INDEX_MASK 0x3FFF

#define PACKET_TYPE(header) extract32(header, 30, 2)
#define PACKET_BODY_DWORDS(header) (extract32(header, 16, 14) + 1)
#define PACKET_OPCODE(header) extract32(header, 8, 7)
#define PACKET_ONE_REG BIT(15)
#define PACKET_HAS_GUI_MASTER_CNTL BIT(15)
#define PACKET_TYPE1_BODY_DWORDS 2

/* The read pointer has 23 bits. */
#define RING_SIZE_CODE_MAX 22

/* One place of a queue stays free. */
#define QUEUE_CAPACITY (W218X_CP_QUEUE_DWORDS - 1)
#define FETCH_DWORDS 4
#define MAX_FETCH_NONE (2 << W218X_CP_RB_CNTL_MAX_FETCH_SHIFT)
#define RING_QUEUE_POSITION 0x10

/* Measured on a W2182: an instruction takes one system clock, a packet header 1.31 clocks. */
#define CLOCK_UNITS 16
#define INSN_UNITS CLOCK_UNITS
#define HEADER_UNITS 21

enum PacketType {
    PACKET_TYPE0,
    PACKET_TYPE1,
    PACKET_TYPE2,
    PACKET_TYPE3,
};

/* RAM addresses of the fixed routines; the table of the type 3 routines overlaps their unused end. */
enum Routine {
    ROUTINE_TYPE0,
    ROUTINE_TYPE0_ONE_REG,
    ROUTINE_TYPE1,
    ROUTINE_GUI_MASTER_CNTL,
};

enum Odata {
    ODATA_INPUT = 0,
    ODATA_ACC = 1,
    ODATA_ACCH_SCR = 2,
    ODATA_SCR_ACCL = 3,
    ODATA_ACC_SWAPPED = 6,
};

enum Flow {
    FLOW_REPEAT = 0x00,
    FLOW_CONTINUE = 0x01,
    FLOW_JUMP = 0x02,
    FLOW_RETURN = 0x03,
    FLOW_JUMP_BIT = 0x04,
    FLOW_JUMP_NOT_BIT = 0x05,
    FLOW_JUMP_INDEX_ZERO = 0x06,
    FLOW_JUMP_INDEX_NOT_ZERO = 0x07,
    FLOW_JUMP_SCR_SIGN = 0x08,
    FLOW_JUMP_ACCH_SIGN = 0x09,
    FLOW_JUMP_ACCL_SIGN = 0x0A,
    FLOW_SKIP = 0x0B,
    FLOW_CALL = 0x0C,
    FLOW_JUMP_ACC_ZERO = 0x0D,
    FLOW_JUMP_ACC_EVEN = 0x0E,
    FLOW_CALL_RF = 0x0F,
    FLOW_CONTINUE_INDEX_ZERO = 0x10,
    FLOW_JUMP_ACC_AND_DATA = 0x11,
};

enum Alu {
    ALU_ACCL_ADD_INPUT_S8 = 0x01,
    ALU_ACCH_INPUT_SUB = 0x02,
    ALU_ACCL_INPUT_SUB = 0x03,
    ALU_ACCH_NEG = 0x04,
    ALU_ACCL_NEG = 0x05,
    ALU_ACC_RAM_BASE = 0x06,
    ALU_ACC_RAM_ADDRESS = 0x07,
    ALU_SCR_ACCH_SUB_INPUT_S8 = 0x08,
    ALU_SCR_INPUT_MUL = 0x09,
    ALU_SCR_ADD_31 = 0x0A,
    ALU_SCR_ACCH_SUB_ACCL = 0x0B,
    ALU_ACC_INPUT = 0x0C,
    ALU_ACC_SHR_1 = 0x0D,
    ALU_ACC_SHR_12 = 0x0E,
    ALU_SCR_SHR_5 = 0x0F,
    ALU_ACC_RAM_NEXT = 0x10,
    ALU_ACCH_MUL_3 = 0x11,
    ALU_ACCL_MUL_3 = 0x12,
    ALU_SCR_ACCL = 0x13,
    ALU_SCR_ACCH = 0x14,
    ALU_ACCL_SCR = 0x15,
    ALU_ACCH_SCR = 0x16,
    ALU_ACC_SWAP = 0x17,
    ALU_ACC_RAM_BASEM = 0x18,
    ALU_ACC_BASEM = 0x19,
    ALU_ACCL_AND_ADDRESS = 0x1A,
    ALU_ACCL_ADD_ADDRESS_S8 = 0x1B,
    ALU_ACCH_ADD_ADDRESS_S8 = 0x1C,
    ALU_ACC_ACCH = 0x1D,
    ALU_RF_RAM_NEXT = 0x1E,
    ALU_ACCH_ADD_INPUT = 0x1F,
    ALU_ACCL_ADD_INPUT = 0x20,
    ALU_ACC_RF = 0x21,
    ALU_RF_ACC = 0x22,
    ALU_ACCL_BSWAP = 0x23,
    ALU_ACCL_OR_ADDRESS = 0x24,
    ALU_ACCL_XOR_ADDRESS = 0x25,
    ALU_ACCL_XOR_FF = 0x26,
    ALU_ACC_ROL_8 = 0x27,
    ALU_ACC_ROR_16 = 0x28,
    ALU_ACC_ROR_8 = 0x29,
    ALU_ACC_AND_DATA = 0x2A,
    ALU_ACC_OR_DATA = 0x2B,
    ALU_ACC_XOR_DATA = 0x2C,
    ALU_ACC_DATA = 0x2D,
    ALU_DATA_REGISTER = 0x2F,
    ALU_ACC_INPUT_BYTES = 0x30,
    ALU_ACC_NEG_HALVES = 0x31,
};

enum Index {
    INDEX_SCR = 0x01,
    INDEX_INC = 0x02,
    INDEX_DEC = 0x03,
    INDEX_CLEAR = 0x04,
    INDEX_INPUT = 0x05,
    INDEX_DEC_BASE_INC = 0x06,
    INDEX_BASE_INC = 0x08,
    INDEX_BASE_ACC = 0x09,
    INDEX_BRUSH = 0x0A,
    INDEX_BASE_INDEX_INPUT = 0x0B,
    INDEX_INPUT_HIGH = 0x0C,
    INDEX_DEC_ALT = 0x0D,
    INDEX_BASEM_ADDRESS = 0x0E,
    INDEX_BASE_ADDRESS = 0x0F,
    INDEX_ADDRESS = 0x10,
    INDEX_DEC_BASE_INC_ALT = 0x11,
    INDEX_BASE_CLEAR = 0x12,
    INDEX_BASE_ACC_SIGNS = 0x13,
};

enum Progress {
    PROGRESS_ADVANCED,
    PROGRESS_STALLED,
    PROGRESS_PACKET_ENDED,
};

typedef struct Brush Brush;

struct Brush {
    uint16_t base;
    uint16_t count;
};

/* First register and dword count of a brush by GMC_BRUSH_DATATYPE, measured on a W2182. */
static const Brush BRUSHES[] = {
    { 0x81E, 0x04 }, { 0x81F, 0x03 }, { 0x81E, 0x03 }, { 0x81F, 0x02 },
    { 0x81E, 0x03 }, { 0x81F, 0x02 }, { 0x81E, 0x03 }, { 0x81F, 0x02 },
    { 0x81E, 0x22 }, { 0x81F, 0x21 }, { 0x504, 0x08 }, { 0x504, 0x08 },
    { 0x504, 0x08 }, { 0x81F, 0x01 }, { 0x81F, 0x01 }, { 0x504, 0x00 },
};

static bool cp_is_queue_enabled(W218xState *s) {
    return (s->mm[W218X_CP_CSQ_CNTL / 4] & W218X_CP_CSQ_CNTL_CSQ_MODE) != W218X_CP_CSQ_CNTL_CSQ_MODE_OFF;
}

static uint32_t cp_get_ring_mask(W218xState *s) {
    uint32_t size_code = s->mm[W218X_CP_RB_CNTL / 4] & W218X_CP_RB_CNTL_RB_BUFSZ;

    return (2u << MIN(size_code, RING_SIZE_CODE_MAX)) - 1;
}

static bool cp_is_ring_empty(W218xState *s) {
    return ((s->mm[W218X_CP_RB_WPTR / 4] ^ s->mm[W218X_CP_RB_RPTR / 4]) & cp_get_ring_mask(s)) == 0;
}

/* The dwords in the ring that have not reached the queue yet. */
static uint32_t cp_get_waiting_ring_dwords(W218xState *s) {
    if (!cp_is_queue_enabled(s) || cp_is_ring_empty(s))
        return 0;
    uint32_t fetch_pointer = s->mm[W218X_CP_RB_RPTR / 4] + s->cp.ring_queue.count;
    return (s->mm[W218X_CP_RB_WPTR / 4] - fetch_pointer) & cp_get_ring_mask(s);
}

static uint32_t cp_get_waiting_indirect_dwords(W218xState *s) {
    return s->mm[W218X_CP_IB_BUFSZ / 4] - s->cp.indirect_queue.count;
}

static uint32_t cp_read_memory(W218xState *s, uint32_t address) {
    const uint8_t *memory = w218x_get_memory(s, address, 4);

    if (!memory) {
        DEBUG_GUEST_ERROR(&s->dbg, "CP reads unmapped address %06X\n", address);
        return 0;
    }
    return ldl_le_p(memory);
}

static void cp_write_memory(W218xState *s, uint32_t address, uint32_t value) {
    uint8_t *memory = w218x_get_memory(s, address, 4);

    if (!memory) {
        DEBUG_GUEST_ERROR(&s->dbg, "CP writes to unmapped address %06X\n", address);
        return;
    }
    stl_le_p(memory, value);
    w218x_memory_written(s, memory, 4);
}

static void cp_queue_push(W218xCpQueue *queue, uint32_t dword) {
    queue->dwords[(queue->read_index + queue->count) % W218X_CP_QUEUE_DWORDS] = dword;
    queue->count++;
}

static uint32_t cp_queue_pop(W218xCpQueue *queue) {
    uint32_t dword = queue->dwords[queue->read_index];

    queue->read_index = (queue->read_index + 1) % W218X_CP_QUEUE_DWORDS;
    queue->count--;
    return dword;
}

/* Measured on a W2182: a halted CP with a packet of two dwords in hand has read exactly 16 dwords ahead. */
static uint32_t cp_get_fetch_dwords(const W218xCpQueue *queue, uint32_t waiting) {
    return MIN(QEMU_ALIGN_DOWN(QUEUE_CAPACITY - queue->count, FETCH_DWORDS), waiting);
}

static void cp_apply_start_pointer(W218xState *s) {
    W218xCp *cp = &s->cp;

    if (!cp->has_start_pointer || cp_is_ring_empty(s))
        return;
    s->mm[W218X_CP_RB_RPTR / 4] = cp->start_pointer & cp_get_ring_mask(s);
    cp->ring_queue.count = 0;
    cp->has_start_pointer = false;
}

static void cp_fetch_ring(W218xState *s) {
    W218xCpQueue *queue = &s->cp.ring_queue;
    uint32_t base = s->mm[W218X_CP_RB_BASE / 4] & W218X_CP_RB_BASE_RB_BASE;

    if ((s->mm[W218X_CP_RB_CNTL / 4] & W218X_CP_RB_CNTL_MAX_FETCH) == MAX_FETCH_NONE)
        return;
    cp_apply_start_pointer(s);
    for (uint32_t left = cp_get_fetch_dwords(queue, cp_get_waiting_ring_dwords(s)); left; left--) {
        uint32_t index = (s->mm[W218X_CP_RB_RPTR / 4] + queue->count) & cp_get_ring_mask(s);
        cp_queue_push(queue, cp_read_memory(s, base + index * 4));
    }
}

static void cp_fetch_indirect(W218xState *s) {
    W218xCpQueue *queue = &s->cp.indirect_queue;

    for (uint32_t left = cp_get_fetch_dwords(queue, cp_get_waiting_indirect_dwords(s)); left; left--)
        cp_queue_push(queue, cp_read_memory(s, s->cp.indirect_address + queue->count * 4));
}

static void cp_write_back_read_pointer(W218xState *s) {
    if (s->mm[W218X_CP_RB_CNTL / 4] & W218X_CP_RB_CNTL_RB_NO_UPDATE)
        return;
    cp_write_memory(s, s->mm[W218X_CP_RB_RPTR_ADDR / 4] & W218X_CP_RB_RPTR_ADDR_RB_RPTR_ADDR,
        s->mm[W218X_CP_RB_RPTR / 4]);
}

static void cp_advance_read_pointer(W218xState *s) {
    uint32_t *read_pointer = &s->mm[W218X_CP_RB_RPTR / 4];
    uint32_t block_code = (s->mm[W218X_CP_RB_CNTL / 4] & W218X_CP_RB_CNTL_RB_BLKSZ) >> W218X_CP_RB_CNTL_RB_BLKSZ_SHIFT;
    uint32_t block_dwords = 2u << MIN(block_code, RING_SIZE_CODE_MAX);

    *read_pointer = (*read_pointer + 1) & cp_get_ring_mask(s);
    if (*read_pointer % block_dwords == 0)
        cp_write_back_read_pointer(s);
}

static uint32_t cp_pop_input(W218xState *s) {
    W218xCp *cp = &s->cp;
    uint32_t dword;

    if (cp->is_indirect) {
        dword = cp_queue_pop(&cp->indirect_queue);
        cp->indirect_address += 4;
        s->mm[W218X_CP_IB_BUFSZ / 4]--;
        cp_fetch_indirect(s);
    } else {
        dword = cp_queue_pop(&cp->ring_queue);
        cp_advance_read_pointer(s);
        cp_fetch_ring(s);
    }
    return dword;
}

static bool cp_has_input(W218xState *s) {
    return (s->cp.is_indirect ? s->cp.indirect_queue.count : s->cp.ring_queue.count) != 0;
}

static void cp_load_body_dword(W218xState *s) {
    W218xCp *cp = &s->cp;

    if (cp->has_body_dword || !cp->body_left || !cp_has_input(s))
        return;
    cp->body_dword = cp_pop_input(s);
    cp->has_body_dword = true;
}

static uint32_t cp_get_output(const W218xCpRegs *regs, uint32_t lo) {
    switch (INSN_ODATA(lo)) {
        case ODATA_INPUT:
            return regs->input;
        case ODATA_ACC:
            return regs->acc;
        case ODATA_ACCH_SCR:
            return deposit32(regs->acc, 0, 16, regs->scr);
        case ODATA_SCR_ACCL:
            return deposit32(regs->acc, 16, 16, regs->scr);
        case ODATA_ACC_SWAPPED:
            return ror32(regs->acc, 16);
        default:
            return 0;
    }
}

/* Measured on a W2182: an indirect buffer starts although WAIT_UNTIL holds the command FIFO. */
static bool cp_is_own_register(uint32_t offset) {
    return offset == W218X_CP_IB_BASE || offset == W218X_CP_IB_BUFSZ;
}

static void cp_execute_output(W218xState *s, const W218xCpRegs *old, uint32_t lo) {
    W218xCp *cp = &s->cp;
    uint32_t address = (lo & INSN_OADDR_BASE) ? old->base : INSN_ADDRESS(lo);
    uint32_t data = cp_get_output(old, lo);

    if (lo & INSN_ODST_RAM) {
        cp->ram_lo[(uint8_t) address] = data;
        cp->ram_hi[(uint8_t) address] = INSN_ODATA(lo) == ODATA_ACC ? old->scr & RAM_HI_MASK : 0;
        cp->has_progress = true;
    } else if (cp_is_own_register(address * 4)) {
        w218x_mm_write(s, address * 4, data, true);
    } else {
        w218x_command_fifo_write(s, address * 4, data);
    }
}

static void cp_execute_alu(W218xState *s, const W218xCpRegs *old, uint32_t lo) {
    W218xCp *cp = &s->cp;
    uint32_t address = INSN_ADDRESS(lo);
    uint32_t next_word = cp->ram_lo[(uint8_t) (old->pc + 1)];
    uint32_t acc = old->acc;
    uint32_t input = old->input;
    uint16_t acch = extract32(acc, 16, 16);
    uint16_t accl = extract32(acc, 0, 16);

    switch (INSN_ALU(lo)) {
        case ALU_ACCL_ADD_INPUT_S8:
            cp->regs.acc = deposit32(acc, 0, 16, accl + (int8_t) input);
            break;
        case ALU_ACCH_INPUT_SUB:
            cp->regs.acc = deposit32(acc, 16, 16, extract32(input, 16, 16) - acch);
            break;
        case ALU_ACCL_INPUT_SUB:
            cp->regs.acc = deposit32(acc, 0, 16, extract32(input, 0, 16) - accl);
            break;
        case ALU_ACCH_NEG:
            cp->regs.acc = deposit32(acc, 16, 16, -acch);
            break;
        case ALU_ACCL_NEG:
            cp->regs.acc = deposit32(acc, 0, 16, -accl);
            break;
        case ALU_ACC_RAM_BASE:
            cp->regs.acc = cp->ram_lo[(uint8_t) old->base];
            break;
        case ALU_ACC_RAM_ADDRESS:
            cp->regs.acc = cp->ram_lo[(uint8_t) address];
            break;
        case ALU_SCR_ACCH_SUB_INPUT_S8:
            cp->regs.scr = acch - (int8_t) extract32(input, 8, 8);
            break;
        case ALU_SCR_INPUT_MUL:
            cp->regs.scr = extract32(input, 24, 8) * extract32(input, 16, 8);
            break;
        case ALU_SCR_ADD_31:
            cp->regs.scr = old->scr + 31;
            break;
        case ALU_SCR_ACCH_SUB_ACCL:
            cp->regs.scr = acch - accl;
            break;
        case ALU_ACC_INPUT:
            cp->regs.acc = input;
            break;
        case ALU_ACC_SHR_1:
            cp->regs.acc = acc >> 1;
            break;
        case ALU_ACC_SHR_12:
            cp->regs.acc = acc >> 12;
            break;
        case ALU_SCR_SHR_5:
            cp->regs.scr = old->scr >> 5;
            break;
        case ALU_ACC_RAM_NEXT:
            cp->regs.acc = next_word;
            break;
        case ALU_ACCH_MUL_3:
            cp->regs.acc = deposit32(acc, 16, 16, acch * 3);
            break;
        case ALU_ACCL_MUL_3:
            cp->regs.acc = deposit32(acc, 0, 16, accl * 3);
            break;
        case ALU_SCR_ACCL:
            cp->regs.scr = accl;
            break;
        case ALU_SCR_ACCH:
            cp->regs.scr = acch;
            break;
        case ALU_ACCL_SCR:
            cp->regs.acc = deposit32(acc, 0, 16, old->scr);
            break;
        case ALU_ACCH_SCR:
            cp->regs.acc = deposit32(acc, 16, 16, old->scr);
            break;
        case ALU_ACC_SWAP:
        case ALU_ACC_ROR_16:
            cp->regs.acc = ror32(acc, 16);
            break;
        case ALU_ACC_RAM_BASEM:
            cp->regs.acc = cp->ram_lo[(uint8_t) old->basem];
            break;
        case ALU_ACC_BASEM:
            cp->regs.acc = old->basem;
            break;
        case ALU_ACCL_AND_ADDRESS:
            cp->regs.acc = deposit32(acc, 0, 8, acc & address);
            break;
        case ALU_ACCL_ADD_ADDRESS_S8:
            cp->regs.acc = deposit32(acc, 0, 16, accl + (int8_t) address);
            break;
        case ALU_ACCH_ADD_ADDRESS_S8:
            cp->regs.acc = deposit32(acc, 16, 16, acch + (int8_t) address);
            break;
        case ALU_ACC_ACCH:
            cp->regs.acc = acch;
            break;
        case ALU_RF_RAM_NEXT:
            cp->regs.rf[address & 1] = next_word;
            break;
        case ALU_ACCH_ADD_INPUT:
            cp->regs.acc = deposit32(acc, 16, 16, extract32(input, 16, 16) + acch);
            break;
        case ALU_ACCL_ADD_INPUT:
            cp->regs.acc = deposit32(acc, 0, 16, extract32(input, 0, 16) + accl);
            break;
        case ALU_ACC_RF:
            cp->regs.acc = old->rf[address & 1];
            break;
        case ALU_RF_ACC:
            cp->regs.rf[address & 1] = acc;
            break;
        case ALU_ACCL_BSWAP:
            cp->regs.acc = deposit32(acc, 0, 16, bswap16(accl));
            break;
        case ALU_ACCL_OR_ADDRESS:
            cp->regs.acc = acc | (uint8_t) address;
            break;
        case ALU_ACCL_XOR_ADDRESS:
            cp->regs.acc = acc ^ (uint8_t) address;
            break;
        case ALU_ACCL_XOR_FF:
            cp->regs.acc = acc ^ 0xFF;
            break;
        case ALU_ACC_ROL_8:
            cp->regs.acc = rol32(acc, 8);
            break;
        case ALU_ACC_ROR_8:
            cp->regs.acc = ror32(acc, 8);
            break;
        case ALU_ACC_AND_DATA:
            cp->regs.acc = acc & old->data;
            break;
        case ALU_ACC_OR_DATA:
            cp->regs.acc = acc | old->data;
            break;
        case ALU_ACC_XOR_DATA:
            cp->regs.acc = acc ^ old->data;
            break;
        case ALU_ACC_DATA:
            cp->regs.acc = old->data;
            break;
        case ALU_DATA_REGISTER:
            cp->regs.data = w218x_mm_read(s, address * 4);
            break;
        case ALU_ACC_INPUT_BYTES:
            cp->regs.acc = (extract32(input, 24, 8) << 16) | extract32(input, 16, 8);
            break;
        case ALU_ACC_NEG_HALVES:
            cp->regs.acc = deposit32((uint16_t) -accl, 16, 16, -acch);
            break;
    }
}

static void cp_execute_index(W218xCpRegs *regs, const W218xCpRegs *old, uint32_t lo) {
    uint32_t address = INSN_ADDRESS(lo);

    switch (INSN_INDEX(lo)) {
        case INDEX_SCR:
            regs->index = old->scr & INDEX_MASK;
            break;
        case INDEX_INC:
            regs->index = (old->index + 1) & INDEX_MASK;
            break;
        case INDEX_DEC:
        case INDEX_DEC_ALT:
            regs->index = (old->index - 1) & INDEX_MASK;
            break;
        case INDEX_CLEAR:
            regs->index = 0;
            break;
        case INDEX_INPUT:
            regs->index = old->input & INDEX_MASK;
            break;
        case INDEX_DEC_BASE_INC:
        case INDEX_DEC_BASE_INC_ALT:
            regs->index = (old->index - 1) & INDEX_MASK;
            regs->base = (old->base + 1) & BASE_MASK;
            break;
        case INDEX_BASE_INC:
            regs->base = (old->base + 1) & BASE_MASK;
            break;
        case INDEX_BASE_ACC:
            regs->base = old->acc & BASE_MASK;
            break;
        case INDEX_BRUSH:
            regs->base = BRUSHES[extract32(old->acc, 4, 4)].base;
            regs->index = BRUSHES[extract32(old->acc, 4, 4)].count;
            break;
        case INDEX_BASE_INDEX_INPUT:
            regs->base = old->input & BASE_MASK;
            regs->index = extract32(old->input, 16, 10);
            break;
        case INDEX_INPUT_HIGH:
            regs->index = extract32(old->input, 16, 10);
            break;
        case INDEX_BASEM_ADDRESS:
            regs->basem = address;
            break;
        case INDEX_BASE_ADDRESS:
            regs->base = address;
            break;
        case INDEX_ADDRESS:
            regs->index = (uint8_t) address;
            break;
        case INDEX_BASE_CLEAR:
            regs->base = 0;
            regs->index = 0;
            break;
        case INDEX_BASE_ACC_SIGNS:
            regs->base = extract32(old->acc, 15, 1) | (extract32(old->acc, 31, 1) << 1);
            break;
    }
}

/* The third nested call loses the oldest return address. */
static void cp_call(W218xCpRegs *regs, uint8_t target) {
    regs->stack[1] = regs->stack[0];
    regs->stack[0] = regs->pc + 1;
    regs->depth = MIN(regs->depth + 1, ARRAY_SIZE(regs->stack));
    regs->pc = target;
}

/* A return outside of a call starts the routine of the packet. */
static void cp_return(W218xCpRegs *regs) {
    if (!regs->depth) {
        regs->pc = regs->routine;
        return;
    }
    regs->pc = regs->stack[0];
    regs->stack[0] = regs->stack[1];
    regs->depth--;
}

static bool cp_is_base_bit_set(const W218xCpRegs *regs) {
    return (regs->base >> (regs->index & 15)) & 1;
}

static void cp_execute_flow(W218xCpRegs *regs, const W218xCpRegs *old, uint32_t lo, uint32_t hi) {
    uint8_t target = INSN_ADDRESS(lo);
    uint8_t next = old->pc + 1;

    switch (INSN_FLOW(hi)) {
        case FLOW_REPEAT:
            if (old->has_repeat_pc)
                regs->pc = old->repeat_pc;
            break;
        case FLOW_CONTINUE:
            regs->pc = next;
            break;
        case FLOW_JUMP:
            regs->pc = target;
            break;
        case FLOW_RETURN:
            cp_return(regs);
            break;
        case FLOW_JUMP_BIT:
            regs->pc = cp_is_base_bit_set(old) ? target : next;
            break;
        case FLOW_JUMP_NOT_BIT:
            regs->pc = cp_is_base_bit_set(old) ? next : target;
            break;
        case FLOW_JUMP_INDEX_ZERO:
            regs->pc = old->index == 0 ? target : next;
            break;
        case FLOW_JUMP_INDEX_NOT_ZERO:
            regs->pc = old->index != 0 ? target : next;
            break;
        case FLOW_JUMP_SCR_SIGN:
            regs->pc = (old->scr & BIT(15)) ? target : next;
            break;
        case FLOW_JUMP_ACCH_SIGN:
            regs->pc = (old->acc & BIT(31)) ? target : next;
            break;
        case FLOW_JUMP_ACCL_SIGN:
            regs->pc = (old->acc & BIT(15)) ? target : next;
            break;
        case FLOW_SKIP:
            regs->pc = next + 1;
            break;
        case FLOW_CALL:
            cp_call(regs, target);
            break;
        case FLOW_JUMP_ACC_ZERO:
            regs->pc = old->acc == 0 ? target : next;
            break;
        case FLOW_JUMP_ACC_EVEN:
            regs->pc = (old->acc & 1) ? next : target;
            break;
        case FLOW_CALL_RF:
            cp_call(regs, extract32(old->rf[extract32(old->acc, 2, 1)], extract32(old->acc, 0, 2) * 8, 8));
            break;
        case FLOW_CONTINUE_INDEX_ZERO:
            if (old->index == 0)
                regs->pc = next;
            break;
        case FLOW_JUMP_ACC_AND_DATA:
            regs->pc = (old->acc & old->data) ? target : next;
            break;
        default:
            /*
             * Measured on a W2182: unused codes continue, a later repeat returns to the next instruction, and the
             * last dword does not end the packet any more.
             */
            regs->repeat_pc = next;
            regs->has_repeat_pc = true;
            regs->pc = next;
            break;
    }
}

static enum Progress cp_execute(W218xState *s) {
    W218xCp *cp = &s->cp;
    uint32_t lo = cp->ram_lo[cp->regs.pc];
    uint32_t hi = cp->ram_hi[cp->regs.pc];
    bool has_body = cp->body_left != 0;

    if ((lo & INSN_IREQ) && !has_body)
        return PROGRESS_PACKET_ENDED;
    if ((lo & (INSN_IREQ | INSN_ORDY)) && has_body && !cp->has_body_dword)
        return PROGRESS_STALLED;

    /* A false write condition also keeps the input. */
    bool is_enabled = (!(lo & INSN_WRITE_IF_BIT) || cp_is_base_bit_set(&cp->regs)) &&
        (!(hi & INSN_WRITE_IF_INDEX) || cp->regs.index != 0);
    /* The output request of a register read starts the read. */
    bool is_output = (lo & INSN_OREQ) && is_enabled && INSN_ALU(lo) != ALU_DATA_REGISTER;

    if (is_output && !(lo & INSN_ODST_RAM)) {
        uint32_t offset = ((lo & INSN_OADDR_BASE) ? cp->regs.base : INSN_ADDRESS(lo)) * 4;
        cp->is_output_blocked = !cp_is_own_register(offset) && w218x_command_fifo_is_full(s);
        if (cp->is_output_blocked)
            return PROGRESS_STALLED;
    }

    if (lo & INSN_IREQ)
        cp->regs.input = cp->body_dword;
    const W218xCpRegs old = cp->regs;
    cp_execute_alu(s, &old, lo);
    cp_execute_index(&cp->regs, &old, lo);
    cp_execute_flow(&cp->regs, &old, lo, hi);

    bool is_last = false;
    if ((lo & INSN_ORDY) && is_enabled && has_body) {
        cp->has_body_dword = false;
        cp->has_progress = true;
        cp->body_left--;
        cp_load_body_dword(s);
        is_last = cp->body_left == 0 && !cp->regs.has_repeat_pc;
    }
    if (is_output)
        cp_execute_output(s, &old, lo);
    return is_last ? PROGRESS_PACKET_ENDED : PROGRESS_ADVANCED;
}

static uint8_t cp_get_type3_routine(W218xCp *cp, uint32_t opcode) {
    return extract32(cp->ram_lo[opcode / 4], opcode % 4 * 8, 8);
}

static enum Progress cp_begin_packet(W218xState *s) {
    W218xCp *cp = &s->cp;

    cp->is_indirect = s->mm[W218X_CP_IB_BUFSZ / 4] != 0;
    if (!cp_has_input(s))
        return PROGRESS_STALLED;

    uint32_t header = cp_pop_input(s);
    cp->has_progress = true;
    if (PACKET_TYPE(header) == PACKET_TYPE2)
        return PROGRESS_ADVANCED;

    uint8_t routine = ROUTINE_TYPE0;
    cp->body_left = PACKET_BODY_DWORDS(header);
    switch (PACKET_TYPE(header)) {
        case PACKET_TYPE0:
            routine = (header & PACKET_ONE_REG) ? ROUTINE_TYPE0_ONE_REG : ROUTINE_TYPE0;
            break;
        case PACKET_TYPE1:
            routine = ROUTINE_TYPE1;
            cp->body_left = PACKET_TYPE1_BODY_DWORDS;
            break;
        case PACKET_TYPE3:
            routine = cp_get_type3_routine(cp, PACKET_OPCODE(header));
            break;
    }

    bool has_gui_master_cntl = PACKET_TYPE(header) == PACKET_TYPE3 && (header & PACKET_HAS_GUI_MASTER_CNTL);
    cp->regs = (W218xCpRegs) {
        .acc = header,
        .rf = { cp->regs.rf[0], cp->regs.rf[1] },
        .base = header & BASE_MASK,
        .pc = has_gui_master_cntl ? ROUTINE_GUI_MASTER_CNTL : routine,
        .routine = routine,
    };
    cp->is_in_packet = true;
    cp_load_body_dword(s);
    DEBUG_LOG(&s->dbg, "CP packet %08X, routine %02X\n", header, routine);
    return PROGRESS_ADVANCED;
}

static bool cp_is_halted(W218xState *s) {
    return !(s->mm[W218X_CP_ME_CNTL / 4] & W218X_CP_ME_CNTL_ME_MODE) && !s->cp.is_stepping;
}

static bool cp_has_packet(W218xState *s) {
    return s->cp.is_in_packet || s->mm[W218X_CP_IB_BUFSZ / 4] != 0 || !cp_is_ring_empty(s);
}

/* A halted CP still takes the next packet from the queue and drops type 2 packets. */
static enum Progress cp_advance_packet(W218xState *s) {
    W218xCp *cp = &s->cp;

    if (!cp->is_in_packet) {
        cp->units_left -= HEADER_UNITS;
        return cp_begin_packet(s);
    }
    cp_load_body_dword(s);
    if (cp_is_halted(s))
        return PROGRESS_STALLED;

    enum Progress progress = cp_execute(s);
    cp->units_left -= INSN_UNITS;
    if (progress == PROGRESS_PACKET_ENDED) {
        cp->is_in_packet = false;
        cp->is_stepping = false;
    }
    return progress;
}

void w218x_cp_run(W218xState *s, uint32_t clocks) {
    W218xCp *cp = &s->cp;
    const W218xCpRegs first = cp->regs;
    enum Progress progress = PROGRESS_ADVANCED;

    if (!cp->is_busy || cp->is_stuck)
        return;

    cp->units_left += clocks * CLOCK_UNITS;
    cp->has_progress = false;
    cp->is_polling = false;
    /* A packet can switch the queue off. */
    while (!cp->is_stuck && cp->units_left > 0 && progress != PROGRESS_STALLED && !cp->is_polling) {
        progress = cp_advance_packet(s);
        cp->is_polling = cp->is_in_packet && progress == PROGRESS_ADVANCED && !cp->has_progress &&
            memcmp(&first, &cp->regs, sizeof(first)) == 0;
    }

    if (!cp->is_stuck && !cp_has_packet(s)) {
        cp->is_busy = false;
        cp_write_back_read_pointer(s);
    }
    if (cp->is_busy && !cp->is_stuck && progress != PROGRESS_STALLED && !cp->is_polling) {
        w218x_engine_kick(s);
    } else {
        cp->units_left = 0;
    }
}

/* Continue after new input or the end of a halt. */
void w218x_cp_kick(W218xState *s) {
    W218xCp *cp = &s->cp;

    if (!cp_is_queue_enabled(s) || cp->is_stuck)
        return;
    cp_fetch_ring(s);
    cp_fetch_indirect(s);
    if (!cp_has_packet(s))
        return;
    if (!cp->is_busy) {
        cp->is_busy = true;
        w218x_engine_update(s);
    }
    w218x_engine_kick(s);
}

void w218x_cp_start_indirect(W218xState *s, uint32_t dwords) {
    if (!cp_is_queue_enabled(s))
        return;
    s->cp.indirect_address = s->mm[W218X_CP_IB_BASE / 4] & W218X_CP_IB_BASE_IB_BASE;
    s->mm[W218X_CP_IB_BUFSZ / 4] = dwords & W218X_CP_IB_BUFSZ_IB_BUFSZ;
    s->cp.indirect_queue.count = 0;
    w218x_cp_kick(s);
}

/* The ring starts again at its first dword. */
void w218x_cp_restart_ring(W218xState *s) {
    s->mm[W218X_CP_RB_RPTR / 4] = 0;
    s->cp.ring_queue.count = 0;
}

static void cp_drop_input(W218xState *s) {
    w218x_cp_restart_ring(s);
    s->mm[W218X_CP_IB_BUFSZ / 4] = 0;
    s->cp.indirect_queue.count = 0;
}

/* Measured on a W2182: a CP that loses its queue in the middle of the work runs no new ring until it is reset. */
void w218x_cp_update_queue(W218xState *s) {
    if (!cp_is_queue_enabled(s)) {
        cp_drop_input(s);
        s->cp.is_stuck = s->cp.is_busy;
    }
    w218x_cp_update_write_counter(s);
    w218x_engine_update(s);
}

/* Measured on a W2182: CP_RB_RPTR keeps its value until the CP reads the ring. */
void w218x_cp_write_start_pointer(W218xState *s, uint32_t value) {
    if (!(s->mm[W218X_CP_RB_CNTL / 4] & W218X_CP_RB_CNTL_RB_RPTR_WR_ENA))
        return;
    s->cp.start_pointer = value & W218X_CP_RB_RPTR_WR_RB_RPTR_WR;
    s->cp.has_start_pointer = true;
    w218x_cp_kick(s);
}

void w218x_cp_write_control(W218xState *s, uint32_t value) {
    if ((value & W218X_CP_ME_CNTL_ME_STEP) && s->cp.is_busy)
        s->cp.is_stepping = true;
    s->mm[W218X_CP_ME_CNTL / 4] = value & ~W218X_CP_ME_CNTL_ME_STEP;
    w218x_cp_kick(s);
}

void w218x_cp_update_write_counter(W218xState *s) {
    bool is_counting = !(s->mm[W218X_CIF_CNTL_DBG / 4] & W218X_CIF_CNTL_DBG_DIS_PM4_HW_UPDATE);

    if (!is_counting)
        s->cp.host_writes = 0;
    s->cp.is_counting_host_writes = is_counting && cp_is_queue_enabled(s);
}

bool w218x_cp_ignores_write_pointer(W218xState *s) {
    uint32_t modes = W218X_CIF_CNTL_DBG_DIS_PM4_HW_UPDATE | W218X_CIF_CNTL_DBG_DIS_ADDR_COMP_PM4_SW_UPDATE;

    return !(s->mm[W218X_CIF_CNTL_DBG / 4] & modes);
}

/* Measured on a W2182: the count is the write pointer, wherever in the ring the dwords are. */
void w218x_cp_count_host_write(W218xState *s, uint32_t address) {
    uint32_t base = s->mm[W218X_CP_RB_BASE / 4] & W218X_CP_RB_BASE_RB_BASE;
    uint32_t mask = cp_get_ring_mask(s);

    if ((address - base) / 4 > mask)
        return;
    s->cp.host_writes++;
    s->mm[W218X_CP_RB_WPTR / 4] = s->cp.host_writes & mask;
    w218x_cp_kick(s);
}

bool w218x_cp_is_above_watermark(W218xState *s) {
    static const uint8_t SIXTEENTHS[] = { 8, 12, 14, 15 };
    uint32_t control = s->mm[W218X_CP_RB_CNTL / 4];
    uint32_t code = (control & W218X_CP_RB_CNTL_RB_WATERMARK) >> W218X_CP_RB_CNTL_RB_WATERMARK_SHIFT;
    uint32_t ring_dwords = cp_get_ring_mask(s) + 1;

    return cp_get_waiting_ring_dwords(s) >= ring_dwords * SIXTEENTHS[code] / 16;
}

/* The selected scratch registers have a copy in the memory. */
void w218x_cp_copy_scratch(W218xState *s, uint32_t offset) {
    uint32_t copy_offset = offset - W218X_SCRATCH_REG0;

    if (s->mm[W218X_SCRATCH_UMSK / 4] & BIT(copy_offset / 4))
        cp_write_memory(s, (s->mm[W218X_SCRATCH_ADDR / 4] & W218X_SCRATCH_ADDR_SCRATCH_ADDR) + copy_offset,
            s->mm[offset / 4]);
}

/* Measured on a W2182: a queue that is switched off has no free places. */
uint32_t w218x_cp_read_queue_control(W218xState *s) {
    uint32_t mode = s->mm[W218X_CP_CSQ_CNTL / 4] & W218X_CP_CSQ_CNTL_CSQ_MODE;

    if (!cp_is_queue_enabled(s))
        return mode;
    return mode | ((QUEUE_CAPACITY - s->cp.ring_queue.count) << W218X_CP_CSQ_CNTL_CSQ_CNT_PRIMARY_SHIFT) |
        ((QUEUE_CAPACITY - s->cp.indirect_queue.count) << W218X_CP_CSQ_CNTL_CSQ_CNT_INDIRECT_SHIFT);
}

static uint32_t cp_get_queue_end(const W218xCpQueue *queue) {
    return (queue->read_index + queue->count) % W218X_CP_QUEUE_DWORDS;
}

uint32_t w218x_cp_read_queue_positions(W218xState *s) {
    const W218xCpQueue *ring = &s->cp.ring_queue;
    const W218xCpQueue *indirect = &s->cp.indirect_queue;

    return ((RING_QUEUE_POSITION + ring->read_index) << W218X_CP_CSQ_STAT_CSQ_RPTR_PRIMARY_SHIFT) |
        ((RING_QUEUE_POSITION + cp_get_queue_end(ring)) << W218X_CP_CSQ_STAT_CSQ_WPTR_PRIMARY_SHIFT) |
        (indirect->read_index << W218X_CP_CSQ_STAT_CSQ_RPTR_INDIRECT_SHIFT) |
        (cp_get_queue_end(indirect) << W218X_CP_CSQ_STAT_CSQ_WPTR_INDIRECT_SHIFT);
}

uint32_t w218x_cp_read_status(W218xState *s) {
    const W218xCp *cp = &s->cp;
    uint32_t status = s->mm[W218X_CP_STAT / 4] | w218x_dma_get_busy_units(s);

    if (cp->is_busy)
        status |= W218X_CP_STAT_CP_BUSY | W218X_CP_STAT_CMDSTRM_BUSY | W218X_CP_STAT_CSI_BUSY;
    if (cp->is_output_blocked)
        status |= W218X_CP_STAT_RCIU_BUSY;
    if (cp_get_waiting_ring_dwords(s))
        status |= W218X_CP_STAT_CSF_PRIMARY_BUSY;
    if (cp->ring_queue.count)
        status |= W218X_CP_STAT_CSQ_PRIMARY_BUSY;
    if (cp_get_waiting_indirect_dwords(s))
        status |= W218X_CP_STAT_CSF_INDIRECT_BUSY;
    if (cp->indirect_queue.count)
        status |= W218X_CP_STAT_CSQ_INDIRECT_BUSY;
    return status;
}

static uint16_t cp_get_internal_state(W218xState *s) {
    const W218xCpRegs *regs = &s->cp.regs;

    switch (s->mm[W218X_CP_ME_CNTL / 4] & W218X_CP_ME_CNTL_ME_STATMUX) {
        case W218X_CP_ME_CNTL_ME_STATMUX_BASE:
            return regs->base;
        case W218X_CP_ME_CNTL_ME_STATMUX_INDEX:
            return regs->index;
        case W218X_CP_ME_CNTL_ME_STATMUX_INPUT_LO:
            return extract32(regs->input, 0, 16);
        case W218X_CP_ME_CNTL_ME_STATMUX_INPUT_HI:
            return extract32(regs->input, 16, 16);
        case W218X_CP_ME_CNTL_ME_STATMUX_ACC_LO:
            return extract32(regs->acc, 0, 16);
        case W218X_CP_ME_CNTL_ME_STATMUX_ACC_HI:
            return extract32(regs->acc, 16, 16);
        case W218X_CP_ME_CNTL_ME_STATMUX_SCR:
            return regs->scr;
        case W218X_CP_ME_CNTL_ME_STATMUX_PC:
            return regs->pc;
        default:
            return 0;
    }
}

uint32_t w218x_cp_read_control(W218xState *s) {
    uint32_t value = s->mm[W218X_CP_ME_CNTL / 4] & ~(W218X_CP_ME_CNTL_ME_STAT | W218X_CP_ME_CNTL_ME_BUSY);

    return value | cp_get_internal_state(s) | (s->cp.is_busy ? W218X_CP_ME_CNTL_ME_BUSY : 0);
}

uint32_t w218x_cp_read_ram(W218xState *s, uint32_t offset) {
    W218xCp *cp = &s->cp;

    if (offset == W218X_CP_ME_RAM_DATAH)
        return cp->ram_hi[cp->ram_read_address];
    return cp->ram_lo[cp->ram_read_address++];
}

void w218x_cp_write_ram(W218xState *s, uint32_t value) {
    W218xCp *cp = &s->cp;
    uint32_t address = s->mm[W218X_CP_ME_RAM_ADDR / 4] & W218X_CP_ME_RAM_ADDR_ME_RAM_ADDR;

    cp->ram_lo[address] = value;
    cp->ram_hi[address] = s->mm[W218X_CP_ME_RAM_DATAH / 4] & RAM_HI_MASK;
    s->mm[W218X_CP_ME_RAM_ADDR / 4] = (address + 1) & W218X_CP_ME_RAM_ADDR_ME_RAM_ADDR;
}

/* Measured on a W2182: the microcode survives. A reset of the chip must set the MM registers before this call. */
void w218x_cp_reset(W218xState *s) {
    W218xCp *cp = &s->cp;

    cp_drop_input(s);
    cp->ring_queue = (W218xCpQueue) { };
    cp->indirect_queue = (W218xCpQueue) { };
    cp->is_in_packet = false;
    cp->has_body_dword = false;
    cp->is_busy = false;
    cp->is_polling = false;
    cp->is_stepping = false;
    cp->is_stuck = false;
    cp->is_output_blocked = false;
    cp->has_start_pointer = false;
    cp->units_left = 0;
    cp->ram_read_address = 0;
    w218x_cp_update_write_counter(s);
}
