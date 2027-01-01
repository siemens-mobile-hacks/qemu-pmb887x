/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"

#include "hw/audio/audio-input.h"
#include "hw/audio/audio-line.h"
#include "hw/core/qdev-properties.h"
#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"

/* Measured on hardware. */
#define AFE_SAMPLE_CYCLES 13056
#define AFE_OUTPUT_BUFFER_MS 60

typedef struct IfxDspAfeV3 IfxDspAfeV3;

struct IfxDspAfeV3 {
    DspPeripheral peripheral;
    uint16_t control;
    int16_t output_sample;
    int16_t input_sample;
    size_t cycles;
    qemu_irq irq;
    AudioLineBus *output_bus;
    AudioInputBus *input_bus;
    /* Zero while the audio buses are stopped. */
    uint32_t sample_rate_hz;
};

#define TYPE_IFX_DSP_AFE_V3 "ifx-dsp-afe-v3"
OBJECT_DECLARE_SIMPLE_TYPE(IfxDspAfeV3, IFX_DSP_AFE_V3)

static bool afe_v3_active(const IfxDspAfeV3 *p) {
    return p->peripheral.clock_hz != 0 && (p->control & TEAK_AFEv3_CTRL_STOP) == 0;
}

static void afe_v3_update_buses(IfxDspAfeV3 *p) {
    uint32_t sample_rate_hz = afe_v3_active(p) ? DIV_ROUND_UP(p->peripheral.clock_hz, AFE_SAMPLE_CYCLES) : 0;

    if (sample_rate_hz == p->sample_rate_hz)
        return;
    if (p->sample_rate_hz) {
        audio_line_stop(p->output_bus, 0);
        audio_input_stop(p->input_bus);
    }
    p->sample_rate_hz = sample_rate_hz;
    if (sample_rate_hz) {
        AudioLineFormat format = {
            .sample_rate_hz = sample_rate_hz,
            .channels = 1,
            .buffer_ms = AFE_OUTPUT_BUFFER_MS,
        };

        audio_line_start(p->output_bus, 0, &format);
        audio_input_start(p->input_bus, sample_rate_hz);
    }
}

static void afe_v3_convert_sample(IfxDspAfeV3 *p) {
    audio_line_write(p->output_bus, 0, &p->output_sample, 1);
    audio_input_read(p->input_bus, &p->input_sample, 1);
    qemu_irq_pulse(p->irq);
}

static void afe_v3_update(DspPeripheral *peripheral) {
    IfxDspAfeV3 *p = container_of(peripheral, IfxDspAfeV3, peripheral);
    size_t cycles = dsp_peripheral_take_cycles(peripheral);

    if (!afe_v3_active(p)) {
        timer_del(peripheral->event_timer);
        return;
    }
    p->cycles += cycles;
    while (p->cycles >= AFE_SAMPLE_CYCLES) {
        p->cycles -= AFE_SAMPLE_CYCLES;
        afe_v3_convert_sample(p);
    }
    dsp_peripheral_arm_event(peripheral, AFE_SAMPLE_CYCLES - p->cycles);
}

static void afe_v3_clock_changed(DspPeripheral *peripheral) {
    afe_v3_update_buses(container_of(peripheral, IfxDspAfeV3, peripheral));
}

static bool afe_v3_is_active(DspPeripheral *peripheral) {
    return afe_v3_active(container_of(peripheral, IfxDspAfeV3, peripheral));
}

static uint64_t afe_v3_read(void *opaque, hwaddr address, unsigned _size) {
    IfxDspAfeV3 *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);
    uint16_t value = 0;

    afe_v3_update(&p->peripheral);
    switch (offset) {
        case TEAK_AFEv3_OUT_DATA:
            value = p->output_sample;
            break;

        case TEAK_AFEv3_IN_DATA:
            value = p->input_sample;
            break;

        case TEAK_AFEv3_CTRL:
            value = p->control;
            break;
    }

    dsp_peripheral_debug_io(&p->peripheral, offset, value, false);
    return value;
}

static void afe_v3_write(void *opaque, hwaddr address, uint64_t value, unsigned _size) {
    IfxDspAfeV3 *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);

    dsp_peripheral_debug_io(&p->peripheral, offset, value, true);
    afe_v3_update(&p->peripheral);
    switch (offset) {
        case TEAK_AFEv3_OUT_DATA:
            p->output_sample = value;
            break;

        case TEAK_AFEv3_CTRL:
            p->control = value;
            afe_v3_update_buses(p);
            afe_v3_update(&p->peripheral);
            break;
    }
}

static const MemoryRegionOps afe_v3_mmio_ops = {
    .read = afe_v3_read,
    .write = afe_v3_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static void afe_v3_reset(DeviceState *dev) {
    IfxDspAfeV3 *p = IFX_DSP_AFE_V3(dev);

    p->control = 0;
    p->output_sample = 0;
    p->input_sample = 0;
    p->cycles = 0;
    afe_v3_update_buses(p);
}

static void afe_v3_init(Object *obj) {
    qdev_init_gpio_out_named(DEVICE(obj), &IFX_DSP_AFE_V3(obj)->irq, "IRQ", 1);
}

static const Property afe_v3_properties[] = {
    DEFINE_PROP_LINK("ep-bus", IfxDspAfeV3, output_bus, TYPE_AUDIO_LINE_BUS, AudioLineBus *),
    DEFINE_PROP_LINK("mic1-bus", IfxDspAfeV3, input_bus, TYPE_AUDIO_INPUT_BUS, AudioInputBus *),
};

static void afe_v3_class_init(ObjectClass *klass, const void *_data) {
    DspPeripheralClass *class = IFX_DSP_PERIPHERAL_CLASS(klass);

    class->mmio_ops = &afe_v3_mmio_ops;
    class->update = afe_v3_update;
    class->clock_changed = afe_v3_clock_changed;
    class->is_active = afe_v3_is_active;
    device_class_set_legacy_reset(DEVICE_CLASS(klass), afe_v3_reset);
    device_class_set_props(DEVICE_CLASS(klass), afe_v3_properties);
}

static const TypeInfo afe_v3_info = {
    .name = TYPE_IFX_DSP_AFE_V3,
    .parent = TYPE_IFX_DSP_PERIPHERAL,
    .instance_size = sizeof(IfxDspAfeV3),
    .instance_init = afe_v3_init,
    .class_init = afe_v3_class_init,
};

static void afe_v3_register_types(void) {
    type_register_static(&afe_v3_info);
}
type_init(afe_v3_register_types)
