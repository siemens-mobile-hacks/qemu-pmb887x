/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/atomic.h"
#include "qemu/main-loop.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-properties.h"

#include "ctrl-regs.h"
#include "modules.h"

#define INT_ENABLE_MASK \
    (CTRL_INT_ENABLE_UNMAPPED_ACCESS | CTRL_INT_ENABLE_MEMORY_READ | CTRL_INT_ENABLE_MEMORY_WRITE | \
        CTRL_INT_ENABLE_DOORBELL | CTRL_INT_ENABLE_UNK1C_ZERO)
#define RUN_MASK (CTRL_RUN_RUN | CTRL_RUN_UNK1 | CTRL_RUN_HALT)
#define UNK18_CONSTANT_BITS (CTRL_UNK18_UNK0 | CTRL_UNK18_UNK8)
#define UNK1C_MASK (CTRL_UNK1C_UNK0 | CTRL_UNK1C_UNK8)
#define UNK1C_RESET_VALUE 0xFF0F

bool ati_dsp_ctrl_has_event(AtiDspCtrl *ctrl, enum AtiDspEvent event) {
    return qatomic_read(&ctrl->int_status) & BIT(event);
}

bool ati_dsp_ctrl_ignores_event(AtiDspCtrl *ctrl, enum AtiDspEvent event) {
    return ati_dsp_ctrl_has_event(ctrl, event) && !(qatomic_read(&ctrl->int_enable) & BIT(event));
}

/* INT_ENABLE acts at the moment of the event: a pending status bit raises no interrupt later. */
static void ctrl_raise(AtiDspCtrl *ctrl, uint32_t status) {
    qatomic_or(&ctrl->int_status, status);
    if (ctrl->int_enable & status)
        qemu_irq_pulse(ctrl->int_out);
}

static void ctrl_update_stall(AtiDspCtrl *ctrl) {
    bool is_running = (ctrl->run & (CTRL_RUN_RUN | CTRL_RUN_HALT)) == CTRL_RUN_RUN;

    qemu_set_irq(ctrl->stall_out, ctrl->is_in_reset || ctrl->is_hung || !is_running);
}

static void ctrl_handle_reset_line(void *opaque, int _line, int level) {
    AtiDspCtrl *ctrl = ATI_DSP_CTRL(opaque);

    qatomic_set(&ctrl->is_in_reset, level != 0);
    if (ctrl->is_in_reset)
        ctrl->is_hung = false;
    ctrl_update_stall(ctrl);
}

static void ctrl_handle_event(void *opaque, int event, int level) {
    AtiDspCtrl *ctrl = ATI_DSP_CTRL(opaque);

    if (!level)
        return;
    if (event == ATI_DSP_EVENT_BUS_HANG) {
        ctrl->is_hung = true;
        ctrl_update_stall(ctrl);
        return;
    }
    ctrl_raise(ctrl, BIT(event));
}

static uint64_t ctrl_read(void *opaque, hwaddr offset, unsigned _size) {
    AtiDspCtrl *ctrl = opaque;

    switch (offset) {
        case CTRL_UNK00:
            return qatomic_read(&ctrl->unk00);
        case CTRL_INT_ENABLE:
            return qatomic_read(&ctrl->int_enable);
        case CTRL_INT_STATUS:
            return qatomic_read(&ctrl->int_status);
        case CTRL_DOORBELL:
            return qatomic_read(&ctrl->doorbell);
        case CTRL_RUN:
            return qatomic_read(&ctrl->run);
        case CTRL_UNK18: {
            bool is_released = !qatomic_read(&ctrl->is_in_reset) && !(qatomic_read(&ctrl->run) & CTRL_RUN_HALT);

            return UNK18_CONSTANT_BITS | (is_released ? CTRL_UNK18_RELEASED : 0);
        }
        case CTRL_UNK1C:
            return qatomic_read(&ctrl->unk1c);
    }
    return 0;
}

static void ctrl_acknowledge(AtiDspCtrl *ctrl, uint32_t status) {
    if (!(ctrl->unk1c & CTRL_UNK1C_UNK8))
        status &= ~CTRL_INT_STATUS_UNK1C_ZERO;
    qatomic_and(&ctrl->int_status, ~status);
    if (status & (CTRL_INT_STATUS_MEMORY_READ | CTRL_INT_STATUS_MEMORY_WRITE))
        qemu_irq_pulse(ctrl->rearm_out);
}

static void ctrl_write_run(AtiDspCtrl *ctrl, uint32_t value) {
    qatomic_set(&ctrl->run, value & RUN_MASK);
    if (!ctrl->is_in_reset && (value & CTRL_RUN_RUN) && (value & CTRL_RUN_HALT))
        ctrl->is_hung = true;
    ctrl_update_stall(ctrl);
}

static void ctrl_write(void *opaque, hwaddr offset, uint64_t value, unsigned _size) {
    AtiDspCtrl *ctrl = opaque;

    BQL_LOCK_GUARD();

    switch (offset) {
        case CTRL_UNK00:
            qatomic_set(&ctrl->unk00, value & (ctrl->index ? CTRL_UNK00_UNK26 : CTRL_UNK00_UNK14));
            break;

        case CTRL_INT_ENABLE:
            qatomic_set(&ctrl->int_enable, value & INT_ENABLE_MASK);
            break;

        case CTRL_INT_STATUS:
            ctrl_acknowledge(ctrl, value);
            break;

        case CTRL_DOORBELL:
            qatomic_set(&ctrl->doorbell, (uint32_t) value);
            if (ctrl->doorbell)
                ctrl_raise(ctrl, CTRL_INT_STATUS_DOORBELL);
            break;

        case CTRL_RUN:
            ctrl_write_run(ctrl, value);
            break;

        case CTRL_UNK1C:
            qatomic_set(&ctrl->unk1c, value & UNK1C_MASK);
            if (!(ctrl->unk1c & CTRL_UNK1C_UNK8))
                ctrl_raise(ctrl, CTRL_INT_STATUS_UNK1C_ZERO);
            break;
    }
}

static const MemoryRegionOps ctrl_ops = {
    .read = ctrl_read,
    .write = ctrl_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 4,
        .max_access_size = 4,
    },
};

static void ctrl_reset_hold(Object *obj, ResetType _type) {
    AtiDspCtrl *ctrl = ATI_DSP_CTRL(obj);

    ctrl->is_hung = false;
    ctrl->unk00 = 0;
    ctrl->int_enable = 0;
    ctrl->int_status = 0;
    ctrl->doorbell = 0;
    ctrl->run = 0;
    ctrl->unk1c = UNK1C_RESET_VALUE;
    qemu_irq_pulse(ctrl->rearm_out);
    ctrl_update_stall(ctrl);
}

static void ctrl_init(Object *obj) {
    AtiDspCtrl *ctrl = ATI_DSP_CTRL(obj);
    DeviceState *dev = DEVICE(obj);

    qdev_init_gpio_in_named(dev, ctrl_handle_reset_line, "RESET", 1);
    qdev_init_gpio_in_named(dev, ctrl_handle_event, "EVENT", ATI_DSP_EVENTS);
    qdev_init_gpio_out_named(dev, &ctrl->stall_out, "STALL", 1);
    qdev_init_gpio_out_named(dev, &ctrl->int_out, "INT", 1);
    qdev_init_gpio_out_named(dev, &ctrl->rearm_out, "REARM", 1);
    memory_region_init_io(&ctrl->mmio, obj, &ctrl_ops, ctrl, "ati-dsp-ctrl", CTRL_IO_SIZE);
    memory_region_enable_lockless_io(&ctrl->mmio);
}

static void ctrl_realize(DeviceState *dev, Error **_errp) {
    AtiDspCtrl *ctrl = ATI_DSP_CTRL(dev);

    debug_channel_init_device_regs(&ctrl->dbg, dev, &ati_dsp_ctrl_debug_regs);
    debug_channel_attach_mr(&ctrl->dbg, &ctrl->mmio, 0);
}

static const Property ctrl_properties[] = {
    DEFINE_PROP_UINT8("index", AtiDspCtrl, index, 0),
};

static void ctrl_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    ResettableClass *rc = RESETTABLE_CLASS(klass);

    dc->realize = ctrl_realize;
    dc->user_creatable = false;
    rc->phases.hold = ctrl_reset_hold;
    device_class_set_props(dc, ctrl_properties);
}

static const TypeInfo ctrl_types[] = {
    {
        .name = TYPE_ATI_DSP_CTRL,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(AtiDspCtrl),
        .instance_init = ctrl_init,
        .class_init = ctrl_class_init,
    },
};

DEFINE_TYPES(ctrl_types)
