/*
 * External Bus Unit
 * */
#include "qemu/osdep.h"
#include "qemu/timer.h"
#include "hw/core/memory-bus.h"
#include "qapi/error.h"
#include "hw/core/sysbus.h"
#include "hw/core/hw-error.h"
#include "system/address-spaces.h"
#include "system/memory.h"
#include "hw/core/qdev-properties.h"
#include "cpu.h"

#include "hw/arm/pmb887x/gen/cpu_regs.h"
#include "hw/arm/pmb887x/gen/cpu_meta.h"
#include "hw/arm/pmb887x/mod.h"

#define TYPE_PMB887X_EBU    "pmb887x-ebu"
#define PMB887X_EBU(obj)    OBJECT_CHECK(struct pmb887x_ebu_t, (obj), TYPE_PMB887X_EBU)

#define EBU_SELF_REFRESH_STATUS (EBU_SDRMREF_SELFRENST | EBU_SDRMREF_SELFREXST)
#define EBU_SELF_REFRESH_EXIT_NS 150

typedef struct pmb887x_ebu_t pmb887x_ebu_t;
typedef struct pmb887x_ebu_regions_t pmb887x_ebu_regions_t;
typedef struct pmb887x_ebu_user_data_t pmb887x_ebu_user_data_t;

struct pmb887x_ebu_regions_t {
    MemoryRegion memory;
    size_t addr;
};

struct pmb887x_ebu_user_data_t {
    pmb887x_ebu_t *p;
    int cs;
};

struct pmb887x_ebu_t {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    uint32_t revision;
    MemoryBus *bus;
    qemu_irq cs_lines[4];
    MemoryRegion *cs[8];
    MemoryRegion regions[8];
    MemoryRegion writable_overlap[4];
    pmb887x_ebu_user_data_t user_data[8];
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

static void ebu_update_overlap(pmb887x_ebu_t *p, int cs) {
    MemoryRegion *primary = &p->regions[cs];
    MemoryRegion *mirror = &p->regions[cs + 4];
    MemoryRegion *overlap = &p->writable_overlap[cs];
    hwaddr start = MAX(primary->addr, mirror->addr);
    hwaddr end = MIN(primary->addr + memory_region_size(primary), mirror->addr + memory_region_size(mirror));

    if (!primary->enabled || !primary->discard_writes || !mirror->enabled || mirror->discard_writes || start >= end) {
        memory_region_set_enabled(overlap, false);
        return;
    }

    memory_region_set_alias_offset(overlap, primary->alias_offset + (start - primary->addr));
    memory_region_set_size(overlap, end - start);
    memory_region_set_address(overlap, start);
    memory_region_set_enabled(overlap, true);
}

static void ebu_update_state(pmb887x_ebu_t *p) {
    memory_region_transaction_begin();
    for (int i = 0; i < 8; ++i) {
        MemoryRegion *region = &p->regions[i];

        uint32_t base = (p->addrsel[i] & EBU_ADDRSEL_BASE) >> EBU_ADDRSEL_BASE_SHIFT;
        uint32_t mask = (p->addrsel[i] & EBU_ADDRSEL_MASK) >> EBU_ADDRSEL_MASK_SHIFT;

        bool is_enabled = (p->addrsel[i] & EBU_ADDRSEL_REGENAB) != 0;
        bool discard_writes = p->cs[i] && (p->buscon[i] & EBU_BUSCON_WRITE);
        uint32_t addr = base << 12;
        uint32_t size = (1 << (27 - mask));

        bool state_changed = memory_region_size(region) != size || region->addr != addr ||
            region->enabled != is_enabled || region->discard_writes != discard_writes;

        if (state_changed) {
            if (is_enabled && !region->enabled) {
                DEBUG_LOG(&p->dbg, "CS%d enable region %08X-%08X%s [%dM]\n", i, addr, addr + size - 1, discard_writes ? " [RO]" : " [RW]", size / 1024 / 1024);
            } else if (!is_enabled && region->enabled) {
                DEBUG_LOG(&p->dbg, "CS%d disable region %08X-%08X [%dM]\n", i, addr, addr + size - 1, size / 1024 / 1024);
            } else if (is_enabled) {
                DEBUG_LOG(&p->dbg, "CS%d update region %08X-%08X%s [%dM]\n", i, addr, addr + size - 1, discard_writes ? " [RO]" : " [RW]", size / 1024 / 1024);
            }

            memory_region_set_enabled(region, is_enabled);
            memory_region_set_size(region, size);
            if (p->cs[i])
                memory_region_set_alias_offset(region, addr & (memory_region_size(p->cs[i]) - 1));
            memory_region_set_discard_writes(region, discard_writes);
            memory_region_set_address(region, addr);
        }
    }
    for (int cs = 0; cs < 4; cs++) {
        if (p->cs[cs] && p->cs[cs] == p->cs[cs + 4])
            ebu_update_overlap(p, cs);
    }
    memory_region_transaction_commit();
}

static void ebu_write_sdrmref0(pmb887x_ebu_t *p, uint32_t value) {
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
    pmb887x_ebu_t *p = opaque;

    uint64_t value = 0;
    switch (haddr) {
        case EBU_CLC:
            value = p->clc;
            break;

        case EBU_ID:
            value = 0x0014C000 | p->revision;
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
    pmb887x_ebu_t *p = opaque;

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
            break;

        case EBU_EMUBC:
            p->buscon[7] = value;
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
            break;

        case EBU_BUSCON0:
        case EBU_BUSCON1:
        case EBU_BUSCON2:
        case EBU_BUSCON3:
        case EBU_BUSCON4:
        case EBU_BUSCON5:
        case EBU_BUSCON6:
            p->buscon[(haddr - EBU_BUSCON0) / 8] = value;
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

    if (haddr != EBU_SDRMREF0 && haddr != EBU_SDRMREF1)
        ebu_update_state(p);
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
    pmb887x_ebu_user_data_t *user_data = opaque;

    DEBUG_LOG(&user_data->p->dbg, "read[%d] undefined memory at %08"PRIX64" [CS%d]\n", size, user_data->p->regions[user_data->cs].addr + haddr, user_data->cs);

    switch (size) {
        case 1:     return 0xFF;
        case 2:     return 0xFFFF;
        case 3:     return 0xFFFFFF;
        default:    return 0xFFFFFFFF;
    }
    return 0xFFFFFFFF;
}

static void ebu_unmapped_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    pmb887x_ebu_user_data_t *user_data = opaque;
    DEBUG_LOG(&user_data->p->dbg, "write[%d] undefined memory at %08"PRIX64" [CS%d]\n", size, user_data->p->regions[user_data->cs].addr + haddr, user_data->cs);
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

static void ebu_init(Object *obj) {
    struct pmb887x_ebu_t *p = PMB887X_EBU(obj);
    qdev_init_clock_in(DEVICE(obj), "clk", NULL, NULL, 0);
    memory_region_init_io(&p->mmio, obj, &io_ops, p, "pmb887x-ebu", EBU_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    p->bus = MEMORY_BUS(qbus_new(TYPE_MEMORY_BUS, DEVICE(obj), "EBU"));
    for (size_t i = 0; i < ARRAY_SIZE(p->cs_lines); i++) {
        g_autofree char *name = g_strdup_printf("CS%zu", i);
        qdev_init_gpio_out_named(DEVICE(obj), &p->cs_lines[i], name, 1);
    }
}

static void ebu_reset(DeviceState *dev) {
    pmb887x_ebu_t *p = PMB887X_EBU(dev);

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

    ebu_update_state(p);
}

static void ebu_select(pmb887x_ebu_t *p, int selected) {
    for (int i = 0; i < ARRAY_SIZE(p->cs_lines); i++)
        qemu_set_irq(p->cs_lines[i], i != selected);
}

static bool ebu_find_memories(pmb887x_ebu_t *p, Error **errp) {
    ERRP_GUARD();

    /* Each chip select also answers in its mirror window CS + 4. */
    for (int i = 0; i < ARRAY_SIZE(p->cs_lines); i++) {
        g_autofree char *name = g_strdup_printf("CS%d", i);
        ebu_select(p, i);
        p->cs[i] = memory_bus_get_selected(p->bus, name, errp);
        if (*errp)
            return false;
        p->cs[i + 4] = p->cs[i];
    }
    ebu_select(p, -1);
    return true;
}

static void ebu_realize(DeviceState *dev, Error **errp) {
    pmb887x_ebu_t *p = PMB887X_EBU(dev);
    pmb887x_mod_debug_init(&p->dbg, dev, &p->mmio, &pmb887x_ebu_regs);

    if (!ebu_find_memories(p, errp))
        return;

    for (int i = 0; i < 8; i++) {
        char memory_region_name[32];
        sprintf(memory_region_name, "EBU_CS%d", i);

        p->user_data[i].p = p;
        p->user_data[i].cs = i;

        if (p->cs[i]) {
            memory_region_init_alias(&p->regions[i], OBJECT(dev), memory_region_name, p->cs[i], 0, memory_region_size(p->cs[i]));
        } else {
            memory_region_init_io(&p->regions[i], OBJECT(dev), &unmapped_io_ops, &p->user_data[i], memory_region_name, 1 << 27);
        }

        int priority = 1000 + (7 - i) * 2;
        memory_region_set_enabled(&p->regions[i], false);
        memory_region_add_subregion_overlap(get_system_memory(), 0, &p->regions[i], priority);

        if (i < 4 && p->cs[i] && p->cs[i] == p->cs[i + 4]) {
            MemoryRegion *overlap = &p->writable_overlap[i];
            sprintf(memory_region_name, "EBU_CS%d_overlap", i);
            memory_region_init_alias(overlap, OBJECT(dev), memory_region_name, p->cs[i], 0, 0);
            memory_region_set_enabled(overlap, false);
            memory_region_add_subregion_overlap(get_system_memory(), 0, overlap, priority + 1);
        }
    }
}

static const Property ebu_properties[] = {
    DEFINE_PROP_UINT32("revision", pmb887x_ebu_t, revision, 0),
};

static void ebu_class_init(ObjectClass *klass, const void *data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    device_class_set_props(dc, ebu_properties);
    device_class_set_legacy_reset(dc, ebu_reset);
    dc->realize = ebu_realize;
}

static const TypeInfo ebu_info = {
    .name           = TYPE_PMB887X_EBU,
    .parent         = TYPE_SYS_BUS_DEVICE,
    .instance_size  = sizeof(pmb887x_ebu_t),
    .instance_init  = ebu_init,
    .class_init     = ebu_class_init,
};

static void ebu_register_types(void) {
    type_register_static(&ebu_info);
}
type_init(ebu_register_types)
