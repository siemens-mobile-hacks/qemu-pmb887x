/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include "hw/core/memory-bus.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "hw/power/power-pin.h"
#include "qapi/error.h"
#include "qemu/module.h"

#define TYPE_SDRAM "sdram"
OBJECT_DECLARE_SIMPLE_TYPE(Sdram, SDRAM)

#define SDRAM_ADDRESS_LINES 13
#define SDRAM_BANK_LINES 2
#define SDRAM_MIN_ROW_BITS 11
#define SDRAM_MIN_COLUMN_BITS 8
#define SDRAM_MAX_COLUMN_BITS 11

/*
 * An SDRAM of four banks. A controller that maps it by bank, row and column
 * needs the geometry: "rows" and "columns" are the numbers of address bits.
 * Without them the chip has only a "size".
 *
 * The contents survive a loss of power, unlike in a real chip.
 */
struct Sdram {
    SysBusDevice parent_obj;
    MemoryRegion ram;
    MemoryBusPort bus_port;
    MemoryBusSdram geometry;
    PowerInput vdd;
    PowerInput vddq;
    uint32_t voltage;
    uint32_t size;
    uint8_t bus_width;
    uint8_t rows;
    uint8_t columns;
};

static void sdram_handle_line(void *_opaque, int _n, int _level) {
}

static void sdram_init_lines(DeviceState *dev, const char *prefix, int count) {
    for (int i = 0; i < count; i++) {
        g_autofree char *name = g_strdup_printf("%s%d", prefix, i);
        qdev_init_gpio_in_named(dev, sdram_handle_line, name, 1);
    }
}

static void sdram_init_bus_port(Sdram *s) {
    static const char *const data_lines[] = {
        "DQ0", "DQ1", "DQ2", "DQ3", "DQ4", "DQ5", "DQ6", "DQ7",
        "DQ8", "DQ9", "DQ10", "DQ11", "DQ12", "DQ13", "DQ14", "DQ15",
        "DQ16", "DQ17", "DQ18", "DQ19", "DQ20", "DQ21", "DQ22", "DQ23",
        "DQ24", "DQ25", "DQ26", "DQ27", "DQ28", "DQ29", "DQ30", "DQ31",
    };
    const MemoryBusPins pins = {
        .select = "CE",
        .write_enable = "WE",
        .data_lines = data_lines,
        .data_lines_count = s->bus_width,
    };

    memory_bus_port_init(&s->bus_port, DEVICE(s), "BUS", &s->ram, &pins);
    if (s->rows)
        s->bus_port.sdram = &s->geometry;
}

static const PowerInputSpec sdram_vdd_1v8 = {
    .name = "VDD",
    .min_mv = 1700,
    .max_mv = 1950,
};

static const PowerInputSpec sdram_vdd_2v5 = {
    .name = "VDD",
    .min_mv = 2300,
    .max_mv = 2700,
};

static const PowerInputSpec sdram_vddq = {
    .name = "VDDQ",
    .min_mv = 1700,
};

static void sdram_handle_supply(PowerInput *input) {
    Sdram *s = SDRAM(input->dev);
    memory_region_set_enabled(&s->ram, power_input_is_on(&s->vdd) && power_input_is_on(&s->vddq));
}

static bool sdram_check_properties(Sdram *s, Error **errp) {
    if (s->bus_width != 16 && s->bus_width != 32) {
        error_setg(errp, "SDRAM bus width must be 16 or 32 bits");
        return false;
    }
    if (s->voltage != 1800 && s->voltage != 2500) {
        error_setg(errp, "SDRAM voltage must be 1800 or 2500 mV");
        return false;
    }
    if (!s->size && !s->rows && !s->columns) {
        error_setg(errp, "SDRAM needs a size, or rows and columns");
        return false;
    }
    if (!s->rows && !s->columns)
        return true;
    if (s->size) {
        error_setg(errp, "SDRAM size follows from its rows and columns");
        return false;
    }
    if (s->rows < SDRAM_MIN_ROW_BITS || s->rows > SDRAM_ADDRESS_LINES) {
        error_setg(errp, "SDRAM rows must be from %d to %d bits", SDRAM_MIN_ROW_BITS, SDRAM_ADDRESS_LINES);
        return false;
    }
    if (s->columns < SDRAM_MIN_COLUMN_BITS || s->columns > SDRAM_MAX_COLUMN_BITS) {
        error_setg(errp, "SDRAM columns must be from %d to %d bits", SDRAM_MIN_COLUMN_BITS, SDRAM_MAX_COLUMN_BITS);
        return false;
    }
    return true;
}

static void sdram_realize(DeviceState *dev, Error **errp) {
    Sdram *s = SDRAM(dev);
    g_autofree char *name = qdev_get_human_name(dev);
    uint64_t size = s->size;

    if (!sdram_check_properties(s, errp))
        return;
    if (s->rows) {
        s->geometry = (MemoryBusSdram) {
            .bank_bits = SDRAM_BANK_LINES,
            .row_bits = s->rows,
            .column_bits = s->columns,
        };
        size = (uint64_t) (s->bus_width / 8) << (SDRAM_BANK_LINES + s->rows + s->columns);
    }
    if (!memory_region_init_ram(&s->ram, OBJECT(dev), name, size, errp))
        return;
    memory_region_set_fetch_kind(&s->ram, MEMORY_FETCH_SDRAM);
    memory_region_set_enabled(&s->ram, false);
    power_input_init(&s->vdd, dev, s->voltage == 2500 ? &sdram_vdd_2v5 : &sdram_vdd_1v8, sdram_handle_supply);
    power_input_init(&s->vddq, dev, &sdram_vddq, sdram_handle_supply);
    sdram_init_bus_port(s);
}

static void sdram_init(Object *obj) {
    Sdram *s = SDRAM(obj);
    DeviceState *dev = DEVICE(obj);

    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->ram);
    qdev_init_gpio_in_named(dev, sdram_handle_line, "CLK", 1);
    qdev_init_gpio_in_named(dev, sdram_handle_line, "CKE", 1);
    qdev_init_gpio_in_named(dev, sdram_handle_line, "RAS", 1);
    qdev_init_gpio_in_named(dev, sdram_handle_line, "CAS", 1);
    sdram_init_lines(dev, "A", SDRAM_ADDRESS_LINES);
    sdram_init_lines(dev, "BA", SDRAM_BANK_LINES);
    sdram_init_lines(dev, "DQM", 4);
}

static const Property sdram_properties[] = {
    DEFINE_PROP_UINT32("size", Sdram, size, 0),
    DEFINE_PROP_UINT32("voltage", Sdram, voltage, 1800),
    DEFINE_PROP_UINT8("bus-width", Sdram, bus_width, 16),
    DEFINE_PROP_UINT8("rows", Sdram, rows, 0),
    DEFINE_PROP_UINT8("columns", Sdram, columns, 0),
};

static void sdram_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_props(dc, sdram_properties);
    dc->realize = sdram_realize;
}

static const TypeInfo sdram_info = {
    .name = TYPE_SDRAM,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(Sdram),
    .instance_init = sdram_init,
    .class_init = sdram_class_init,
};

static void sdram_register_types(void) {
    type_register_static(&sdram_info);
}

type_init(sdram_register_types)
