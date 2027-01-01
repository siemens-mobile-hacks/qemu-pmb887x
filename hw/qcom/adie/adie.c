/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include <math.h>

#include "hw/analog/analog-wire.h"
#include "hw/audio/audio-input.h"
#include "hw/audio/audio-router.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/sysbus.h"
#include "hw/qcom/adie.h"
#include "hw/qcom/mod.h"
#include "hw/ssi/sbi-bus.h"
#include "system/debug-channel.h"

#include "regs.h"

OBJECT_DECLARE_SIMPLE_TYPE(QcomAdie, QCOM_ADIE)

#define ADIE_SBI_ADDRESS 0x25
#define ADIE_REGS 128

#define HKADC_EXTERNAL_INPUTS 6
#define HKADC_INTERNAL_INPUT 7
#define HKADC_INTERNAL_INPUT_VOLTS 1.826
#define HKADC_CONVERSION_CLOCKS 16

#define CODEC_DAC_INPUT 0
#define CODEC_DAC_STREAM 0

/* MICAMP2 is an external filter circuit; this is its typical gain. */
#define CODEC_MIC_AMP2_GAIN_DB 18

enum CodecOutput {
    CODEC_OUTPUT_EAR1,
    CODEC_OUTPUT_AUXO,
    CODEC_OUTPUT_COUNT,
};

enum CodecInput {
    CODEC_INPUT_MIC1,
    CODEC_INPUT_MIC2,
    CODEC_INPUT_COUNT,
};

struct QcomAdie {
    SysBusDevice parent_obj;
    DebugChannel dbg;
    SbiSlavePort sbi_port;
    Clock *hkadc_clock;
    AnalogWire *hkain[HKADC_EXTERNAL_INPUTS];
    AnalogPort vdd_a;

    QcomCycleTimer conversion_timer;
    uint8_t hkadc_config;
    uint8_t hkadc_setup;
    uint8_t hkadc_data;
    uint8_t hkadc_status;

    uint8_t codec[ADIE_REGS];
    AudioLineBus *outputs[CODEC_OUTPUT_COUNT];
    AudioRouter router;
    AudioInputBus *inputs[CODEC_INPUT_COUNT];
    AudioInputBus *captured_input;
    uint32_t capture_hz;
};

static const char *const HKADC_INPUT_NAMES[HKADC_EXTERNAL_INPUTS] = {
    "HKAIN0", "HKAIN1", "HKAIN2", "HKAIN3", "HKAIN4", "HKAIN5",
};

static AnalogLoad adie_get_vdd_a_load(AnalogPort *_port) {
    return (AnalogLoad) { };
}

static double adie_get_load_volts(AnalogLoad load) {
    return load.conductance > 0 ? load.current / load.conductance : 0;
}

static uint32_t hkadc_get_hz(QcomAdie *p) {
    uint32_t divider_code = (p->hkadc_setup & ADIE_HKADC_SETUP_CLK_DIV) >> ADIE_HKADC_SETUP_CLK_DIV_SHIFT;

    return clock_get_hz(p->hkadc_clock) / (2 << divider_code);
}

static double hkadc_get_reference_volts(QcomAdie *p) {
    if (p->hkadc_config & ADIE_HKADC_CONFIG_VREF_VDD_A)
        return adie_get_load_volts(analog_port_get_far_load(&p->vdd_a));

    switch (p->hkadc_config & ADIE_HKADC_CONFIG_VREF) {
        case ADIE_HKADC_CONFIG_VREF_1V826:
            return 1.826;
        case ADIE_HKADC_CONFIG_VREF_1V217:
            return 1.217;
        case ADIE_HKADC_CONFIG_VREF_0V609:
            return 0.609;
        default:
            DEBUG_UNIMP(&p->dbg, "reference of HKADC_CONFIG = %02X\n", p->hkadc_config);
            return 0;
    }
}

static double hkadc_get_input_volts(QcomAdie *p) {
    uint32_t channel = (p->hkadc_config & ADIE_HKADC_CONFIG_CHANNEL) >> ADIE_HKADC_CONFIG_CHANNEL_SHIFT;

    if (channel < HKADC_EXTERNAL_INPUTS)
        return adie_get_load_volts(analog_wire_get_load(p->hkain[channel], NULL));
    if (channel == HKADC_INTERNAL_INPUT)
        return HKADC_INTERNAL_INPUT_VOLTS;
    DEBUG_UNIMP(&p->dbg, "input of HKADC_CONFIG = %02X\n", p->hkadc_config);
    return 0;
}

static uint8_t hkadc_measure(QcomAdie *p) {
    double reference_volts = hkadc_get_reference_volts(p);
    double input_volts = hkadc_get_input_volts(p);
    uint8_t data = UINT8_MAX;

    if (input_volts < reference_volts)
        data = lround(MAX(input_volts, 0) / reference_volts * UINT8_MAX);
    DEBUG_LOG(&p->dbg, "HKADC_CONFIG %02X: input %.3f V, reference %.3f V, data %02X\n", p->hkadc_config, input_volts,
        reference_volts, data);
    return data;
}

static void hkadc_start(QcomAdie *p, int64_t start_ns) {
    if (p->hkadc_setup & ADIE_HKADC_SETUP_RESET)
        return;
    p->hkadc_status = 0;
    qcom_cycle_timer_start(&p->conversion_timer, start_ns, HKADC_CONVERSION_CLOCKS, hkadc_get_hz(p));
}

static void hkadc_complete_elapsed(QcomAdie *p, int64_t time_ns) {
    if (!p->conversion_timer.is_running || p->conversion_timer.end_ns > time_ns)
        return;
    qcom_cycle_timer_stop(&p->conversion_timer);
    p->hkadc_data = hkadc_measure(p);
    p->hkadc_status = ADIE_HKADC_STATUS_EOC;
}

static void hkadc_reset(QcomAdie *p) {
    qcom_cycle_timer_stop(&p->conversion_timer);
    p->hkadc_data = 0;
    p->hkadc_status = 0;
}

static void hkadc_write_setup(QcomAdie *p, uint8_t value, int64_t time_ns) {
    p->hkadc_setup = value;
    if (value & ADIE_HKADC_SETUP_RESET)
        hkadc_reset(p);
    qcom_cycle_timer_set_hz(&p->conversion_timer, time_ns, hkadc_get_hz(p));
}

static void hkadc_handle_timer(void *opaque) {
    hkadc_complete_elapsed(opaque, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static void hkadc_handle_clock(void *opaque, ClockEvent _event) {
    QcomAdie *p = opaque;
    int64_t now_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    hkadc_complete_elapsed(p, now_ns);
    qcom_cycle_timer_set_hz(&p->conversion_timer, now_ns, hkadc_get_hz(p));
}

static void codec_update_outputs(QcomAdie *p) {
    bool is_auxo_on = p->codec[ADIE_CODEC_OUTPUT] & ADIE_CODEC_OUTPUT_AUXO;

    audio_router_set_route(&p->router, CODEC_OUTPUT_EAR1, CODEC_DAC_INPUT, !is_auxo_on, 0);
    audio_router_set_route(&p->router, CODEC_OUTPUT_AUXO, CODEC_DAC_INPUT, is_auxo_on, 0);
    audio_router_update(&p->router);
}

static AudioInputBus *codec_get_selected_input(QcomAdie *p) {
    switch (p->codec[ADIE_CODEC_C1] & ADIE_CODEC_C1_MICSEL) {
        case ADIE_CODEC_C1_MICSEL_MIC1:
            return p->inputs[CODEC_INPUT_MIC1];
        case ADIE_CODEC_C1_MICSEL_MIC2:
            return p->inputs[CODEC_INPUT_MIC2];
        default:
            return NULL;
    }
}

static void codec_update_capture(QcomAdie *p) {
    AudioInputBus *input = p->capture_hz ? codec_get_selected_input(p) : NULL;

    if (input == p->captured_input)
        return;
    if (p->captured_input)
        audio_input_stop(p->captured_input);
    p->captured_input = input;
    if (input)
        audio_input_start(input, p->capture_hz);
}

static int codec_get_capture_gain_db(QcomAdie *p) {
    switch (p->codec[ADIE_CODEC_C1] & ADIE_CODEC_C1_MIC_AMP1_GAIN) {
        case ADIE_CODEC_C1_MIC_AMP1_GAIN_MINUS_2DB:
            return CODEC_MIC_AMP2_GAIN_DB - 2;
        case ADIE_CODEC_C1_MIC_AMP1_GAIN_PLUS_6DB:
            return CODEC_MIC_AMP2_GAIN_DB + 6;
        case ADIE_CODEC_C1_MIC_AMP1_GAIN_PLUS_8DB:
            return CODEC_MIC_AMP2_GAIN_DB + 8;
        case ADIE_CODEC_C1_MIC_AMP1_GAIN_PLUS_16DB:
            return CODEC_MIC_AMP2_GAIN_DB + 16;
        default:
            DEBUG_UNIMP(&p->dbg, "microphone gain in CODEC_C1 = %02X\n", p->codec[ADIE_CODEC_C1]);
            return CODEC_MIC_AMP2_GAIN_DB;
    }
}

void qcom_adie_start_playback(DeviceState *dev, const AudioLineFormat *format) {
    audio_router_start(&QCOM_ADIE(dev)->router, CODEC_DAC_INPUT, CODEC_DAC_STREAM, format);
}

void qcom_adie_stop_playback(DeviceState *dev) {
    audio_router_stop(&QCOM_ADIE(dev)->router, CODEC_DAC_INPUT, CODEC_DAC_STREAM);
}

void qcom_adie_write_playback(DeviceState *dev, const int16_t *frames, size_t frame_count) {
    audio_router_write(&QCOM_ADIE(dev)->router, CODEC_DAC_INPUT, CODEC_DAC_STREAM, frames, frame_count);
}

void qcom_adie_start_capture(DeviceState *dev, uint32_t sample_rate_hz) {
    QcomAdie *p = QCOM_ADIE(dev);

    p->capture_hz = sample_rate_hz;
    codec_update_capture(p);
}

void qcom_adie_stop_capture(DeviceState *dev) {
    QcomAdie *p = QCOM_ADIE(dev);

    p->capture_hz = 0;
    codec_update_capture(p);
}

void qcom_adie_read_capture(DeviceState *dev, int16_t *frames, size_t frame_count) {
    QcomAdie *p = QCOM_ADIE(dev);

    if (!p->captured_input) {
        memset(frames, 0, frame_count * sizeof(frames[0]));
        return;
    }
    audio_input_read(p->captured_input, frames, frame_count);

    float gain = powf(10.0f, codec_get_capture_gain_db(p) / 20.0f);
    for (size_t i = 0; i < frame_count; i++)
        frames[i] = CLAMP(lrintf(frames[i] * gain), INT16_MIN, INT16_MAX);
}

static uint8_t adie_get_reg(QcomAdie *p, uint8_t reg) {
    switch (reg) {
        case ADIE_HKADC_CONFIG:
            return p->hkadc_config;
        case ADIE_HKADC_SETUP:
            return p->hkadc_setup;
        case ADIE_HKADC_CONV_START:
            return 0;
        case ADIE_HKADC_DATA:
            return p->hkadc_data;
        case ADIE_HKADC_STATUS:
            return p->hkadc_status;
        default:
            return p->codec[reg];
    }
}

static uint8_t adie_read(SbiSlave *slave, uint8_t reg, int64_t end_ns) {
    QcomAdie *p = QCOM_ADIE(slave);

    hkadc_complete_elapsed(p, end_ns);
    uint8_t value = adie_get_reg(p, reg);
    DEBUG_IO_READ(&p->dbg, reg, 1, value);
    return value;
}

static void adie_write(SbiSlave *slave, uint8_t reg, uint8_t value, int64_t end_ns) {
    QcomAdie *p = QCOM_ADIE(slave);

    DEBUG_IO_WRITE(&p->dbg, reg, 1, value);
    hkadc_complete_elapsed(p, end_ns);

    switch (reg) {
        case ADIE_HKADC_CONFIG:
            p->hkadc_config = value;
            if (p->hkadc_setup & ADIE_HKADC_SETUP_CONVERT_ON_CONFIG_WR)
                hkadc_start(p, end_ns);
            break;
        case ADIE_HKADC_SETUP:
            hkadc_write_setup(p, value, end_ns);
            break;
        case ADIE_HKADC_CONV_START:
            hkadc_start(p, end_ns);
            break;
        case ADIE_HKADC_DATA:
        case ADIE_HKADC_STATUS:
            break;
        case ADIE_CODEC_C1:
            p->codec[reg] = value;
            codec_update_capture(p);
            break;
        case ADIE_CODEC_OUTPUT:
            p->codec[reg] = value;
            codec_update_outputs(p);
            break;
        default:
            p->codec[reg] = value;
            break;
    }
}

static void adie_init(Object *obj) {
    QcomAdie *p = QCOM_ADIE(obj);
    DeviceState *dev = DEVICE(obj);

    for (int i = 0; i < HKADC_EXTERNAL_INPUTS; i++)
        p->hkain[i] = analog_wire_init(dev, HKADC_INPUT_NAMES[i]);
    analog_port_init(&p->vdd_a, dev, "VDD_A", adie_get_vdd_a_load);
    qcom_cycle_timer_init(&p->conversion_timer, hkadc_handle_timer, p);
    sbi_slave_port_init(&p->sbi_port, dev, "SBI", SBI_SLAVE(obj));
    p->outputs[CODEC_OUTPUT_EAR1] = audio_line_bus_init(dev, "EAR1");
    p->outputs[CODEC_OUTPUT_AUXO] = audio_line_bus_init(dev, "AUXO");
    audio_line_bus_add_pins(p->outputs[CODEC_OUTPUT_EAR1], "EAR1OP", "EAR1ON");
    audio_line_bus_add_pins(p->outputs[CODEC_OUTPUT_AUXO], "AUXOP_AUXOL", "AUXON_AUXOR");
    audio_router_init(&p->router, p->outputs, CODEC_OUTPUT_COUNT, CODEC_DAC_INPUT + 1, &p->dbg);
    p->inputs[CODEC_INPUT_MIC1] = audio_input_bus_init(dev, "MIC1");
    p->inputs[CODEC_INPUT_MIC2] = audio_input_bus_init(dev, "MIC2");
    audio_input_bus_add_pins(p->inputs[CODEC_INPUT_MIC1], "MIC1P", "MIC1N");
    audio_input_bus_add_pins(p->inputs[CODEC_INPUT_MIC2], "MIC2P", "MIC2N");
    p->hkadc_clock = qdev_init_clock_in(dev, "HKADC_CLK", hkadc_handle_clock, p, ClockUpdate);
}

static void adie_realize(DeviceState *dev, Error **_errp) {
    debug_channel_init_device_regs(&QCOM_ADIE(dev)->dbg, dev, &qcom_adie_debug_regs);
}

static void adie_finalize(Object *obj) {
    QcomAdie *p = QCOM_ADIE(obj);

    qcom_cycle_timer_destroy(&p->conversion_timer);
    audio_router_cleanup(&p->router);
}

static void adie_reset(DeviceState *dev) {
    QcomAdie *p = QCOM_ADIE(dev);

    hkadc_reset(p);
    p->hkadc_config = 0;
    p->hkadc_setup = 0;
    memset(p->codec, 0, sizeof(p->codec));
    codec_update_outputs(p);
    codec_update_capture(p);
}

static void adie_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    SbiSlaveClass *sc = SBI_SLAVE_CLASS(klass);

    dc->realize = adie_realize;
    device_class_set_legacy_reset(dc, adie_reset);
    sc->address = ADIE_SBI_ADDRESS;
    sc->read = adie_read;
    sc->write = adie_write;
}

static const TypeInfo adie_types[] = {
    {
        .name = TYPE_QCOM_ADIE,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(QcomAdie),
        .instance_init = adie_init,
        .instance_finalize = adie_finalize,
        .class_init = adie_class_init,
        .interfaces = (const InterfaceInfo[]) {
            { TYPE_SBI_SLAVE },
            { NULL },
        },
    },
};

DEFINE_TYPES(adie_types)
