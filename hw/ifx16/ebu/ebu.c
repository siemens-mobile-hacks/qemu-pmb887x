/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/memory-bus.h"
#include "hw/ifx16/mod.h"
#include "migration/vmstate.h"
#include "qemu/units.h"
#include "regs.h"

#define TYPE_C166_EBU "c166-ebu"
OBJECT_DECLARE_SIMPLE_TYPE(C166Ebu, C166_EBU)

/* The window 0 is everything outside of the windows 1-4. */
#define EBU_WINDOW_COUNT 5
#define EBU_BUS_SIZE (16 * MiB)
#define EBU_MIN_WINDOW_SIZE (4 * KiB)
#define EBU_ADDRESS_LINES 24
#define EBU_DATA_LINES 16
/* A device repeats in a window that is larger than it. */
#define EBU_MAX_COPIES 16

/* A chip select with the device behind it. Without a device the bus reads all ones. */
typedef struct EbuWindow {
    MemoryRegion region;
    MemoryRegion copies[EBU_MAX_COPIES];
    uint64_t device_offset;
    uint64_t device_size;
    uint16_t addrsel;
    uint16_t buscon;
} EbuWindow;

struct C166Ebu {
    Ifx16Module parent_obj;

    MemoryBus *memory_bus;
    qemu_irq cs_lines[EBU_WINDOW_COUNT];
    qemu_irq address_lines[EBU_ADDRESS_LINES];
    qemu_irq data_lines[EBU_DATA_LINES];
    qemu_irq rd_line;
    qemu_irq wr_line;
    qemu_irq bhe_line;

    MemoryRegion bus;
    EbuWindow windows[EBU_WINDOW_COUNT];
};

static uint64_t open_bus_read(void *_opaque, hwaddr _addr, unsigned _size) {
    return UINT64_MAX;
}

static void open_bus_write(void *_opaque, hwaddr _addr, uint64_t _value, unsigned _size) {
}

static const MemoryRegionOps open_bus_ops = {
    .read = open_bus_read,
    .write = open_bus_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid.min_access_size = 1,
    .valid.max_access_size = 2,
};

/* A device sees only the address lines inside of its size. */
static void map_device(EbuWindow *window, uint64_t base, uint64_t size) {
    uint64_t device_size = window->device_size;

    if (!device_size)
        return;
    for (int i = 0; i < EBU_MAX_COPIES; i++) {
        MemoryRegion *copy = &window->copies[i];
        uint64_t offset = i * device_size;

        memory_region_set_enabled(copy, offset < size);
        memory_region_set_alias_offset(copy, window->device_offset + (base & (device_size - 1)));
        memory_region_set_size(copy, MIN(size, device_size));
    }
}

static void ebu_update_window(C166Ebu *p, int index) {
    EbuWindow *window = &p->windows[index];
    uint64_t base = 0;
    uint64_t size = EBU_BUS_SIZE;

    if (index > 0) {
        size = MIN(EBU_MIN_WINDOW_SIZE << (window->addrsel & EBU_ADDRSEL1__RGSZ), EBU_BUS_SIZE);
        base = ((uint64_t) (window->addrsel & EBU_ADDRSEL1__RGSAD) << 8) & ~(size - 1);
    }

    memory_region_transaction_begin();
    memory_region_set_enabled(&window->region, window->buscon & EBU_BUSCON0_BUSACT);
    memory_region_set_address(&window->region, base);
    memory_region_set_size(&window->region, size);
    map_device(window, base, size);
    memory_region_transaction_commit();
}

static int find_window(uint32_t offset) {
    switch (offset) {
        case EBU_ADDRSEL1_0 ... EBU_ADDRSEL1_3:
            return 1 + (offset - EBU_ADDRSEL1_0) / 2;
        case EBU_BUSCON1_0 ... EBU_BUSCON1_3:
            return 1 + (offset - EBU_BUSCON1_0) / 2;
    }
    return 0;
}

static uint16_t *find_register(C166Ebu *p, uint32_t offset) {
    EbuWindow *window = &p->windows[find_window(offset)];

    return offset <= EBU_ADDRSEL1_3 ? &window->addrsel : &window->buscon;
}

static uint32_t ebu_read(Ifx16Module *module, uint32_t offset) {
    return *find_register(C166_EBU(module), offset);
}

static void ebu_write(Ifx16Module *module, uint32_t offset, uint32_t value) {
    C166Ebu *p = C166_EBU(module);

    *find_register(p, offset) = value;
    ebu_update_window(p, find_window(offset));
}

static void ebu_set_window(DeviceState *dev, int cs, const MemoryBusWindow *device) {
    C166Ebu *p = C166_EBU(dev);
    EbuWindow *window = &p->windows[cs];

    memory_region_transaction_begin();
    for (int i = 0; window->device_size && i < EBU_MAX_COPIES; i++) {
        memory_region_del_subregion(&window->region, &window->copies[i]);
        object_unparent(OBJECT(&window->copies[i]));
    }
    window->device_offset = device->offset;
    window->device_size = device->size;
    for (int i = 0; device->region && i < EBU_MAX_COPIES; i++) {
        g_autofree char *name = g_strdup_printf("EBU_CS%d_memory%d", cs, i);
        memory_region_init_alias(&window->copies[i], OBJECT(dev), name, device->region, device->offset, device->size);
        memory_region_add_subregion(&window->region, i * device->size, &window->copies[i]);
    }
    ebu_update_window(p, cs);
    memory_region_transaction_commit();
}

static void ebu_reset_hold(Object *obj, ResetType _type) {
    C166Ebu *p = C166_EBU(obj);

    for (int i = 0; i < EBU_WINDOW_COUNT; i++) {
        p->windows[i].addrsel = 0;
        p->windows[i].buscon = 0;
        ebu_update_window(p, i);
        qemu_irq_raise(p->cs_lines[i]);
    }
    qemu_irq_raise(p->rd_line);
    qemu_irq_raise(p->wr_line);
    qemu_irq_raise(p->bhe_line);
}

static int ebu_post_load(void *opaque, int _version_id) {
    for (int i = 0; i < EBU_WINDOW_COUNT; i++)
        ebu_update_window(opaque, i);
    return 0;
}

static void ebu_handle_data_line(void *_opaque, int _n, int _level) {
}

static void ebu_init_bus(C166Ebu *p) {
    static const char *const select_lines[EBU_WINDOW_COUNT] = { "CS0", "CS1", "CS2", "CS3", "CS4" };
    static const char *const data_lines[EBU_DATA_LINES] = {
        "D0", "D1", "D2", "D3", "D4", "D5", "D6", "D7",
        "D8", "D9", "D10", "D11", "D12", "D13", "D14", "D15",
    };
    /* A0 and BHE select the bytes of a word. */
    static const char *const address_lines[EBU_ADDRESS_LINES] = {
        "A0", "A1", "A2", "A3", "A4", "A5", "A6", "A7",
        "A8", "A9", "A10", "A11", "A12", "A13", "A14", "A15",
        "A16", "A17", "A18", "A19", "A20", "A21", "A22", "A23",
    };
    const MemoryBusPins pins = {
        .write_enable = "WR",
        .output_enable = "RD",
        .data_lines = data_lines,
        .data_lines_count = EBU_DATA_LINES,
        .address_lines = &address_lines[1],
        .address_lines_count = EBU_ADDRESS_LINES - 1,
    };
    DeviceState *dev = DEVICE(p);

    for (int i = 0; i < EBU_WINDOW_COUNT; i++)
        qdev_init_gpio_out_named(dev, &p->cs_lines[i], select_lines[i], 1);
    for (int i = 0; i < EBU_ADDRESS_LINES; i++)
        qdev_init_gpio_out_named(dev, &p->address_lines[i], address_lines[i], 1);
    for (int i = 0; i < EBU_DATA_LINES; i++) {
        qdev_init_gpio_in_named(dev, ebu_handle_data_line, data_lines[i], 1);
        qdev_init_gpio_out_named(dev, &p->data_lines[i], data_lines[i], 1);
    }
    qdev_init_gpio_out_named(dev, &p->rd_line, "RD", 1);
    qdev_init_gpio_out_named(dev, &p->wr_line, "WR", 1);
    qdev_init_gpio_out_named(dev, &p->bhe_line, "BHE", 1);
    p->memory_bus = memory_bus_new(dev, "EBU", &pins);
    memory_bus_set_select_lines(p->memory_bus, select_lines, EBU_WINDOW_COUNT, ebu_set_window);
}

static void ebu_init(Object *obj) {
    C166Ebu *p = C166_EBU(obj);

    memory_region_init(&p->bus, obj, "c166-ebu.bus", EBU_BUS_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->bus);
    for (int i = 0; i < EBU_WINDOW_COUNT; i++) {
        EbuWindow *window = &p->windows[i];
        g_autofree char *region_name = g_strdup_printf("c166-ebu.window%d", i);
        /* The windows 2 and 4 win over the windows 1 and 3. */
        int priority = i == 0 ? 0 : 1 + (i + 1) % 2;

        memory_region_init_io(&window->region, obj, &open_bus_ops, p, region_name, EBU_BUS_SIZE);
        memory_region_set_enabled(&window->region, false);
        memory_region_add_subregion_overlap(&p->bus, 0, &window->region, priority);
    }
    ebu_init_bus(p);
}

static const VMStateDescription vmstate_ebu_window = {
    .name = "c166-ebu/window",
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT16(addrsel, EbuWindow),
        VMSTATE_UINT16(buscon, EbuWindow),
        VMSTATE_END_OF_LIST()
    }
};

static const VMStateDescription vmstate_ebu = {
    .name = TYPE_C166_EBU,
    .version_id = 1,
    .minimum_version_id = 1,
    .post_load = ebu_post_load,
    .fields = (const VMStateField[]) {
        VMSTATE_STRUCT_ARRAY(windows, C166Ebu, EBU_WINDOW_COUNT, 1, vmstate_ebu_window, EbuWindow),
        VMSTATE_END_OF_LIST()
    }
};

static void ebu_class_init(ObjectClass *oc, const void *_data) {
    Ifx16ModuleClass *mc = IFX16_MODULE_CLASS(oc);

    mc->regs = &c166_ebu_debug_regs;
    mc->read = ebu_read;
    mc->write = ebu_write;
    RESETTABLE_CLASS(oc)->phases.hold = ebu_reset_hold;
    DEVICE_CLASS(oc)->vmsd = &vmstate_ebu;
}

static const TypeInfo ebu_type = {
    .name = TYPE_C166_EBU,
    .parent = TYPE_IFX16_MODULE,
    .instance_size = sizeof(C166Ebu),
    .instance_init = ebu_init,
    .class_init = ebu_class_init,
};

static void ebu_register_types(void) {
    type_register_static(&ebu_type);
}

type_init(ebu_register_types)
