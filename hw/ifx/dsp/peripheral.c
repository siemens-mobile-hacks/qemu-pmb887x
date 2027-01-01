/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "qemu/rcu.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/split-irq.h"
#include "qapi/error.h"

#include "hw/ifx/dsp.h"
#include "hw/ifx/dsp/ext.h"
#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"
#include "hw/ifx/wiring.h"

#define DSP_EXTERNAL_COUNT      4
#define IRQ_SOURCE_COUNT        3
#define IRQ_SOURCE(group, flag) ((group) * 16 + (flag))
#define INTERRUPT_GROUP_COUNT   4
#define DSPIN_INTERRUPT_GROUP   2

#define E001_INT_FINTB0_I2S3TX_SHIFT    4

typedef struct DspGsmInterrupts DspGsmInterrupts;
typedef struct DspMmioWord DspMmioWord;
typedef struct DspPeripheralType DspPeripheralType;
typedef struct DspWiring DspWiring;

struct DspPeripheralType {
    const char *name;
    size_t irq_count;
    uint8_t irq_sources[IRQ_SOURCE_COUNT];
};

/* The interrupt flags of the edges of a line, 0 for an edge without an interrupt. */
struct DspGsmInterrupts {
    const char *line;
    uint8_t group;
    uint16_t high_flags;
    uint16_t low_flags;
};

struct DspWiring {
    const DspPeripheralType *types;
    const char *interrupt_groups[INTERRUPT_GROUP_COUNT];
    uint8_t request_sources[DSP_EXT_REQUEST_COUNT];
    DspGsmInterrupts gsm_interrupts[DSP_EXT_GSM_LINE_COUNT];
};

/* The regions are mapped once, so the region of a word is looked up once, like in a TLB entry. */
struct DspMmioWord {
    MemoryRegion *mr;
    hwaddr offset;
};

struct DspBus {
    struct rcu_head rcu;
    const DebugChannel *dbg;
    const DspWiring *wiring;
    DspRuntime *runtime;
    IfxDspExt *ext;
    Object *container;
    MemoryRegion mmio;
    AddressSpace mmio_as;
    DspTime time;
    IfxDspPeripheralConfig unknown_config;
    DspMmioWord *mmio_words;
    DspMmioWord external_words[DSP_EXTERNAL_COUNT];
    DspPeripheral **peripherals;
    size_t peripheral_count;
    DeviceState *baseband;
    DeviceState *control;
    DeviceState *interrupt;
    DeviceState *modulator;
    size_t i2s_count;
};

static const DspPeripheralType PERIPHERAL_TYPES[] = {
    [IFX_DSP_PERIPHERAL_ACS] = { TYPE_IFX_DSP_UNKNOWN },
    [IFX_DSP_PERIPHERAL_AFE] = {
        TYPE_IFX_DSP_AFE, 2, {
            IRQ_SOURCE(1, TEAK_INT_FINTB0_VBRX_SHIFT),
            IRQ_SOURCE(1, TEAK_INT_FINTB0_VBTX_SHIFT),
        },
    },
    [IFX_DSP_PERIPHERAL_BASEBAND] = {
        TYPE_IFX_DSP_BASEBAND, 1, { IRQ_SOURCE(0, TEAK_INT_FINTA0_BB_FULL_SHIFT) },
    },
    [IFX_DSP_PERIPHERAL_CHANNEL_DECODER] = {
        TYPE_IFX_DSP_CHDEC, 1, { IRQ_SOURCE(0, TEAK_INT_FINTA0_CHADEC_SHIFT) },
    },
    [IFX_DSP_PERIPHERAL_CIPHER] = {
        TYPE_IFX_DSP_CIPHER, 1, { IRQ_SOURCE(2, TEAK_INT_FINT1_CIPH_SHIFT) },
    },
    [IFX_DSP_PERIPHERAL_DSP] = { TYPE_IFX_DSP_CONTROL },
    [IFX_DSP_PERIPHERAL_EQUALIZER] = {
        TYPE_IFX_DSP_EQUALIZER, 1, { IRQ_SOURCE(0, TEAK_INT_FINTA0_EQ_SHIFT) },
    },
    [IFX_DSP_PERIPHERAL_I2S] = {
        TYPE_IFX_DSP_I2S, 2, {
            IRQ_SOURCE(1, TEAK_INT_FINTB0_I2S1TX_SHIFT),
            IRQ_SOURCE(1, TEAK_INT_FINTB0_I2S1RX_SHIFT),
        },
    },
    [IFX_DSP_PERIPHERAL_I2S_TX] = {
        TYPE_IFX_DSP_I2S_TX, 1, { IRQ_SOURCE(1, TEAK_INT_FINTB0_I2S3TX_SHIFT) },
    },
    [IFX_DSP_PERIPHERAL_INTERRUPT] = { TYPE_IFX_DSP_INT },
    [IFX_DSP_PERIPHERAL_MCS] = { TYPE_IFX_DSP_MCS },
    [IFX_DSP_PERIPHERAL_MODULATOR] = {
        TYPE_IFX_DSP_MODULATOR, 1, { IRQ_SOURCE(0, TEAK_INT_FINTA0_MODU_SHIFT) },
    },
    [IFX_DSP_PERIPHERAL_SSC] = {
        TYPE_IFX_DSP_SSC, 3, {
            IRQ_SOURCE(1, TEAK_INT_FINTB0_SSC1RX_SHIFT),
            IRQ_SOURCE(1, TEAK_INT_FINTB0_SSC1TX_SHIFT),
            IRQ_SOURCE(1, TEAK_INT_FINTB0_SSC1ERR_SHIFT),
        },
    },
    [IFX_DSP_PERIPHERAL_TIMER1] = {
        TYPE_IFX_DSP_TIMER1, 2, {
            IRQ_SOURCE(2, TEAK_INT_FINT1_TMR10_SHIFT),
            IRQ_SOURCE(2, TEAK_INT_FINT1_TMR11_SHIFT),
        },
    },
    [IFX_DSP_PERIPHERAL_TIMER2] = {
        TYPE_IFX_DSP_TIMER2, 1, { IRQ_SOURCE(2, TEAK_INT_FINT1_TMR2_SHIFT) },
    },
    [IFX_DSP_PERIPHERAL_XBIU] = { TYPE_IFX_DSP_UNKNOWN },
};

static const DspPeripheralType A030_PERIPHERAL_TYPES[] = {
    [IFX_DSP_PERIPHERAL_ACS] = { TYPE_IFX_DSP_UNKNOWN },
    [IFX_DSP_PERIPHERAL_AFE] = { TYPE_IFX_DSP_UNKNOWN },
    [IFX_DSP_PERIPHERAL_BASEBAND] = { TYPE_IFX_DSP_UNKNOWN },
    [IFX_DSP_PERIPHERAL_CIPHER] = {
        TYPE_IFX_DSP_CIPHER, 1, { IRQ_SOURCE(1, TEAK_INTERRUPTv2_FINT1_CIPH_SHIFT) },
    },
    [IFX_DSP_PERIPHERAL_DSP] = { TYPE_IFX_DSP_CONTROL_V3 },
    [IFX_DSP_PERIPHERAL_I2S_TX] = { TYPE_IFX_DSP_UNKNOWN },
    [IFX_DSP_PERIPHERAL_INTERRUPT] = { TYPE_IFX_DSP_INT_V2 },
    [IFX_DSP_PERIPHERAL_MCS] = { TYPE_IFX_DSP_MCS },
    [IFX_DSP_PERIPHERAL_MODULATOR] = {
        TYPE_IFX_DSP_MODULATOR, 1, { IRQ_SOURCE(1, TEAK_INTERRUPTv2_FINT1_MODU_SHIFT) },
    },
    [IFX_DSP_PERIPHERAL_TIMER1] = {
        TYPE_IFX_DSP_TIMER1, 2, {
            IRQ_SOURCE(1, TEAK_INTERRUPTv2_FINT1_TMR10_SHIFT),
            IRQ_SOURCE(1, TEAK_INTERRUPTv2_FINT1_TMR11_SHIFT),
        },
    },
    [IFX_DSP_PERIPHERAL_TIMER2] = {
        TYPE_IFX_DSP_TIMER2, 1, { IRQ_SOURCE(1, TEAK_INTERRUPTv2_FINT1_TMR2_SHIFT) },
    },
    [IFX_DSP_PERIPHERAL_XBIU] = { TYPE_IFX_DSP_UNKNOWN },
};

static const DspPeripheralType I2S2_TYPE = {
    TYPE_IFX_DSP_I2S, 2, {
        IRQ_SOURCE(1, TEAK_INT_FINTB0_I2S2TX_SHIFT),
        IRQ_SOURCE(1, TEAK_INT_FINTB0_I2S2RX_SHIFT),
    },
};
static const DspPeripheralType E001_I2S_TX_TYPE = {
    TYPE_IFX_DSP_I2S_TX, 1, { IRQ_SOURCE(1, E001_INT_FINTB0_I2S3TX_SHIFT) },
};
static const DspPeripheralType UNKNOWN_TYPE = { TYPE_IFX_DSP_UNKNOWN };

static const DspWiring TEAK_WIRING = {
    .types = PERIPHERAL_TYPES,
    .interrupt_groups = { "FINTA0", "FINTB0", "FINT1", "FINT2" },
    .request_sources = {
        IRQ_SOURCE(0, TEAK_INT_FINTA0_MCU0_SHIFT),
        IRQ_SOURCE(0, TEAK_INT_FINTA0_MCU1_SHIFT),
        IRQ_SOURCE(0, TEAK_INT_FINTA0_MCU2_SHIFT),
        IRQ_SOURCE(0, TEAK_INT_FINTA0_MCU3_SHIFT),
    },
    .gsm_interrupts = {
        { "EQON", 0, TEAK_INT_FINTA0_BBHI, TEAK_INT_FINTA0_BBLO },
        { "MONON", 0, TEAK_INT_FINTA0_BBHI, TEAK_INT_FINTA0_BBLO },
        { "SCON", 0, TEAK_INT_FINTA0_BBHI, TEAK_INT_FINTA0_BBLO },
        { "FCON", 0, TEAK_INT_FINTA0_BBHI, TEAK_INT_FINTA0_BBLO },
        { "CODON", 0, TEAK_INT_FINTA0_CODONHI, TEAK_INT_FINTA0_CODONLO },
        { "FRAME", 0, TEAK_INT_FINTA0_FRAME },
        { "SYSMCU", 1, TEAK_INT_FINTB0_SYSMCU },
    },
};
static const DspWiring A030_WIRING = {
    .types = A030_PERIPHERAL_TYPES,
    .interrupt_groups = { "FINT0", "FINT1", "FINT2" },
    .request_sources = {
        IRQ_SOURCE(0, TEAK_INTERRUPTv2_FINT0_MCU0_SHIFT),
        IRQ_SOURCE(0, TEAK_INTERRUPTv2_FINT0_MCU1_SHIFT),
        IRQ_SOURCE(0, TEAK_INTERRUPTv2_FINT0_MCU2_SHIFT),
        IRQ_SOURCE(1, TEAK_INTERRUPTv2_FINT1_MCU3_SHIFT),
    },
    .gsm_interrupts = {
        { "EQON", 0, TEAK_INTERRUPTv2_FINT0_EQSTART, TEAK_INTERRUPTv2_FINT0_EQSTOP },
        { "MONON", 0, TEAK_INTERRUPTv2_FINT0_MONSTART },
        { "SCON", 0, TEAK_INTERRUPTv2_FINT0_SCSTART },
        { "FCON", 0, TEAK_INTERRUPTv2_FINT0_FCSTART, TEAK_INTERRUPTv2_FINT0_FCSTOP },
        { "CODON", 0, TEAK_INTERRUPTv2_FINT0_TXSTART, TEAK_INTERRUPTv2_FINT0_TXSTOP },
        { "TPU14", 1, TEAK_INTERRUPTv2_FINT1_TPU14 },
        { "TPU15", 1, TEAK_INTERRUPTv2_FINT1_TPU15 },
    },
};

static const IfxWire BUS_LINKS[] = {
    { IFX_WIRE_LINK, "AFE",  "ep-bus",   0, "EXT", "AFE_EP",   0 },
    { IFX_WIRE_LINK, "AFE",  "eppa-bus", 0, "EXT", "AFE_EPPA", 0 },
    { IFX_WIRE_LINK, "AFE",  "mic1-bus", 0, "EXT", "AFE_MIC1", 0 },
    { IFX_WIRE_LINK, "AFE",  "mic2-bus", 0, "EXT", "AFE_MIC2", 0 },
    { IFX_WIRE_LINK, "BB",   "iq-bus",   0, "EXT", "IQ_RX",    0 },
    { IFX_WIRE_LINK, "MOD",  "iq-bus",   0, "EXT", "IQ_RX",    0 },
    { IFX_WIRE_LINK, "SSC",  "bus",      0, "EXT", "SSC",      0 },
    { IFX_WIRE_LINK, "I2S1", "tx-bus",   0, "EXT", "I2S1_TX",  0 },
    { IFX_WIRE_LINK, "I2S1", "rx-bus",   0, "EXT", "I2S1_RX",  0 },
    { IFX_WIRE_LINK, "I2S2", "tx-bus",   0, "EXT", "I2S2_TX",  0 },
    { IFX_WIRE_LINK, "I2S2", "rx-bus",   0, "EXT", "I2S2_RX",  0 },
};

static const DspPeripheralType *dsp_bus_get_peripheral_type(
    const DspBus *bus,
    const IfxDspPeripheralConfig *config,
    uint16_t hardware_version
) {
    if (config->type == IFX_DSP_PERIPHERAL_I2S && bus->i2s_count == 1)
        return &I2S2_TYPE;
    if (config->type == IFX_DSP_PERIPHERAL_I2S_TX && hardware_version == IFX_DSP_HW_VERSION_E001)
        return &E001_I2S_TX_TYPE;
    return &bus->wiring->types[config->type];
}

static void dsp_bus_timers_changed(void *opaque) {
    DspBus *bus = opaque;
    dsp_runtime_request_exit(bus->runtime);
}

static Clock *dsp_bus_get_clock(const DspBus *bus, IfxDspPeripheralType type) {
    switch (type) {
        case IFX_DSP_PERIPHERAL_AFE:
            return bus->ext->afe_clock;
        case IFX_DSP_PERIPHERAL_BASEBAND:
            return bus->ext->baseband_clock;
        default:
            return bus->ext->peripheral_clock;
    }
}

static void dsp_bus_connect_interrupt(
    const DspBus *bus,
    DeviceState *out,
    const char *line,
    int n,
    uint8_t source,
    const char *edge
) {
    g_autofree char *input = g_strdup_printf("%s_%s", bus->wiring->interrupt_groups[source / 16], edge);

    split_irq_connect_gpio_out(out, line, n, qdev_get_gpio_in_named(bus->interrupt, input, source % 16));
}

static DeviceState *dsp_bus_create_peripheral(
    DspBus *bus,
    const DspPeripheralType *type,
    const IfxDspPeripheralConfig *config,
    uint16_t hardware_version
) {
    DeviceState *dev = qdev_new(type->name);
    SysBusDevice *sbd = SYS_BUS_DEVICE(dev);
    DspPeripheral *peripheral = IFX_DSP_PERIPHERAL(dev);

    peripheral->config = config;
    peripheral->hardware_version = hardware_version;
    peripheral->runtime = bus->runtime;
    peripheral->time = &bus->time;
    peripheral->parent_dbg = bus->dbg;
    qdev_connect_clock_in(dev, "CLK", dsp_bus_get_clock(bus, config->type));
    qdev_connect_clock_in(dev, "MS_CLK", bus->ext->ms_clock);
    object_property_add_child(bus->container, config->name, OBJECT(dev));
    for (size_t i = 0; i < ARRAY_SIZE(BUS_LINKS); i++)
        if (g_str_equal(BUS_LINKS[i].out_device, config->name))
            ifx_wiring_connect(&BUS_LINKS[i], dev, DEVICE(bus->ext));
    sysbus_realize_and_unref(sbd, &error_abort);
    for (size_t i = 0; i < type->irq_count; i++)
        dsp_bus_connect_interrupt(bus, dev, SYSBUS_DEVICE_GPIO_IRQ, i, type->irq_sources[i], "RISE");
    bus->peripherals[bus->peripheral_count++] = peripheral;
    return dev;
}

static void dsp_bus_connect_peripheral(DspBus *bus, IfxDspPeripheralType type, DeviceState *dev) {
    switch (type) {
        case IFX_DSP_PERIPHERAL_BASEBAND:
            bus->baseband = dev;
            break;

        case IFX_DSP_PERIPHERAL_CHANNEL_DECODER:
            bus->external_words[0].mr = &IFX_DSP_PERIPHERAL(dev)->external;
            break;

        case IFX_DSP_PERIPHERAL_DSP:
            bus->control = dev;
            break;

        case IFX_DSP_PERIPHERAL_EQUALIZER:
            bus->external_words[1].mr = &IFX_DSP_PERIPHERAL(dev)->external;
            break;

        case IFX_DSP_PERIPHERAL_I2S:
            bus->i2s_count++;
            break;

        case IFX_DSP_PERIPHERAL_MODULATOR:
            bus->modulator = dev;
            break;

        default:
            break;
    }
}

static void dsp_bus_create_interrupt(DspBus *bus, const IfxDspConfig *config, qemu_irq *core_irqs) {
    for (size_t i = 0; i < config->peripheral_count; i++) {
        const IfxDspPeripheralConfig *peripheral = &config->peripherals[i];

        if (peripheral->type != IFX_DSP_PERIPHERAL_INTERRUPT)
            continue;
        bus->interrupt = dsp_bus_create_peripheral(bus, &bus->wiring->types[peripheral->type], peripheral,
            config->hardware_version);
    }
    g_assert(bus->interrupt != NULL);

    for (int i = 0; i < DSP_CORE_IRQ_COUNT; i++)
        qdev_connect_gpio_out_named(bus->interrupt, "CORE", i, core_irqs[i]);
    for (int i = 0; i < IFX_DSP_MCU_INT_COUNT; i++)
        qdev_connect_gpio_out_named(bus->interrupt, "TOMCU", i,
            qdev_get_gpio_in_named(DEVICE(bus->ext), "TOMCU", i));
}

static void dsp_bus_connect_gsm_line(const DspBus *bus, const char *line) {
    DeviceState *const receivers[] = { bus->baseband, bus->modulator };

    for (size_t i = 0; i < ARRAY_SIZE(receivers); i++)
        if (receivers[i] != NULL && qdev_has_gpio_in_named(receivers[i], line, 0))
            split_irq_connect_gpio_out(DEVICE(bus->ext), line, 0, qdev_get_gpio_in_named(receivers[i], line, 0));
}

static void dsp_bus_connect_ext(const DspBus *bus) {
    DeviceState *ext = DEVICE(bus->ext);

    for (size_t i = 0; i < DSP_EXT_REQUEST_COUNT; i++)
        dsp_bus_connect_interrupt(bus, ext, "INT", i, bus->wiring->request_sources[i], "RISE");

    for (size_t i = 0; i < DSP_EXT_INPUT_COUNT; i++) {
        uint8_t source = IRQ_SOURCE(DSPIN_INTERRUPT_GROUP, TEAK_INT_FINT1_DSPIN0HI_SHIFT + i * 2);

        split_irq_connect_gpio_out(ext, "DSPIN", i, qdev_get_gpio_in_named(bus->control, "DSPIN", i));
        dsp_bus_connect_interrupt(bus, ext, "DSPIN", i, source, "RISE");
        dsp_bus_connect_interrupt(bus, ext, "DSPIN", i, source + 1, "FALL");
    }
    for (size_t i = 0; i < DSP_EXT_OUTPUT_COUNT; i++)
        qdev_connect_gpio_out_named(bus->control, "DSPOUT", i, qdev_get_gpio_in_named(ext, "DSPOUT", i));

    for (size_t i = 0; i < DSP_EXT_GSM_LINE_COUNT; i++)
        dsp_bus_connect_gsm_line(bus, dsp_gsm_line_names[i]);

    for (size_t i = 0; i < ARRAY_SIZE(bus->wiring->gsm_interrupts); i++) {
        const DspGsmInterrupts *interrupts = &bus->wiring->gsm_interrupts[i];

        if (interrupts->high_flags != 0) {
            uint8_t source = IRQ_SOURCE(interrupts->group, ctz32(interrupts->high_flags));

            dsp_bus_connect_interrupt(bus, ext, interrupts->line, 0, source, "RISE");
        }
        if (interrupts->low_flags != 0) {
            uint8_t source = IRQ_SOURCE(interrupts->group, ctz32(interrupts->low_flags));

            dsp_bus_connect_interrupt(bus, ext, interrupts->line, 0, source, "FALL");
        }
    }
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

DspBus *dsp_bus_create(
    const IfxDspConfig *config,
    Object *parent,
    DspRuntime *runtime,
    IfxDspExt *ext,
    qemu_irq *core_irqs,
    const DebugChannel *dbg
) {
    DspBus *bus = g_new0(DspBus, 1);
    uint64_t mmio_bytes = config->mmio_size * sizeof(uint16_t);

    bus->dbg = dbg;
    bus->wiring = config->hardware_version == IFX_DSP_HW_VERSION_A030 ? &A030_WIRING : &TEAK_WIRING;
    bus->runtime = runtime;
    bus->ext = ext;
    bus->unknown_config = (IfxDspPeripheralConfig) {
        .name = "UNKNOWN",
        .base = config->mmio_base,
        .size = config->mmio_size,
    };
    bus->container = object_property_add_new_container(parent, "peripherals");
    memory_region_init(&bus->mmio, bus->container, "ifx-dsp-data-mmio", mmio_bytes);
    dsp_time_init(&bus->time, dsp_bus_timers_changed, bus);

    bus->peripherals = g_new0(DspPeripheral *, config->peripheral_count + 1);
    dsp_bus_create_interrupt(bus, config, core_irqs);
    dsp_bus_create_peripheral(bus, &UNKNOWN_TYPE, &bus->unknown_config, config->hardware_version);
    for (size_t i = 0; i < config->peripheral_count; i++) {
        const IfxDspPeripheralConfig *peripheral = &config->peripherals[i];

        if (peripheral->type == IFX_DSP_PERIPHERAL_INTERRUPT)
            continue;

        const DspPeripheralType *type = dsp_bus_get_peripheral_type(bus, peripheral, config->hardware_version);
        DeviceState *dev = dsp_bus_create_peripheral(bus, type, peripheral, config->hardware_version);

        dsp_bus_connect_peripheral(bus, peripheral->type, dev);
    }
    g_assert(bus->control != NULL);
    dsp_bus_connect_ext(bus);

    for (size_t i = 0; i < bus->peripheral_count; i++)
        dsp_bus_map(bus, bus->peripherals[i], bus->peripherals[i]->config == &bus->unknown_config ? -1 : 0);
    address_space_init(&bus->mmio_as, &bus->mmio, "ifx-dsp-data-mmio");
    dsp_bus_cache_mmio_words(bus);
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

DeviceState *dsp_bus_get_peripheral(const DspBus *bus, IfxDspPeripheralType type) {
    for (size_t i = 0; i < bus->peripheral_count; i++) {
        const IfxDspPeripheralConfig *config = bus->peripherals[i]->config;

        if (config != &bus->unknown_config && config->type == type)
            return DEVICE(bus->peripherals[i]);
    }
    return NULL;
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
