/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "system/address-spaces.h"
#include "system/memory.h"
#include "transfer.h"

static uint16_t load_word(uint32_t addr) {
    return address_space_lduw_le(&address_space_memory, addr, MEMTXATTRS_UNSPECIFIED, NULL);
}

static void store_word(uint32_t addr, uint16_t value) {
    address_space_stw_le(&address_space_memory, addr, value, MEMTXATTRS_UNSPECIFIED, NULL);
}

bool pec_execute_move(const PecMove *move) {
    uint16_t source = load_word(move->pointers);
    uint16_t target = load_word(move->pointers + 2);
    uint32_t source_addr = (move->source_segment << 16) | source;
    uint32_t target_addr = (move->target_segment << 16) | target;
    uint32_t size = move->is_byte ? 1 : 2;

    if (!move->is_byte && ((source | target) & 1))
        return false;

    if (move->is_byte) {
        uint8_t value = address_space_ldub(&address_space_memory, source_addr, MEMTXATTRS_UNSPECIFIED, NULL);
        address_space_stb(&address_space_memory, target_addr, value, MEMTXATTRS_UNSPECIFIED, NULL);
    } else {
        store_word(target_addr, load_word(source_addr));
    }

    if (move->increments_source)
        store_word(move->pointers, source + size);
    if (move->increments_target)
        store_word(move->pointers + 2, target + size);
    return true;
}
