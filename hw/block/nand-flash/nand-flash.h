/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/timer.h"
#include "hw/block/block-writeback.h"
#include "hw/core/memory-bus.h"
#include "hw/core/sysbus.h"
#include "hw/power/power-pin.h"
#include "system/debug-channel.h"

#define TYPE_NAND_FLASH "nand-flash"
OBJECT_DECLARE_SIMPLE_TYPE(NandFlash, NAND_FLASH)

#define NAND_FLASH_MAX_ID_SIZE 8

#define NAND_FLASH_COPY_BACK BIT(0)

typedef enum NandFlashOperation NandFlashOperation;
typedef struct NandFlashFamily NandFlashFamily;
typedef struct NandFlashPart NandFlashPart;

enum NandFlashOperation {
    NAND_FLASH_IDLE,
    NAND_FLASH_READ,
    NAND_FLASH_PROGRAM,
    NAND_FLASH_ERASE,
    NAND_FLASH_RESET,
};

/*
 * A command set. The cycles carry one data bus word: a byte or a 16-bit word.
 */
struct NandFlashFamily {
    size_t state_size;
    void (*reset)(NandFlash *flash);
    void (*write_command)(NandFlash *flash, uint8_t command);
    void (*write_address)(NandFlash *flash, uint8_t address);
    void (*write_data)(NandFlash *flash, uint16_t value);
    uint16_t (*read_data)(NandFlash *flash);
};

struct NandFlashPart {
    const char *model;
    const NandFlashFamily *family;
    uint8_t id[NAND_FLASH_MAX_ID_SIZE];
    uint8_t id_size;
    uint8_t bus_width;
    uint16_t page_size;
    uint16_t spare_size;
    uint16_t pages_per_block;
    uint32_t blocks;
    uint8_t address_cycles;
    uint32_t commands;
    uint32_t read_us;
    uint32_t program_us;
    uint32_t erase_us;
    uint32_t reset_ready_us;
    uint32_t reset_program_us;
    uint32_t reset_erase_us;
    PowerInputSpec vcc;
};

struct NandFlash {
    SysBusDevice parent_obj;
    DebugChannel dbg;
    MemoryRegion region;
    MemoryBusPort bus_port;
    PowerInput vcc;
    qemu_irq ready_busy;
    bool is_write_protected;

    char *model;
    const NandFlashPart *part;
    void *family_state;

    BlockBackend *blk;
    BlockWriteback writeback;
    BlockWritebackArea writeback_area;
    bool is_writable;

    /* The array as it lies in the image; a data-only image leaves the spare areas to spare_array. */
    uint8_t *image;
    uint32_t image_page_size;
    uint8_t *spare_array;

    uint8_t *page_register;
    NandFlashOperation operation;
    uint32_t operation_page;
    QEMUTimer *operation_timer;
};

const NandFlashPart *nand_flash_find_part(const char *model);

uint32_t nand_flash_get_pages(const NandFlashPart *part);

/**
 * nand_flash_start: run @operation on @page for the time the part needs.
 *
 * R/B is low until the operation ends. A program takes its data from the page
 * register, a read leaves them there.
 */
void nand_flash_start(NandFlash *flash, NandFlashOperation operation, uint32_t page);
bool nand_flash_is_busy(NandFlash *flash);
uint8_t nand_flash_get_status(NandFlash *flash);

extern const NandFlashFamily nand_flash_small_page;
