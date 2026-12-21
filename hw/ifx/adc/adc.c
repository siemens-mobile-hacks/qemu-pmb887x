/*
 * ADC
 * */
#include "qemu/osdep.h"

#include <math.h>

#include "hw/core/sysbus.h"
#include "system/memory.h"
#include "cpu.h"
#include "qemu/timer.h"
#include "hw/core/qdev-properties.h"
#include "hw/analog/analog-wire.h"

#include "hw/arm/pmb887x/adc.h"
#include "hw/arm/pmb887x/gen/cpu_regs.h"
#include "hw/arm/pmb887x/gen/cpu_meta.h"
#include "hw/arm/pmb887x/mod.h"

#define TYPE_PMB887X_ADC    "pmb887x-adc"
#define PMB887X_ADC(obj)    OBJECT_CHECK(pmb887x_adc_t, (obj), TYPE_PMB887X_ADC)

#define ADC_ZERO_VALUE      0x800
#define ADC_MAX_VALUE       0xFFF
#define ADC_LSB_PER_VOLT    2075.0

#define ADC_CURRENT_STEP_AMPERES        30e-6
#define ADC_REFERENCE_CURRENT_AMPERES   60e-6

/* Clock cycles after the K/L divider, measured by the adc-timing test */
#define ADC_CONVERSION_CYCLES           449
#define ADC_WAKEUP_CYCLES               373
#define ADC_SAMPLE_CYCLES_PER_DIVIDER   32

typedef enum pmb887x_adc_input_t pmb887x_adc_input_t;
typedef struct pmb887x_adc_amplifier_t pmb887x_adc_amplifier_t;
typedef struct pmb887x_adc_mode_t pmb887x_adc_mode_t;
typedef struct pmb887x_adc_t pmb887x_adc_t;

enum pmb887x_adc_input_t {
    ADC_INPUT_NONE,
    ADC_INPUT_M0,
    ADC_INPUT_M1,
    ADC_INPUT_M2,
    ADC_INPUT_M7,
    ADC_INPUT_M8,
    ADC_INPUT_M9,
    ADC_INPUT_M10,
    ADC_INPUT_COUNT,
};

/*
 * The preamplifier loads every selected input with a resistor to its own bias
 * voltage and joins the two inputs of a differential mode with another one.
 * The values are fitted to measured hardware.
 */
struct pmb887x_adc_amplifier_t {
    double gain;
    double bias_volts;
    double bias_ohms;
    double cross_ohms;
};

struct pmb887x_adc_mode_t {
    const pmb887x_adc_amplifier_t *amplifier;
    pmb887x_adc_input_t input;
    pmb887x_adc_input_t reference;
    int polarity;
};

struct pmb887x_adc_t {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    uint32_t revision;

    qemu_irq irq[2];

    pmb887x_clc_reg_t clc;
    pmb887x_src_reg_t src[2];

    uint32_t pllcon;
    uint32_t con0;
    uint32_t con1;
    uint32_t stat;
    uint16_t data[8];

    QEMUTimer *timer;
    int64_t timer_remaining_ns;
    int64_t wakeup_end_ns;
    int64_t sample_start_ns;
    int64_t sample_end_ns;
    int64_t group_start_ns;
    uint32_t sample_index;
    bool is_converting;
    bool is_reference_sample;
    bool is_triggered;

    AnalogWire *wires[ADC_INPUT_COUNT];
};

static const char *const INPUT_NAMES[ADC_INPUT_COUNT] = {
    [ADC_INPUT_M0]  = "M0",
    [ADC_INPUT_M1]  = "M1",
    [ADC_INPUT_M2]  = "M2",
    [ADC_INPUT_M7]  = "M7",
    [ADC_INPUT_M8]  = "M8",
    [ADC_INPUT_M9]  = "M9",
    [ADC_INPUT_M10] = "M10",
};

static const pmb887x_adc_amplifier_t SINGLE_A = { 0.5, 0.48, 538e3 };
static const pmb887x_adc_amplifier_t SINGLE_B = { 1.0, 0.40, 597e3 };
static const pmb887x_adc_amplifier_t SINGLE_M10 = { 0.4, 0.50, 131e3 };
static const pmb887x_adc_amplifier_t DIFFERENTIAL_A = { 0.5, 0.60, 672e3, 2688e3 };
static const pmb887x_adc_amplifier_t DIFFERENTIAL_B = { 1.0, 0.60, 896e3, 1792e3 };

static const pmb887x_adc_mode_t MODES[] = {
    [ADC_CTRL_MX_M0]    = { &SINGLE_A, ADC_INPUT_M0, ADC_INPUT_NONE, 1 },
    [ADC_CTRL_MX_M1]    = { &SINGLE_A, ADC_INPUT_M1, ADC_INPUT_NONE, 1 },
    [ADC_CTRL_MX_M2]    = { &SINGLE_A, ADC_INPUT_M2, ADC_INPUT_NONE, 1 },
    [ADC_CTRL_MX_M7]    = { &SINGLE_B, ADC_INPUT_M7, ADC_INPUT_NONE, -1 },
    [ADC_CTRL_MX_M8]    = { &SINGLE_B, ADC_INPUT_M8, ADC_INPUT_NONE, -1 },
    [ADC_CTRL_MX_M9]    = { &SINGLE_B, ADC_INPUT_M9, ADC_INPUT_NONE, -1 },
    [ADC_CTRL_MX_M10]   = { &SINGLE_M10, ADC_INPUT_M10, ADC_INPUT_NONE, 1 },
    [ADC_CTRL_MX_M0_M9_A]   = { &DIFFERENTIAL_A, ADC_INPUT_M0, ADC_INPUT_M9, 1 },
    [ADC_CTRL_MX_M1_M9_A]   = { &DIFFERENTIAL_A, ADC_INPUT_M1, ADC_INPUT_M9, 1 },
    [ADC_CTRL_MX_M2_M9_A]   = { &DIFFERENTIAL_A, ADC_INPUT_M2, ADC_INPUT_M9, 1 },
    [ADC_CTRL_MX_M8_M7_A]   = { &DIFFERENTIAL_A, ADC_INPUT_M7, ADC_INPUT_M8, -1 },
    [ADC_CTRL_MX_M1_M8_A]   = { &DIFFERENTIAL_A, ADC_INPUT_M1, ADC_INPUT_M8, 1 },
    [ADC_CTRL_MX_M2_M7_A]   = { &DIFFERENTIAL_A, ADC_INPUT_M2, ADC_INPUT_M7, 1 },
    [ADC_CTRL_MX_M0_M9_B]   = { &DIFFERENTIAL_B, ADC_INPUT_M0, ADC_INPUT_M9, 1 },
    [ADC_CTRL_MX_M1_M9_B]   = { &DIFFERENTIAL_B, ADC_INPUT_M1, ADC_INPUT_M9, 1 },
    [ADC_CTRL_MX_M2_M9_B]   = { &DIFFERENTIAL_B, ADC_INPUT_M2, ADC_INPUT_M9, 1 },
    [ADC_CTRL_MX_M1_M8_B]   = { &DIFFERENTIAL_B, ADC_INPUT_M1, ADC_INPUT_M8, 1 },
    [ADC_CTRL_MX_M8_M7_B]   = { &DIFFERENTIAL_B, ADC_INPUT_M7, ADC_INPUT_M8, -1 },
    [ADC_CTRL_MX_M2_M7_B]   = { &DIFFERENTIAL_B, ADC_INPUT_M2, ADC_INPUT_M7, 1 },
};

static AnalogLoad adc_get_loaded_input(
    pmb887x_adc_t *p,
    pmb887x_adc_input_t input,
    const pmb887x_adc_amplifier_t *amplifier,
    double current
) {
    AnalogLoad load = analog_wire_get_load(p->wires[input], NULL);
    load.conductance += 1.0 / amplifier->bias_ohms;
    load.current += amplifier->bias_volts / amplifier->bias_ohms + current;
    return load;
}

static double adc_get_amplifier_volts(pmb887x_adc_t *p, const pmb887x_adc_mode_t *mode) {
    const pmb887x_adc_amplifier_t *amplifier = mode->amplifier;
    uint32_t current_steps = (p->con1 & ADC_CTRL_TC) >> ADC_CTRL_TC_SHIFT;
    double input_current = mode->input == ADC_INPUT_M10 ? 0 : current_steps * ADC_CURRENT_STEP_AMPERES;
    AnalogLoad input = adc_get_loaded_input(p, mode->input, amplifier, input_current);
    if (mode->reference == ADC_INPUT_NONE)
        return input.current / input.conductance;

    double reference_current = current_steps ? ADC_REFERENCE_CURRENT_AMPERES : 0;
    AnalogLoad reference = adc_get_loaded_input(p, mode->reference, amplifier, reference_current);
    double open_volts = input.current / input.conductance - reference.current / reference.conductance;
    double source_ohms = 1.0 / input.conductance + 1.0 / reference.conductance;
    return open_volts * amplifier->cross_ohms / (amplifier->cross_ohms + source_ohms);
}

static uint16_t adc_measure(pmb887x_adc_t *p, uint32_t mx) {
    const pmb887x_adc_mode_t *mode = mx < ARRAY_SIZE(MODES) ? &MODES[mx] : NULL;
    if (!mode || !mode->amplifier) {
        DEBUG_GUEST_ERROR(&p->dbg, "unsupported measurement mode %02X\n", mx);
        return ADC_ZERO_VALUE;
    }

    double volts = adc_get_amplifier_volts(p, mode);
    int polarity = (p->con1 & ADC_CTRL_INV) ? -mode->polarity : mode->polarity;
    long value = ADC_ZERO_VALUE + lrint(volts * mode->amplifier->gain * ADC_LSB_PER_VOLT) * polarity;
    uint16_t data = CLAMP(value, 0, ADC_MAX_VALUE);
    DEBUG_LOG(&p->dbg, "measure %s%s%s: %.1f mV, value=%03X\n", INPUT_NAMES[mode->input],
        mode->reference ? "-" : "", mode->reference ? INPUT_NAMES[mode->reference] : "", volts * 1000, data);
    return data;
}

static uint32_t adc_get_kernel_hz(pmb887x_adc_t *p) {
    uint32_t module_hz = pmb887x_clc_get_hz(&p->clc);
    uint32_t numerator = (p->pllcon & ADC_CLK_K) >> ADC_CLK_K_SHIFT;
    uint32_t denominator = (p->pllcon & ADC_CLK_L) >> ADC_CLK_L_SHIFT;

    if (denominator == 0)
        return module_hz;
    return muldiv64(module_hz, numerator, denominator);
}

static int64_t adc_cycles_to_ns(pmb887x_adc_t *p, uint32_t cycles) {
    uint32_t kernel_hz = adc_get_kernel_hz(p);
    return kernel_hz ? muldiv64_round_up(cycles, NANOSECONDS_PER_SECOND, kernel_hz) : 0;
}

static uint32_t adc_get_sample_cycles(pmb887x_adc_t *p) {
    switch (p->con1 & ADC_CTRL_FREQ) {
        case ADC_CTRL_FREQ_DIV_640: return 640 * ADC_SAMPLE_CYCLES_PER_DIVIDER;
        case ADC_CTRL_FREQ_DIV_320: return 320 * ADC_SAMPLE_CYCLES_PER_DIVIDER;
        case ADC_CTRL_FREQ_DIV_160: return 160 * ADC_SAMPLE_CYCLES_PER_DIVIDER;
        case ADC_CTRL_FREQ_DIV_80:  return 80 * ADC_SAMPLE_CYCLES_PER_DIVIDER;
        case ADC_CTRL_FREQ_DIV_40:  return 40 * ADC_SAMPLE_CYCLES_PER_DIVIDER;
        case ADC_CTRL_FREQ_DIV_20:  return 20 * ADC_SAMPLE_CYCLES_PER_DIVIDER;
        case ADC_CTRL_FREQ_DIV_15:  return 15 * ADC_SAMPLE_CYCLES_PER_DIVIDER;
        default:                    return 0;
    }
}

static bool adc_is_busy(pmb887x_adc_t *p) {
    if (!(p->con1 & ADC_CTRL_ADCON))
        return true;
    return p->is_converting && qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) >= p->sample_start_ns;
}

static void adc_schedule_sample(pmb887x_adc_t *p, int64_t start_ns) {
    p->sample_start_ns = start_ns;
    p->sample_end_ns = start_ns + adc_cycles_to_ns(p, ADC_CONVERSION_CYCLES);
    if (adc_get_kernel_hz(p) != 0)
        timer_mod(p->timer, p->sample_end_ns);
}

static void adc_start_group(pmb887x_adc_t *p, int64_t start_ns) {
    p->group_start_ns = start_ns;
    p->is_reference_sample = false;
    adc_schedule_sample(p, start_ns);
}

static void adc_start_sequence(pmb887x_adc_t *p, int64_t start_ns) {
    if (p->is_converting || !(p->con1 & ADC_CTRL_ADCON) || start_ns < p->wakeup_end_ns)
        return;

    p->is_converting = true;
    adc_start_group(p, start_ns);
}

static void adc_stop_sequence(pmb887x_adc_t *p) {
    timer_del(p->timer);
    p->timer_remaining_ns = 0;
    p->is_converting = false;
}

static void adc_store_sample(pmb887x_adc_t *p, uint16_t value, bool is_last) {
    p->data[p->sample_index] = value;
    p->stat = (p->stat & ADC_STAT_READY) | p->sample_index;
    if (is_last) {
        p->stat |= ADC_STAT_READY;
        pmb887x_src_update(&p->src[0], 0, MOD_SRC_SETR);
    }
    p->sample_index = is_last ? 0 : p->sample_index + 1;
}

static void adc_complete_sample(pmb887x_adc_t *p) {
    uint32_t mode = (p->con1 & ADC_CTRL_MX) >> ADC_CTRL_MX_SHIFT;
    uint32_t reference_mode = (p->con1 & ADC_CTRL_MXREF) >> ADC_CTRL_MXREF_SHIFT;
    bool is_last = p->sample_index == (p->con1 & ADC_CTRL_BUFSIZE) >> ADC_CTRL_BUFSIZE_SHIFT;

    adc_store_sample(p, adc_measure(p, p->is_reference_sample ? reference_mode : mode), is_last);
    if (reference_mode && !p->is_reference_sample && !is_last) {
        p->is_reference_sample = true;
        adc_schedule_sample(p, p->sample_end_ns);
        return;
    }

    uint32_t sample_cycles = adc_get_sample_cycles(p);
    bool is_single_shot = sample_cycles == 0;
    if ((p->con1 & ADC_CTRL_ENSTOP) && (is_single_shot || is_last)) {
        p->sample_index = 0;
        adc_stop_sequence(p);
    } else if (is_single_shot) {
        adc_stop_sequence(p);
    } else {
        adc_start_group(p, MAX(p->sample_end_ns, p->group_start_ns + adc_cycles_to_ns(p, sample_cycles)));
    }
}

static void adc_complete_elapsed_samples(pmb887x_adc_t *p, int64_t time_ns) {
    while (timer_pending(p->timer) && p->sample_end_ns <= time_ns)
        adc_complete_sample(p);
}

static void adc_timer_callback(void *opaque) {
    pmb887x_adc_t *p = opaque;
    adc_complete_sample(p);
    adc_complete_elapsed_samples(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

void pmb887x_adc_set_trigger(DeviceState *dev, bool level, int64_t timestamp_ns) {
    pmb887x_adc_t *p = PMB887X_ADC(dev);
    bool is_rising_edge = level && !p->is_triggered;
    p->is_triggered = level;
    if (!is_rising_edge || !(p->con1 & ADC_CTRL_ENTRIG))
        return;

    adc_complete_elapsed_samples(p, timestamp_ns);
    adc_start_sequence(p, timestamp_ns);
}

static void adc_write_ctrl(pmb887x_adc_t *p, uint32_t value) {
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    adc_complete_elapsed_samples(p, now);

    bool was_converting = p->is_converting;
    bool is_powered_up = !(p->con1 & ADC_CTRL_ADCON) && (value & ADC_CTRL_ADCON);
    bool is_reconfigured = ((value ^ p->con1) & ~(ADC_CTRL_START | ADC_CTRL_ENSTOP)) != 0;
    if (is_reconfigured) {
        adc_stop_sequence(p);
        p->sample_index = 0;
    }

    p->con1 = value & ~ADC_CTRL_START;
    if (is_powered_up)
        p->wakeup_end_ns = now + adc_cycles_to_ns(p, ADC_WAKEUP_CYCLES);
    if ((value & ADC_CTRL_START) && !(value & ADC_CTRL_ENTRIG) && !was_converting)
        adc_start_sequence(p, now);
}

static void adc_clock_changed(void *opaque) {
    pmb887x_adc_t *p = opaque;

    if (adc_get_kernel_hz(p) == 0) {
        pmb887x_clc_pause_timer(p->timer, &p->timer_remaining_ns);
    } else if (pmb887x_clc_resume_timer(p->timer, &p->timer_remaining_ns)) {
        int64_t paused_start_ns = p->sample_start_ns;
        p->sample_end_ns = timer_expire_time_ns(p->timer);
        p->sample_start_ns = p->sample_end_ns - adc_cycles_to_ns(p, ADC_CONVERSION_CYCLES);
        p->group_start_ns += p->sample_start_ns - paused_start_ns;
    } else if (p->is_converting && !timer_pending(p->timer)) {
        adc_schedule_sample(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    }
}

static uint64_t adc_io_read(void *opaque, hwaddr haddr, unsigned size) {
    pmb887x_adc_t *p = opaque;

    uint64_t value = 0;
    switch (haddr) {
        case ADC_CLC:
            value = pmb887x_clc_get(&p->clc);
            break;

        case ADC_ID:
            value = 0xF024C000 | p->revision;
            break;

        case ADC_STAT:
            adc_complete_elapsed_samples(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
            value = p->stat | (adc_is_busy(p) ? ADC_STAT_BUSY : 0);
            break;

        case ADC_DATA0 ... ADC_DATA7: {
            uint32_t index = (haddr - ADC_DATA0) / 4;
            adc_complete_elapsed_samples(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
            value = p->data[index];
            p->stat &= ~ADC_STAT_READY;
            break;
        }

        case ADC_CLK:
            value = p->pllcon;
            break;

        case ADC_ANA_CTRL:
            value = p->con0;
            break;

        case ADC_CTRL:
            value = p->con1;
            break;

        case ADC_SRC0:
            value = pmb887x_src_get(&p->src[0]);
            break;

        case ADC_SRC1:
            value = pmb887x_src_get(&p->src[1]);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
            break;
    }

    return value;
}

static void adc_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    pmb887x_adc_t *p = opaque;

    switch (haddr) {
        case ADC_CLC:
            pmb887x_clc_set(&p->clc, value);
            break;

        case ADC_CLK:
            p->pllcon = value;
            adc_clock_changed(p);
            break;

        case ADC_ANA_CTRL:
            p->con0 = value;
            break;

        case ADC_CTRL:
            adc_write_ctrl(p, value);
            break;

        case ADC_SRC0:
            pmb887x_src_set(&p->src[0], value);
            break;

        case ADC_SRC1:
            pmb887x_src_set(&p->src[1], value);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08"PRIX64"\n", haddr, value);
            break;
    }
}

static const MemoryRegionOps io_ops = {
    .read           = adc_io_read,
    .write          = adc_io_write,
    .endianness     = DEVICE_NATIVE_ENDIAN,
    .valid          = {
        .min_access_size    = 1,
        .max_access_size    = 4
    }
};

static void adc_init(Object *obj) {
    pmb887x_adc_t *p = PMB887X_ADC(obj);
    pmb887x_clc_init(&p->clc, DEVICE(obj));
    pmb887x_clc_set_callback(&p->clc, adc_clock_changed, p);
    memory_region_init_io(&p->mmio, obj, &io_ops, p, "pmb887x-adc", ADC_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);

    for (size_t i = 0; i < ARRAY_SIZE(p->irq); i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq[i]);

    for (size_t i = ADC_INPUT_M0; i < ADC_INPUT_COUNT; i++)
        p->wires[i] = analog_wire_init(DEVICE(obj), INPUT_NAMES[i]);
}

static void adc_reset(DeviceState *dev) {
    pmb887x_adc_t *p = PMB887X_ADC(dev);

    adc_stop_sequence(p);
    pmb887x_clc_set(&p->clc, 1U << MOD_CLC_RMC_SHIFT);

    for (size_t i = 0; i < ARRAY_SIZE(p->src); i++)
        pmb887x_src_reset(&p->src[i]);

    p->pllcon = 0;
    p->con0 = 0;
    p->con1 = 0;
    p->stat = 0;
    p->wakeup_end_ns = 0;
    p->sample_start_ns = 0;
    p->sample_end_ns = 0;
    p->group_start_ns = 0;
    p->sample_index = 0;
    p->is_reference_sample = false;
    memset(p->data, 0, sizeof(p->data));
}

static void adc_realize(DeviceState *dev, Error **errp) {
    pmb887x_adc_t *p = PMB887X_ADC(dev);
    pmb887x_mod_debug_init(&p->dbg, dev, &p->mmio, &pmb887x_adc_regs);
    pmb887x_clc_guard_mmio(&p->clc, &p->dbg, &p->mmio, 0);

    pmb887x_clc_set(&p->clc, 1U << MOD_CLC_RMC_SHIFT);

    for (size_t i = 0; i < ARRAY_SIZE(p->irq); i++)
        pmb887x_src_init(&p->src[i], p->irq[i]);
    p->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, adc_timer_callback, p);
}

static void adc_unrealize(DeviceState *dev) {
    pmb887x_adc_t *p = PMB887X_ADC(dev);

    timer_free(p->timer);
}

static const Property adc_properties[] = {
    DEFINE_PROP_UINT32("revision", pmb887x_adc_t, revision, 0),
};

static void adc_class_init(ObjectClass *klass, const void *data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    device_class_set_props(dc, adc_properties);
    device_class_set_legacy_reset(dc, adc_reset);
    dc->realize = adc_realize;
    dc->unrealize = adc_unrealize;
}

static const TypeInfo adc_info = {
    .name           = TYPE_PMB887X_ADC,
    .parent         = TYPE_SYS_BUS_DEVICE,
    .instance_size  = sizeof(pmb887x_adc_t),
    .instance_init  = adc_init,
    .class_init     = adc_class_init,
};

static void adc_register_types(void) {
    type_register_static(&adc_info);
}
type_init(adc_register_types)
