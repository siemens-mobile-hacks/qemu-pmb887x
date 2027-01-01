/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qapi/error.h"

#include "hw/ifx/dsp/peripheral.h"
#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/wiring.h"

static const IfxDspPeripheralConfig dsp_unknown_config = {
    .name = "UNKNOWN",
    .type = TYPE_IFX_DSP_UNKNOWN,
    .base = 0,
    .size = IFX_DSP_ADDRESS_SPACE_WORDS,
};

static DeviceState *dsp_peripherals_get(Object *peripherals, const char *name) {
    return DEVICE(object_resolve_path_component(peripherals, name));
}

static void dsp_create_peripheral(
    Object *peripherals,
    const IfxDspPeripheralConfig *config,
    DspTime *time,
    const DebugChannel *dbg
) {
    DeviceState *dev = qdev_new(config->type);
    DspPeripheral *peripheral = IFX_DSP_PERIPHERAL(dev);

    peripheral->config = config;
    peripheral->parent_dbg = dbg;
    object_property_set_link(OBJECT(dev), "time", OBJECT(time), &error_abort);
    object_property_add_child(peripherals, config->name, OBJECT(dev));
}

static void dsp_set_properties(Object *peripherals, const IfxDspConfig *config) {
    for (size_t i = 0; i < config->property_count; i++) {
        const IfxProperty *property = &config->properties[i];
        Object *peripheral = OBJECT(dsp_peripherals_get(peripherals, property->device));

        object_property_parse(peripheral, property->name, property->value, &error_abort);
    }
}

static void dsp_map_ram(DspPeripheral *peripheral, IfxDspCore *core) {
    const IfxDspPeripheralConfig *config = peripheral->config;

    dsp_core_map_region(core, config->ram_base, &peripheral->ram_region, 0);
    if (config->ram_period == 0)
        return;

    size_t repeat_count = DSP_RAM_WINDOW_WORDS / config->ram_period - 1;
    g_assert(repeat_count <= ARRAY_SIZE(peripheral->ram_repeats));
    for (size_t i = 0; i < repeat_count; i++) {
        MemoryRegion *repeat = &peripheral->ram_repeats[i];

        memory_region_init_alias(repeat, OBJECT(peripheral), "ram-repeat", &peripheral->ram_region, 0,
            memory_region_size(&peripheral->ram_region));
        dsp_core_map_region(core, config->ram_base + (i + 1) * config->ram_period, repeat, 0);
    }
}

static void dsp_realize_peripheral(Object *peripherals, const IfxDspPeripheralConfig *config, IfxDspCore *core) {
    DeviceState *dev = dsp_peripherals_get(peripherals, config->name);
    DspPeripheral *peripheral = IFX_DSP_PERIPHERAL(dev);
    int priority = config == &dsp_unknown_config ? -1 : 0;

    sysbus_realize_and_unref(SYS_BUS_DEVICE(dev), &error_abort);
    dsp_core_map_region(core, config->base, &peripheral->mmio, priority);
    if (config->ram_size != 0)
        dsp_map_ram(peripheral, core);
}

static DeviceState *dsp_get_wire_device(Object *peripherals, IfxDspExt *ext, IfxDspCore *core, const char *name) {
    if (strcmp(name, "EXT") == 0)
        return DEVICE(ext);
    if (strcmp(name, "CORE") == 0)
        return DEVICE(core);
    return dsp_peripherals_get(peripherals, name);
}

static void dsp_connect_wires(
    Object *peripherals,
    const IfxDspConfig *config,
    IfxDspExt *ext,
    IfxDspCore *core,
    bool gpios
) {
    for (size_t i = 0; i < config->wire_count; i++) {
        const IfxWire *wire = &config->wires[i];

        if ((wire->kind == IFX_WIRE_CONNECT) == gpios)
            ifx_wiring_connect(wire, dsp_get_wire_device(peripherals, ext, core, wire->out_device),
                dsp_get_wire_device(peripherals, ext, core, wire->in_device));
    }
}

static void dsp_map_external_registers(Object *peripherals, const IfxDspConfig *config, IfxDspCore *core) {
    for (size_t i = 0; i < config->external_count; i++) {
        const IfxDspExternal *external = &config->externals[i];
        DspPeripheral *peripheral = IFX_DSP_PERIPHERAL(dsp_peripherals_get(peripherals, external->peripheral));

        g_assert(peripheral->class->external_ops != NULL);
        dsp_core_map_external(core, external->index, &peripheral->external);
    }
}

Object *dsp_peripherals_create(
    Object *dsp,
    const IfxDspConfig *config,
    IfxDspExt *ext,
    IfxDspCore *core,
    const DebugChannel *dbg
) {
    Object *peripherals = object_property_add_new_container(dsp, "peripherals");

    dsp_create_peripheral(peripherals, &dsp_unknown_config, ext->time, dbg);
    for (size_t i = 0; i < config->peripheral_count; i++)
        dsp_create_peripheral(peripherals, &config->peripherals[i], ext->time, dbg);

    dsp_set_properties(peripherals, config);
    /* Clocks and links must be there before realize, GPIOs may need the realized device. */
    dsp_connect_wires(peripherals, config, ext, core, false);
    dsp_realize_peripheral(peripherals, &dsp_unknown_config, core);
    for (size_t i = 0; i < config->peripheral_count; i++)
        dsp_realize_peripheral(peripherals, &config->peripherals[i], core);
    dsp_connect_wires(peripherals, config, ext, core, true);

    dsp_map_external_registers(peripherals, config, core);
    dsp_core_finish_map(core);
    return peripherals;
}

void dsp_peripherals_reset(Object *peripherals, const IfxDspConfig *config) {
    for (size_t i = 0; i < config->peripheral_count; i++)
        device_cold_reset(dsp_peripherals_get(peripherals, config->peripherals[i].name));
}
