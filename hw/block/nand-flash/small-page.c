/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "nand-flash.h"

#define COLUMN_BITS 8

enum SmallPageCommand {
    CMD_READ_A              = 0x00,
    CMD_READ_B              = 0x01,
    CMD_PROGRAM_CONFIRM     = 0x10,
    CMD_READ_C              = 0x50,
    CMD_ERASE               = 0x60,
    CMD_READ_STATUS         = 0x70,
    CMD_PROGRAM             = 0x80,
    CMD_COPY_BACK           = 0x8A,
    CMD_READ_ID             = 0x90,
    CMD_ERASE_CONFIRM       = 0xD0,
    CMD_RESET               = 0xFF,
};

enum SmallPageOutput {
    OUTPUT_PAGE,
    OUTPUT_STATUS,
    OUTPUT_ID,
};

typedef struct SmallPageState SmallPageState;

struct SmallPageState {
    uint8_t command;
    uint8_t pointer;
    enum SmallPageOutput output;
    uint32_t address;
    unsigned address_cycle;
    uint32_t column;
    unsigned id_offset;
};

static unsigned small_page_get_word_size(const NandFlashPart *part) {
    return part->bus_width / 8;
}

static uint32_t small_page_get_page(NandFlash *flash, uint32_t row) {
    return row % nand_flash_get_pages(flash->part);
}

static void small_page_reset(NandFlash *flash) {
    SmallPageState *state = flash->family_state;

    *state = (SmallPageState) {
        .command = CMD_READ_A,
        .pointer = CMD_READ_A,
    };
}

static uint32_t small_page_get_column(NandFlash *flash) {
    const NandFlashPart *part = flash->part;
    SmallPageState *state = flash->family_state;
    unsigned word_size = small_page_get_word_size(part);
    uint32_t column = (state->address & MAKE_64BIT_MASK(0, COLUMN_BITS)) * word_size;

    switch (state->pointer) {
        case CMD_READ_B:
            return part->page_size / 2 + column;
        case CMD_READ_C:
            return part->page_size + column % part->spare_size;
        default:
            return column;
    }
}

static void small_page_begin(SmallPageState *state, uint8_t command) {
    state->command = command;
    state->address = 0;
    state->address_cycle = 0;
}

static void small_page_return_to_read(SmallPageState *state) {
    if (state->pointer == CMD_READ_B)
        state->pointer = CMD_READ_A;
    small_page_begin(state, state->pointer);
}

static bool small_page_has_address(NandFlash *flash, unsigned cycles) {
    SmallPageState *state = flash->family_state;

    if (state->address_cycle == cycles)
        return true;
    DEBUG_GUEST_ERROR(&flash->dbg, "command %02X confirmed after %u address cycles\n", state->command,
        state->address_cycle);
    return false;
}

static void small_page_confirm(NandFlash *flash, NandFlashOperation operation, uint32_t row) {
    SmallPageState *state = flash->family_state;

    small_page_return_to_read(state);
    if (flash->is_write_protected) {
        DEBUG_GUEST_ERROR(&flash->dbg, "program or erase with WP low\n");
        return;
    }
    nand_flash_start(flash, operation, small_page_get_page(flash, row));
}

static void small_page_write_command(NandFlash *flash, uint8_t command) {
    const NandFlashPart *part = flash->part;
    SmallPageState *state = flash->family_state;

    DEBUG_LOG(&flash->dbg, "command %02X\n", command);
    if (nand_flash_is_busy(flash) && command != CMD_READ_STATUS && command != CMD_RESET) {
        DEBUG_GUEST_ERROR(&flash->dbg, "command %02X while busy\n", command);
        return;
    }

    switch (command) {
        case CMD_READ_B:
            if (part->bus_width != 8)
                break;
            /* fallthrough */
        case CMD_READ_A:
        case CMD_READ_C:
            small_page_begin(state, command);
            state->pointer = command;
            state->output = OUTPUT_PAGE;
            return;

        case CMD_COPY_BACK:
            if (!(part->commands & NAND_FLASH_COPY_BACK))
                break;
            small_page_begin(state, command);
            return;

        case CMD_PROGRAM:
            small_page_begin(state, command);
            memset(flash->page_register, 0xFF, part->page_size + part->spare_size);
            return;

        case CMD_PROGRAM_CONFIRM:
            if (state->command != CMD_PROGRAM && state->command != CMD_COPY_BACK)
                break;
            if (small_page_has_address(flash, part->address_cycles))
                small_page_confirm(flash, NAND_FLASH_PROGRAM, state->address >> COLUMN_BITS);
            return;

        case CMD_ERASE:
            small_page_begin(state, command);
            return;

        case CMD_ERASE_CONFIRM:
            if (state->command != CMD_ERASE)
                break;
            if (small_page_has_address(flash, part->address_cycles - 1))
                small_page_confirm(flash, NAND_FLASH_ERASE, state->address);
            return;

        case CMD_READ_STATUS:
            small_page_begin(state, state->pointer);
            state->output = OUTPUT_STATUS;
            return;

        case CMD_READ_ID:
            small_page_begin(state, command);
            state->output = OUTPUT_ID;
            state->id_offset = 0;
            return;

        case CMD_RESET:
            if (flash->operation == NAND_FLASH_RESET)
                return;
            small_page_reset(flash);
            nand_flash_start(flash, NAND_FLASH_RESET, 0);
            return;
    }
    DEBUG_GUEST_ERROR(&flash->dbg, "unexpected command %02X\n", command);
}

static void small_page_write_address(NandFlash *flash, uint8_t address) {
    SmallPageState *state = flash->family_state;
    uint32_t page;

    if (nand_flash_is_busy(flash) || state->address_cycle == flash->part->address_cycles) {
        DEBUG_GUEST_ERROR(&flash->dbg, "unexpected address cycle %02X\n", address);
        return;
    }
    state->address |= (uint32_t) address << (state->address_cycle * 8);
    state->address_cycle++;
    if (state->address_cycle != flash->part->address_cycles)
        return;

    switch (state->command) {
        case CMD_READ_A:
        case CMD_READ_B:
        case CMD_READ_C:
            page = small_page_get_page(flash, state->address >> COLUMN_BITS);
            state->column = small_page_get_column(flash);
            small_page_return_to_read(state);
            nand_flash_start(flash, NAND_FLASH_READ, page);
            break;
        case CMD_PROGRAM:
            state->column = small_page_get_column(flash);
            break;
    }
}

static bool small_page_has_column(NandFlash *flash) {
    SmallPageState *state = flash->family_state;

    if (state->column < flash->part->page_size + flash->part->spare_size)
        return true;
    DEBUG_GUEST_ERROR(&flash->dbg, "data cycle after the end of the page\n");
    return false;
}

static void small_page_write_data(NandFlash *flash, uint16_t value) {
    SmallPageState *state = flash->family_state;
    unsigned word_size = small_page_get_word_size(flash->part);

    if (state->command != CMD_PROGRAM || state->address_cycle != flash->part->address_cycles) {
        DEBUG_GUEST_ERROR(&flash->dbg, "unexpected data input %04X\n", value);
        return;
    }
    if (!small_page_has_column(flash))
        return;
    stn_le_p(flash->page_register + state->column, word_size, value);
    state->column += word_size;
}

static uint16_t small_page_read_page(NandFlash *flash) {
    SmallPageState *state = flash->family_state;
    unsigned word_size = small_page_get_word_size(flash->part);

    if (nand_flash_is_busy(flash)) {
        DEBUG_GUEST_ERROR(&flash->dbg, "data read while busy\n");
        return UINT16_MAX;
    }
    if (!small_page_has_column(flash))
        return UINT16_MAX;

    uint16_t value = ldn_le_p(flash->page_register + state->column, word_size);
    state->column += word_size;
    return value;
}

static uint16_t small_page_read_id(NandFlash *flash) {
    SmallPageState *state = flash->family_state;

    if (state->id_offset == flash->part->id_size)
        return UINT16_MAX;
    return flash->part->id[state->id_offset++];
}

static uint16_t small_page_read_data(NandFlash *flash) {
    SmallPageState *state = flash->family_state;

    switch (state->output) {
        case OUTPUT_PAGE:
            return small_page_read_page(flash);
        case OUTPUT_STATUS:
            return nand_flash_get_status(flash);
        case OUTPUT_ID:
            return small_page_read_id(flash);
    }
    g_assert_not_reached();
}

const NandFlashFamily nand_flash_small_page = {
    .state_size = sizeof(SmallPageState),
    .reset = small_page_reset,
    .write_command = small_page_write_command,
    .write_address = small_page_write_address,
    .write_data = small_page_write_data,
    .read_data = small_page_read_data,
};
