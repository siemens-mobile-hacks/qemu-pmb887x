/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "qapi/error.h"
#include "hw/core/qdev-clock.h"

#include "hw/ifx/dsp/ext.h"

const char *const dsp_gsm_line_names[DSP_EXT_GSM_LINE_COUNT] = {
    "EQON",
    "MONON",
    "SCON",
    "FCON",
    "RXON",
    "TXON",
    "CODON",
    "FRAME",
    "SYSMCU",
    "MONON2",
    "TPU14",
    "TPU15",
};

static void ext_set_line(qemu_irq line, uint16_t *levels, size_t index, bool level) {
    uint16_t new_levels = deposit32(*levels, index, 1, level);

    if (new_levels == *levels)
        return;
    *levels = new_levels;
    qemu_set_irq(line, level);
}

void dsp_ext_set_input(IfxDspExt *ext, size_t index, bool level) {
    g_assert(index < ARRAY_SIZE(ext->inputs));
    ext_set_line(ext->inputs[index], &ext->input_levels, index, level);
}

void dsp_ext_set_gsm_line(IfxDspExt *ext, size_t index, bool level) {
    g_assert(index < ARRAY_SIZE(ext->gsm_lines));
    ext_set_line(ext->gsm_lines[index], &ext->gsm_levels, index, level);
}

void dsp_ext_set_clocks(IfxDspExt *ext, const DspClocks *clocks) {
    clock_update_hz(ext->peripheral_clock, clocks->peripheral_hz);
    clock_update_hz(ext->afe_clock, clocks->afe_hz);
    clock_update_hz(ext->baseband_clock, clocks->baseband_hz);
}

static void ext_handle_mcu_interrupt(void *opaque, int n, int level) {
    IfxDspExt *ext = opaque;

    if (level)
        ext->mcu_interrupts |= BIT(n);
}

static void ext_handle_output(void *opaque, int n, int level) {
    IfxDspExt *ext = opaque;

    ext->output_levels = deposit32(ext->output_levels, n, 1, level);
    ext->output_changes |= BIT(n);
}

static void ext_reset(DeviceState *dev) {
    IfxDspExt *ext = IFX_DSP_EXT(dev);

    ext->mcu_interrupts = 0;
    ext->output_changes = 0;
}

static void ext_init(Object *obj) {
    DeviceState *dev = DEVICE(obj);
    IfxDspExt *ext = IFX_DSP_EXT(obj);

    ext->time = IFX_DSP_TIME(object_new(TYPE_IFX_DSP_TIME));
    object_property_add_child(obj, "TIME", OBJECT(ext->time));
    object_unref(OBJECT(ext->time));
    ext->peripheral_clock = qdev_init_clock_out(dev, "PERIPHERAL");
    ext->afe_clock = qdev_init_clock_out(dev, "AFE");
    ext->baseband_clock = qdev_init_clock_out(dev, "BASEBAND");
    ext->ms_clock = qdev_init_clock_out(dev, "MS");
    qdev_init_gpio_out_named(dev, ext->requests, "INT", ARRAY_SIZE(ext->requests));
    qdev_init_gpio_out_named(dev, ext->inputs, "DSPIN", ARRAY_SIZE(ext->inputs));
    for (size_t i = 0; i < ARRAY_SIZE(ext->gsm_lines); i++)
        qdev_init_gpio_out_named(dev, &ext->gsm_lines[i], dsp_gsm_line_names[i], 1);
    qdev_init_gpio_in_named(dev, ext_handle_mcu_interrupt, "TOMCU", IFX_DSP_MCU_INT_COUNT);
    qdev_init_gpio_in_named(dev, ext_handle_output, "DSPOUT", DSP_EXT_OUTPUT_COUNT);
}

static void ext_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, ext_reset);
    dc->user_creatable = false;
}

IfxDspExt *dsp_ext_create(DeviceState *dsp, MemoryRegion *mcu_memory) {
    DeviceState *dev = qdev_new(TYPE_IFX_DSP_EXT);
    BusState *bus;

    object_property_add_child(OBJECT(dsp), "ext", OBJECT(dev));
    QLIST_FOREACH(bus, &dsp->child_bus, sibling)
        object_property_add_const_link(OBJECT(dev), bus->name, OBJECT(bus));
    if (mcu_memory != NULL)
        object_property_add_const_link(OBJECT(dev), "MCU_MEMORY", OBJECT(mcu_memory));
    qdev_realize_and_unref(dev, NULL, &error_abort);
    return IFX_DSP_EXT(dev);
}

static const TypeInfo ext_info = {
    .name = TYPE_IFX_DSP_EXT,
    .parent = TYPE_DEVICE,
    .instance_size = sizeof(IfxDspExt),
    .instance_init = ext_init,
    .class_init = ext_class_init,
};

static void ext_register_types(void) {
    type_register_static(&ext_info);
}
type_init(ext_register_types)
