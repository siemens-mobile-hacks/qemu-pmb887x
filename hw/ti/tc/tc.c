/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/units.h"
#include "hw/core/irq.h"
#include "hw/core/memory-bus.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/sysbus.h"
#include "system/address-spaces.h"
#include "hw/ti/tipb.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_TI_TC "ti-tc"
OBJECT_DECLARE_SIMPLE_TYPE(TiTc, TI_TC)

#define TC_EMIFS_CS_COUNT           4
#define TC_EMIFS_ADDRESS_LINES      24
#define TC_DATA_LINES               16
#define TC_REGS_COUNT               ((TC_EMIFS_CFG_DYN_WAIT / 4) + 1)

/* SPRS197D Table 3-1: each EMIFS chip select decodes 32 MiB at a 64 MiB step; EMIFF decodes 64 MiB. */
#define TC_EMIFS_WINDOW_STEP    (64 * MiB)
#define TC_EMIFS_WINDOW_SIZE    (32 * MiB)
#define TC_EMIFF_BASE           0x10000000
#define TC_EMIFF_WINDOW_SIZE    (64 * MiB)

/* SPRS197D Table 3-46 */
#define TC_EMIFS_CS_CONFIG_RESET    0x0010FFFB
#define TC_EMIFF_SDRAM_CONFIG_RESET 0x00618800
#define TC_EMIFF_MRS_RESET          0x00000037
#define TC_EMIFF_SDRAM_CONFIG_2_RESET 0x00000003

struct TiTc {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    TiTipbPort tipb;
    Clock *clk;
    MemoryBus *emifs;
    MemoryBus *emiff;
    qemu_irq cs_lines[TC_EMIFS_CS_COUNT];
    qemu_irq flash_address_lines[TC_EMIFS_ADDRESS_LINES];
    qemu_irq flash_data_lines[TC_DATA_LINES];
    qemu_irq flash_oe_line;
    qemu_irq flash_we_line;
    qemu_irq sdram_data_lines[TC_DATA_LINES];
    qemu_irq sdram_we_line;
    bool mpu_boot;

    MemoryRegion cs_windows[TC_EMIFS_CS_COUNT];
    MemoryRegion sdram_window;
    uint32_t regs[TC_REGS_COUNT];
};

/* SPRU673: EMIFS_CONFIG_REG.BM swaps the decode of CS0 and CS3. */
static hwaddr tc_get_cs_base(TiTc *p, int cs) {
    bool is_swapped = p->regs[TC_EMIFS_CONFIG_REG / 4] & TC_EMIFS_CONFIG_REG_BM;

    if (is_swapped && (cs == 0 || cs == TC_EMIFS_CS_COUNT - 1))
        cs = TC_EMIFS_CS_COUNT - 1 - cs;
    return cs * TC_EMIFS_WINDOW_STEP;
}

/* SPRU673 Table 14: FL keeps the address of the second 16-bit access of a 32-bit write. */
static void tc_update_write_steps(TiTc *p) {
    for (int i = 0; i < TC_EMIFS_CS_COUNT; i++)
        memory_bus_set_write_address_fixed(p->emifs, i, p->regs[TC_EMIFS_CS_CONFIG0 / 4 + i] & TC_EMIFS_CS_CONFIG_FL);
}

static void tc_update_windows(TiTc *p) {
    memory_region_transaction_begin();
    for (int i = 0; i < TC_EMIFS_CS_COUNT; i++) {
        if (memory_region_is_mapped(&p->cs_windows[i]))
            memory_region_set_address(&p->cs_windows[i], tc_get_cs_base(p, i));
    }
    memory_region_transaction_commit();
}

static void tc_map_window(
    TiTc *p,
    MemoryRegion *alias,
    const char *name,
    const MemoryBusWindow *window,
    hwaddr base,
    uint64_t size
) {
    memory_region_transaction_begin();
    if (memory_region_is_mapped(alias)) {
        memory_region_del_subregion(get_system_memory(), alias);
        object_unparent(OBJECT(alias));
    }
    if (window->region) {
        memory_region_init_alias(alias, OBJECT(p), name, window->region, window->offset, MIN(window->size, size));
        memory_region_add_subregion(get_system_memory(), base, alias);
    }
    memory_region_transaction_commit();
}

static void tc_set_emifs_window(DeviceState *dev, int cs, const MemoryBusWindow *window) {
    TiTc *p = TI_TC(dev);
    g_autofree char *name = g_strdup_printf("EMIFS_CS%d", cs);

    tc_map_window(p, &p->cs_windows[cs], name, window, tc_get_cs_base(p, cs), TC_EMIFS_WINDOW_SIZE);
}

static void tc_set_emiff_window(DeviceState *dev, int _select, const MemoryBusWindow *window) {
    TiTc *p = TI_TC(dev);

    tc_map_window(p, &p->sdram_window, "EMIFF", window, TC_EMIFF_BASE, TC_EMIFF_WINDOW_SIZE);
}

static uint64_t tc_io_read(void *opaque, hwaddr addr, unsigned _size) {
    TiTc *p = opaque;

    switch (addr) {
        case TC_IMIF_PRIO ... TC_ENDIANISM:
        case TC_EMIFF_SDRAM_CONFIG_2:
        case TC_EMIFS_CFG_DYN_WAIT:
            return p->regs[addr / 4];
        default:
            return 0;
    }
}

static void tc_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    TiTc *p = opaque;

    switch (addr) {
        case TC_EMIFS_CONFIG_REG:
            p->regs[addr / 4] = value;
            tc_update_windows(p);
            break;
        case TC_EMIFS_CS_CONFIG0 ... TC_EMIFS_CS_CONFIG3:
            p->regs[addr / 4] = value;
            tc_update_write_steps(p);
            break;
        case TC_IMIF_PRIO ... TC_EMIFF_PRIO:
        case TC_EMIFF_SDRAM_CONFIG ... TC_ENDIANISM:
        case TC_EMIFF_SDRAM_CONFIG_2:
        case TC_EMIFS_CFG_DYN_WAIT:
            p->regs[addr / 4] = value;
            break;
        default:
            break;
    }
}

static const MemoryRegionOps tc_io_ops = {
    .read = tc_io_read,
    .write = tc_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void tc_handle_mpu_boot(void *opaque, int _n, int level) {
    TiTc *p = opaque;
    p->mpu_boot = level;
}

static void tc_handle_data_line(void *_opaque, int _n, int _level) {
}

static void tc_init_data_lines(DeviceState *dev, qemu_irq *lines, const char *const *names) {
    for (int i = 0; i < TC_DATA_LINES; i++) {
        qdev_init_gpio_in_named(dev, tc_handle_data_line, names[i], 1);
        qdev_init_gpio_out_named(dev, &lines[i], names[i], 1);
    }
}

static void tc_init_emifs(TiTc *p) {
    static const char *const select_lines[TC_EMIFS_CS_COUNT] = { "FLASH_CS0", "FLASH_CS1", "FLASH_CS2", "FLASH_CS3" };
    static const char *const data_lines[TC_DATA_LINES] = {
        "FLASH_D0", "FLASH_D1", "FLASH_D2", "FLASH_D3", "FLASH_D4", "FLASH_D5", "FLASH_D6", "FLASH_D7",
        "FLASH_D8", "FLASH_D9", "FLASH_D10", "FLASH_D11", "FLASH_D12", "FLASH_D13", "FLASH_D14", "FLASH_D15",
    };
    static const char *const address_lines[TC_EMIFS_ADDRESS_LINES] = {
        "FLASH_A1", "FLASH_A2", "FLASH_A3", "FLASH_A4", "FLASH_A5", "FLASH_A6", "FLASH_A7", "FLASH_A8",
        "FLASH_A9", "FLASH_A10", "FLASH_A11", "FLASH_A12", "FLASH_A13", "FLASH_A14", "FLASH_A15", "FLASH_A16",
        "FLASH_A17", "FLASH_A18", "FLASH_A19", "FLASH_A20", "FLASH_A21", "FLASH_A22", "FLASH_A23", "FLASH_A24",
    };
    const MemoryBusPins pins = {
        .write_enable = "FLASH_WE",
        .output_enable = "FLASH_OE",
        .data_lines = data_lines,
        .data_lines_count = TC_DATA_LINES,
        .address_lines = address_lines,
        .address_lines_count = TC_EMIFS_ADDRESS_LINES,
    };
    DeviceState *dev = DEVICE(p);

    for (int i = 0; i < TC_EMIFS_CS_COUNT; i++)
        qdev_init_gpio_out_named(dev, &p->cs_lines[i], select_lines[i], 1);
    for (int i = 0; i < TC_EMIFS_ADDRESS_LINES; i++)
        qdev_init_gpio_out_named(dev, &p->flash_address_lines[i], address_lines[i], 1);
    tc_init_data_lines(dev, p->flash_data_lines, data_lines);
    qdev_init_gpio_out_named(dev, &p->flash_oe_line, "FLASH_OE", 1);
    qdev_init_gpio_out_named(dev, &p->flash_we_line, "FLASH_WE", 1);
    p->emifs = memory_bus_new(dev, "EMIFS", &pins);
    memory_bus_set_select_lines(p->emifs, select_lines, TC_EMIFS_CS_COUNT, tc_set_emifs_window);
}

/* SPRS197D Table 2-4: the EMIFF has no chip select pin and no modelled address lines (they carry rows and columns). */
static void tc_init_emiff(TiTc *p) {
    static const char *const data_lines[TC_DATA_LINES] = {
        "SDRAM_D0", "SDRAM_D1", "SDRAM_D2", "SDRAM_D3", "SDRAM_D4", "SDRAM_D5", "SDRAM_D6", "SDRAM_D7",
        "SDRAM_D8", "SDRAM_D9", "SDRAM_D10", "SDRAM_D11", "SDRAM_D12", "SDRAM_D13", "SDRAM_D14", "SDRAM_D15",
    };
    const MemoryBusPins pins = {
        .write_enable = "SDRAM_WE",
        .data_lines = data_lines,
        .data_lines_count = TC_DATA_LINES,
    };
    DeviceState *dev = DEVICE(p);

    tc_init_data_lines(dev, p->sdram_data_lines, data_lines);
    qdev_init_gpio_out_named(dev, &p->sdram_we_line, "SDRAM_WE", 1);
    p->emiff = memory_bus_new(dev, "EMIFF", &pins);
    memory_bus_map_device(p->emiff, tc_set_emiff_window);
}

static void tc_init(Object *obj) {
    TiTc *p = TI_TC(obj);
    DeviceState *dev = DEVICE(obj);

    memory_region_init_io(&p->mmio, obj, &tc_io_ops, p, TYPE_TI_TC, TC_IO_SIZE);
    ti_tipb_port_init(&p->tipb, &p->mmio, &p->dbg);
    ti_tipb_port_add_clock(&p->tipb, DEVICE(obj), "TIPB_CK");
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    p->clk = qdev_init_clock_in(dev, "clk", NULL, NULL, 0);
    tc_init_emifs(p);
    tc_init_emiff(p);
    qdev_init_gpio_in_named(dev, tc_handle_mpu_boot, "MPU_BOOT", 1);
}

static void tc_realize(DeviceState *dev, Error **_errp) {
    TiTc *p = TI_TC(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &ti_tc_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    ti_tipb_port_realize(&p->tipb);
}

/* SPRS197D Table 3-46: EMIFS_CONFIG_REG samples FLASH.RDY into FR and MPU_BOOT into BM; FLASH.RDY reads ready. */
static void tc_reset_hold(Object *obj, ResetType _type) {
    TiTc *p = TI_TC(obj);

    memset(p->regs, 0, sizeof(p->regs));
    p->regs[TC_EMIFS_CONFIG_REG / 4] = TC_EMIFS_CONFIG_REG_FR | (p->mpu_boot ? TC_EMIFS_CONFIG_REG_BM : 0);
    for (int i = 0; i < TC_EMIFS_CS_COUNT; i++)
        p->regs[TC_EMIFS_CS_CONFIG0 / 4 + i] = TC_EMIFS_CS_CONFIG_RESET;
    p->regs[TC_EMIFF_SDRAM_CONFIG / 4] = TC_EMIFF_SDRAM_CONFIG_RESET;
    p->regs[TC_EMIFF_MRS / 4] = TC_EMIFF_MRS_RESET;
    p->regs[TC_EMIFF_SDRAM_CONFIG_2 / 4] = TC_EMIFF_SDRAM_CONFIG_2_RESET;
    tc_update_windows(p);
    tc_update_write_steps(p);
}

static void tc_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = tc_realize;
    RESETTABLE_CLASS(klass)->phases.hold = tc_reset_hold;
}

static const TypeInfo tc_types[] = {
    {
        .name = TYPE_TI_TC,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiTc),
        .instance_init = tc_init,
        .class_init = tc_class_init,
    },
};

DEFINE_TYPES(tc_types)
