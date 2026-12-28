/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/qdev-properties.h"
#include "hw/ifx16/mod.h"
#include "migration/vmstate.h"
#include "qemu/units.h"
#include "regs.h"

#define TYPE_C166_XBUS "c166-xbus"
OBJECT_DECLARE_SIMPLE_TYPE(C166Xbus, C166_XBUS)

#define XBUS_WINDOW_COUNT 6
#define XBUS_SPACE_SIZE (1 * MiB)
#define XBUS_MIN_WINDOW_SIZE 256

/* Shows the same memory twice in a row. */
typedef struct XbusPair {
    MemoryRegion memory;
    MemoryRegion halves[2];
} XbusPair;

/* The modules of a window repeat in a window that is larger than them. */
typedef struct XbusWindow {
    MemoryRegion *modules;
    MemoryRegion view;
    uint16_t address;
    uint16_t control;
} XbusWindow;

struct C166Xbus {
    Ifx16Module parent_obj;

    MemoryRegion space;
    XbusWindow windows[XBUS_WINDOW_COUNT];
};

static void xbus_update_window(XbusWindow *window) {
    if (!window->modules)
        return;

    uint32_t size = MIN(XBUS_MIN_WINDOW_SIZE << (window->address & XBUS_XADRS1__RGSZ), XBUS_SPACE_SIZE);
    uint32_t base = ((window->address & XBUS_XADRS1__RGSAD) << 4) & ~(size - 1);

    memory_region_transaction_begin();
    memory_region_set_enabled(&window->view, window->control & XBUS_XBCON1__BUSACT);
    memory_region_set_address(&window->view, base);
    memory_region_set_size(&window->view, size);
    memory_region_transaction_commit();
}

static uint16_t *find_register(C166Xbus *p, uint32_t offset, int *index) {
    if (offset >= XBUS_XBCON1_0) {
        *index = (offset - XBUS_XBCON1_0) / 2;
        return &p->windows[*index].control;
    }
    *index = (offset - XBUS_XADRS1_0) / 2;
    return &p->windows[*index].address;
}

static uint32_t xbus_read(Ifx16Module *module, uint32_t offset) {
    int index;

    return *find_register(C166_XBUS(module), offset, &index);
}

static void xbus_write(Ifx16Module *module, uint32_t offset, uint32_t value) {
    C166Xbus *p = C166_XBUS(module);
    int index;

    *find_register(p, offset, &index) = value;
    xbus_update_window(&p->windows[index]);
}

static void xbus_reset_hold(Object *obj, ResetType _type) {
    C166Xbus *p = C166_XBUS(obj);

    for (int i = 0; i < XBUS_WINDOW_COUNT; i++) {
        p->windows[i].address = 0;
        p->windows[i].control = 0;
        xbus_update_window(&p->windows[i]);
    }
}

static int xbus_post_load(void *opaque, int _version_id) {
    C166Xbus *p = opaque;

    for (int i = 0; i < XBUS_WINDOW_COUNT; i++)
        xbus_update_window(&p->windows[i]);
    return 0;
}

/* Fills the X-Bus space with the memory, whose size is a power of two. */
static MemoryRegion *xbus_repeat_memory(C166Xbus *p, MemoryRegion *memory) {
    for (uint32_t size = memory_region_size(memory); size < XBUS_SPACE_SIZE; size *= 2) {
        XbusPair *pair = g_new0(XbusPair, 1);

        memory_region_init(&pair->memory, OBJECT(p), "c166-xbus.pair", size * 2);
        for (int i = 0; i < ARRAY_SIZE(pair->halves); i++) {
            memory_region_init_alias(&pair->halves[i], OBJECT(p), "c166-xbus.half", memory, 0, size);
            memory_region_add_subregion(&pair->memory, i * size, &pair->halves[i]);
        }
        memory = &pair->memory;
    }
    return memory;
}

static void xbus_realize(DeviceState *dev, Error **_errp) {
    C166Xbus *p = C166_XBUS(dev);

    for (int i = 0; i < XBUS_WINDOW_COUNT; i++) {
        XbusWindow *window = &p->windows[i];

        if (!window->modules)
            continue;
        memory_region_init_alias(&window->view, OBJECT(p), "c166-xbus.window",
            xbus_repeat_memory(p, window->modules), 0, XBUS_SPACE_SIZE);
        memory_region_set_enabled(&window->view, false);
        memory_region_add_subregion_overlap(&p->space, 0, &window->view, 0);
    }
}

static void xbus_init(Object *obj) {
    C166Xbus *p = C166_XBUS(obj);

    memory_region_init(&p->space, obj, "c166-xbus.space", XBUS_SPACE_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->space);
    for (int i = 0; i < XBUS_WINDOW_COUNT; i++) {
        g_autofree char *name = g_strdup_printf("window%d", i);

        object_property_add_link(obj, name, TYPE_MEMORY_REGION, (Object **) &p->windows[i].modules,
            qdev_prop_allow_set_link_before_realize, 0);
    }
}

static const VMStateDescription vmstate_xbus_window = {
    .name = "c166-xbus/window",
    .version_id = 1,
    .minimum_version_id = 1,
    .fields = (const VMStateField[]) {
        VMSTATE_UINT16(address, XbusWindow),
        VMSTATE_UINT16(control, XbusWindow),
        VMSTATE_END_OF_LIST()
    }
};

static const VMStateDescription vmstate_xbus = {
    .name = TYPE_C166_XBUS,
    .version_id = 1,
    .minimum_version_id = 1,
    .post_load = xbus_post_load,
    .fields = (const VMStateField[]) {
        VMSTATE_STRUCT_ARRAY(windows, C166Xbus, XBUS_WINDOW_COUNT, 1, vmstate_xbus_window, XbusWindow),
        VMSTATE_END_OF_LIST()
    }
};

static void xbus_class_init(ObjectClass *oc, const void *_data) {
    Ifx16ModuleClass *mc = IFX16_MODULE_CLASS(oc);

    mc->regs = &c166_xbus_debug_regs;
    mc->read = xbus_read;
    mc->write = xbus_write;
    RESETTABLE_CLASS(oc)->phases.hold = xbus_reset_hold;
    DEVICE_CLASS(oc)->realize = xbus_realize;
    DEVICE_CLASS(oc)->vmsd = &vmstate_xbus;
}

static const TypeInfo xbus_type = {
    .name = TYPE_C166_XBUS,
    .parent = TYPE_IFX16_MODULE,
    .instance_size = sizeof(C166Xbus),
    .instance_init = xbus_init,
    .class_init = xbus_class_init,
};

static void xbus_register_types(void) {
    type_register_static(&xbus_type);
}

type_init(xbus_register_types)
