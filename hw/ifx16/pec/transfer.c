/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "system/address-spaces.h"
#include "system/memory.h"
#include "transfer.h"

static uint8_t load_byte(uint32_t addr) {
    return address_space_ldub(&address_space_memory, addr, MEMTXATTRS_UNSPECIFIED, NULL);
}

static void store_byte(uint32_t addr, uint8_t value) {
    address_space_stb(&address_space_memory, addr, value, MEMTXATTRS_UNSPECIFIED, NULL);
}

static uint16_t load_word(uint32_t addr) {
    return address_space_lduw_le(&address_space_memory, addr, MEMTXATTRS_UNSPECIFIED, NULL);
}

static void store_word(uint32_t addr, uint16_t value) {
    address_space_stw_le(&address_space_memory, addr, value, MEMTXATTRS_UNSPECIFIED, NULL);
}

/* An odd address returns the high byte of its word. */
static uint16_t load_operand(uint32_t addr) {
    return addr & 1 ? load_byte(addr) : load_word(addr);
}

static void store_operand(const C166CPU *cpu, uint32_t addr, uint16_t value) {
    if ((addr & 1) && !c166_cpu_is_internal(cpu, addr) && !c166_cpu_is_xbus_ram(cpu, addr)) {
        store_byte(addr, value >> 8);
    } else {
        store_word(addr & ~1, value);
    }
}

bool pec_execute_move(const C166CPU *cpu, const PecMove *move, bool *is_misaligned) {
    uint16_t source = load_word(move->pointers);
    uint16_t target = load_word(move->pointers + 2);
    uint32_t source_addr = (move->source_segment << 16) | source;
    uint32_t target_addr = (move->target_segment << 16) | target;
    uint32_t size = move->is_byte ? 1 : 2;

    if (move->is_byte) {
        store_byte(target_addr, load_byte(source_addr));
    } else {
        /* An SFR does not report a read from an odd address. */
        *is_misaligned = (target & 1) || ((source & 1) && !c166_is_sfr(source_addr));
        if (((source | target) & 1) && !cpu->env.model->completes_odd_words)
            return false;
        store_operand(cpu, target_addr, load_operand(source_addr));
    }

    if (move->increments_source)
        store_word(move->pointers, source + size);
    if (move->increments_target)
        store_word(move->pointers + 2, target + size);
    return true;
}
