/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/pin-net.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/qdev-properties-system.h"
#include "qapi/error.h"
#include "qemu/cutils.h"
#include "nand-flash.h"


#define NAND_FLASH_STATUS_READY BIT(6)
#define NAND_FLASH_STATUS_NOT_PROTECTED BIT(7)

/* The number on the address lines ALE and CLE selects the kind of a bus cycle. */
enum NandFlashCycle {
    NAND_FLASH_CYCLE_DATA,
    NAND_FLASH_CYCLE_ADDRESS,
    NAND_FLASH_CYCLE_COMMAND,
    NAND_FLASH_CYCLES = 4,
};

uint32_t nand_flash_get_pages(const NandFlashPart *part) {
    return part->blocks * part->pages_per_block;
}

static uint8_t *nand_flash_get_data(NandFlash *flash, uint32_t page) {
    return flash->image + (uint64_t) page * flash->image_page_size;
}

static uint8_t *nand_flash_get_spare(NandFlash *flash, uint32_t page) {
    if (flash->spare_array)
        return flash->spare_array + (uint64_t) page * flash->part->spare_size;
    return nand_flash_get_data(flash, page) + flash->part->page_size;
}

static void nand_flash_mark_dirty(NandFlash *flash, uint32_t page, uint32_t count) {
    if (!flash->is_writable)
        return;
    block_writeback_mark_dirty(&flash->writeback_area, (uint64_t) page * flash->image_page_size,
        (uint64_t) count * flash->image_page_size);
}

static void nand_flash_read_page(NandFlash *flash, uint32_t page) {
    memcpy(flash->page_register, nand_flash_get_data(flash, page), flash->part->page_size);
    memcpy(flash->page_register + flash->part->page_size, nand_flash_get_spare(flash, page), flash->part->spare_size);
}

static void nand_flash_program_bytes(uint8_t *cells, const uint8_t *data, uint32_t size) {
    for (uint32_t i = 0; i < size; i++)
        cells[i] &= data[i];
}

static void nand_flash_program_page(NandFlash *flash, uint32_t page) {
    const NandFlashPart *part = flash->part;

    nand_flash_program_bytes(nand_flash_get_data(flash, page), flash->page_register, part->page_size);
    nand_flash_program_bytes(nand_flash_get_spare(flash, page), flash->page_register + part->page_size,
        part->spare_size);
    nand_flash_mark_dirty(flash, page, 1);
}

static void nand_flash_erase_block(NandFlash *flash, uint32_t page) {
    const NandFlashPart *part = flash->part;
    uint32_t first_page = QEMU_ALIGN_DOWN(page, part->pages_per_block);

    for (uint32_t i = first_page; i < first_page + part->pages_per_block; i++) {
        memset(nand_flash_get_data(flash, i), 0xFF, part->page_size);
        memset(nand_flash_get_spare(flash, i), 0xFF, part->spare_size);
    }
    nand_flash_mark_dirty(flash, first_page, part->pages_per_block);
}

static uint32_t nand_flash_get_reset_us(NandFlash *flash) {
    switch (flash->operation) {
        case NAND_FLASH_PROGRAM:
            return flash->part->reset_program_us;
        case NAND_FLASH_ERASE:
            return flash->part->reset_erase_us;
        default:
            return flash->part->reset_ready_us;
    }
}

static uint32_t nand_flash_get_operation_us(NandFlash *flash, NandFlashOperation operation) {
    switch (operation) {
        case NAND_FLASH_READ:
            return flash->part->read_us;
        case NAND_FLASH_PROGRAM:
            return flash->part->program_us;
        case NAND_FLASH_ERASE:
            return flash->part->erase_us;
        case NAND_FLASH_RESET:
            return nand_flash_get_reset_us(flash);
        case NAND_FLASH_IDLE:
            break;
    }
    g_assert_not_reached();
}

void nand_flash_start(NandFlash *flash, NandFlashOperation operation, uint32_t page) {
    int64_t duration_ns = (int64_t) nand_flash_get_operation_us(flash, operation) * SCALE_US;

    flash->operation = operation;
    flash->operation_page = page;
    timer_mod(flash->operation_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + duration_ns);
    qemu_set_irq(flash->ready_busy, PIN_NET_LOW);
}

static void nand_flash_finish_operation(void *opaque) {
    NandFlash *flash = opaque;
    NandFlashOperation operation = flash->operation;

    flash->operation = NAND_FLASH_IDLE;
    switch (operation) {
        case NAND_FLASH_READ:
            nand_flash_read_page(flash, flash->operation_page);
            break;
        case NAND_FLASH_PROGRAM:
            nand_flash_program_page(flash, flash->operation_page);
            break;
        case NAND_FLASH_ERASE:
            nand_flash_erase_block(flash, flash->operation_page);
            break;
        case NAND_FLASH_IDLE:
        case NAND_FLASH_RESET:
            break;
    }
    qemu_set_irq(flash->ready_busy, PIN_NET_RELEASED);
}

bool nand_flash_is_busy(NandFlash *flash) {
    return flash->operation != NAND_FLASH_IDLE;
}

uint8_t nand_flash_get_status(NandFlash *flash) {
    uint8_t status = 0;

    if (!nand_flash_is_busy(flash))
        status |= NAND_FLASH_STATUS_READY;
    if (!flash->is_write_protected)
        status |= NAND_FLASH_STATUS_NOT_PROTECTED;
    return status;
}

static uint64_t nand_flash_io_read(void *opaque, hwaddr offset, unsigned _size) {
    NandFlash *flash = opaque;

    if (offset / sizeof(uint16_t) != NAND_FLASH_CYCLE_DATA) {
        DEBUG_GUEST_ERROR(&flash->dbg, "data read with ALE or CLE high\n");
        return UINT16_MAX;
    }
    return flash->part->family->read_data(flash);
}

static void nand_flash_io_write(void *opaque, hwaddr offset, uint64_t value, unsigned _size) {
    NandFlash *flash = opaque;
    const NandFlashFamily *family = flash->part->family;

    switch (offset / sizeof(uint16_t)) {
        case NAND_FLASH_CYCLE_DATA:
            family->write_data(flash, value);
            break;
        case NAND_FLASH_CYCLE_ADDRESS:
            family->write_address(flash, value);
            break;
        case NAND_FLASH_CYCLE_COMMAND:
            family->write_command(flash, value);
            break;
        default:
            DEBUG_GUEST_ERROR(&flash->dbg, "write with both ALE and CLE high\n");
            break;
    }
}

static const MemoryRegionOps nand_flash_io_ops = {
    .read = nand_flash_io_read,
    .write = nand_flash_io_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .impl = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static void nand_flash_set_write_protect(void *opaque, int _n, int level) {
    NandFlash *flash = opaque;
    bool is_changing_array = flash->operation == NAND_FLASH_PROGRAM || flash->operation == NAND_FLASH_ERASE;

    flash->is_write_protected = !level;
    if (flash->is_write_protected && is_changing_array)
        nand_flash_start(flash, NAND_FLASH_RESET, 0);
}

static void nand_flash_init_bus_port(NandFlash *flash) {
    static const char *const data_lines[] = {
        "IO0", "IO1", "IO2", "IO3", "IO4", "IO5", "IO6", "IO7",
        "IO8", "IO9", "IO10", "IO11", "IO12", "IO13", "IO14", "IO15",
    };
    static const char *const address_lines[] = { "ALE", "CLE" };
    const MemoryBusPins pins = {
        .select = "CE",
        .write_enable = "WE",
        .output_enable = "RE",
        .data_lines = data_lines,
        .data_lines_count = flash->part->bus_width,
        .address_lines = address_lines,
        .address_lines_count = ARRAY_SIZE(address_lines),
    };

    memory_bus_port_init(&flash->bus_port, DEVICE(flash), "BUS", &flash->region, &pins);
}

static bool nand_flash_is_data_blank(NandFlash *flash, uint32_t page) {
    const uint8_t *data = nand_flash_get_data(flash, page);

    return data[0] == 0xFF && !memcmp(data, data + 1, flash->part->page_size - 1);
}

static bool nand_flash_is_data_zero(NandFlash *flash, uint32_t page) {
    return buffer_is_zero(nand_flash_get_data(flash, page), flash->part->page_size);
}

/*
 * A bad block reads as zeros in the dumps. Zeros that continue in the next page or come from the previous one are
 * ordinary data.
 */
static bool nand_flash_is_block_bad(NandFlash *flash, uint32_t block) {
    const NandFlashPart *part = flash->part;
    uint32_t first_page = block * part->pages_per_block;
    uint32_t next_page = first_page + part->pages_per_block;

    for (uint32_t page = first_page; page < next_page; page++) {
        if (!nand_flash_is_data_zero(flash, page))
            return false;
    }
    if (block > 0 && nand_flash_is_data_zero(flash, first_page - 1))
        return false;
    return block == part->blocks - 1 || !nand_flash_is_data_zero(flash, next_page);
}

/*
 * A data-only image has lost what the spare areas held. The pages of a block are programmed in order, so a page of FF
 * data before a programmed one is programmed too: its spare area held an ECC code and must not look erased. Byte 0 says
 * so, because byte 5 is the bad block mark. The spare areas of a bad block are zeros like its data.
 */
static void nand_flash_restore_spare(NandFlash *flash) {
    const NandFlashPart *part = flash->part;

    for (uint32_t block = 0; block < part->blocks; block++) {
        uint32_t first_page = block * part->pages_per_block;
        bool is_programmed = false;

        if (nand_flash_is_block_bad(flash, block)) {
            memset(nand_flash_get_spare(flash, first_page), 0x00, part->pages_per_block * part->spare_size);
            continue;
        }
        for (uint32_t i = part->pages_per_block; i > 0; i--) {
            uint32_t page = first_page + i - 1;

            if (!nand_flash_is_data_blank(flash, page)) {
                is_programmed = true;
            } else if (is_programmed) {
                nand_flash_get_spare(flash, page)[0] = 0x00;
            }
        }
    }
}

static bool nand_flash_load_image(NandFlash *flash, Error **errp) {
    const NandFlashPart *part = flash->part;
    uint64_t pages = nand_flash_get_pages(part);
    uint64_t data_size = pages * part->page_size;
    uint64_t full_size = data_size + pages * part->spare_size;
    int64_t image_size = flash->blk ? blk_getlength(flash->blk) : full_size;

    if (image_size != data_size && image_size != full_size) {
        error_setg(errp, "the image of %s has %"PRId64" bytes instead of %"PRIu64", or %"PRIu64" with the spare areas",
            part->model, image_size, data_size, full_size);
        return false;
    }

    flash->image = g_malloc(image_size);
    flash->image_page_size = image_size / pages;
    if (image_size == data_size) {
        flash->spare_array = g_malloc(pages * part->spare_size);
        memset(flash->spare_array, 0xFF, pages * part->spare_size);
    }
    if (!flash->blk) {
        memset(flash->image, 0xFF, image_size);
        return true;
    }

    flash->is_writable = blk_supports_write_perm(flash->blk);
    uint64_t perm = BLK_PERM_CONSISTENT_READ | (flash->is_writable ? BLK_PERM_WRITE : 0);
    if (blk_set_perm(flash->blk, perm, BLK_PERM_ALL, errp) < 0)
        return false;

    int ret = blk_pread(flash->blk, 0, image_size, flash->image, 0);
    if (ret < 0) {
        error_setg_errno(errp, -ret, "can't read the image");
        return false;
    }
    if (flash->spare_array)
        nand_flash_restore_spare(flash);
    if (flash->is_writable) {
        block_writeback_init(&flash->writeback, flash->blk, DEVICE(flash)->id, NULL, NULL);
        block_writeback_add_area(&flash->writeback, &flash->writeback_area, flash->image, 0, image_size);
    }
    return true;
}

static void nand_flash_device_reset(DeviceState *dev) {
    NandFlash *flash = NAND_FLASH(dev);

    timer_del(flash->operation_timer);
    flash->operation = NAND_FLASH_IDLE;
    flash->part->family->reset(flash);
    qemu_set_irq(flash->ready_busy, PIN_NET_RELEASED);
}

/* An operation that loses its power leaves the array as it was. */
static void nand_flash_handle_vcc(PowerInput *input) {
    bool is_powered = power_input_is_on(input);

    memory_region_set_enabled(&NAND_FLASH(input->dev)->region, is_powered);
    if (!is_powered)
        nand_flash_device_reset(input->dev);
}

static void nand_flash_realize(DeviceState *dev, Error **errp) {
    NandFlash *flash = NAND_FLASH(dev);

    debug_channel_init_device(&flash->dbg, dev);
    if (!flash->model) {
        error_setg(errp, "the property 'model' is not set");
        return;
    }
    flash->part = nand_flash_find_part(flash->model);
    if (!flash->part) {
        error_setg(errp, "unknown NAND flash '%s'", flash->model);
        return;
    }
    if (!nand_flash_load_image(flash, errp))
        return;

    flash->page_register = g_malloc0(flash->part->page_size + flash->part->spare_size);
    flash->family_state = g_malloc0(flash->part->family->state_size);
    flash->operation_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, nand_flash_finish_operation, flash);

    memory_region_init_io(&flash->region, OBJECT(dev), &nand_flash_io_ops, flash, TYPE_NAND_FLASH,
        NAND_FLASH_CYCLES * sizeof(uint16_t));
    sysbus_init_mmio(SYS_BUS_DEVICE(dev), &flash->region);
    memory_region_set_enabled(&flash->region, false);
    nand_flash_init_bus_port(flash);
    power_input_init(&flash->vcc, dev, &flash->part->vcc, nand_flash_handle_vcc);
}

static void nand_flash_init(Object *obj) {
    DeviceState *dev = DEVICE(obj);

    qdev_init_gpio_out_named(dev, &NAND_FLASH(obj)->ready_busy, "RB", 1);
    qdev_init_gpio_in_named(dev, nand_flash_set_write_protect, "WP", 1);
}

static const Property nand_flash_properties[] = {
    DEFINE_PROP_DRIVE("drive", NandFlash, blk),
    DEFINE_PROP_STRING("model", NandFlash, model),
};

static void nand_flash_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_props(dc, nand_flash_properties);
    device_class_set_legacy_reset(dc, nand_flash_device_reset);
    dc->realize = nand_flash_realize;
    set_bit(DEVICE_CATEGORY_STORAGE, dc->categories);
}

static const TypeInfo nand_flash_types[] = {
    {
        .name = TYPE_NAND_FLASH,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(NandFlash),
        .instance_init = nand_flash_init,
        .class_init = nand_flash_class_init,
    },
};

DEFINE_TYPES(nand_flash_types)
