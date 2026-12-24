/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bswap.h"
#include "qemu/main-loop.h"
#include "accel/tcg/device-cpu.h"
#include "exec/cputlb.h"
#include "exec/page-protection.h"
#include "exec/target_page.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/gpu/ati-dsp.h"
#include "hw/xtensa/device-cpu.h"
#include "qapi/error.h"
#include "system/address-spaces.h"
#include "system/debug-channel.h"

#include "ctrl-regs.h"
#include "debug-regs.h"
#include "mailbox-regs.h"
#include "modules.h"
#include "pmb-regs.h"
#include "semaphore-regs.h"

#define CTRL_BASE 0x00
#define MAILBOX_BASE 0x20
#define PMB_BASE 0x40
#define SEMAPHORE_BASE 0x80
#define DEBUG_BASE 0xC0

/* Addresses on the bus of the core */
#define BUS_UNCACHED BIT(31)
#define BUS_NONCACHE1_BASE 0xC0000000
#define BUS_REGISTERS_BASE 0x9FFC0000
#define BUS_REGISTERS_END 0x9FFFFFFF
#define BUS_HANG_BASE 0x9FFE0000
#define BUS_HANG_END 0x9FFEFFFF
#define BUS_BLOCK_BASE 0x9FFFFF00
#define BUS_WINDOW_SHIFT 24
#define BUS_SIZE 0x100000000

#define CHIP_MEMORY_SIZE 0x1000000
#define CHIP_MEMORY_MASK (CHIP_MEMORY_SIZE - 1)

/*
 * The memory of the core: the chip memory at 0, the registers at their bus addresses, and a region for each window. The
 * region serves pages that only partly are RAM, when the base of the window is not a multiple of a page.
 */
#define SHIFTED_WINDOWS_BASE 0x10000000

/* The machine has one core with cluster 0xFF and the DSPs of other chips; the media DSPs count down from here. */
#define CLUSTER_INDEX_MAX 0xFD

/* Measured on a W2182 at the reset clock: the cycles that an access adds to its instruction */
#define MEMORY_LOAD_CYCLES 12
#define BLOCK_LOAD_CYCLES 5
#define BLOCK_STORE_CYCLES 4
#define REGISTER_LOAD_CYCLES 14
#define REGISTER_STORE_CYCLES 2

typedef struct AtiDspShiftedWindow {
    AtiDsp *dsp;
    enum AtiDspWindow window;
    MemoryRegion mmio;
} AtiDspShiftedWindow;

typedef struct AtiDspModule {
    MemoryRegion *mmio;
    uint32_t base;
    uint32_t size;
} AtiDspModule;

struct AtiDsp {
    DeviceState parent_obj;
    DebugChannel dbg;

    CPUState *cpu;
    Clock *sclk;
    AtiDspCtrl ctrl;
    AtiDspMailbox mailbox;
    AtiDspPmb pmb;
    AtiDspSemaphore semaphore;
    AtiDspDebug debug;
    AtiDspModule modules[5];
    uint32_t read_bus;
    bool is_stalled;

    uint8_t index;
    MemoryRegion *chip_memory;
    MemoryRegion *chip_registers;
    AddressSpace chip_as;

    MemoryRegion bus;
    MemoryRegion bus_memory;
    MemoryRegion bus_registers;
    MemoryRegion bus_block;
    MemoryRegion bus_unmapped;
    AtiDspShiftedWindow shifted_windows[ATI_DSP_WINDOWS];
};

static void dsp_raise_event(AtiDsp *dsp, enum AtiDspEvent event) {
    if (ati_dsp_ctrl_ignores_event(&dsp->ctrl, event))
        return;

    BQL_LOCK_GUARD();
    qemu_irq_pulse(qdev_get_gpio_in_named(DEVICE(&dsp->ctrl), "EVENT", event));
}

static const AtiDspModule *dsp_find_module(AtiDsp *dsp, hwaddr offset) {
    for (int i = 0; i < ARRAY_SIZE(dsp->modules); i++) {
        const AtiDspModule *module = &dsp->modules[i];

        if (offset - module->base < module->size)
            return module;
    }
    g_assert_not_reached();
}

/* Every access to the block ends the effect of the previous semaphore read. */
static uint32_t dsp_read_block(AtiDsp *dsp, hwaddr offset) {
    const AtiDspModule *module = dsp_find_module(dsp, offset);
    uint64_t value;

    memory_region_dispatch_read(module->mmio, offset - module->base, &value, MO_32 | MO_LE, MEMTXATTRS_UNSPECIFIED);
    qatomic_set(&dsp->read_bus, module->base == SEMAPHORE_BASE ? value : 0);
    return value;
}

static void dsp_write_block(AtiDsp *dsp, hwaddr offset, uint32_t value) {
    const AtiDspModule *module = dsp_find_module(dsp, offset);

    qatomic_set(&dsp->read_bus, 0);
    memory_region_dispatch_write(module->mmio, offset - module->base, value, MO_32 | MO_LE, MEMTXATTRS_UNSPECIFIED);
}

uint32_t ati_dsp_read(AtiDsp *dsp, hwaddr offset) {
    uint32_t value = dsp_read_block(dsp, offset);

    return offset == CTRL_BASE + CTRL_UNK00 ? 0 : value;
}

void ati_dsp_write(AtiDsp *dsp, hwaddr offset, uint32_t value) {
    if (offset != CTRL_BASE + CTRL_UNK00)
        dsp_write_block(dsp, offset, value);
}

uint32_t ati_dsp_get_neutral_value(AtiDsp *dsp, hwaddr offset) {
    switch (offset) {
        case CTRL_BASE + CTRL_INT_STATUS:
            return 0;
        case SEMAPHORE_BASE ... SEMAPHORE_BASE + SEMAPHORE_IO_SIZE - 1:
            return SEMAPHORE_SEMAPHORE_LOCKED;
    }
    return dsp_read_block(dsp, offset);
}

uint32_t ati_dsp_get_read_bus(AtiDsp *dsp) {
    return qatomic_read(&dsp->read_bus);
}

static uint64_t block_read(void *opaque, hwaddr offset, unsigned size) {
    AtiDsp *dsp = opaque;

    xtensa_device_cpu_set_access_cycles(dsp->cpu, BLOCK_LOAD_CYCLES);
    return extract32(dsp_read_block(dsp, offset & ~3), (offset & 3) * 8, size * 8);
}

static void block_write(void *opaque, hwaddr offset, uint64_t value, unsigned size) {
    AtiDsp *dsp = opaque;
    hwaddr reg = offset & ~3;

    xtensa_device_cpu_set_access_cycles(dsp->cpu, BLOCK_STORE_CYCLES);
    if (size < 4)
        value = deposit32(ati_dsp_get_neutral_value(dsp, reg), (offset & 3) * 8, size * 8, value);
    dsp_write_block(dsp, reg, value);
}

static const MemoryRegionOps block_ops = {
    .read = block_read,
    .write = block_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
};

static uint64_t registers_read(void *opaque, hwaddr offset, unsigned size) {
    AtiDsp *dsp = opaque;
    uint64_t value;

    xtensa_device_cpu_set_access_cycles(dsp->cpu, REGISTER_LOAD_CYCLES);
    memory_region_dispatch_read(dsp->chip_registers, offset, &value, size_memop(size) | MO_LE, MEMTXATTRS_UNSPECIFIED);
    return value;
}

static void registers_write(void *opaque, hwaddr offset, uint64_t value, unsigned size) {
    AtiDsp *dsp = opaque;

    xtensa_device_cpu_set_access_cycles(dsp->cpu, REGISTER_STORE_CYCLES);
    memory_region_dispatch_write(dsp->chip_registers, offset, value, size_memop(size) | MO_LE, MEMTXATTRS_UNSPECIFIED);
}

static const MemoryRegionOps registers_ops = {
    .read = registers_read,
    .write = registers_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
};

static uint64_t unmapped_read(void *opaque, hwaddr address, unsigned _size) {
    AtiDsp *dsp = opaque;

    DEBUG_GUEST_ERROR(&dsp->dbg, "read from unmapped address %08" PRIX64 "\n", address);
    dsp_raise_event(dsp, ATI_DSP_EVENT_UNMAPPED_ACCESS);
    return 0;
}

static void unmapped_write(void *opaque, hwaddr address, uint64_t value, unsigned _size) {
    AtiDsp *dsp = opaque;

    DEBUG_GUEST_ERROR(&dsp->dbg, "write to unmapped address %08" PRIX64 " = %08" PRIX64 "\n", address, value);
    dsp_raise_event(dsp, ATI_DSP_EVENT_UNMAPPED_ACCESS);
}

static const MemoryRegionOps unmapped_ops = {
    .read = unmapped_read,
    .write = unmapped_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
};

static hwaddr shifted_window_get_chip_address(AtiDspShiftedWindow *shifted, hwaddr offset) {
    return (ati_dsp_pmb_get_base(&shifted->dsp->pmb, shifted->window) + offset) & CHIP_MEMORY_MASK;
}

static MemTxResult shifted_window_access(AtiDspShiftedWindow *shifted, hwaddr offset, void *data, unsigned size,
                                         bool is_write) {
    AtiDsp *dsp = shifted->dsp;
    hwaddr address = shifted_window_get_chip_address(shifted, offset);
    MemTxResult result = address_space_rw(&dsp->chip_as, address, MEMTXATTRS_UNSPECIFIED, data, size, is_write);

    if (result != MEMTX_OK) {
        DEBUG_GUEST_ERROR(&dsp->dbg, "access to unmapped chip address %06" PRIX64 "\n", address);
        dsp_raise_event(dsp, ATI_DSP_EVENT_UNMAPPED_ACCESS);
    } else {
        dsp_raise_event(dsp, is_write ? ATI_DSP_EVENT_MEMORY_WRITE : ATI_DSP_EVENT_MEMORY_READ);
    }
    return result;
}

static uint64_t shifted_window_read(void *opaque, hwaddr offset, unsigned size) {
    uint8_t data[8];

    if (shifted_window_access(opaque, offset, data, size, false) != MEMTX_OK)
        return 0;
    return ldn_le_p(data, size);
}

static void shifted_window_write(void *opaque, hwaddr offset, uint64_t value, unsigned size) {
    uint8_t data[8];

    stn_le_p(data, size, value);
    shifted_window_access(opaque, offset, data, size, true);
}

static const MemoryRegionOps shifted_window_ops = {
    .read = shifted_window_read,
    .write = shifted_window_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .impl = {
        .min_access_size = 1,
        .max_access_size = 8,
    },
    .valid = {
        .min_access_size = 1,
        .max_access_size = 8,
    },
};

static enum AtiDspWindow bus_get_window(uint32_t address) {
    if (!(address & BUS_UNCACHED))
        return ATI_DSP_WINDOW_CACHE0 + extract32(address, BUS_WINDOW_SHIFT, 2);
    return address >= BUS_NONCACHE1_BASE ? ATI_DSP_WINDOW_NONCACHE1 : ATI_DSP_WINDOW_NONCACHE0;
}

static bool chip_memory_is_ram(AtiDsp *dsp, hwaddr address, hwaddr size) {
    hwaddr offset, length = size;
    MemoryRegion *mr =
        address_space_translate(&dsp->chip_as, address, &offset, &length, false, MEMTXATTRS_UNSPECIFIED);

    return memory_region_is_ram(mr) && length == size;
}

/*
 * The first load and the first store of a page come here. A page stays closed for accesses of the kind that INT_STATUS
 * does not show yet, so that the next one comes here too.
 */
static void dsp_note_memory_access(AtiDsp *dsp, MMUAccessType access_type, int *prot) {
    enum AtiDspEvent event = access_type == MMU_DATA_STORE ? ATI_DSP_EVENT_MEMORY_WRITE : ATI_DSP_EVENT_MEMORY_READ;

    if (!ati_dsp_ctrl_has_event(&dsp->ctrl, event))
        dsp_raise_event(dsp, event);
    if (event != ATI_DSP_EVENT_MEMORY_WRITE && !ati_dsp_ctrl_has_event(&dsp->ctrl, ATI_DSP_EVENT_MEMORY_WRITE))
        *prot &= ~PAGE_WRITE;
    if (event != ATI_DSP_EVENT_MEMORY_READ && !ati_dsp_ctrl_has_event(&dsp->ctrl, ATI_DSP_EVENT_MEMORY_READ))
        *prot &= ~(PAGE_READ | PAGE_EXEC);
}

static XtensaMapResult dsp_map_address(void *opaque, hwaddr *address, MMUAccessType access_type, int *prot) {
    AtiDsp *dsp = opaque;
    uint32_t bus_address = *address;

    if (bus_address >= BUS_HANG_BASE && bus_address <= BUS_HANG_END) {
        DEBUG_GUEST_ERROR(&dsp->dbg, "access to %08X never completes\n", bus_address);
        dsp_raise_event(dsp, ATI_DSP_EVENT_BUS_HANG);
        return XTENSA_MAP_RETRY;
    }
    if (bus_address >= BUS_REGISTERS_BASE && bus_address <= BUS_REGISTERS_END) {
        if (access_type != MMU_INST_FETCH)
            return XTENSA_MAP_OK;
        DEBUG_GUEST_ERROR(&dsp->dbg, "fetch from register address %08X\n", bus_address);
        dsp_raise_event(dsp, ATI_DSP_EVENT_UNMAPPED_ACCESS);
        return XTENSA_MAP_ERROR;
    }

    enum AtiDspWindow window = bus_get_window(bus_address);
    uint32_t offset = bus_address & CHIP_MEMORY_MASK;
    uint32_t base = ati_dsp_pmb_get_base(&dsp->pmb, window);
    uint32_t chip_address = (base + offset) & CHIP_MEMORY_MASK;
    uint32_t page_size = qemu_target_page_size();
    bool is_ram_page = chip_memory_is_ram(dsp, chip_address, page_size);

    if (is_ram_page) {
        dsp_note_memory_access(dsp, access_type, prot);
    } else if (access_type == MMU_INST_FETCH && !chip_memory_is_ram(dsp, chip_address, 1)) {
        DEBUG_GUEST_ERROR(&dsp->dbg, "fetch from unmapped chip address %06X\n", chip_address);
        dsp_raise_event(dsp, ATI_DSP_EVENT_UNMAPPED_ACCESS);
        return XTENSA_MAP_ERROR;
    }
    if (is_ram_page || QEMU_IS_ALIGNED(base, page_size)) {
        *address = chip_address;
    } else {
        *address = SHIFTED_WINDOWS_BASE + ((hwaddr) window << BUS_WINDOW_SHIFT) + offset;
    }
    return XTENSA_MAP_OK;
}

static void dsp_do_tlb_flush(CPUState *cpu, run_on_cpu_data _data) {
    tlb_flush(cpu);
}

static const XtensaDeviceCPUOps dsp_cpu_ops = {
    .map_address = dsp_map_address,
    .uncached_load_cycles = MEMORY_LOAD_CYCLES,
};

/* A core that changes its own windows sees the new ones with its next access. */
static void dsp_handle_map_change(void *opaque, int _line, int level) {
    AtiDsp *dsp = ATI_DSP(opaque);

    if (!level || !dsp->cpu->created)
        return;
    if (qemu_cpu_is_self(dsp->cpu)) {
        tlb_flush(dsp->cpu);
    } else {
        async_run_on_cpu(dsp->cpu, dsp_do_tlb_flush, RUN_ON_CPU_NULL);
    }
}

static void dsp_handle_stall(void *opaque, int _line, int level) {
    AtiDsp *dsp = ATI_DSP(opaque);

    dsp->is_stalled = level != 0;
    if (!dsp->cpu->created)
        return;
    if (level) {
        tcg_device_cpu_stop(dsp->cpu);
    } else {
        tcg_device_cpu_start(dsp->cpu);
    }
}

static void dsp_do_core_reset(CPUState *cpu, run_on_cpu_data _data) {
    cpu_reset(cpu);
}

/*
 * A stalled core has left its code, unless a media DSP stalled it: that one does not wait. While others wait, a media
 * DSP may let the core run again.
 */
static void dsp_reset_core(AtiDsp *dsp) {
    bool is_media_dsp = current_cpu && current_cpu->device_cpu;

    if (dsp->is_stalled && !is_media_dsp) {
        cpu_reset(dsp->cpu);
    } else {
        async_run_on_cpu(dsp->cpu, dsp_do_core_reset, RUN_ON_CPU_NULL);
    }
}

static void dsp_handle_reset_line(void *opaque, int _line, int level) {
    AtiDsp *dsp = ATI_DSP(opaque);

    qemu_set_irq(qdev_get_gpio_in_named(DEVICE(&dsp->debug), "RESET", 0), level);
    qemu_set_irq(qdev_get_gpio_in_named(DEVICE(&dsp->ctrl), "RESET", 0), level);
    if (level)
        dsp_reset_core(dsp);
}

static void dsp_reset_exit(Object *obj, ResetType _type) {
    AtiDsp *dsp = ATI_DSP(obj);

    device_cold_reset(DEVICE(&dsp->ctrl));
    device_cold_reset(DEVICE(&dsp->mailbox));
    device_cold_reset(DEVICE(&dsp->pmb));
    device_cold_reset(DEVICE(&dsp->semaphore));
    device_cold_reset(DEVICE(&dsp->debug));
    dsp->read_bus = 0;
    dsp_reset_core(dsp);
}

static void dsp_init_bus(AtiDsp *dsp) {
    Object *obj = OBJECT(dsp);

    memory_region_init(&dsp->bus, obj, "ati-dsp-bus", BUS_SIZE);
    memory_region_init_io(&dsp->bus_unmapped, obj, &unmapped_ops, dsp, "ati-dsp-unmapped", BUS_SIZE);
    memory_region_enable_lockless_io(&dsp->bus_unmapped);
    memory_region_add_subregion_overlap(&dsp->bus, 0, &dsp->bus_unmapped, -1);
    memory_region_init_alias(&dsp->bus_memory, obj, "ati-dsp-memory", dsp->chip_memory, 0, CHIP_MEMORY_SIZE);
    memory_region_add_subregion(&dsp->bus, 0, &dsp->bus_memory);
    memory_region_init_io(&dsp->bus_registers, obj, &registers_ops, dsp, "ati-dsp-registers",
        memory_region_size(dsp->chip_registers));
    memory_region_add_subregion(&dsp->bus, BUS_REGISTERS_BASE, &dsp->bus_registers);
    memory_region_init_io(&dsp->bus_block, obj, &block_ops, dsp, "ati-dsp-block", ATI_DSP_BLOCK_SIZE);
    memory_region_enable_lockless_io(&dsp->bus_block);
    memory_region_add_subregion(&dsp->bus, BUS_BLOCK_BASE, &dsp->bus_block);

    for (int i = 0; i < ATI_DSP_WINDOWS; i++) {
        AtiDspShiftedWindow *shifted = &dsp->shifted_windows[i];

        shifted->dsp = dsp;
        shifted->window = i;
        memory_region_init_io(&shifted->mmio, obj, &shifted_window_ops, shifted, "ati-dsp-shifted-window",
            CHIP_MEMORY_SIZE);
        memory_region_enable_lockless_io(&shifted->mmio);
        memory_region_add_subregion(&dsp->bus, SHIFTED_WINDOWS_BASE + ((hwaddr) i << BUS_WINDOW_SHIFT),
            &shifted->mmio);
    }
}

static bool dsp_realize_core(AtiDsp *dsp, Error **errp) {
    DeviceState *dev = DEVICE(dsp->cpu);

    dsp->cpu->cluster_index = CLUSTER_INDEX_MAX - dsp->index;
    xtensa_device_cpu_setup(dsp->cpu, &dsp_cpu_ops, dsp);
    if (!object_property_set_link(OBJECT(dev), "memory", OBJECT(&dsp->bus), errp))
        return false;
    qdev_connect_clock_in(dev, "clk-in", dsp->sclk);
    return qdev_realize(dev, NULL, errp);
}

static bool dsp_realize_modules(AtiDsp *dsp, Error **errp) {
    DeviceState *const devices[] = {
        DEVICE(&dsp->ctrl), DEVICE(&dsp->mailbox), DEVICE(&dsp->pmb), DEVICE(&dsp->semaphore), DEVICE(&dsp->debug),
    };

    qdev_prop_set_uint8(DEVICE(&dsp->ctrl), "index", dsp->index);
    object_property_set_link(OBJECT(&dsp->debug), "cpu", OBJECT(dsp->cpu), &error_abort);
    for (int i = 0; i < ARRAY_SIZE(devices); i++) {
        const char *name = object_get_canonical_path_component(OBJECT(devices[i]));

        devices[i]->id = g_strdup_printf("%s_%s", DEVICE(dsp)->id, name);
        if (!qdev_realize(devices[i], NULL, errp))
            return false;
    }
    return true;
}

static void dsp_realize(DeviceState *dev, Error **errp) {
    AtiDsp *dsp = ATI_DSP(dev);

    if (!dsp->chip_memory || !dsp->chip_registers) {
        error_setg(errp, "links 'memory' and 'registers' must be set");
        return;
    }
    debug_channel_init_device(&dsp->dbg, dev);
    address_space_init(&dsp->chip_as, dsp->chip_memory, "ati-dsp-chip");
    dsp_init_bus(dsp);
    if (!dsp_realize_core(dsp, errp) || !dsp_realize_modules(dsp, errp))
        return;

    qdev_connect_gpio_out_named(DEVICE(&dsp->ctrl), "STALL", 0, qdev_get_gpio_in_named(dev, "STALL", 0));
    qdev_connect_gpio_out_named(DEVICE(&dsp->ctrl), "REARM", 0, qdev_get_gpio_in_named(dev, "MAP_CHANGE", 0));
    qdev_connect_gpio_out_named(DEVICE(&dsp->pmb), "UPDATE", 0, qdev_get_gpio_in_named(dev, "MAP_CHANGE", 0));
}

static void dsp_init(Object *obj) {
    AtiDsp *dsp = ATI_DSP(obj);
    DeviceState *dev = DEVICE(obj);

    dsp->cpu = CPU(object_new(TYPE_XTENSA_T1050_CPU));
    object_property_add_child(obj, "cpu", OBJECT(dsp->cpu));
    object_unref(OBJECT(dsp->cpu));
    object_initialize_child(obj, "CTRL", &dsp->ctrl, TYPE_ATI_DSP_CTRL);
    object_initialize_child(obj, "MAILBOX", &dsp->mailbox, TYPE_ATI_DSP_MAILBOX);
    object_initialize_child(obj, "PMB", &dsp->pmb, TYPE_ATI_DSP_PMB);
    object_initialize_child(obj, "SEMAPHORE", &dsp->semaphore, TYPE_ATI_DSP_SEMAPHORE);
    object_initialize_child(obj, "DEBUG", &dsp->debug, TYPE_ATI_DSP_DEBUG);

    dsp->modules[0] = (AtiDspModule) { &dsp->ctrl.mmio, CTRL_BASE, CTRL_IO_SIZE };
    dsp->modules[1] = (AtiDspModule) { &dsp->mailbox.mmio, MAILBOX_BASE, MAILBOX_IO_SIZE };
    dsp->modules[2] = (AtiDspModule) { &dsp->pmb.mmio, PMB_BASE, PMB_IO_SIZE };
    dsp->modules[3] = (AtiDspModule) { &dsp->semaphore.mmio, SEMAPHORE_BASE, SEMAPHORE_IO_SIZE };
    dsp->modules[4] = (AtiDspModule) { &dsp->debug.mmio, DEBUG_BASE, DEBUG_IO_SIZE };

    dsp->sclk = qdev_init_clock_in(dev, "SCLK", NULL, NULL, 0);
    qdev_init_gpio_in_named(dev, dsp_handle_reset_line, "RESET", 1);
    qdev_init_gpio_in_named(dev, dsp_handle_stall, "STALL", 1);
    qdev_init_gpio_in_named(dev, dsp_handle_map_change, "MAP_CHANGE", 1);
    qdev_pass_gpios(DEVICE(&dsp->ctrl), dev, "INT");
}

static const Property dsp_properties[] = {
    DEFINE_PROP_UINT8("index", AtiDsp, index, 0),
    DEFINE_PROP_LINK("memory", AtiDsp, chip_memory, TYPE_MEMORY_REGION, MemoryRegion *),
    DEFINE_PROP_LINK("registers", AtiDsp, chip_registers, TYPE_MEMORY_REGION, MemoryRegion *),
};

static void dsp_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    ResettableClass *rc = RESETTABLE_CLASS(klass);

    dc->realize = dsp_realize;
    dc->user_creatable = false;
    device_class_set_props(dc, dsp_properties);
    rc->phases.exit = dsp_reset_exit;
}

static const TypeInfo dsp_types[] = {
    {
        .name = TYPE_ATI_DSP,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(AtiDsp),
        .instance_init = dsp_init,
        .class_init = dsp_class_init,
    },
};

DEFINE_TYPES(dsp_types)
