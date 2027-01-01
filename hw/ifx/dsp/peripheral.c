/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/rcu.h"
#include "qapi/error.h"

#include "hw/ifx/dsp/ext.h"
#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/wiring.h"

#define DSP_EXTERNAL_REGISTER_COUNT 4

typedef struct DspMmioWord DspMmioWord;

/* The regions are mapped once, so the region of a word is looked up once, like in a TLB entry. */
struct DspMmioWord {
    MemoryRegion *mr;
    hwaddr offset;
};

struct DspBus {
    struct rcu_head rcu;
    DspRuntime *runtime;
    Object *container;
    IfxDspExt *ext;
    DeviceState *core;
    MemoryRegion mmio;
    AddressSpace mmio_as;
    DspTime time;
    IfxDspPeripheralConfig unknown_config;
    DspMmioWord *mmio_words;
    DspMmioWord external_words[DSP_EXTERNAL_REGISTER_COUNT];
    DspPeripheral **peripherals;
    size_t peripheral_count;
};

static void dsp_bus_timers_changed(void *opaque) {
    DspBus *bus = opaque;
    dsp_runtime_request_exit(bus->runtime);
}

static void dsp_bus_create_peripheral(
    DspBus *bus,
    const IfxDspPeripheralConfig *config,
    uint16_t hardware_version,
    const DebugChannel *dbg
) {
    DeviceState *dev = qdev_new(config->type);
    DspPeripheral *peripheral = IFX_DSP_PERIPHERAL(dev);

    peripheral->config = config;
    peripheral->hardware_version = hardware_version;
    peripheral->runtime = bus->runtime;
    peripheral->time = &bus->time;
    peripheral->parent_dbg = dbg;
    object_property_add_child(bus->container, config->name, OBJECT(dev));
    bus->peripherals[bus->peripheral_count++] = peripheral;
}

DeviceState *dsp_bus_get_device(const DspBus *bus, const char *name) {
    if (strcmp(name, "EXT") == 0)
        return DEVICE(bus->ext);
    if (strcmp(name, "CORE") == 0)
        return bus->core;
    return DEVICE(object_resolve_path_component(bus->container, name));
}

static void dsp_bus_connect_wires(const DspBus *bus, const IfxDspConfig *config, bool gpios) {
    for (size_t i = 0; i < config->wire_count; i++) {
        const IfxWire *wire = &config->wires[i];

        if ((wire->kind == IFX_WIRE_CONNECT) == gpios)
            ifx_wiring_connect(wire, dsp_bus_get_device(bus, wire->out_device),
                dsp_bus_get_device(bus, wire->in_device));
    }
}

static void dsp_bus_create_peripherals(DspBus *bus, const IfxDspConfig *config, const DebugChannel *dbg) {
    bus->peripherals = g_new0(DspPeripheral *, config->peripheral_count + 1);
    dsp_bus_create_peripheral(bus, &bus->unknown_config, config->hardware_version, dbg);
    for (size_t i = 0; i < config->peripheral_count; i++)
        dsp_bus_create_peripheral(bus, &config->peripherals[i], config->hardware_version, dbg);

    dsp_bus_connect_wires(bus, config, false);
    for (size_t i = 0; i < bus->peripheral_count; i++)
        sysbus_realize_and_unref(SYS_BUS_DEVICE(bus->peripherals[i]), &error_abort);
    dsp_bus_connect_wires(bus, config, true);
}

static void dsp_bus_map(DspBus *bus, DspPeripheral *peripheral, int priority) {
    hwaddr offset = (peripheral->config->base - bus->unknown_config.base) * sizeof(uint16_t);
    memory_region_add_subregion_overlap(&bus->mmio, offset, &peripheral->mmio, priority);
}

static void dsp_bus_cache_mmio_words(DspBus *bus) {
    bus->mmio_words = g_new(DspMmioWord, bus->unknown_config.size);
    for (size_t i = 0; i < bus->unknown_config.size; i++) {
        MemoryRegionSection section = memory_region_find(&bus->mmio, i * sizeof(uint16_t), sizeof(uint16_t));

        for (int is_write = 0; is_write <= 1; is_write++) {
            g_assert(memory_region_access_valid(section.mr, section.offset_within_region, sizeof(uint16_t), is_write,
                MEMTXATTRS_UNSPECIFIED));
        }
        bus->mmio_words[i].mr = section.mr;
        bus->mmio_words[i].offset = section.offset_within_region;
        memory_region_unref(section.mr);
    }
}

static void dsp_bus_map_external_registers(DspBus *bus, const IfxDspConfig *config) {
    for (size_t i = 0; i < config->external_count; i++) {
        const IfxDspExternal *external = &config->externals[i];
        DspPeripheral *peripheral = IFX_DSP_PERIPHERAL(dsp_bus_get_device(bus, external->peripheral));

        g_assert(peripheral->class->external_ops != NULL);
        g_assert(external->index < ARRAY_SIZE(bus->external_words));
        bus->external_words[external->index].mr = &peripheral->external;
    }
}

DspBus *dsp_bus_create(
    const IfxDspConfig *config,
    Object *parent,
    DspRuntime *runtime,
    IfxDspExt *ext,
    DeviceState *core,
    const DebugChannel *dbg
) {
    DspBus *bus = g_new0(DspBus, 1);
    uint64_t mmio_bytes = config->mmio_size * sizeof(uint16_t);

    bus->runtime = runtime;
    bus->ext = ext;
    bus->core = core;
    bus->unknown_config = (IfxDspPeripheralConfig) {
        .name = "UNKNOWN",
        .type = TYPE_IFX_DSP_UNKNOWN,
        .base = config->mmio_base,
        .size = config->mmio_size,
    };
    bus->container = object_property_add_new_container(parent, "peripherals");
    memory_region_init(&bus->mmio, bus->container, "ifx-dsp-data-mmio", mmio_bytes);
    dsp_time_init(&bus->time, dsp_bus_timers_changed, bus);
    dsp_bus_create_peripherals(bus, config, dbg);

    for (size_t i = 0; i < bus->peripheral_count; i++)
        dsp_bus_map(bus, bus->peripherals[i], bus->peripherals[i]->config == &bus->unknown_config ? -1 : 0);
    address_space_init(&bus->mmio_as, &bus->mmio, "ifx-dsp-data-mmio");
    dsp_bus_cache_mmio_words(bus);
    dsp_bus_map_external_registers(bus, config);
    return bus;
}

void dsp_bus_destroy(DspBus *bus) {
    address_space_destroy(&bus->mmio_as);
    for (size_t i = 0; i < bus->peripheral_count; i++) {
        memory_region_del_subregion(&bus->mmio, &bus->peripherals[i]->mmio);
        object_unparent(OBJECT(bus->peripherals[i]));
    }
    object_unparent(bus->container);
    dsp_time_cleanup(&bus->time);
    g_free(bus->mmio_words);
    g_free(bus->peripherals);
    g_free_rcu(bus, rcu);
}

void dsp_bus_reset(DspBus *bus) {
    for (size_t i = 0; i < bus->peripheral_count; i++)
        device_cold_reset(DEVICE(bus->peripherals[i]));
    device_cold_reset(DEVICE(bus->ext));
}

void dsp_bus_set_position(DspBus *bus, int64_t position_ns) {
    dsp_time_set_anchor(&bus->time, position_ns, bus->time.clock_hz);

    for (size_t i = 0; i < bus->peripheral_count; i++)
        dsp_peripheral_restart_time(bus->peripherals[i]);
}

void dsp_bus_set_clocks(DspBus *bus, const DspClocks *clocks, int64_t position_ns) {
    if (bus->time.clock_hz != clocks->core_hz)
        dsp_time_set_anchor(&bus->time, MAX(position_ns, dsp_time_get_ns(&bus->time)), clocks->core_hz);

    dsp_ext_set_clocks(bus->ext, clocks);
}

void dsp_bus_advance(DspBus *bus, size_t cycles) {
    dsp_time_advance(&bus->time, cycles);
}

size_t dsp_bus_get_cycles_until_event(DspBus *bus) {
    return dsp_time_get_cycles_until_event(&bus->time);
}

bool dsp_bus_needs_core_catchup(const DspBus *bus) {
    for (size_t i = 0; i < bus->peripheral_count; i++) {
        DspPeripheral *peripheral = bus->peripherals[i];

        if (peripheral->class->is_active != NULL && peripheral->class->is_active(peripheral))
            return true;
    }
    return false;
}

uint16_t dsp_bus_read(DspBus *bus, uint16_t address) {
    const DspMmioWord *word = &bus->mmio_words[address - bus->unknown_config.base];
    return word->mr->ops->read(word->mr->opaque, word->offset, sizeof(uint16_t));
}

void dsp_bus_write(DspBus *bus, uint16_t address, uint16_t value) {
    const DspMmioWord *word = &bus->mmio_words[address - bus->unknown_config.base];

    word->mr->ops->write(word->mr->opaque, word->offset, value, sizeof(uint16_t));
}

uint16_t dsp_bus_external_read(DspBus *bus, size_t index) {
    const DspMmioWord *word = &bus->external_words[index];

    if (word->mr == NULL)
        return 0;
    return word->mr->ops->read(word->mr->opaque, word->offset, sizeof(uint16_t));
}

void dsp_bus_external_write(DspBus *bus, size_t index, uint16_t value) {
    const DspMmioWord *word = &bus->external_words[index];

    if (word->mr != NULL)
        word->mr->ops->write(word->mr->opaque, word->offset, value, sizeof(uint16_t));
}

void dsp_bus_commit(DspBus *bus, int64_t idle_until_ns) {
    dsp_time_commit(&bus->time, idle_until_ns);
}
