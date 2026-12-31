/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"
#include "hw/core/memory-bus.h"
#include "hw/core/sysbus.h"
#include "hw/core/hw-error.h"
#include "system/address-spaces.h"
#include "system/memory.h"
#include "hw/core/qdev-properties.h"

#include "regs.h"
#include "hw/ifx/mod.h"

#define TYPE_IFX_EBU    "ifx-ebu"
OBJECT_DECLARE_SIMPLE_TYPE(IfxEbu, IFX_EBU)

#define EBU_ID_BASE 0x0014C000
#define EBU_SELF_REFRESH_STATUS (EBU_SDRMREF_SELFRENST | EBU_SDRMREF_SELFREXST)
#define EBU_SELF_REFRESH_EXIT_NS 150
#define EBU_CS_COUNT 4
#define EBU_CS_MAX_SIZE (1 << 27)
#define EBU_ADDRESS_LINES 25
#define EBU_DATA_LINES 16

typedef struct IfxEbuRegions IfxEbuRegions;
typedef struct IfxEbuUserData IfxEbuUserData;

struct IfxEbuRegions {
    MemoryRegion memory;
    size_t addr;
};

struct IfxEbuUserData {
    IfxEbu *p;
    int cs;
};

struct IfxEbu {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    uint32_t module_id;
    MemoryBus *bus;
    qemu_irq cs_lines[EBU_CS_COUNT];
    qemu_irq address_lines[EBU_ADDRESS_LINES];
    qemu_irq data_lines[EBU_DATA_LINES];
    qemu_irq rd_line;
    qemu_irq wr_line;
    uint64_t window_sizes[EBU_CS_COUNT];
    MemoryRegion chips[EBU_CS_COUNT];
    MemoryRegion memories[EBU_CS_COUNT];
    MemoryRegion unmapped[EBU_CS_COUNT];
    MemoryRegion regions[2 * EBU_CS_COUNT];
    MemoryRegion overlap[EBU_CS_COUNT];
    IfxEbuUserData user_data[EBU_CS_COUNT];
    uint32_t clc;

    uint32_t con;
    uint32_t bfcon;
    uint32_t emuovl;
    uint32_t usercon;
    uint32_t addrsel[8];
    uint32_t buscon[8];
    uint32_t busap[8];
    uint32_t sdrmcon[2];
    uint32_t sdrmref[2];
    uint32_t sdrmod[2];
    int64_t self_refresh_exit_ns;
};

static void ebu_update_overlap(IfxEbu *p, int cs) {
    MemoryRegion *primary = &p->regions[cs];
    MemoryRegion *mirror = &p->regions[cs + 4];
    MemoryRegion *overlap = &p->overlap[cs];
    hwaddr start = MAX(primary->addr, mirror->addr);
    hwaddr end = MIN(primary->addr + memory_region_size(primary), mirror->addr + memory_region_size(mirror));

    if (!primary->enabled || !mirror->enabled || start >= end) {
        memory_region_set_enabled(overlap, false);
        return;
    }

    memory_region_set_alias_offset(overlap, primary->alias_offset + (start - primary->addr));
    memory_region_set_size(overlap, end - start);
    memory_region_set_address(overlap, start);
    memory_region_set_enabled(overlap, true);
}

static void ebu_update_write_protection(IfxEbu *p, int cs) {
    int chip = cs % EBU_CS_COUNT;
    if (!p->window_sizes[chip])
        return;

    MemoryRegion *primary = &p->regions[chip];
    MemoryRegion *mirror = &p->regions[chip + 4];
    memory_region_set_discard_writes(&p->regions[cs], (p->buscon[cs] & EBU_BUSCON_WRITE) != 0);
    memory_region_set_discard_writes(&p->overlap[chip], primary->discard_writes && mirror->discard_writes);
}

static void ebu_update_window(IfxEbu *p, int cs) {
    MemoryRegion *region = &p->regions[cs];

    uint32_t base = (p->addrsel[cs] & EBU_ADDRSEL_BASE) >> EBU_ADDRSEL_BASE_SHIFT;
    uint32_t mask = (p->addrsel[cs] & EBU_ADDRSEL_MASK) >> EBU_ADDRSEL_MASK_SHIFT;

    bool is_enabled = (p->addrsel[cs] & EBU_ADDRSEL_REGENAB) != 0;
    uint32_t addr = base << 12;
    uint32_t size = (1 << (27 - mask));
    uint64_t window_size = p->window_sizes[cs % EBU_CS_COUNT];
    hwaddr offset = window_size ? addr & (window_size - 1) : 0;

    if (memory_region_size(region) == size && region->addr == addr && region->enabled == is_enabled &&
            region->alias_offset == offset)
        return;

    if (is_enabled || region->enabled) {
        const char *action = !is_enabled ? "disable" : region->enabled ? "update" : "enable";
        const char *access = region->discard_writes ? "RO" : "RW";
        DEBUG_LOG(&p->dbg, "CS%d %s region %08X-%08X [%s] [%dM]\n", cs, action, addr, addr + size - 1, access, size / 1024 / 1024);
    }

    memory_region_transaction_begin();
    memory_region_set_enabled(region, is_enabled);
    memory_region_set_size(region, size);
    memory_region_set_address(region, addr);
    memory_region_set_alias_offset(region, offset);
    if (window_size)
        ebu_update_overlap(p, cs % EBU_CS_COUNT);
    memory_region_transaction_commit();
}

static void ebu_write_sdrmref0(IfxEbu *p, uint32_t value) {
    uint32_t status = p->sdrmref[0] & EBU_SELF_REFRESH_STATUS;
    if (value & EBU_SDRMREF_SELFREN) {
        p->self_refresh_exit_ns = 0;
        status = EBU_SDRMREF_SELFRENST;
    } else if ((value & EBU_SDRMREF_SELFREX) && !p->self_refresh_exit_ns && status != EBU_SDRMREF_SELFREXST) {
        p->self_refresh_exit_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + EBU_SELF_REFRESH_EXIT_NS;
    }
    p->sdrmref[0] = (value & ~EBU_SELF_REFRESH_STATUS) | status;
}

static uint64_t ebu_io_read(void *opaque, hwaddr haddr, unsigned _size) {
    IfxEbu *p = opaque;

    uint64_t value = 0;
    switch (haddr) {
        case EBU_CLC:
            value = p->clc;
            break;

        case EBU_ID:
            value = p->module_id;
            break;

        case EBU_CON:
            value = p->con;
            break;

        case EBU_BFCON:
            value = p->bfcon;
            break;

        case EBU_EMUOVL:
            value = p->emuovl;
            break;

        case EBU_USERCON:
            value = p->usercon;
            break;

        case EBU_EMUAS:
            value = p->addrsel[7];
            break;

        case EBU_EMUBC:
            value = p->buscon[7];
            break;

        case EBU_EMUBAP:
            value = p->busap[7];
            break;

        case EBU_ADDRSEL0:
        case EBU_ADDRSEL1:
        case EBU_ADDRSEL2:
        case EBU_ADDRSEL3:
        case EBU_ADDRSEL4:
        case EBU_ADDRSEL5:
        case EBU_ADDRSEL6:
            value = p->addrsel[(haddr - EBU_ADDRSEL0) / 8];
            break;

        case EBU_BUSCON0:
        case EBU_BUSCON1:
        case EBU_BUSCON2:
        case EBU_BUSCON3:
        case EBU_BUSCON4:
        case EBU_BUSCON5:
        case EBU_BUSCON6:
            value = p->buscon[(haddr - EBU_BUSCON0) / 8];
            break;

        case EBU_BUSAP0:
        case EBU_BUSAP1:
        case EBU_BUSAP2:
        case EBU_BUSAP3:
        case EBU_BUSAP4:
        case EBU_BUSAP5:
        case EBU_BUSAP6:
            value = p->busap[(haddr - EBU_BUSAP0) / 8];
            break;

        case EBU_SDRMCON0:
        case EBU_SDRMCON1:
            value = p->sdrmcon[(haddr - EBU_SDRMCON0) / 8];
            break;

        case EBU_SDRMREF0:
            if (p->self_refresh_exit_ns && qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) >= p->self_refresh_exit_ns) {
                p->self_refresh_exit_ns = 0;
                p->sdrmref[0] = (p->sdrmref[0] & ~EBU_SELF_REFRESH_STATUS) | EBU_SDRMREF_SELFREXST;
            }
            value = p->sdrmref[0];
            break;

        case EBU_SDRMREF1:
            value = p->sdrmref[1];
            break;

        case EBU_SDRSTAT0:
        case EBU_SDRSTAT1:
            value = EBU_SDRSTAT_UNK8;
            break;

        case EBU_SDRMOD0:
        case EBU_SDRMOD1:
            value = p->sdrmod[(haddr - EBU_SDRMOD0) / 8];
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
            break;
    }

    return value;
}

static void ebu_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned _size) {
    IfxEbu *p = opaque;

    switch (haddr) {
        case EBU_CLC:
            p->clc = value & MOD_CLC_DISR;
            break;

        case EBU_CON:
            p->con = value;
            break;

        case EBU_BFCON:
            p->bfcon = value;
            break;

        case EBU_EMUOVL:
            p->emuovl = value;
            break;

        case EBU_USERCON:
            p->usercon = value;
            break;

        case EBU_EMUAS:
            p->addrsel[7] = value;
            ebu_update_window(p, 7);
            break;

        case EBU_EMUBC:
            p->buscon[7] = value;
            ebu_update_write_protection(p, 7);
            break;

        case EBU_EMUBAP:
            p->busap[7] = value;
            break;

        case EBU_ADDRSEL0:
        case EBU_ADDRSEL1:
        case EBU_ADDRSEL2:
        case EBU_ADDRSEL3:
        case EBU_ADDRSEL4:
        case EBU_ADDRSEL5:
        case EBU_ADDRSEL6:
            p->addrsel[(haddr - EBU_ADDRSEL0) / 8] = value;
            ebu_update_window(p, (haddr - EBU_ADDRSEL0) / 8);
            break;

        case EBU_BUSCON0:
        case EBU_BUSCON1:
        case EBU_BUSCON2:
        case EBU_BUSCON3:
        case EBU_BUSCON4:
        case EBU_BUSCON5:
        case EBU_BUSCON6:
            p->buscon[(haddr - EBU_BUSCON0) / 8] = value;
            ebu_update_write_protection(p, (haddr - EBU_BUSCON0) / 8);
            break;

        case EBU_BUSAP0:
        case EBU_BUSAP1:
        case EBU_BUSAP2:
        case EBU_BUSAP3:
        case EBU_BUSAP4:
        case EBU_BUSAP5:
        case EBU_BUSAP6:
            p->busap[(haddr - EBU_BUSAP0) / 8] = value;
            break;

        case EBU_SDRMCON0:
        case EBU_SDRMCON1:
            p->sdrmcon[(haddr - EBU_SDRMCON0) / 8] = value;
            break;

        case EBU_SDRMREF0:
            ebu_write_sdrmref0(p, value);
            break;

        case EBU_SDRMREF1:
            p->sdrmref[1] = value & ~EBU_SELF_REFRESH_STATUS;
            break;

        case EBU_SDRMOD0:
        case EBU_SDRMOD1:
            p->sdrmod[(haddr - EBU_SDRMOD0) / 8] = value;
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08"PRIX64"\n", haddr, value);
            break;
    }
}

static const MemoryRegionOps io_ops = {
    .read           = ebu_io_read,
    .write          = ebu_io_write,
    .endianness     = DEVICE_NATIVE_ENDIAN,
    .valid          = {
        .min_access_size    = 1,
        .max_access_size    = 4
    }
};

static uint64_t ebu_unmapped_io_read(void *opaque, hwaddr haddr, unsigned size) {
    IfxEbuUserData *user_data = opaque;

    DEBUG_LOG(&user_data->p->dbg, "read[%d] undefined memory at CS%d + %08"PRIX64"\n", size, user_data->cs, haddr);

    switch (size) {
        case 1:     return 0xFF;
        case 2:     return 0xFFFF;
        case 3:     return 0xFFFFFF;
        default:    return 0xFFFFFFFF;
    }
    return 0xFFFFFFFF;
}

static void ebu_unmapped_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    IfxEbuUserData *user_data = opaque;
    DEBUG_LOG(&user_data->p->dbg, "write[%d] undefined memory at CS%d + %08"PRIX64"\n", size, user_data->cs, haddr);
}

static const MemoryRegionOps unmapped_io_ops = {
    .read           = ebu_unmapped_io_read,
    .write          = ebu_unmapped_io_write,
    .endianness     = DEVICE_NATIVE_ENDIAN,
    .valid          = {
        .min_access_size    = 1,
        .max_access_size    = 4
    }
};

static void ebu_set_window(DeviceState *dev, int cs, const MemoryBusWindow *window) {
    IfxEbu *p = IFX_EBU(dev);
    MemoryRegion *memory = &p->memories[cs];

    memory_region_transaction_begin();
    if (p->window_sizes[cs]) {
        memory_region_del_subregion(&p->chips[cs], memory);
        object_unparent(OBJECT(memory));
    }
    if (window->region) {
        g_autofree char *name = g_strdup_printf("EBU_CS%d_memory", cs);
        memory_region_init_alias(memory, OBJECT(dev), name, window->region, window->offset, window->size);
        memory_region_add_subregion(&p->chips[cs], 0, memory);
    }
    p->window_sizes[cs] = window->size;
    memory_region_set_size(&p->chips[cs], window->size ? window->size : EBU_CS_MAX_SIZE);

    /* Each chip select also answers in its mirror window CS + 4. */
    for (int i = cs; i < ARRAY_SIZE(p->regions); i += EBU_CS_COUNT) {
        ebu_update_write_protection(p, i);
        ebu_update_window(p, i);
    }
    ebu_update_overlap(p, cs);
    memory_region_transaction_commit();
}

static void ebu_handle_data_line(void *_opaque, int _n, int _level) {
}

static void ebu_init_bus(IfxEbu *p) {
    static const char *const select_lines[EBU_CS_COUNT] = { "CS0", "CS1", "CS2", "CS3" };
    static const char *const data_lines[EBU_DATA_LINES] = {
        "AD0", "AD1", "AD2", "AD3", "AD4", "AD5", "AD6", "AD7",
        "AD8", "AD9", "AD10", "AD11", "AD12", "AD13", "AD14", "AD15",
    };
    static const char *const address_lines[EBU_ADDRESS_LINES] = {
        "A0", "A1", "A2", "A3", "A4", "A5", "A6", "A7",
        "A8", "A9", "A10", "A11", "A12", "A13", "A14", "A15",
        "A16", "A17", "A18", "A19", "A20", "A21", "A22", "A23",
        "A24",
    };
    const MemoryBusPins pins = {
        .write_enable = "WR",
        .output_enable = "RD",
        .data_lines = data_lines,
        .data_lines_count = EBU_DATA_LINES,
        .address_lines = address_lines,
        .address_lines_count = EBU_ADDRESS_LINES,
    };
    DeviceState *dev = DEVICE(p);

    for (int i = 0; i < EBU_CS_COUNT; i++)
        qdev_init_gpio_out_named(dev, &p->cs_lines[i], select_lines[i], 1);
    for (int i = 0; i < EBU_ADDRESS_LINES; i++)
        qdev_init_gpio_out_named(dev, &p->address_lines[i], address_lines[i], 1);
    for (int i = 0; i < EBU_DATA_LINES; i++) {
        qdev_init_gpio_in_named(dev, ebu_handle_data_line, data_lines[i], 1);
        qdev_init_gpio_out_named(dev, &p->data_lines[i], data_lines[i], 1);
    }
    qdev_init_gpio_out_named(dev, &p->rd_line, "RD", 1);
    qdev_init_gpio_out_named(dev, &p->wr_line, "WR", 1);
    p->bus = memory_bus_new(dev, "EBU", &pins);
    memory_bus_set_select_lines(p->bus, select_lines, EBU_CS_COUNT, ebu_set_window);
}

static void ebu_init_regions(IfxEbu *p) {
    Object *obj = OBJECT(p);

    for (int i = 0; i < EBU_CS_COUNT; i++) {
        g_autofree char *chip_name = g_strdup_printf("EBU_CS%d_chip", i);
        g_autofree char *unmapped_name = g_strdup_printf("EBU_CS%d_unmapped", i);
        g_autofree char *overlap_name = g_strdup_printf("EBU_CS%d_overlap", i);

        p->user_data[i].p = p;
        p->user_data[i].cs = i;
        memory_region_init(&p->chips[i], obj, chip_name, EBU_CS_MAX_SIZE);
        memory_region_init_io(&p->unmapped[i], obj, &unmapped_io_ops, &p->user_data[i], unmapped_name, EBU_CS_MAX_SIZE);
        memory_region_add_subregion_overlap(&p->chips[i], 0, &p->unmapped[i], -1);
        memory_region_init_alias(&p->overlap[i], obj, overlap_name, &p->chips[i], 0, 0);
        memory_region_set_enabled(&p->overlap[i], false);
    }
    for (int i = 0; i < ARRAY_SIZE(p->regions); i++) {
        g_autofree char *name = g_strdup_printf("EBU_CS%d", i);

        memory_region_init_alias(&p->regions[i], obj, name, &p->chips[i % EBU_CS_COUNT], 0, EBU_CS_MAX_SIZE);
        memory_region_set_enabled(&p->regions[i], false);
    }
}

static void ebu_init(Object *obj) {
    struct IfxEbu *p = IFX_EBU(obj);
    qdev_init_clock_in(DEVICE(obj), "clk", NULL, NULL, 0);
    memory_region_init_io(&p->mmio, obj, &io_ops, p, "ifx-ebu", EBU_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    ebu_init_regions(p);
    ebu_init_bus(p);
}

static void ebu_reset(DeviceState *dev) {
    IfxEbu *p = IFX_EBU(dev);

    p->clc = 0;

    p->con = 0;
    p->bfcon = 0;
    p->emuovl = 0;
    p->usercon = 0;
    memset(p->addrsel, 0, sizeof(p->addrsel));
    memset(p->buscon, 0, sizeof(p->buscon));
    memset(p->busap, 0, sizeof(p->busap));
    memset(p->sdrmcon, 0, sizeof(p->sdrmcon));
    p->self_refresh_exit_ns = 0;
    memset(p->sdrmref, 0, sizeof(p->sdrmref));
    memset(p->sdrmod, 0, sizeof(p->sdrmod));

    for (int i = 0; i < EBU_CS_COUNT; i++)
        qemu_irq_raise(p->cs_lines[i]);
    qemu_irq_raise(p->rd_line);
    qemu_irq_raise(p->wr_line);

    memory_region_transaction_begin();
    for (int cs = 0; cs < ARRAY_SIZE(p->regions); cs++) {
        ebu_update_write_protection(p, cs);
        ebu_update_window(p, cs);
    }
    memory_region_transaction_commit();
}

static void ebu_realize(DeviceState *dev, Error **_errp) {
    IfxEbu *p = IFX_EBU(dev);
    g_assert((p->module_id & ~MOD_ID_REV) == EBU_ID_BASE);
    ifx_mod_debug_init(&p->dbg, dev, &p->mmio, &ifx_ebu_debug_regs);

    for (int i = 0; i < ARRAY_SIZE(p->regions); i++) {
        int priority = 1000 + (7 - i) * 2;

        memory_region_add_subregion_overlap(get_system_memory(), 0, &p->regions[i], priority);
        if (i < EBU_CS_COUNT)
            memory_region_add_subregion_overlap(get_system_memory(), 0, &p->overlap[i], priority + 1);
    }
}

static const Property ebu_properties[] = {
    DEFINE_PROP_UINT32("module-id", IfxEbu, module_id, EBU_ID_BASE),
};

static void ebu_class_init(ObjectClass *klass, const void *data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    device_class_set_props(dc, ebu_properties);
    device_class_set_legacy_reset(dc, ebu_reset);
    dc->realize = ebu_realize;
}

static const TypeInfo ebu_info = {
    .name           = TYPE_IFX_EBU,
    .parent         = TYPE_SYS_BUS_DEVICE,
    .instance_size  = sizeof(IfxEbu),
    .instance_init  = ebu_init,
    .class_init     = ebu_class_init,
};

static void ebu_register_types(void) {
    type_register_static(&ebu_info);
}
type_init(ebu_register_types)
