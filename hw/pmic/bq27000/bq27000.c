/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/analog/analog-wire.h"
#include "hw/char/uart-bus.h"
#include "hw/core/qdev-properties.h"
#include "hw/power/power-pin.h"
#include "qapi/error.h"
#include "qemu/bitops.h"
#include "qemu/timer.h"
#include "regs.h"
#include "system/debug-channel.h"

#define TYPE_BQ27000 "bq27000"
OBJECT_DECLARE_SIMPLE_TYPE(Bq27000, BQ27000)

#define BQ27000_SENSE_MILLIOHMS 20
#define BQ27000_CAPACITY_NVH 3570
#define BQ27000_MAX_MILLIVOLTS 5000
#define BQ27000_TIME_UNKNOWN 0xFFFF

#define BQ27000_BREAK_NS (190 * SCALE_US)
#define BQ27000_ONE_MAX_NS (50 * SCALE_US)
#define BQ27000_RESPONSE_DELAY_NS (250 * SCALE_US)
#define BQ27000_BIT_NS (220 * SCALE_US)
#define BQ27000_SEND_ONE_NS (41 * SCALE_US)
#define BQ27000_SEND_ZERO_NS (112 * SCALE_US)

#define BQ27000_COMMAND_WRITE BIT(7)
#define BQ27000_COMMAND_ADDRESS 0x7F

/*
 * TI SLUS556D. The gauge of a battery at rest: no current flows through the sense resistor, the charge stays the same.
 * The battery powers it, so a reset of the host does not reach it. The backup supply RBI is not modelled.
 */
struct Bq27000 {
    DeviceState parent_obj;
    DebugChannel dbg;
    UARTPort hdq;
    AnalogPort bat;
    PowerInput vcc;
    QEMUTimer *tx_timer;

    uint32_t capacity;
    uint32_t charge;
    int32_t temperature;

    uint8_t mode;
    uint16_t at_rate;

    uint8_t command;
    uint8_t rx_data;
    int rx_bits_count;
    uint8_t tx_data;
    int tx_bits_count;
    int64_t tx_frame_end_ns;
    uint32_t host_baud;
    int64_t line_low_ns;
    bool is_line_low;
};

static uint16_t bq27000_get_millivolts(Bq27000 *s) {
    AnalogLoad load = analog_port_get_far_load(&s->bat);

    if (!load.conductance)
        return 0;
    return MIN(load.current / load.conductance * 1000, BQ27000_MAX_MILLIVOLTS);
}

static uint8_t bq27000_get_initial_capacity(Bq27000 *s) {
    uint32_t capacity_nvh = s->capacity * BQ27000_SENSE_MILLIOHMS * 1000;
    uint32_t step_nvh = BQ27000_CAPACITY_NVH * 256;

    return MIN((capacity_nvh + step_nvh / 2) / step_nvh, UINT8_MAX);
}

static uint16_t bq27000_get_full_capacity(Bq27000 *s) {
    return bq27000_get_initial_capacity(s) << 8;
}

static uint16_t bq27000_get_available_capacity(Bq27000 *s) {
    return bq27000_get_full_capacity(s) * s->charge / 100;
}

static uint16_t bq27000_get_at_rate_minutes(Bq27000 *s) {
    if (!s->at_rate)
        return BQ27000_TIME_UNKNOWN;
    return MIN(60 * bq27000_get_available_capacity(s) / s->at_rate, BQ27000_TIME_UNKNOWN);
}

static uint16_t bq27000_get_temperature(Bq27000 *s) {
    return (s->temperature * 100 + 27315) * 4 / 100;
}

static uint16_t bq27000_read_word(Bq27000 *s, uint8_t reg) {
    switch (reg) {
        case BQ27000_ARL:
            return s->at_rate;
        case BQ27000_ARTTEL:
            return bq27000_get_at_rate_minutes(s);
        case BQ27000_TEMPL:
            return bq27000_get_temperature(s);
        case BQ27000_VOLTL:
            return bq27000_get_millivolts(s);
        case BQ27000_NACL:
        case BQ27000_CACDL:
        case BQ27000_CACTL:
            return bq27000_get_available_capacity(s);
        case BQ27000_LMDL:
            return bq27000_get_full_capacity(s);
        case BQ27000_TTEL:
        case BQ27000_TTFL:
        case BQ27000_STTEL:
        case BQ27000_MLTTEL:
        case BQ27000_TTECPL:
            return BQ27000_TIME_UNKNOWN;
        default:
            return 0;
    }
}

static uint8_t bq27000_read(Bq27000 *s, uint8_t reg) {
    switch (reg) {
        case BQ27000_MODE:
            return s->mode;
        case BQ27000_FLAGS:
            return BQ27000_FLAGS_NOACT | BQ27000_FLAGS_CI;
        case BQ27000_RSOC:
        case BQ27000_CSOC:
            return s->charge;
        case BQ27000_ILMD:
            return bq27000_get_initial_capacity(s);
        default:
            return bq27000_read_word(s, reg & ~1) >> ((reg & 1) * 8);
    }
}

static void bq27000_write(Bq27000 *s, uint8_t reg, uint8_t value) {
    switch (reg) {
        case BQ27000_MODE:
            s->mode = value;
            break;
        case BQ27000_ARL:
            s->at_rate = deposit32(s->at_rate, 0, 8, value);
            break;
        case BQ27000_ARH:
            s->at_rate = deposit32(s->at_rate, 8, 8, value);
            break;
        default:
            DEBUG_UNIMP(&s->dbg, "write %02X = %02X\n", reg, value);
            break;
    }
}

static int64_t bq27000_get_host_bits_ns(Bq27000 *s, int bits) {
    return bits * NANOSECONDS_PER_SECOND / s->host_baud;
}

/* The receiver of the host sees a low pulse as the start bit and the zeros after it. */
static uint8_t bq27000_get_pulse_frame(Bq27000 *s, int64_t low_ns) {
    int low_bits = DIV_ROUND_UP(low_ns * s->host_baud, NANOSECONDS_PER_SECOND);

    return 0xFF << MIN(low_bits - 1, 8);
}

/* The response delay runs from the start of the last host bit to the start of the first own one. */
static void bq27000_start_response(Bq27000 *s, int64_t last_bit_end_ns) {
    s->tx_data = bq27000_read(s, s->command);
    s->tx_bits_count = 0;
    DEBUG_IO_READ(&s->dbg, s->command, 1, s->tx_data);
    s->tx_frame_end_ns = last_bit_end_ns + BQ27000_RESPONSE_DELAY_NS;
    timer_mod_ns(s->tx_timer, s->tx_frame_end_ns);
}

static void bq27000_send_bit(void *opaque) {
    Bq27000 *s = opaque;
    bool bit = extract32(s->tx_data, s->tx_bits_count++, 1);
    uint8_t frame = bq27000_get_pulse_frame(s, bit ? BQ27000_SEND_ONE_NS : BQ27000_SEND_ZERO_NS);
    int64_t frame_end_ns = s->tx_frame_end_ns;

    if (s->tx_bits_count < 8) {
        s->tx_frame_end_ns += BQ27000_BIT_NS;
        timer_mod_ns(s->tx_timer, s->tx_frame_end_ns);
    }
    uart_port_send(&s->hdq, frame, s->host_baud, frame_end_ns);
}

static void bq27000_handle_byte(Bq27000 *s, uint8_t value, int64_t end_ns) {
    if (s->command & BQ27000_COMMAND_WRITE) {
        uint8_t reg = s->command & BQ27000_COMMAND_ADDRESS;

        DEBUG_IO_WRITE(&s->dbg, reg, 1, value);
        bq27000_write(s, reg, value);
        s->command = 0;
        return;
    }
    s->command = value;
    if (!(value & BQ27000_COMMAND_WRITE))
        bq27000_start_response(s, end_ns);
}

static void bq27000_reset_line(Bq27000 *s) {
    timer_del(s->tx_timer);
    s->command = 0;
    s->rx_data = 0;
    s->rx_bits_count = 0;
}

static void bq27000_receive(UARTPort *port, uint8_t byte, uint32_t baud, int64_t frame_end_ns) {
    Bq27000 *s = container_of(port, Bq27000, hdq);

    if (!baud || !power_input_is_on(&s->vcc))
        return;
    s->host_baud = baud;

    int64_t low_ns = bq27000_get_host_bits_ns(s, 1 + ctz32(byte | 0x100));
    if (low_ns >= BQ27000_BREAK_NS) {
        bq27000_reset_line(s);
        return;
    }
    s->rx_data = deposit32(s->rx_data, s->rx_bits_count++, 1, low_ns <= BQ27000_ONE_MAX_NS);
    if (s->rx_bits_count == 8) {
        s->rx_bits_count = 0;
        bq27000_handle_byte(s, s->rx_data, frame_end_ns);
    }
}

static AnalogLoad bq27000_get_no_load(AnalogPort *_port) {
    return (AnalogLoad) { };
}

/* The bits of the host arrive as UART frames, only a long break shows up as a level. */
static void bq27000_handle_hdq(void *opaque, int _n, int level) {
    Bq27000 *s = opaque;
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    if (level && s->is_line_low && now_ns - s->line_low_ns >= BQ27000_BREAK_NS)
        bq27000_reset_line(s);
    if (!level && !s->is_line_low)
        s->line_low_ns = now_ns;
    s->is_line_low = !level;
}

static const PowerInputSpec bq27000_vcc = {
    .name = "VCC",
    .min_mv = 2600,
    .max_mv = 4500,
    .absolute_max_mv = 7000,
};

static void bq27000_handle_vcc(PowerInput *input) {
    Bq27000 *s = BQ27000(input->dev);

    if (power_input_is_on(input))
        return;
    bq27000_reset_line(s);
    s->mode = BQ27000_MODE_GPSTAT;
    s->at_rate = 0;
}

static const UARTPortOps bq27000_hdq_ops = {
    .receive = bq27000_receive,
};

static void bq27000_init(Object *obj) {
    static const char *const hdq_lines[UART_SINGLE_WIRE_PINS] = { [UART_SINGLE_WIRE_PIN_DEVICE] = "HDQ" };
    Bq27000 *s = BQ27000(obj);
    DeviceState *dev = DEVICE(obj);

    qdev_init_gpio_in_named(dev, bq27000_handle_hdq, "HDQ", 1);
    uart_port_init(dev, &s->hdq, "HDQ", &bq27000_hdq_ops);
    pin_group_add_port(dev, "HDQ", &uart_single_wire_pin_protocol, hdq_lines, "HDQ");
    analog_port_init(&s->bat, dev, "BAT", bq27000_get_no_load);
    power_input_init(&s->vcc, dev, &bq27000_vcc, bq27000_handle_vcc);
    s->tx_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, bq27000_send_bit, s);
    s->mode = BQ27000_MODE_GPSTAT;
}

static void bq27000_realize(DeviceState *dev, Error **errp) {
    Bq27000 *s = BQ27000(dev);

    if (s->charge > 100) {
        error_setg(errp, "charge is a percentage, %u is too much", s->charge);
        return;
    }
    debug_channel_init_device_regs(&s->dbg, dev, &bq27000_debug_regs);
}

static void bq27000_finalize(Object *obj) {
    timer_free(BQ27000(obj)->tx_timer);
}

static const Property bq27000_properties[] = {
    DEFINE_PROP_UINT32("capacity", Bq27000, capacity, 1000),
    DEFINE_PROP_UINT32("charge", Bq27000, charge, 100),
    DEFINE_PROP_INT32("temperature", Bq27000, temperature, 25),
};

static void bq27000_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = bq27000_realize;
    device_class_set_props(dc, bq27000_properties);
}

static const TypeInfo bq27000_types[] = {
    {
        .name = TYPE_BQ27000,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(Bq27000),
        .instance_init = bq27000_init,
        .instance_finalize = bq27000_finalize,
        .class_init = bq27000_class_init,
    },
};

DEFINE_TYPES(bq27000_types)
