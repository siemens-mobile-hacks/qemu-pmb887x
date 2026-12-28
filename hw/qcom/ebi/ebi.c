/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/sysbus.h"
#include "hw/ssi/ssi-port.h"
#include "qemu/units.h"
#include "system/cpu-timers.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_QCOM_EBI "qcom-ebi"
OBJECT_DECLARE_SIMPLE_TYPE(QcomEbi, QCOM_EBI)

#define EBI_CHIP_SELECTS 4
#define EBI_PAUSE_EXTRA_PERIODS 4

#define EBI_LCD_WINDOW_BASE 0x20000000
#define EBI_LCD_WINDOW_SIZE (2 * MiB)
#define EBI_LCD_WINDOW_A20 (1 << 20)
#define EBI_LCD_DATA_LINES 16

typedef struct EbiChipSelect EbiChipSelect;

struct EbiChipSelect {
    uint32_t cfg0;
    uint32_t cfg1;
};

struct QcomEbi {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    MemoryRegion lcd_window;
    DebugChannel dbg;
    Clock *hclk;

    SSIBus *lcd_bus;
    qemu_irq lcd_select_line;
    qemu_irq address_line;
    qemu_irq read_line;
    qemu_irq write_line;
    qemu_irq data_lines[EBI_LCD_DATA_LINES];

    uint32_t pause_prescaler;
    uint32_t ebi1_cfg;
    uint32_t ebi1_mpmc_stdy_sel;
    uint32_t ebi1_psram_cre;
    EbiChipSelect ebi1_cs[EBI_CHIP_SELECTS];
    uint32_t ebi1_mem_ctlr_sel;
    uint32_t ebi2_cfg;
    EbiChipSelect ebi2_mem[EBI_CHIP_SELECTS];
    EbiChipSelect lcd;
    uint32_t mdsp_ext_mem;
};

static void ebi_pause_cpu(QcomEbi *p, uint32_t pause_timer) {
    uint64_t periods = ((pause_timer & EBI_PAUSE_TIMER_PERIODS) >> EBI_PAUSE_TIMER_PERIODS_SHIFT) +
        EBI_PAUSE_EXTRA_PERIODS;
    uint64_t hclk_per_period = (uint64_t) p->pause_prescaler + 1;

    cpu_clock_owner_stall(clock_ticks_to_ns(p->hclk, periods * hclk_per_period));
}

static uint64_t ebi_io_read(void *opaque, hwaddr addr, unsigned _size) {
    QcomEbi *p = opaque;

    switch (addr) {
        case EBI_PAUSE_PRESCALER:
            return p->pause_prescaler;
        case EBI_EBI1_CFG:
            return p->ebi1_cfg;
        case EBI_EBI1_MPMC_STDY_SEL:
            return p->ebi1_mpmc_stdy_sel;
        case EBI_EBI1_PSRAM_CRE:
            return p->ebi1_psram_cre;
        case EBI_EBI1_CS_CFG00:
        case EBI_EBI1_CS_CFG01:
        case EBI_EBI1_CS_CFG02:
        case EBI_EBI1_CS_CFG03:
            return p->ebi1_cs[(addr - EBI_EBI1_CS_CFG00) / 8].cfg0;
        case EBI_EBI1_CS_CFG10:
        case EBI_EBI1_CS_CFG11:
        case EBI_EBI1_CS_CFG12:
        case EBI_EBI1_CS_CFG13:
            return p->ebi1_cs[(addr - EBI_EBI1_CS_CFG10) / 8].cfg1;
        case EBI_EBI1_MEM_CTLR_SEL_CMD:
        case EBI_EBI1_MEM_CTLR_SEL_STATUS:
            return p->ebi1_mem_ctlr_sel;
        case EBI_EBI2_CFG:
            return p->ebi2_cfg;
        case EBI_EBI2_MEM_CFG00:
        case EBI_EBI2_MEM_CFG01:
        case EBI_EBI2_MEM_CFG02:
        case EBI_EBI2_MEM_CFG03:
            return p->ebi2_mem[(addr - EBI_EBI2_MEM_CFG00) / 8].cfg0;
        case EBI_EBI2_MEM_CFG10:
        case EBI_EBI2_MEM_CFG11:
        case EBI_EBI2_MEM_CFG12:
        case EBI_EBI2_MEM_CFG13:
            return p->ebi2_mem[(addr - EBI_EBI2_MEM_CFG10) / 8].cfg1;
        case EBI_LCD_CFG0:
            return p->lcd.cfg0;
        case EBI_LCD_CFG1:
            return p->lcd.cfg1;
        case EBI_MDSP_EXT_MEM:
            return p->mdsp_ext_mem;
        default:
            return 0;
    }
}

static void ebi_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    QcomEbi *p = opaque;

    switch (addr) {
        case EBI_PAUSE_PRESCALER:
            p->pause_prescaler = value;
            break;
        case EBI_PAUSE_TIMER:
            ebi_pause_cpu(p, value);
            break;
        case EBI_EBI1_CFG:
            p->ebi1_cfg = value;
            break;
        case EBI_EBI1_MPMC_STDY_SEL:
            p->ebi1_mpmc_stdy_sel = value;
            break;
        case EBI_EBI1_PSRAM_CRE:
            p->ebi1_psram_cre = value;
            break;
        case EBI_EBI1_CS_CFG00:
        case EBI_EBI1_CS_CFG01:
        case EBI_EBI1_CS_CFG02:
        case EBI_EBI1_CS_CFG03:
            p->ebi1_cs[(addr - EBI_EBI1_CS_CFG00) / 8].cfg0 = value;
            break;
        case EBI_EBI1_CS_CFG10:
        case EBI_EBI1_CS_CFG11:
        case EBI_EBI1_CS_CFG12:
        case EBI_EBI1_CS_CFG13:
            p->ebi1_cs[(addr - EBI_EBI1_CS_CFG10) / 8].cfg1 = value;
            break;
        case EBI_EBI1_MEM_CTLR_SEL_CMD:
            p->ebi1_mem_ctlr_sel = value;
            break;
        case EBI_EBI2_CFG:
            p->ebi2_cfg = value;
            break;
        case EBI_EBI2_MEM_CFG00:
        case EBI_EBI2_MEM_CFG01:
        case EBI_EBI2_MEM_CFG02:
        case EBI_EBI2_MEM_CFG03:
            p->ebi2_mem[(addr - EBI_EBI2_MEM_CFG00) / 8].cfg0 = value;
            break;
        case EBI_EBI2_MEM_CFG10:
        case EBI_EBI2_MEM_CFG11:
        case EBI_EBI2_MEM_CFG12:
        case EBI_EBI2_MEM_CFG13:
            p->ebi2_mem[(addr - EBI_EBI2_MEM_CFG10) / 8].cfg1 = value;
            break;
        case EBI_LCD_CFG0:
            p->lcd.cfg0 = value;
            break;
        case EBI_LCD_CFG1:
            p->lcd.cfg1 = value;
            if ((value & EBI_LCD_CFG1_INTERFACE_TYPE) == EBI_LCD_CFG1_INTERFACE_TYPE_MOTOROLA)
                DEBUG_UNIMP(&p->dbg, "Motorola 6800 bus of the LCD\n");
            break;
        case EBI_MDSP_EXT_MEM:
            p->mdsp_ext_mem = value;
            break;
        default:
            break;
    }
}

static const MemoryRegionOps ebi_io_ops = {
    .read = ebi_io_read,
    .write = ebi_io_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

/* The read strobe stays low until the next write, so the panel sees consecutive reads as one. */
static uint16_t ebi_lcd_transfer(QcomEbi *p, hwaddr addr, bool is_read, uint16_t value) {
    qemu_set_irq(p->address_line, (addr & EBI_LCD_WINDOW_A20) != 0);
    qemu_set_irq(p->read_line, !is_read);
    qemu_set_irq(p->lcd_select_line, 0);
    uint16_t reply = ssi_transfer(p->lcd_bus, value);
    qemu_set_irq(p->lcd_select_line, 1);
    return reply;
}

static uint64_t ebi_lcd_read(void *opaque, hwaddr addr, unsigned size) {
    QcomEbi *p = opaque;
    uint32_t value = ebi_lcd_transfer(p, addr, true, 0);

    switch (size) {
        case 1:
            return extract32(value, (addr & 1) * 8, 8);
        case 2:
            return value;
        default:
            return value | ((uint32_t) ebi_lcd_transfer(p, addr, true, 0) << 16);
    }
}

static void ebi_lcd_write(void *opaque, hwaddr addr, uint64_t value, unsigned size) {
    QcomEbi *p = opaque;

    switch (size) {
        case 1:
            ebi_lcd_transfer(p, addr, false, (value & 0xFF) << ((addr & 1) * 8));
            break;
        case 2:
            ebi_lcd_transfer(p, addr, false, value);
            break;
        default:
            ebi_lcd_transfer(p, addr, false, value);
            ebi_lcd_transfer(p, addr, false, value >> 16);
            break;
    }
}

static const MemoryRegionOps ebi_lcd_ops = {
    .read = ebi_lcd_read,
    .write = ebi_lcd_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void ebi_handle_data_line(void *_opaque, int _n, int _level) {
}

static void ebi_init_lcd_bus(QcomEbi *p, DeviceState *dev) {
    static const char *const data_lines[EBI_LCD_DATA_LINES] = {
        "D2_0", "D2_1", "D2_2", "D2_3", "D2_4", "D2_5", "D2_6", "D2_7",
        "D2_8", "D2_9", "D2_10", "D2_11", "D2_12", "D2_13", "D2_14", "D2_15",
    };
    const char *lines[SSI_PARALLEL_PINS] = {
        [SSI_PARALLEL_PIN_WR] = "WE2_N",
        [SSI_PARALLEL_PIN_RD] = "OE2_N",
    };

    for (int i = 0; i < EBI_LCD_DATA_LINES; i++) {
        qdev_init_gpio_in_named(dev, ebi_handle_data_line, data_lines[i], 1);
        qdev_init_gpio_out_named(dev, &p->data_lines[i], data_lines[i], 1);
        lines[SSI_PARALLEL_PIN_D0 + i] = data_lines[i];
    }
    qdev_init_gpio_out_named(dev, &p->address_line, "A2_20", 1);
    qdev_init_gpio_out_named(dev, &p->lcd_select_line, "LCD2_CS_N", 1);
    qdev_init_gpio_out_named(dev, &p->read_line, "OE2_N", 1);
    qdev_init_gpio_out_named(dev, &p->write_line, "WE2_N", 1);
    p->lcd_bus = ssi_create_bus(dev, "LCD");
    pin_group_add_bus(dev, "LCD", &ssi_parallel_pin_protocol, lines, BUS(p->lcd_bus));
}

static void ebi_init(Object *obj) {
    QcomEbi *p = QCOM_EBI(obj);

    memory_region_init_io(&p->mmio, obj, &ebi_io_ops, p, TYPE_QCOM_EBI, EBI_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    memory_region_init_io(&p->lcd_window, obj, &ebi_lcd_ops, p, "qcom-ebi-lcd", EBI_LCD_WINDOW_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->lcd_window);
    ebi_init_lcd_bus(p, DEVICE(obj));
    p->hclk = qdev_init_clock_in(DEVICE(obj), "HCLK", NULL, NULL, 0);
}

static void ebi_realize(DeviceState *dev, Error **_errp) {
    QcomEbi *p = QCOM_EBI(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &qcom_ebi_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    debug_channel_attach_mr(&p->dbg, &p->lcd_window, EBI_LCD_WINDOW_BASE);
}

static void ebi_reset(DeviceState *dev) {
    QcomEbi *p = QCOM_EBI(dev);

    p->pause_prescaler = 0;
    p->ebi1_cfg = 0;
    p->ebi1_mpmc_stdy_sel = 0;
    p->ebi1_psram_cre = 0;
    memset(p->ebi1_cs, 0, sizeof(p->ebi1_cs));
    p->ebi1_mem_ctlr_sel = 0;
    p->ebi2_cfg = 0;
    memset(p->ebi2_mem, 0, sizeof(p->ebi2_mem));
    p->lcd = (EbiChipSelect) { 0 };
    p->mdsp_ext_mem = 0;
    qemu_irq_raise(p->lcd_select_line);
    qemu_irq_raise(p->read_line);
    qemu_irq_raise(p->write_line);
}

static void ebi_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = ebi_realize;
    device_class_set_legacy_reset(dc, ebi_reset);
}

static const TypeInfo ebi_types[] = {
    {
        .name = TYPE_QCOM_EBI,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(QcomEbi),
        .instance_init = ebi_init,
        .class_init = ebi_class_init,
    },
};

DEFINE_TYPES(ebi_types)
