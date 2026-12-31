/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/qdev.h"
#include "hw/lcd/rgb-bus.h"
#include "hw/power/power-pin.h"
#include "system/debug-channel.h"
#include "ui/console.h"

#include "regs.h"

/*
 * Epson L2F50021P00: a 176x220 MD-TFD module that shows the pixels of its RGB input and takes commands on a serial
 * port. The command set is that of the Epson L2F50052T01 (specification MP02049). The serial port runs in the 9-bit
 * mode of the Epson drivers (S1D15G00 MF1387-04 section 8.1.3): a D/C bit, 1 for data, then D7 to D0, sampled on the
 * rising edge of SCLK while XCS is low; the SX1 Linux driver sends every byte this way. SA0 and XRD are inputs the
 * 9-bit mode does not use. The RGB input carries RGB565 on D[15:0].
 */
#define TYPE_L2F50021P00 "l2f50021p00"
OBJECT_DECLARE_SIMPLE_TYPE(L2f50021p00, L2F50021P00)

#define L2F50021P00_WIDTH 176
#define L2F50021P00_HEIGHT 220
#define L2F50021P00_SERIAL_BITS 9
#define L2F50021P00_SERIAL_DATA BIT(8)
#define L2F50021P00_TRACED_PARAMS 8

enum L2f50021p00Pin {
    L2F50021P00_PIN_RES,
    L2F50021P00_PIN_XCS,
    L2F50021P00_PIN_SCLK,
    L2F50021P00_PIN_SI,
    L2F50021P00_PINS,
};

typedef struct L2f50021p00Line L2f50021p00Line;

struct L2f50021p00Line {
    L2f50021p00 *panel;
    enum L2f50021p00Pin pin;
};

struct L2f50021p00 {
    DeviceState parent_obj;
    DebugChannel dbg;
    RgbBus *bus;
    PowerInput vddi;
    PowerInput vddl;
    QemuConsole *console;
    DisplaySurface *surface;
    L2f50021p00Line inputs[L2F50021P00_PINS];
    uint16_t pixels[L2F50021P00_WIDTH * L2F50021P00_HEIGHT];
    bool is_dirty;

    bool levels[L2F50021P00_PINS];
    uint16_t shifter;
    unsigned shifted_bits;

    uint8_t command;
    uint64_t params;
    unsigned params_count;
    bool is_traced;
    bool is_sleeping;
    bool is_display_on;
    bool is_inverted;
};

static bool l2f50021p00_is_showing(L2f50021p00 *p) {
    return !p->is_sleeping && p->is_display_on;
}

static void l2f50021p00_blank(L2f50021p00 *p) {
    memset(p->pixels, 0, sizeof(p->pixels));
    p->is_dirty = true;
}

/* A command is traced with its parameters once XCS rises or the next command comes. */
static void l2f50021p00_trace_command(L2f50021p00 *p) {
    if (p->is_traced)
        return;
    p->is_traced = true;
    DEBUG_IO_WRITE(&p->dbg, p->command, MIN(p->params_count, L2F50021P00_TRACED_PARAMS), p->params);
}

/* MP02049 section 4.2.2: the commands that change what the module shows. */
static void l2f50021p00_execute_command(L2f50021p00 *p, uint8_t command) {
    bool was_showing = l2f50021p00_is_showing(p);

    l2f50021p00_trace_command(p);
    p->command = command;
    p->params = 0;
    p->params_count = 0;
    p->is_traced = false;
    switch (command) {
        case L2F50021P00_SLPIN:
            p->is_sleeping = true;
            break;
        case L2F50021P00_SLPOUT:
            p->is_sleeping = false;
            break;
        case L2F50021P00_DISON:
            p->is_display_on = true;
            break;
        case L2F50021P00_DISOFF:
            p->is_display_on = false;
            break;
        case L2F50021P00_DISNOR:
            p->is_inverted = false;
            break;
        case L2F50021P00_DISINV:
            p->is_inverted = true;
            break;
        default:
            break;
    }
    if (was_showing && !l2f50021p00_is_showing(p))
        l2f50021p00_blank(p);
}

static void l2f50021p00_handle_word(L2f50021p00 *p, uint16_t word) {
    uint8_t byte = extract32(word, 0, 8);

    if (!(word & L2F50021P00_SERIAL_DATA)) {
        l2f50021p00_execute_command(p, byte);
        return;
    }
    p->params = (p->params << 8) | byte;
    p->params_count++;
}

/* MP02049 section 4.2.2: RES low resets the module to sleep in, display off and normal image. */
static void l2f50021p00_reset(L2f50021p00 *p) {
    p->shifter = 0;
    p->shifted_bits = 0;
    p->command = L2F50021P00_NOP;
    p->params = 0;
    p->params_count = 0;
    p->is_traced = true;
    p->is_sleeping = true;
    p->is_display_on = false;
    p->is_inverted = false;
    l2f50021p00_blank(p);
}

static const PowerInputSpec l2f50021p00_vddi = {
    .name = "VDDI",
    .min_mv = 2700,
    .max_mv = 3000,
    .absolute_max_mv = 3300,
};

/* MP02049 gives VDDL 2.5 V, this module runs it on 1.8 V. */
static const PowerInputSpec l2f50021p00_vddl = {
    .name = "VDDL",
};

static bool l2f50021p00_is_powered(const L2f50021p00 *p) {
    return power_input_is_on(&p->vddi) && power_input_is_on(&p->vddl);
}

static void l2f50021p00_handle_supply(PowerInput *input) {
    if (!power_input_is_on(input))
        l2f50021p00_reset(L2F50021P00(input->dev));
}

/* MF1387-04 section 8.1.3: XCS high clears the serial-to-parallel counter; SI is sampled on the rising edge of SCLK. */
static void l2f50021p00_handle_pin(void *opaque, int _n, int level) {
    L2f50021p00Line *line = opaque;
    L2f50021p00 *p = line->panel;
    bool is_high = level == 1;
    bool was_high = p->levels[line->pin];

    p->levels[line->pin] = is_high;
    if (line->pin == L2F50021P00_PIN_RES) {
        if (was_high && !is_high)
            l2f50021p00_reset(p);
        return;
    }
    if (!p->levels[L2F50021P00_PIN_RES] || !l2f50021p00_is_powered(p))
        return;

    switch (line->pin) {
        case L2F50021P00_PIN_XCS:
            p->shifter = 0;
            p->shifted_bits = 0;
            if (is_high)
                l2f50021p00_trace_command(p);
            break;
        case L2F50021P00_PIN_SCLK:
            if (was_high || !is_high || p->levels[L2F50021P00_PIN_XCS])
                break;
            p->shifter = (p->shifter << 1) | p->levels[L2F50021P00_PIN_SI];
            if (++p->shifted_bits == L2F50021P00_SERIAL_BITS) {
                l2f50021p00_handle_word(p, p->shifter);
                p->shifter = 0;
                p->shifted_bits = 0;
            }
            break;
        default:
            break;
    }
}

/* The RGB565 colors of D[15:0], inverted by DISINV. */
static void l2f50021p00_handle_frame(void *opaque, const RgbFrame *frame) {
    L2f50021p00 *p = opaque;
    uint32_t width = MIN(frame->width, L2F50021P00_WIDTH);
    uint32_t height = MIN(frame->height, L2F50021P00_HEIGHT);
    uint16_t mask = p->is_inverted ? 0xFFFF : 0;

    if (!l2f50021p00_is_showing(p))
        return;
    for (uint32_t y = 0; y < height; y++) {
        const uint16_t *src = &frame->data[y * frame->width];
        uint16_t *dst = &p->pixels[y * L2F50021P00_WIDTH];

        for (uint32_t x = 0; x < width; x++)
            dst[x] = src[x] ^ mask;
    }
    p->is_dirty = true;
}

static const RgbReceiverOps l2f50021p00_bus_ops = {
    .frame = l2f50021p00_handle_frame,
};

static void l2f50021p00_invalidate(void *opaque) {
    L2f50021p00 *p = opaque;
    p->is_dirty = true;
}

static bool l2f50021p00_update(void *opaque) {
    L2f50021p00 *p = opaque;

    if (p->is_dirty) {
        p->is_dirty = false;
        qemu_console_update(p->console, 0, 0, L2F50021P00_WIDTH, L2F50021P00_HEIGHT);
    }
    return true;
}

static const GraphicHwOps l2f50021p00_gfx_ops = {
    .invalidate = l2f50021p00_invalidate,
    .gfx_update = l2f50021p00_update,
};

static void l2f50021p00_handle_unused_pin(void *_opaque, int _n, int _level) {
}

static void l2f50021p00_init(Object *obj) {
    static const char *const serial_lines[L2F50021P00_PINS] = {
        [L2F50021P00_PIN_RES] = "RES",
        [L2F50021P00_PIN_XCS] = "XCS",
        [L2F50021P00_PIN_SCLK] = "SCLK",
        [L2F50021P00_PIN_SI] = "SI",
    };
    static const char *const rgb_lines[RGB_SIGNALS] = {
        "DCK", "HSYNC", "VSYNC", NULL, "D0", "D1", "D2", "D3", "D4", "D5", "D6", "D7", "D8", "D9", "D10", "D11",
        "D12", "D13", "D14", "D15",
    };
    L2f50021p00 *p = L2F50021P00(obj);
    DeviceState *dev = DEVICE(obj);

    for (int i = 0; i < L2F50021P00_PINS; i++) {
        p->inputs[i] = (L2f50021p00Line) { p, i };
        qdev_init_gpio_in_named_with_opaque(dev, l2f50021p00_handle_pin, &p->inputs[i], serial_lines[i], 1);
    }
    qdev_init_gpio_in_named(dev, l2f50021p00_handle_unused_pin, "SA0", 1);
    qdev_init_gpio_in_named(dev, l2f50021p00_handle_unused_pin, "XRD", 1);
    power_input_init(&p->vddi, dev, &l2f50021p00_vddi, l2f50021p00_handle_supply);
    power_input_init(&p->vddl, dev, &l2f50021p00_vddl, l2f50021p00_handle_supply);
    p->bus = rgb_bus_init(dev, "RGB", &l2f50021p00_bus_ops, p);
    rgb_bus_add_pins(p->bus, dev, rgb_lines);
}

static void l2f50021p00_realize(DeviceState *dev, Error **_errp) {
    L2f50021p00 *p = L2F50021P00(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &l2f50021p00_debug_regs);
    p->console = qemu_graphic_console_create(dev, 0, &l2f50021p00_gfx_ops, p);
    p->surface = qemu_create_displaysurface_from(L2F50021P00_WIDTH, L2F50021P00_HEIGHT, PIXMAN_r5g6b5,
        L2F50021P00_WIDTH * sizeof(uint16_t), (uint8_t *) p->pixels);
    qemu_console_set_surface(p->console, p->surface);
    l2f50021p00_reset(p);
}

static void l2f50021p00_class_init(ObjectClass *klass, const void *_data) {
    DEVICE_CLASS(klass)->realize = l2f50021p00_realize;
}

static const TypeInfo l2f50021p00_types[] = {
    {
        .name = TYPE_L2F50021P00,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(L2f50021p00),
        .instance_init = l2f50021p00_init,
        .class_init = l2f50021p00_class_init,
    },
};

DEFINE_TYPES(l2f50021p00_types)
