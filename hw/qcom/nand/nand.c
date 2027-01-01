/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/clock.h"
#include "hw/core/irq.h"
#include "hw/core/memory-bus.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/sysbus.h"
#include "qapi/error.h"
#include "qemu/timer.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_QCOM_NAND "qcom-nand"
OBJECT_DECLARE_SIMPLE_TYPE(QcomNand, QCOM_NAND)

#define NAND_DATA_LINES 8
#define NAND_PAGE_SIZE 512
#define NAND_SPARE_SIZE 16
#define NAND_SPARE_SIZE_WITH_ECC 13
/* With the ECC the other spare bytes hold the code. */
#define NAND_SPARE_FLAG_OFFSET 5
#define NAND_BUFFER_SIZE (NAND_PAGE_SIZE + NAND_SPARE_SIZE)
#define NAND_PAGE_ADDRESS_CYCLES 4
#define NAND_BLOCK_ADDRESS_CYCLES 3
#define NAND_ACCESS_BASE_CYCLES 2

/* The reset value of the wait states is unknown; the slowest access works with every flash. */
#define NAND_FLASH_CFG_RESET_VALUE NAND_FLASH_CFG_WAIT_STATE_SEL

/* The firmware takes UNK3 and UNK7 both as an error; what tells them apart is unknown. */
#define NAND_STATUS_ERROR (NAND_FLASH_STATUS_OP_FAILURE | NAND_FLASH_STATUS_UNK3)

#define NAND_CHIP_STATUS_FAILED BIT(0)
#define NAND_CHIP_STATUS_NOT_PROTECTED BIT(7)

/* ALE and CLE are the address lines 0 and 1 of the bus. */
enum NandCycle {
    NAND_CYCLE_DATA,
    NAND_CYCLE_ADDRESS,
    NAND_CYCLE_COMMAND,
};

enum NandCommand {
    NAND_COMMAND_READ = 0x00,
    NAND_COMMAND_PROGRAM_CONFIRM = 0x10,
    NAND_COMMAND_READ_SPARE = 0x50,
    NAND_COMMAND_ERASE = 0x60,
    NAND_COMMAND_READ_STATUS = 0x70,
    NAND_COMMAND_PROGRAM = 0x80,
    NAND_COMMAND_READ_ID = 0x90,
    NAND_COMMAND_ERASE_CONFIRM = 0xD0,
    NAND_COMMAND_RESET = 0xFF,
};

enum NandIrq {
    NAND_IRQ_OP_DONE,
    NAND_IRQ_WR_ER_DONE,
    NAND_IRQS,
};

/*
 * An operation issues its command, waits for the flash and transfers what the flash returns. The bus cycles of a phase
 * run together at its end, after the time they take.
 */
enum NandPhase {
    NAND_PHASE_IDLE,
    NAND_PHASE_ISSUE,
    NAND_PHASE_WAIT,
    NAND_PHASE_TRANSFER,
};

struct QcomNand {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    MemoryBus *bus;
    Clock *hclk;
    QEMUTimer *timer;
    qemu_irq irq[NAND_IRQS];
    qemu_irq address_lines[2];
    qemu_irq data_lines[NAND_DATA_LINES];
    qemu_irq select_line;
    qemu_irq read_line;
    qemu_irq write_line;
    bool is_flash_ready;

    enum NandPhase phase;
    uint32_t operation;
    uint32_t address;
    uint32_t status;
    uint32_t config;
    uint8_t flag_data;
    uint8_t buffer[NAND_BUFFER_SIZE];
};

static uint32_t nand_get_transfer_size(QcomNand *p) {
    return NAND_PAGE_SIZE + ((p->config & NAND_FLASH_CFG_ECC_DISABLED) ? NAND_SPARE_SIZE : NAND_SPARE_SIZE_WITH_ECC);
}

static unsigned nand_get_issue_cycles(QcomNand *p) {
    switch (p->operation) {
        case NAND_FLASH_CMD_OP_CMD_PAGE_READ:
        case NAND_FLASH_CMD_OP_CMD_FLAG_READ:
            return 1 + NAND_PAGE_ADDRESS_CYCLES;
        case NAND_FLASH_CMD_OP_CMD_PAGE_WRITE:
            return 1 + NAND_PAGE_ADDRESS_CYCLES + nand_get_transfer_size(p) + 1;
        case NAND_FLASH_CMD_OP_CMD_BLOCK_ERASE:
            return 1 + NAND_BLOCK_ADDRESS_CYCLES + 1;
        case NAND_FLASH_CMD_OP_CMD_ID_FETCH:
            return 1 + 1;
        case NAND_FLASH_CMD_OP_CMD_STATUS_CHECK:
        case NAND_FLASH_CMD_OP_CMD_FLASH_RESET:
            return 1;
    }
    g_assert_not_reached();
}

static unsigned nand_get_transfer_cycles(QcomNand *p) {
    switch (p->operation) {
        case NAND_FLASH_CMD_OP_CMD_PAGE_READ:
            return nand_get_transfer_size(p);
        case NAND_FLASH_CMD_OP_CMD_FLAG_READ:
        case NAND_FLASH_CMD_OP_CMD_STATUS_CHECK:
            return 1;
        case NAND_FLASH_CMD_OP_CMD_ID_FETCH:
            return 2;
        default:
            return 0;
    }
}

static void nand_start_phase(QcomNand *p, enum NandPhase phase, unsigned bus_cycles) {
    uint32_t wait_states = (p->config & NAND_FLASH_CFG_WAIT_STATE_SEL) >> NAND_FLASH_CFG_WAIT_STATE_SEL_SHIFT;
    uint64_t clocks = bus_cycles * (NAND_ACCESS_BASE_CYCLES + wait_states);

    p->phase = phase;
    timer_mod(p->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + clock_ticks_to_ns(p->hclk, clocks));
}

static void nand_write_command(QcomNand *p, uint8_t command) {
    memory_bus_write(p->bus, NAND_CYCLE_COMMAND, command);
}

static void nand_write_page_address(QcomNand *p, unsigned cycles) {
    uint32_t page = p->address >> NAND_FLASH_ADDR_PAGE_SHIFT;

    for (unsigned i = 0; i < cycles; i++)
        memory_bus_write(p->bus, NAND_CYCLE_ADDRESS, extract32(page, i * 8, 8));
}

static void nand_write_byte_address(QcomNand *p, uint8_t column) {
    memory_bus_write(p->bus, NAND_CYCLE_ADDRESS, column);
    nand_write_page_address(p, NAND_PAGE_ADDRESS_CYCLES - 1);
}

/* The model has no ECC: zeros in place of the code tell a programmed page of FF data from an erased one. */
static uint8_t nand_get_programmed_byte(QcomNand *p, uint32_t offset) {
    bool is_ecc_code = !(p->config & NAND_FLASH_CFG_ECC_DISABLED) && offset >= NAND_PAGE_SIZE &&
        offset != NAND_PAGE_SIZE + NAND_SPARE_FLAG_OFFSET;

    return is_ecc_code ? 0x00 : p->buffer[offset];
}

static void nand_issue(QcomNand *p) {
    switch (p->operation) {
        case NAND_FLASH_CMD_OP_CMD_PAGE_READ:
            nand_write_command(p, NAND_COMMAND_READ);
            nand_write_byte_address(p, 0);
            break;
        case NAND_FLASH_CMD_OP_CMD_FLAG_READ:
            nand_write_command(p, NAND_COMMAND_READ_SPARE);
            nand_write_byte_address(p, p->address);
            break;
        case NAND_FLASH_CMD_OP_CMD_PAGE_WRITE:
            nand_write_command(p, NAND_COMMAND_PROGRAM);
            nand_write_byte_address(p, 0);
            for (uint32_t i = 0; i < nand_get_transfer_size(p); i++)
                memory_bus_write(p->bus, NAND_CYCLE_DATA, nand_get_programmed_byte(p, i));
            nand_write_command(p, NAND_COMMAND_PROGRAM_CONFIRM);
            break;
        case NAND_FLASH_CMD_OP_CMD_BLOCK_ERASE:
            nand_write_command(p, NAND_COMMAND_ERASE);
            nand_write_page_address(p, NAND_BLOCK_ADDRESS_CYCLES);
            nand_write_command(p, NAND_COMMAND_ERASE_CONFIRM);
            break;
        case NAND_FLASH_CMD_OP_CMD_ID_FETCH:
            nand_write_command(p, NAND_COMMAND_READ_ID);
            memory_bus_write(p->bus, NAND_CYCLE_ADDRESS, 0x00);
            break;
        case NAND_FLASH_CMD_OP_CMD_STATUS_CHECK:
            nand_write_command(p, NAND_COMMAND_READ_STATUS);
            break;
        case NAND_FLASH_CMD_OP_CMD_FLASH_RESET:
            nand_write_command(p, NAND_COMMAND_RESET);
            break;
    }
}

static void nand_read_page(QcomNand *p) {
    uint8_t set_bits = 0xFF;

    for (uint32_t i = 0; i < nand_get_transfer_size(p); i++) {
        p->buffer[i] = memory_bus_read(p->bus, NAND_CYCLE_DATA);
        set_bits &= p->buffer[i];
    }
    /* An erased page has no valid code; boot loaders find the end of an image by this error. */
    if (set_bits == 0xFF && !(p->config & NAND_FLASH_CFG_ECC_DISABLED))
        p->status |= NAND_STATUS_ERROR;
}

static void nand_transfer(QcomNand *p) {
    uint8_t flash_status;

    switch (p->operation) {
        case NAND_FLASH_CMD_OP_CMD_PAGE_READ:
            nand_read_page(p);
            break;
        case NAND_FLASH_CMD_OP_CMD_FLAG_READ:
            p->flag_data = memory_bus_read(p->bus, NAND_CYCLE_DATA);
            break;
        case NAND_FLASH_CMD_OP_CMD_ID_FETCH:
            p->status &= ~(NAND_FLASH_STATUS_MAKER_ID | NAND_FLASH_STATUS_DEVICE_ID);
            p->status |= (memory_bus_read(p->bus, NAND_CYCLE_DATA) & 0xFF) << NAND_FLASH_STATUS_MAKER_ID_SHIFT;
            p->status |= (memory_bus_read(p->bus, NAND_CYCLE_DATA) & 0xFF) << NAND_FLASH_STATUS_DEVICE_ID_SHIFT;
            break;
        case NAND_FLASH_CMD_OP_CMD_STATUS_CHECK:
            flash_status = memory_bus_read(p->bus, NAND_CYCLE_DATA);
            if ((flash_status & NAND_CHIP_STATUS_FAILED) || !(flash_status & NAND_CHIP_STATUS_NOT_PROTECTED))
                p->status |= NAND_STATUS_ERROR;
            break;
    }
}

static void nand_finish(QcomNand *p) {
    p->phase = NAND_PHASE_IDLE;
    p->status &= ~NAND_FLASH_STATUS_BUSY;

    switch (p->operation) {
        case NAND_FLASH_CMD_OP_CMD_PAGE_WRITE:
        case NAND_FLASH_CMD_OP_CMD_BLOCK_ERASE:
        case NAND_FLASH_CMD_OP_CMD_FLASH_RESET:
            qemu_irq_pulse(p->irq[NAND_IRQ_WR_ER_DONE]);
            break;
    }
    /* The receiver may start the next operation from here. */
    qemu_irq_pulse(p->irq[NAND_IRQ_OP_DONE]);
}

static void nand_continue_if_ready(QcomNand *p) {
    if (p->phase == NAND_PHASE_WAIT && p->is_flash_ready)
        nand_start_phase(p, NAND_PHASE_TRANSFER, nand_get_transfer_cycles(p));
}

static void nand_handle_timer(void *opaque) {
    QcomNand *p = opaque;

    if (p->phase == NAND_PHASE_ISSUE) {
        p->phase = NAND_PHASE_WAIT;
        nand_issue(p);
        nand_continue_if_ready(p);
        return;
    }
    nand_transfer(p);
    nand_finish(p);
}

static void nand_handle_ready(void *opaque, int _n, int level) {
    QcomNand *p = opaque;

    p->is_flash_ready = level;
    nand_continue_if_ready(p);
}

static void nand_handle_data_line(void *_opaque, int _n, int _level) {
}

static void nand_soft_reset(QcomNand *p) {
    timer_del(p->timer);
    p->phase = NAND_PHASE_IDLE;
    p->status = 0;
    p->config = NAND_FLASH_CFG_RESET_VALUE;
}

static void nand_start_operation(QcomNand *p, uint32_t operation) {
    if (operation == NAND_FLASH_CMD_OP_CMD_SOFT_RESET) {
        nand_soft_reset(p);
        return;
    }
    if (p->phase != NAND_PHASE_IDLE) {
        DEBUG_GUEST_ERROR(&p->dbg, "operation %u while operation %u runs\n", operation, p->operation);
        return;
    }
    p->operation = operation;
    p->status &= ~(NAND_FLASH_STATUS_OP_FAILURE | NAND_FLASH_STATUS_UNK3 | NAND_FLASH_STATUS_UNK7);
    p->status |= NAND_FLASH_STATUS_BUSY;
    nand_start_phase(p, NAND_PHASE_ISSUE, nand_get_issue_cycles(p));
}

static uint64_t nand_io_read(void *opaque, hwaddr addr, unsigned size) {
    QcomNand *p = opaque;

    switch (addr) {
        case NAND_BUFFER_BASE ... NAND_BUFFER_BASE + NAND_BUFFER_SIZE - 1:
            return ldn_le_p(p->buffer + addr - NAND_BUFFER_BASE, size);
        case NAND_FLASH_ADDR:
            return p->address;
        case NAND_FLASH_STATUS:
            return p->status;
        case NAND_FLASH_CFG:
            return p->config;
        case NAND_FLAG_DATA:
            return p->flag_data;
        default:
            return 0;
    }
}

static void nand_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned size) {
    QcomNand *p = opaque;

    switch (addr) {
        case NAND_BUFFER_BASE ... NAND_BUFFER_BASE + NAND_BUFFER_SIZE - 1:
            stn_le_p(p->buffer + addr - NAND_BUFFER_BASE, size, value);
            break;
        case NAND_FLASH_CMD:
            nand_start_operation(p, value & NAND_FLASH_CMD_OP_CMD);
            break;
        case NAND_FLASH_ADDR:
            p->address = value;
            break;
        case NAND_FLASH_CFG:
            p->config = value;
            break;
        default:
            break;
    }
}

static const MemoryRegionOps nand_io_ops = {
    .read = nand_io_read,
    .write = nand_io_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void nand_init_bus(QcomNand *p, DeviceState *dev) {
    static const char *const data_lines[NAND_DATA_LINES] = { "D0", "D1", "D2", "D3", "D4", "D5", "D6", "D7" };
    static const char *const address_lines[] = { "ALE", "CLE" };
    const MemoryBusPins pins = {
        .select = "CS_N",
        .write_enable = "WE_N",
        .output_enable = "RE_N",
        .data_lines = data_lines,
        .data_lines_count = NAND_DATA_LINES,
        .address_lines = address_lines,
        .address_lines_count = ARRAY_SIZE(address_lines),
    };

    for (int i = 0; i < NAND_DATA_LINES; i++) {
        qdev_init_gpio_in_named(dev, nand_handle_data_line, data_lines[i], 1);
        qdev_init_gpio_out_named(dev, &p->data_lines[i], data_lines[i], 1);
    }
    for (int i = 0; i < ARRAY_SIZE(address_lines); i++)
        qdev_init_gpio_out_named(dev, &p->address_lines[i], address_lines[i], 1);
    qdev_init_gpio_out_named(dev, &p->select_line, "CS_N", 1);
    qdev_init_gpio_out_named(dev, &p->read_line, "RE_N", 1);
    qdev_init_gpio_out_named(dev, &p->write_line, "WE_N", 1);
    qdev_init_gpio_in_named(dev, nand_handle_ready, "READY", 1);
    p->bus = memory_bus_new(dev, "FLASH", &pins);
}

static void nand_init(Object *obj) {
    QcomNand *p = QCOM_NAND(obj);

    memory_region_init_io(&p->mmio, obj, &nand_io_ops, p, TYPE_QCOM_NAND, NAND_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    for (int i = 0; i < NAND_IRQS; i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq[i]);
    p->hclk = qdev_init_clock_in(DEVICE(obj), "HCLK", NULL, NULL, 0);
    nand_init_bus(p, DEVICE(obj));
}

static void nand_realize(DeviceState *dev, Error **errp) {
    QcomNand *p = QCOM_NAND(dev);

    if (!clock_has_source(p->hclk)) {
        error_setg(errp, "the clock HCLK is not connected");
        return;
    }
    debug_channel_init_device_regs(&p->dbg, dev, &qcom_nand_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    p->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, nand_handle_timer, p);
}

static void nand_reset(DeviceState *dev) {
    QcomNand *p = QCOM_NAND(dev);

    nand_soft_reset(p);
    p->address = 0;
    p->flag_data = 0;
    memset(p->buffer, 0, sizeof(p->buffer));
}

static void nand_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = nand_realize;
    device_class_set_legacy_reset(dc, nand_reset);
}

static const TypeInfo nand_types[] = {
    {
        .name = TYPE_QCOM_NAND,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(QcomNand),
        .instance_init = nand_init,
        .class_init = nand_class_init,
    },
};

DEFINE_TYPES(nand_types)
