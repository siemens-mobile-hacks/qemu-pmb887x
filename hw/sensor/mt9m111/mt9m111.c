/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/i2c/i2c.h"
#include "system/debug-channel.h"
#include "regs.h"

#define TYPE_MT9M111 "mt9m111"
OBJECT_DECLARE_SIMPLE_TYPE(MT9M111State, MT9M111)

#define MT9M111_PAGE_REGS 256
#define MT9M111_PAGE_COUNT 3
#define MT9M111_REG_COUNT (MT9M111_PAGE_COUNT * MT9M111_PAGE_REGS)
/* Measured on an MT9M111: a register of a page that does not exist. */
#define MT9M111_ABSENT_VALUE 0xDEAD
/* Measured on an MT9M111: the bits of GLOBAL_CONTEXT_CONTROL that CONTEXT_CONTROL of the sensor page shows. */
#define MT9M111_SENSOR_CONTEXT_MASK 0x008F

struct MT9M111State {
    DeviceState parent_obj;
    I2CTargetPort i2c_port;
    uint32_t i2c_address;
    DebugChannel dbg;
    Clock *clkin;
    bool is_powered;
    uint16_t regs[MT9M111_REG_COUNT];
    uint16_t page;

    /* A register passes as two bytes; half_reg and high_byte also serve BYTE_WISE_ADDR in a later transfer. */
    uint8_t index;
    bool has_index;
    bool is_low_byte;
    uint8_t half_reg;
    uint8_t high_byte;
};

/* The datasheet defaults; the registers it lists without one hold values measured after a reset. */
static const uint16_t MT9M111_RESET_REGS[MT9M111_REG_COUNT] = {
    [MT9M111_CHIP_VERSION] = 0x143A, [MT9M111_ROW_START] = 0x000C, [MT9M111_COLUMN_START] = 0x001E,
    [MT9M111_WINDOW_HEIGHT] = 0x0400, [MT9M111_WINDOW_WIDTH] = 0x0500, [MT9M111_HORIZONTAL_BLANKING_B] = 0x0184,
    [MT9M111_VERTICAL_BLANKING_B] = 0x002A, [MT9M111_HORIZONTAL_BLANKING_A] = 0x00BE,
    [MT9M111_VERTICAL_BLANKING_A] = 0x0011, [MT9M111_SHUTTER_WIDTH] = 0x0219, [MT9M111_ROW_SPEED] = 0x0011,
    [MT9M111_RESET] = 0x0008, [MT9M111_READ_MODE_B] = 0x0300, [MT9M111_READ_MODE_A] = 0x040C,
    [MT9M111_FLASH_CONTROL] = 0x0608, [MT9M111_GREEN1_GAIN] = 0x0020, [MT9M111_BLUE_GAIN] = 0x0020,
    [MT9M111_RED_GAIN] = 0x0020, [MT9M111_GREEN2_GAIN] = 0x0020, [MT9M111_GLOBAL_GAIN] = 0x0020,
    [MT9M111_UNK_034] = 0xC019, [MT9M111_UNK_041] = 0x00D7, [MT9M111_UNK_05F] = 0x231D, [MT9M111_UNK_060] = 0x0080,
    [MT9M111_CHIP_VERSION_COPY] = 0x143A, [MT9M111_APERTURE_CORR] = 0x0003, [MT9M111_OPER_MODE_CTRL] = 0x700E,
    [MT9M111_OUTPUT_FORMAT_CTRL] = 0x0080, [MT9M111_COLOR_SATURATION] = 0x0005, [MT9M111_LUMA_OFFSET] = 0x0010,
    [MT9M111_LUMA_CLIP] = 0xF010, [MT9M111_OUTPUT_FORMAT_CTRL2_A] = 0x0200, [MT9M111_LENS_CORR_1] = 0x042A,
    [MT9M111_LENS_CORR_2] = 0x0400, [MT9M111_GAMMA_CORR_1] = 0x1E14, [MT9M111_GAMMA_CORR_2] = 0x462E,
    [MT9M111_GAMMA_CORR_3] = 0x876A, [MT9M111_GAMMA_CORR_4] = 0xB7A0, [MT9M111_GAMMA_CORR_5] = 0xE0CC,
    [MT9M111_LENS_CORR_3] = 0x0007, [MT9M111_LENS_CORR_4] = 0xDD0C, [MT9M111_LENS_CORR_5] = 0xF4E8,
    [MT9M111_LENS_CORR_6] = 0x04FC, [MT9M111_LENS_CORR_7] = 0xE20C, [MT9M111_LENS_CORR_8] = 0xF6EC,
    [MT9M111_LENS_CORR_9] = 0x02FC, [MT9M111_LENS_CORR_10] = 0xDD0C, [MT9M111_LENS_CORR_11] = 0xF4E8,
    [MT9M111_LENS_CORR_12] = 0x00FA, [MT9M111_LENS_CORR_13] = 0x8832, [MT9M111_LENS_CORR_14] = 0xDDB2,
    [MT9M111_LENS_CORR_15] = 0xF7EA, [MT9M111_LENS_CORR_16] = 0x0002, [MT9M111_LENS_CORR_17] = 0xBA1E,
    [MT9M111_LENS_CORR_18] = 0xECD3, [MT9M111_LENS_CORR_19] = 0xF7F1, [MT9M111_LENS_CORR_20] = 0x00FF,
    [MT9M111_LENS_CORR_21] = 0xBF1E, [MT9M111_LENS_CORR_22] = 0xEED6, [MT9M111_LENS_CORR_23] = 0xF7F2,
    [MT9M111_LENS_CORR_24] = 0x0003, [MT9M111_OUTPUT_FORMAT_CTRL2_B] = 0x0200, [MT9M111_REDUCER_XZOOM_B] = 0x0500,
    [MT9M111_REDUCER_XSIZE_B] = 0x0500, [MT9M111_REDUCER_YZOOM_B] = 0x0400, [MT9M111_REDUCER_YSIZE_B] = 0x0400,
    [MT9M111_REDUCER_XZOOM_A] = 0x0500, [MT9M111_REDUCER_XSIZE_A] = 0x0280, [MT9M111_REDUCER_YZOOM_A] = 0x0400,
    [MT9M111_REDUCER_YSIZE_A] = 0x0200, [MT9M111_REDUCER_XZOOM_CURRENT] = 0x0500,
    [MT9M111_REDUCER_YZOOM_CURRENT] = 0x0400, [MT9M111_REDUCER_ZOOM_STEP] = 0x0504,
    [MT9M111_REDUCER_ZOOM_CTRL] = 0x0010, [MT9M111_CLOCK_CTRL] = 0x0002, [MT9M111_UNIFORM_CLOCKING] = 0x0101,
    [MT9M111_LENS_CORR_25] = 0x110B, [MT9M111_LENS_CORR_26] = 0x3C27, [MT9M111_LENS_CORR_27] = 0x110A,
    [MT9M111_LENS_CORR_28] = 0x3222, [MT9M111_LENS_CORR_29] = 0x160B, [MT9M111_LENS_CORR_30] = 0x3224,
    [MT9M111_LENS_CORR_31] = 0x240C, [MT9M111_LENS_CORR_32] = 0x5E3C, [MT9M111_LENS_CORR_33] = 0x007F,
    [MT9M111_LENS_CORR_34] = 0x2008, [MT9M111_LENS_CORR_35] = 0x4E37, [MT9M111_LENS_CORR_36] = 0x0064,
    [MT9M111_LENS_CORR_37] = 0x210F, [MT9M111_LENS_CORR_38] = 0x4B32, [MT9M111_LENS_CORR_39] = 0x0064,
    [MT9M111_GAMMA_CORR_7] = 0x1E14, [MT9M111_GAMMA_CORR_8] = 0x462E, [MT9M111_GAMMA_CORR_9] = 0x876A,
    [MT9M111_GAMMA_CORR_10] = 0xB7A0, [MT9M111_GAMMA_CORR_11] = 0xE0CC, [MT9M111_EFFECTS_MODE] = 0x7000,
    [MT9M111_EFFECTS_SEPIA] = 0xB023, [MT9M111_COLOR_CORR_1] = 0x006E, [MT9M111_COLOR_CORR_2] = 0x2923,
    [MT9M111_COLOR_CORR_3] = 0x0524, [MT9M111_COLOR_CORR_4] = 0x0092, [MT9M111_COLOR_CORR_5] = 0x0016,
    [MT9M111_COLOR_CORR_6] = 0x0008, [MT9M111_COLOR_CORR_7] = 0x00AB, [MT9M111_COLOR_CORR_8] = 0x0093,
    [MT9M111_COLOR_CORR_9] = 0x0058, [MT9M111_COLOR_CORR_10] = 0x004D, [MT9M111_COLOR_CORR_11] = 0x00A9,
    [MT9M111_COLOR_CORR_12] = 0x00A0, [MT9M111_COLOR_CORR_13] = 0x0040, [MT9M111_COLOR_CORR_14] = 0x0080,
    [MT9M111_COLOR_CORR_15] = 0x0080, [MT9M111_COLOR_CORR_16] = 0x0175, [MT9M111_COLOR_CORR_17] = 0x0016,
    [MT9M111_COLOR_CORR_18] = 0x0043, [MT9M111_COLOR_CORR_19] = 0x000C, [MT9M111_COLOR_CORR_21] = 0x0015,
    [MT9M111_COLOR_CORR_22] = 0x001F, [MT9M111_COLOR_CORR_23] = 0x0016, [MT9M111_COLOR_CORR_24] = 0x0098,
    [MT9M111_COLOR_CORR_25] = 0x004C, [MT9M111_AWB_1] = 0x00A0, [MT9M111_AWB_2] = 0xC814, [MT9M111_AWB_3] = 0x8080,
    [MT9M111_AWB_4] = 0xD960, [MT9M111_AWB_5] = 0xD960, [MT9M111_AWB_6] = 0x7F00, [MT9M111_AE_WINDOW_H] = 0x8000,
    [MT9M111_AE_WINDOW_V] = 0x8008, [MT9M111_AWB_7] = 0xEF04, [MT9M111_AWB_8] = 0x8D73, [MT9M111_AWB_9] = 0x00D0,
    [MT9M111_AE_CENTER_WINDOW_H] = 0x6020, [MT9M111_AE_CENTER_WINDOW_V] = 0x6020, [MT9M111_AWB_WINDOW] = 0xF0A0,
    [MT9M111_AE_TARGET] = 0x0C4A, [MT9M111_AE_SPEED_A] = 0xDF20, [MT9M111_AUTO_EXPOSURE_1] = 0x146E,
    [MT9M111_AUTO_EXPOSURE_2] = 0x7810, [MT9M111_AUTO_EXPOSURE_3] = 0x0300, [MT9M111_AUTO_EXPOSURE_4] = 0x0440,
    [MT9M111_AUTO_EXPOSURE_5] = 0x068C, [MT9M111_AUTO_EXPOSURE_6] = 0x068C, [MT9M111_AUTO_EXPOSURE_7] = 0x068C,
    [MT9M111_AUTO_EXPOSURE_8] = 0x068C, [MT9M111_AUTO_EXPOSURE_9] = 0x17D9, [MT9M111_AWB_13] = 0x1CFF,
    [MT9M111_AUTO_EXPOSURE_10] = 0x0004, [MT9M111_AUTO_EXPOSURE_11] = 0xD900, [MT9M111_AUTO_EXPOSURE_14] = 0x0219,
    [MT9M111_AUTO_EXPOSURE_15] = 0x0284, [MT9M111_AUTO_EXPOSURE_16] = 0x0219, [MT9M111_AUTO_EXPOSURE_17] = 0x0284,
    [MT9M111_FLICKER_CTRL] = 0x8002, [MT9M111_UNK_25C] = 0x120C, [MT9M111_UNK_25D] = 0x1512,
    [MT9M111_COLOR_CORR_26] = 0x683C, [MT9M111_COLOR_CORR_27] = 0x3008, [MT9M111_COLOR_CORR_28] = 0x0002,
    [MT9M111_AE_DIGITAL_GAIN] = 0x1010, [MT9M111_UNK_264] = 0x59FC, [MT9M111_AE_DIGITAL_GAIN_LIMIT] = 0x4010,
    [MT9M111_AUTO_EXPOSURE_19] = 0x03FC, [MT9M111_AUTO_EXPOSURE_20] = 0x0301, [MT9M111_AUTO_EXPOSURE_21] = 0x00C1,
    [MT9M111_AUTO_EXPOSURE_22] = 0x03A1, [MT9M111_AUTO_EXPOSURE_23] = 0x03D4, [MT9M111_AUTO_EXPOSURE_24] = 0x03D7,
    [MT9M111_AUTO_EXPOSURE_25] = 0x0399, [MT9M111_AUTO_EXPOSURE_26] = 0x03F8, [MT9M111_AUTO_EXPOSURE_27] = 0x001C,
    [MT9M111_AUTO_EXPOSURE_28] = 0x03BD, [MT9M111_AUTO_EXPOSURE_29] = 0x03DB, [MT9M111_AUTO_EXPOSURE_30] = 0x03BD,
    [MT9M111_AUTO_EXPOSURE_31] = 0x03FC, [MT9M111_AUTO_EXPOSURE_32] = 0x03DE, [MT9M111_AUTO_EXPOSURE_33] = 0x03DE,
    [MT9M111_AUTO_EXPOSURE_34] = 0x03DE, [MT9M111_AUTO_EXPOSURE_35] = 0x03DE, [MT9M111_AUTO_EXPOSURE_36] = 0x001F,
    [MT9M111_AUTO_EXPOSURE_37] = 0x0041, [MT9M111_AUTO_EXPOSURE_38] = 0x0363, [MT9M111_UNK_298] = 0x00FF,
    [MT9M111_AE_SPEED_B] = 0xDF20, [MT9M111_SEQUENCER_2] = 0x0100, [MT9M111_SEQUENCER_5] = 0x21A0,
    [MT9M111_SEQUENCER_6] = 0x1E9B, [MT9M111_SEQUENCER_7] = 0x4A4A, [MT9M111_SEQUENCER_8] = 0x168D,
    [MT9M111_SEQUENCER_9] = 0x004D, [MT9M111_SEQUENCER_11] = 0x0208, [MT9M111_AWB_14] = 0x0008,
    [MT9M111_COLOR_CORR_29] = 0x006E, [MT9M111_COLOR_CORR_30] = 0x0087, [MT9M111_COLOR_CORR_31] = 0x0036,
    [MT9M111_COLOR_CORR_32] = 0x000D, [MT9M111_COLOR_CORR_33] = 0x00AB, [MT9M111_COLOR_CORR_34] = 0x0088,
    [MT9M111_COLOR_CORR_35] = 0x0048, [MT9M111_COLOR_CORR_36] = 0x0057, [MT9M111_COLOR_CORR_37] = 0x005E,
    [MT9M111_COLOR_CORR_38] = 0x007A, [MT9M111_COLOR_CORR_39] = 0x503F, [MT9M111_COLOR_CORR_40] = 0xA880,
};

static void mt9m111_reset_pages(MT9M111State *s, uint32_t first_page, uint32_t count) {
    uint32_t first = first_page * MT9M111_PAGE_REGS;

    memcpy(&s->regs[first], &MT9M111_RESET_REGS[first], count * MT9M111_PAGE_REGS * sizeof(s->regs[0]));
}

static bool mt9m111_is_held_in_reset(MT9M111State *s, uint32_t reg) {
    uint16_t mask = reg < MT9M111_PAGE_REGS ? MT9M111_RESET_RESET_MODE : MT9M111_RESET_RESET_SOC;

    return (s->regs[MT9M111_RESET] & mask) != 0;
}

static uint16_t mt9m111_read_reg(MT9M111State *s, uint32_t reg) {
    if (reg >= MT9M111_REG_COUNT)
        return MT9M111_ABSENT_VALUE;
    if (reg >= MT9M111_PAGE_REGS && mt9m111_is_held_in_reset(s, reg))
        return 0;

    switch (reg) {
        case MT9M111_CONTEXT_CONTROL:
            return s->regs[MT9M111_GLOBAL_CONTEXT_CONTROL] & MT9M111_SENSOR_CONTEXT_MASK;
        case MT9M111_GLOBAL_GAIN:
            return s->regs[MT9M111_GREEN1_GAIN];
        default:
            return s->regs[reg];
    }
}

static uint16_t mt9m111_read(MT9M111State *s, uint8_t index) {
    uint32_t reg = s->page * MT9M111_PAGE_REGS + index;
    uint16_t value = index == MT9M111_PAGE_MAP ? s->page : mt9m111_read_reg(s, reg);

    DEBUG_IO_READ(&s->dbg, reg, 2, value);
    return value;
}

static void mt9m111_write_reset(MT9M111State *s, uint16_t value) {
    if (value & MT9M111_RESET_RESET_MODE) {
        mt9m111_reset_pages(s, 0, 1);
        value |= MT9M111_RESET_CHIP_ENABLE;
    }
    if (value & MT9M111_RESET_RESET_SOC)
        mt9m111_reset_pages(s, 1, MT9M111_PAGE_COUNT - 1);
    s->regs[MT9M111_RESET] = value & ~MT9M111_RESET_RESTART_FRAME;
}

static void mt9m111_write_reg(MT9M111State *s, uint32_t reg, uint16_t value) {
    if (reg == MT9M111_RESET) {
        mt9m111_write_reset(s, value);
        return;
    }
    if (reg >= MT9M111_REG_COUNT || mt9m111_is_held_in_reset(s, reg))
        return;

    switch (reg) {
        case MT9M111_CHIP_VERSION:
        case MT9M111_CHIP_VERSION_COPY:
        case MT9M111_LINE_COUNTER:
        case MT9M111_FRAME_COUNTER:
        case MT9M111_REDUCER_XZOOM_CURRENT:
        case MT9M111_REDUCER_YZOOM_CURRENT:
            break;

        case MT9M111_CONTEXT_CONTROL:
            s->regs[MT9M111_GLOBAL_CONTEXT_CONTROL] = value;
            break;

        case MT9M111_GLOBAL_GAIN:
            s->regs[MT9M111_GREEN1_GAIN] = value;
            s->regs[MT9M111_BLUE_GAIN] = value;
            s->regs[MT9M111_RED_GAIN] = value;
            s->regs[MT9M111_GREEN2_GAIN] = value;
            break;

        default:
            s->regs[reg] = value;
            break;
    }
}

static void mt9m111_write(MT9M111State *s, uint8_t index, uint16_t value) {
    uint32_t reg = s->page * MT9M111_PAGE_REGS + index;

    DEBUG_IO_WRITE(&s->dbg, reg, 2, value);
    if (index == MT9M111_PAGE_MAP) {
        s->page = value & MT9M111_PAGE_MAP_PAGE;
        return;
    }
    mt9m111_write_reg(s, reg, value);
}

static int mt9m111_event(I2CTarget *target, enum i2c_event event) {
    MT9M111State *s = MT9M111(OBJECT(target));

    if (!s->is_powered || !clock_get_hz(s->clkin))
        return -1;

    if (event == I2C_START_SEND || event == I2C_START_SEND_ASYNC)
        s->has_index = false;
    s->is_low_byte = false;
    return 0;
}

static uint8_t mt9m111_recv(I2CTarget *target) {
    MT9M111State *s = MT9M111(OBJECT(target));

    if (s->index == MT9M111_BYTE_WISE_ADDR)
        return mt9m111_read(s, s->half_reg);

    uint16_t value = mt9m111_read(s, s->index);

    s->half_reg = s->index;
    s->is_low_byte = !s->is_low_byte;
    if (s->is_low_byte)
        return value >> 8;
    s->index++;
    return value;
}

static int mt9m111_send(I2CTarget *target, uint8_t data) {
    MT9M111State *s = MT9M111(OBJECT(target));

    if (!s->has_index) {
        s->index = data;
        s->has_index = true;
        return 0;
    }
    if (s->index == MT9M111_BYTE_WISE_ADDR) {
        mt9m111_write(s, s->half_reg, (s->high_byte << 8) | data);
        return 0;
    }

    s->is_low_byte = !s->is_low_byte;
    if (s->is_low_byte) {
        s->half_reg = s->index;
        s->high_byte = data;
        return 0;
    }
    mt9m111_write(s, s->index, (s->high_byte << 8) | data);
    s->index++;
    return 0;
}

static void mt9m111_reset(DeviceState *dev) {
    MT9M111State *s = MT9M111(dev);

    mt9m111_reset_pages(s, 0, MT9M111_PAGE_COUNT);
    s->page = 0;
    s->index = 0;
    s->has_index = false;
    s->is_low_byte = false;
    s->half_reg = 0;
    s->high_byte = 0;
}

static void mt9m111_handle_vdd(void *opaque, int _line, int level) {
    MT9M111State *s = opaque;
    bool is_powered = level != 0;

    if (is_powered && !s->is_powered)
        mt9m111_reset(DEVICE(s));
    s->is_powered = is_powered;
}

static void mt9m111_realize(DeviceState *dev, Error **_errp) {
    MT9M111State *s = MT9M111(dev);

    debug_channel_init_device_regs(&s->dbg, dev, &mt9m111_debug_regs);
}

static void mt9m111_unrealize(DeviceState *dev) {
    MT9M111State *s = MT9M111(dev);

    debug_channel_cleanup(&s->dbg);
}

static const Property mt9m111_properties[] = {
    DEFINE_PROP_UINT32("addr", MT9M111State, i2c_address, 0),
};

static void mt9m111_init(Object *obj) {
    MT9M111State *s = MT9M111(obj);
    DeviceState *dev = DEVICE(obj);

    s->clkin = qdev_init_clock_in(dev, "CLKIN", NULL, NULL, 0);
    qdev_init_gpio_in_named(dev, mt9m111_handle_vdd, "VDD", 1);
    i2c_target_port_init(&s->i2c_port, dev, "I2C", I2C_TARGET(obj), &s->i2c_address);
    i2c_target_port_add_pins(&s->i2c_port, "SCLK", "SDATA");
}

static void mt9m111_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    I2CTargetClass *k = I2C_TARGET_CLASS(klass);

    device_class_set_props(dc, mt9m111_properties);
    device_class_set_legacy_reset(dc, mt9m111_reset);
    dc->realize = mt9m111_realize;
    dc->unrealize = mt9m111_unrealize;
    k->event = mt9m111_event;
    k->recv = mt9m111_recv;
    k->send = mt9m111_send;
}

static const TypeInfo mt9m111_types[] = {
    {
        .name = TYPE_MT9M111,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(MT9M111State),
        .instance_init = mt9m111_init,
        .class_init = mt9m111_class_init,
        .interfaces = (const InterfaceInfo[]) {
            { TYPE_I2C_TARGET },
            { }
        },
    },
};

DEFINE_TYPES(mt9m111_types)
