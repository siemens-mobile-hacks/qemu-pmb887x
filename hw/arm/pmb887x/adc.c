/*
 * ADC
 * */
#include "qemu/osdep.h"
#include "hw/core/sysbus.h"
#include "system/memory.h"
#include "cpu.h"
#include "qemu/timer.h"
#include "hw/core/qdev-properties.h"

#include "hw/arm/pmb887x/adc.h"
#include "hw/arm/pmb887x/gen/cpu_regs.h"
#include "hw/arm/pmb887x/gen/cpu_meta.h"
#include "hw/arm/pmb887x/mod.h"

#define TYPE_PMB887X_ADC	"pmb887x-adc"
#define PMB887X_ADC(obj)	OBJECT_CHECK(pmb887x_adc_t, (obj), TYPE_PMB887X_ADC)

#define CPU_VCC_VOLTAGE		2650
#define ADC_REF_VOLTAGE		1000
#define ADC_MAX_VALUE		0x7FF
#define ADC_ZERO_VALUE		0x800

/* Clock cycles after the K/L divider, measured by the adc-timing test */
#define ADC_CONVERSION_CYCLES			449
#define ADC_WAKEUP_CYCLES				373
#define ADC_SAMPLE_CYCLES_PER_DIVIDER	32

// Virtual ADC channels
enum {
	ADC_CH_M0			= 0x01,
	ADC_CH_M1			= 0x02,
	ADC_CH_M2			= 0x03,
	ADC_CH_M7			= 0x08,
	ADC_CH_M8			= 0x09,
	ADC_CH_M9			= 0x10,
	ADC_CH_M10			= 0x11,
	ADC_CH_M0_M9_A		= 0x0C,
	ADC_CH_M0_M9_B		= 0x18,
};

enum {
	ADC_CH_TYPE_NORMAL,
	ADC_CH_TYPE_DIFFERENTIAL,
};

typedef struct pmb887x_adc_ch_cfg_t pmb887x_adc_ch_cfg_t;
typedef struct pmb887x_adc_t pmb887x_adc_t;

struct pmb887x_adc_ch_cfg_t {
	const char *name;
	uint8_t gain; // 100 - 1.0
	int8_t polarity_a;
	int8_t polarity_b;
	uint8_t type;
	uint8_t input_a;
	uint8_t input_b;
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
	uint32_t sample_index;
	bool is_converting;

	pmb887x_adc_input_t inputs[PMB887X_ADC_MAX_INPUTS];
};

// Known channels with known parameters
static const pmb887x_adc_ch_cfg_t channels_cfg[0xFF] = {
	[ADC_CH_M0] = {"+M0", 50, 1, 1, ADC_CH_TYPE_NORMAL, PMB887X_ADC_INPUT_M0, PMB887X_ADC_INPUT_M0},
	[ADC_CH_M1] = {"+M1", 44, 1, 1, ADC_CH_TYPE_NORMAL, PMB887X_ADC_INPUT_M1, PMB887X_ADC_INPUT_M1},
	[ADC_CH_M2] = {"+M2", 50, 1, 1, ADC_CH_TYPE_NORMAL, PMB887X_ADC_INPUT_M2, PMB887X_ADC_INPUT_M2},
	[ADC_CH_M7] = {"-M7", 100, -1, -1, ADC_CH_TYPE_NORMAL, PMB887X_ADC_INPUT_M7, PMB887X_ADC_INPUT_M7},
	[ADC_CH_M8] = {"-M8", 50, -1, -1, ADC_CH_TYPE_NORMAL, PMB887X_ADC_INPUT_M8, PMB887X_ADC_INPUT_M8},
	[ADC_CH_M9] = {"-M9", 50, -1, -1, ADC_CH_TYPE_NORMAL, PMB887X_ADC_INPUT_M9, PMB887X_ADC_INPUT_M9},
	[ADC_CH_M10] = {"-M10", 50, 1, 1, ADC_CH_TYPE_NORMAL, PMB887X_ADC_INPUT_M10, PMB887X_ADC_INPUT_M10},
	[ADC_CH_M0_M9_A] = {"+M0,-M9(A)", 50, 1, -1, ADC_CH_TYPE_DIFFERENTIAL, PMB887X_ADC_INPUT_M0, PMB887X_ADC_INPUT_M9},
	[ADC_CH_M0_M9_B] = {"+M0,-M9(B)", 100, 1, -1, ADC_CH_TYPE_DIFFERENTIAL, PMB887X_ADC_INPUT_M0, PMB887X_ADC_INPUT_M9},
};

static int32_t adc_get_input_voltage(pmb887x_adc_t *p, uint8_t input_n, uint8_t current) {
	const pmb887x_adc_input_t *input = &p->inputs[input_n];

	switch (input->type) {
		case PMB887X_ADC_INPUT_RESISTOR_DIV:
			// INPUT -[ R1 ]- ADC_INPUT -[ R2 ]- GND
			return (int) DIV_ROUND_UP(input->value * input->r2, (input->r1 + input->r2));

		case PMB887X_ADC_INPUT_RESISTOR:
			// ADC_INPUT -[ R1 ]- GND
			return current ? (int) DIV_ROUND_UP(current * input->r1, 1000) : 0;

		case PMB887X_ADC_INPUT_VOLTAGE:
			return (int) input->value;

		case PMB887X_ADC_INPUT_NONE:
			// Not connected
			break;

		default:
			g_assert_not_reached();
	}

	return current > 0 ? CPU_VCC_VOLTAGE : 0;
}

static uint16_t adc_get_ch_current(pmb887x_adc_t *p) {
	switch ((p->con1 & ADC_CTRL_TC)) {
		case ADC_CTRL_TC_I_30:		return 30;
		case ADC_CTRL_TC_I_60:		return 60;
		case ADC_CTRL_TC_I_90:		return 90;
		case ADC_CTRL_TC_I_120:	return 120;
		case ADC_CTRL_TC_I_150:	return 150;
		case ADC_CTRL_TC_I_180:	return 180;
		case ADC_CTRL_TC_I_210:	return 210;
		default:					return 0;
	}
}

static uint16_t adc_read_channel(pmb887x_adc_t *p) {
	uint8_t ch = (p->con1 & ADC_CTRL_MX) >> ADC_CTRL_MX_SHIFT;
	uint16_t current_a = adc_get_ch_current(p);
	uint16_t current_b = adc_get_ch_current(p);
	const pmb887x_adc_ch_cfg_t *cfg = &channels_cfg[ch];
	
	// On real hardware M9 has only 60 uA mode...
	if (current_a > 0 && cfg->input_a == PMB887X_ADC_INPUT_M9)
		current_a = 60;
	if (current_b > 0 && cfg->input_b == PMB887X_ADC_INPUT_M9)
		current_b = 60;
	
	int32_t input;
	if (cfg->type == ADC_CH_TYPE_DIFFERENTIAL) {
		int32_t input_a = adc_get_input_voltage(p, cfg->input_a, current_a) * cfg->polarity_a;
		int32_t input_b = adc_get_input_voltage(p, cfg->input_b, current_b) * cfg->polarity_b;
		input = input_a + input_b;
	} else {
		input = adc_get_input_voltage(p, cfg->input_a, current_a) * cfg->polarity_a;
	}
	
	// Apply preamp gain
	if (cfg->gain != 100)
		input = DIV_ROUND_UP(input * cfg->gain, 100);
	
	// Clip value to [-1V, 1V]
	input = MAX(-ADC_REF_VOLTAGE, MIN(ADC_REF_VOLTAGE, input));
	
	// Invert signal polarity
	input = input * (p->con1 & ADC_CTRL_INV ? -1 : 1);
	
	// [-1V, 1V] -> [0V, 2V] -> [0, 0xFFF]
	uint16_t adc_value = DIV_ROUND_UP(((input + ADC_REF_VOLTAGE) * 0xFFF), (ADC_REF_VOLTAGE * 2));
	
	if (current_a > 0) {
		if (cfg->type == ADC_CH_TYPE_DIFFERENTIAL) {
			DEBUG_LOG(&p->dbg, "ADC %02X (%s): input=%d mV, value=%03X%s (%duA, %duA)\n", ch, cfg->name, input, adc_value, (p->con1 & ADC_CTRL_INV ? " [INV]" : ""), current_a, current_b);
		} else {
			DEBUG_LOG(&p->dbg, "ADC %02X (%s): input=%d mV, value=%03X%s (%duA)\n", ch, cfg->name, input, adc_value, (p->con1 & ADC_CTRL_INV ? " [INV]" : ""), current_a);
		}
	} else {
		DEBUG_LOG(&p->dbg, "ADC %02X (%s): input=%d mV, value=%03X%s (voltage)\n", ch, cfg->name, input, adc_value, (p->con1 & ADC_CTRL_INV ? " [INV]" : ""));
	}
	
	return adc_value;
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
		case ADC_CTRL_FREQ_DIV_640:	return 640 * ADC_SAMPLE_CYCLES_PER_DIVIDER;
		case ADC_CTRL_FREQ_DIV_320:	return 320 * ADC_SAMPLE_CYCLES_PER_DIVIDER;
		case ADC_CTRL_FREQ_DIV_160:	return 160 * ADC_SAMPLE_CYCLES_PER_DIVIDER;
		case ADC_CTRL_FREQ_DIV_80:	return 80 * ADC_SAMPLE_CYCLES_PER_DIVIDER;
		case ADC_CTRL_FREQ_DIV_40:	return 40 * ADC_SAMPLE_CYCLES_PER_DIVIDER;
		case ADC_CTRL_FREQ_DIV_20:	return 20 * ADC_SAMPLE_CYCLES_PER_DIVIDER;
		case ADC_CTRL_FREQ_DIV_15:	return 15 * ADC_SAMPLE_CYCLES_PER_DIVIDER;
		default:					return 0;
	}
}

static bool adc_is_busy(pmb887x_adc_t *p) {
	if (!(p->con1 & ADC_CTRL_ADCON))
		return true;
	return p->is_converting && qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) >= p->sample_start_ns;
}

static void adc_schedule_sample(pmb887x_adc_t *p, int64_t start_ns) {
	p->sample_start_ns = start_ns;
	if (adc_get_kernel_hz(p) != 0)
		timer_mod(p->timer, start_ns + adc_cycles_to_ns(p, ADC_CONVERSION_CYCLES));
}

static void adc_start_sequence(pmb887x_adc_t *p) {
	int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
	if (p->is_converting || (p->con1 & ADC_CTRL_ENTRIG) || now < p->wakeup_end_ns)
		return;

	p->is_converting = true;
	p->sample_index = 0;
	adc_schedule_sample(p, now);
}

static void adc_stop_sequence(pmb887x_adc_t *p) {
	timer_del(p->timer);
	p->timer_remaining_ns = 0;
	p->is_converting = false;
}

static void adc_sample_complete(void *opaque) {
	pmb887x_adc_t *p = opaque;
	uint32_t sample_cycles = adc_get_sample_cycles(p);
	uint32_t last_index = (p->con1 & ADC_CTRL_BUFSIZE) >> ADC_CTRL_BUFSIZE_SHIFT;
	bool is_last = p->sample_index == last_index;

	p->data[p->sample_index] = adc_read_channel(p);
	p->stat = (p->stat & ADC_STAT_READY) | p->sample_index;
	if (is_last) {
		p->stat |= ADC_STAT_READY;
		pmb887x_src_update(&p->src[0], 0, MOD_SRC_SETR);
	}

	if (sample_cycles == 0 || (is_last && (p->con1 & ADC_CTRL_ENSTOP))) {
		adc_stop_sequence(p);
		return;
	}

	p->sample_index = is_last ? 0 : p->sample_index + 1;
	adc_schedule_sample(p, p->sample_start_ns + adc_cycles_to_ns(p, sample_cycles));
}

static void adc_write_ctrl(pmb887x_adc_t *p, uint32_t value) {
	bool was_converting = p->is_converting;
	bool is_powered_up = !(p->con1 & ADC_CTRL_ADCON) && (value & ADC_CTRL_ADCON);
	bool is_reconfigured = ((value ^ p->con1) & ~(ADC_CTRL_START | ADC_CTRL_ENSTOP)) != 0;
	if (is_reconfigured)
		adc_stop_sequence(p);

	p->con1 = value & ~ADC_CTRL_START;
	if (is_powered_up)
		p->wakeup_end_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + adc_cycles_to_ns(p, ADC_WAKEUP_CYCLES);
	if ((value & ADC_CTRL_ADCON) && (value & ADC_CTRL_START) && !was_converting)
		adc_start_sequence(p);
}

static void adc_clock_changed(void *opaque) {
	pmb887x_adc_t *p = opaque;

	if (adc_get_kernel_hz(p) == 0) {
		pmb887x_clc_pause_timer(p->timer, &p->timer_remaining_ns);
	} else if (pmb887x_clc_resume_timer(p->timer, &p->timer_remaining_ns)) {
		p->sample_start_ns = (int64_t) timer_expire_time_ns(p->timer) - adc_cycles_to_ns(p, ADC_CONVERSION_CYCLES);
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
			value = p->stat | (adc_is_busy(p) ? ADC_STAT_BUSY : 0);
			break;

		case ADC_DATA0 ... ADC_DATA7: {
			uint32_t index = (haddr - ADC_DATA0) / 4;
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

void pmb887x_adc_set_input(DeviceState *dev, uint32_t n, const pmb887x_adc_input_t *input) {
	pmb887x_adc_t *p = PMB887X_ADC(dev);
	memcpy(&p->inputs[n], input, sizeof(pmb887x_adc_input_t));
}

static const MemoryRegionOps io_ops = {
	.read			= adc_io_read,
	.write			= adc_io_write,
	.endianness		= DEVICE_NATIVE_ENDIAN,
	.valid			= {
		.min_access_size	= 1,
		.max_access_size	= 4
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
	p->sample_index = 0;
	memset(p->data, 0, sizeof(p->data));
}

static void adc_realize(DeviceState *dev, Error **errp) {
	pmb887x_adc_t *p = PMB887X_ADC(dev);
	pmb887x_mod_debug_init(&p->dbg, dev, &p->mmio, &pmb887x_adc_regs);
	pmb887x_clc_guard_mmio(&p->clc, &p->dbg, &p->mmio, 0);
	
	pmb887x_clc_set(&p->clc, 1U << MOD_CLC_RMC_SHIFT);
	
	for (size_t i = 0; i < ARRAY_SIZE(p->irq); i++)
		pmb887x_src_init(&p->src[i], p->irq[i]);
	p->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, adc_sample_complete, p);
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
    .name          	= TYPE_PMB887X_ADC,
    .parent        	= TYPE_SYS_BUS_DEVICE,
    .instance_size 	= sizeof(pmb887x_adc_t),
    .instance_init 	= adc_init,
    .class_init    	= adc_class_init,
};

static void adc_register_types(void) {
	type_register_static(&adc_info);
}
type_init(adc_register_types)
