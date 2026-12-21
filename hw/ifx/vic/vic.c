/*
 * VIC
 * */
#include "qemu/osdep.h"
#include "hw/core/sysbus.h"
#include "system/memory.h"
#include "cpu.h"
#include "qapi/error.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/irq.h"
#include "qemu/bitmap.h"

#include "hw/arm/pmb887x/gen/cpu_regs.h"
#include "hw/arm/pmb887x/gen/cpu_meta.h"
#include "hw/arm/pmb887x/mod.h"

#define TYPE_PMB887X_VIC    "pmb887x-vic"
#define PMB887X_VIC(obj)    OBJECT_CHECK(pmb887x_vic_t, (obj), TYPE_PMB887X_VIC)
#define IRQS_COUNT          ((VIC_CON169 - VIC_CON0) / 4 + 1)
#define VIC_FRAME_DEPTH     15

typedef struct pmb887x_vic_irq_t pmb887x_vic_irq_t;
typedef struct pmb887x_vic_frame_t pmb887x_vic_frame_t;
typedef struct pmb887x_vic_t pmb887x_vic_t;

struct pmb887x_vic_irq_t {
    uint8_t id;
    bool fiq;
    uint8_t priority;
    uint8_t level;
};

struct pmb887x_vic_frame_t {
    uint8_t irq;
    uint8_t priority;
};

struct pmb887x_vic_t {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    uint32_t revision;

    pmb887x_vic_irq_t irq_state[IRQS_COUNT];
    DECLARE_BITMAP(asserted, IRQS_COUNT);

    uint32_t fiq_con;
    uint32_t irq_con;

    qemu_irq parent_irq;
    qemu_irq parent_fiq;
    qemu_irq wakeup;

    int pending_irq;
    int pending_fiq;
    bool is_irq_asserted;
    bool is_fiq_asserted;

    pmb887x_vic_frame_t irq_frames[VIC_FRAME_DEPTH];
    pmb887x_vic_frame_t fiq_frames[VIC_FRAME_DEPTH];
    uint8_t irq_depth;
    uint8_t fiq_depth;

    char **irq_names;
    uint32_t irq_names_count;
};

static uint32_t vic_get_nested_priority(pmb887x_vic_irq_t *line) {
    if (!line->level)
        return 0;
    return (line->priority << 16) | (IRQS_COUNT - line->id);
}

static uint32_t vic_get_irq_mask_priority(pmb887x_vic_t *p) {
    if (p->irq_depth)
        return p->irq_frames[p->irq_depth - 1].priority;
    return (p->irq_con & VIC_IRQ_CON_MASK_PRIORITY) >> VIC_IRQ_CON_MASK_PRIORITY_SHIFT;
}

static uint32_t vic_get_fiq_mask_priority(pmb887x_vic_t *p) {
    if (p->fiq_depth)
        return p->fiq_frames[p->fiq_depth - 1].priority;
    return (p->fiq_con & VIC_FIQ_CON_MASK_PRIORITY) >> VIC_FIQ_CON_MASK_PRIORITY_SHIFT;
}

static void vic_update_pending(pmb887x_vic_t *p) {
    uint32_t irq_mask_priority = vic_get_irq_mask_priority(p);
    uint32_t fiq_mask_priority = vic_get_fiq_mask_priority(p);
    uint32_t irq_max_priority = 0;
    uint32_t fiq_max_priority = 0;

    p->pending_irq = -1;
    p->pending_fiq = -1;
    int i = find_first_bit(p->asserted, IRQS_COUNT);
    for (; i < IRQS_COUNT; i = find_next_bit(p->asserted, IRQS_COUNT, i + 1)) {
        pmb887x_vic_irq_t *line = &p->irq_state[i];
        uint32_t priority = vic_get_nested_priority(line);

        if (line->fiq) {
            if (line->priority > fiq_mask_priority && fiq_max_priority < priority) {
                p->pending_fiq = i;
                fiq_max_priority = priority;
            }
        } else if (line->priority > irq_mask_priority && irq_max_priority < priority) {
            p->pending_irq = i;
            irq_max_priority = priority;
        }
    }
}

static void vic_set_line_level(pmb887x_vic_t *p, int irq, int level) {
    p->irq_state[irq].level = level;
    if (level) {
        set_bit(irq, p->asserted);
    } else {
        clear_bit(irq, p->asserted);
    }
}

static void vic_update_state(pmb887x_vic_t *p) {
    vic_update_pending(p);

    bool is_irq_pending = p->pending_irq >= 0;
    bool is_fiq_pending = p->pending_fiq >= 0;
    if (p->is_irq_asserted == is_irq_pending && p->is_fiq_asserted == is_fiq_pending)
        return;

    if (p->is_irq_asserted != is_irq_pending) {
        p->is_irq_asserted = is_irq_pending;
        qemu_set_irq(p->parent_irq, is_irq_pending);
    }
    if (p->is_fiq_asserted != is_fiq_pending) {
        p->is_fiq_asserted = is_fiq_pending;
        qemu_set_irq(p->parent_fiq, is_fiq_pending);
    }
    qemu_set_irq(p->wakeup, is_irq_pending || is_fiq_pending);
}

static void vic_irq_handler(void *opaque, int irq, int level) {
    pmb887x_vic_t *p = (pmb887x_vic_t *) opaque;

    bool was_asserted = p->irq_state[irq].level != 0;

    vic_set_line_level(p, irq, level);
    if (was_asserted != (level != 0))
        vic_update_state(p);
}

static int vic_current_irq(pmb887x_vic_t *p) {
    int irq = p->pending_irq;

    if (irq < 0 || p->irq_depth >= VIC_FRAME_DEPTH)
        return -1;

    p->irq_frames[p->irq_depth].irq = irq;
    p->irq_frames[p->irq_depth].priority = p->irq_state[irq].priority;
    p->irq_depth++;
    vic_update_state(p);
    return irq;
}

static int vic_current_fiq(pmb887x_vic_t *p) {
    int irq = p->pending_fiq;

    if (irq < 0 || p->fiq_depth >= VIC_FRAME_DEPTH)
        return -1;

    p->fiq_frames[p->fiq_depth].irq = irq;
    p->fiq_frames[p->fiq_depth].priority = p->irq_state[irq].priority;
    p->fiq_depth++;
    vic_update_state(p);
    return irq;
}

static void vic_ack_irq(pmb887x_vic_t *p) {
    if (p->irq_depth)
        p->irq_depth--;
    if (!p->irq_depth)
        p->irq_con &= ~VIC_IRQ_CON_MASK_PRIORITY;
    vic_update_state(p);
}

static void vic_ack_fiq(pmb887x_vic_t *p) {
    if (p->fiq_depth)
        p->fiq_depth--;
    if (!p->fiq_depth)
        p->fiq_con &= ~VIC_FIQ_CON_MASK_PRIORITY;
    vic_update_state(p);
}

static uint64_t vic_io_read(void *opaque, hwaddr haddr, unsigned size) {
    pmb887x_vic_t *p = opaque;

    uint64_t value = 0;

    switch (haddr) {
        case VIC_ID:
            value = 0x0031C000 | p->revision;
            break;

        case VIC_FIQ_CON:
            value = vic_get_fiq_mask_priority(p) << VIC_FIQ_CON_MASK_PRIORITY_SHIFT;
            if (p->pending_fiq >= 0) {
                value |= p->irq_state[p->pending_fiq].priority << VIC_FIQ_CON_PRIORITY_SHIFT;
                value |= p->pending_fiq;
            }
            break;

        case VIC_IRQ_CON:
            value = vic_get_irq_mask_priority(p) << VIC_IRQ_CON_MASK_PRIORITY_SHIFT;
            if (p->pending_irq >= 0) {
                value |= p->irq_state[p->pending_irq].priority << VIC_IRQ_CON_PRIORITY_SHIFT;
                value |= p->pending_irq;
            }
            break;

        case VIC_IRQ_CURRENT: {
            int irq = vic_current_irq(p);
            value = irq >= 0 ? irq : 0;
            break;
        }

        case VIC_FIQ_CURRENT: {
            int irq = vic_current_fiq(p);
            value = irq >= 0 ? irq : 0;
            break;
        }

        case VIC_CON0 ... VIC_CON169:
        {
            uint32_t irq_n = (haddr - VIC_CON0) / 4;
            value = p->irq_state[irq_n].priority << VIC_CON_PRIORITY_SHIFT;
            if (p->irq_state[irq_n].fiq)
                value |= VIC_CON_FIQ;
            break;
        }

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
            break;
    }

    return value;
}

static void vic_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned _size) {
    pmb887x_vic_t *p = opaque;

    switch (haddr) {
        case VIC_IRQ_ACK:
            vic_ack_irq(p);
        break;

        case VIC_FIQ_ACK:
            vic_ack_fiq(p);
        break;

        case VIC_CON0 ... VIC_CON169:
        {
            uint32_t irq_n = (haddr - VIC_CON0) / 4;
            p->irq_state[irq_n].fiq = (value & VIC_CON_FIQ) != 0;
            p->irq_state[irq_n].priority = (value & VIC_CON_PRIORITY) >> VIC_CON_PRIORITY_SHIFT;
        }
        break;

        case VIC_IRQ_CON:
            p->irq_con = value & VIC_IRQ_CON_MASK_PRIORITY;
            break;

        case VIC_FIQ_CON:
            p->fiq_con = value & VIC_FIQ_CON_MASK_PRIORITY;
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08"PRIX64"\n", haddr, value);
            break;
    }

    vic_update_state(p);
}

static const MemoryRegionOps io_ops = {
    .read           = vic_io_read,
    .write          = vic_io_write,
    .endianness     = DEVICE_NATIVE_ENDIAN,
    .valid          = {
        .min_access_size    = 1,
        .max_access_size    = 4
    }
};

static void vic_init(Object *obj) {
    pmb887x_vic_t *p = PMB887X_VIC(obj);
    memory_region_init_io(&p->mmio, obj, &io_ops, p, "pmb887x-vic", VIC_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);

    p->pending_fiq = -1;
    p->pending_irq = -1;

    for (int i = 0; i < ARRAY_SIZE(p->irq_state); i++)
        p->irq_state[i].id = i;

    DEBUG_LOG(&p->dbg, "irq count: %d\n", IRQS_COUNT);

    qdev_init_gpio_in(DEVICE(obj), vic_irq_handler, IRQS_COUNT);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->parent_irq);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->parent_fiq);
    qdev_init_gpio_out_named(DEVICE(obj), &p->wakeup, "WAKEUP", 1);
}

static void vic_reset(DeviceState *dev) {
    pmb887x_vic_t *p = PMB887X_VIC(dev);

    for (int i = 0; i < IRQS_COUNT; i++) {
        p->irq_state[i].id = i;
        p->irq_state[i].fiq = false;
        p->irq_state[i].priority = 0;
        p->irq_state[i].level = 0;
    }
    bitmap_zero(p->asserted, IRQS_COUNT);

    p->fiq_con = 0;
    p->irq_con = 0;

    p->pending_irq = -1;
    p->pending_fiq = -1;
    p->irq_depth = 0;
    p->fiq_depth = 0;
    memset(p->irq_frames, 0, sizeof(p->irq_frames));
    memset(p->fiq_frames, 0, sizeof(p->fiq_frames));

    vic_update_state(p);
}

static const char *vic_debug_irq_suffix(const DebugChannel *ch, uint64_t offset) {
    const pmb887x_vic_t *p = container_of(ch, pmb887x_vic_t, dbg);
    if (offset < VIC_CON0)
        return NULL;

    uint64_t irq = (offset - VIC_CON0) / 4;
    if (irq >= p->irq_names_count || !p->irq_names[irq][0])
        return NULL;
    return p->irq_names[irq];
}

static void vic_realize(DeviceState *dev, Error **errp) {
    pmb887x_vic_t *p = PMB887X_VIC(dev);
    pmb887x_mod_debug_init(&p->dbg, dev, &p->mmio, &pmb887x_vic_regs);
    p->dbg.get_reg_suffix = vic_debug_irq_suffix;
    vic_update_state(p);
}

static const Property vic_properties[] = {
    DEFINE_PROP_UINT32("revision", pmb887x_vic_t, revision, 0),
    DEFINE_PROP_ARRAY("irq-names", pmb887x_vic_t, irq_names_count, irq_names, qdev_prop_string, char *),
};

static void vic_class_init(ObjectClass *klass, const void *data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    device_class_set_props(dc, vic_properties);
    device_class_set_legacy_reset(dc, vic_reset);
    dc->realize = vic_realize;
}

static const TypeInfo vic_info = {
    .name           = TYPE_PMB887X_VIC,
    .parent         = TYPE_SYS_BUS_DEVICE,
    .instance_size  = sizeof(pmb887x_vic_t),
    .instance_init  = vic_init,
    .class_init     = vic_class_init,
};

static void vic_register_types(void) {
    type_register_static(&vic_info);
}
type_init(vic_register_types);
