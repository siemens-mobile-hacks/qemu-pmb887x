/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/sysbus.h"
#include "hw/gsm/gea.h"
#include "hw/qcom/gsm-core.h"
#include "hw/qcom/mod.h"
#include "qemu/bswap.h"
#include "qemu/host-utils.h"
#include "qemu/timer.h"
#include "system/debug-channel.h"

#include "regs.h"

OBJECT_DECLARE_SIMPLE_TYPE(QcomGsmCore, QCOM_GSM_CORE)

#define GSM_CLOCKS_PER_QSYMBOL 12
#define GSM_QSYMBOLS_PER_FRAME 5000
#define GSM_CLOCKS_PER_FRAME (GSM_CLOCKS_PER_QSYMBOL * GSM_QSYMBOLS_PER_FRAME)
/* The terminal count of a normal frame, 0x1387A, is two clocks before the end of the frame. */
#define GSM_TERMINAL_COUNT_CLOCKS 2
/* ODD_FRAME and QSYMBOL */
#define GSM_QSYMBOL_COMPARE_BITS 15
/* 20 ms */
#define GSM_CLOCKS_PER_VFR 260000
#define GSM_NO_IRQ UINT64_MAX
#define GSM_GEA_KEY_STREAM_WORDS 7

struct QcomGsmCore {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    QcomClockGate clock_gate;
    Clock *clock;
    QEMUTimer *timer;
    qemu_irq irq;
    qemu_irq pp_frame;
    qemu_irq asleep;
    qemu_irq vfr;

    uint32_t hz;
    int64_t base_ns;
    uint64_t base_clocks;
    bool is_sleep_pending;
    bool is_asleep;
    int64_t sleep_start_ns;

    uint64_t frame_start;
    uint32_t frame_length;
    uint32_t previous_frame_length;
    bool is_odd_frame;
    uint64_t irq_clocks;
    uint64_t vfr_clocks;
    bool is_vfr_align_pending;

    uint32_t irq_config;
    uint32_t micro_reset;
    uint32_t a5_ctl;
    uint32_t a5_count;
    uint32_t a5_kc_hi;
    uint32_t a5_kc_lo;
    QcomA5Keystream a5_keystream;
    uint32_t gea_config;
    uint32_t gea_kc_0;
    uint32_t gea_kc_1;
    uint32_t gea_input;
    uint32_t gea_key_stream[GSM_GEA_KEY_STREAM_WORDS];
    GEAKeystream gea;
};

static uint32_t gsm_core_get_prescale(uint32_t time) {
    return (time & GSM_CORE_MICRO_GSM_TIME_RD_PRESCALE_TIME) >> GSM_CORE_MICRO_GSM_TIME_RD_PRESCALE_TIME_SHIFT;
}

static uint32_t gsm_core_time_to_clocks(uint32_t time) {
    uint32_t qsymbol = (time & GSM_CORE_MICRO_GSM_TIME_RD_QSYMBOL) >> GSM_CORE_MICRO_GSM_TIME_RD_QSYMBOL_SHIFT;

    return qsymbol * GSM_CLOCKS_PER_QSYMBOL + gsm_core_get_prescale(time);
}

/* Finds the first match after @now, which lies in the present frame. */
static uint64_t gsm_core_find_match(QcomGsmCore *p, uint64_t now) {
    if (gsm_core_get_prescale(p->irq_config) >= GSM_CLOCKS_PER_QSYMBOL)
        return GSM_NO_IRQ;

    uint32_t ignored_bits = (p->irq_config & GSM_CORE_MICRO_IRQ_CONFIG_RW_IGNORE_MSB) >>
        GSM_CORE_MICRO_IRQ_CONFIG_RW_IGNORE_MSB_SHIFT;
    uint32_t period = GSM_CLOCKS_PER_QSYMBOL << (GSM_QSYMBOL_COMPARE_BITS - MAX(ignored_bits, 1));
    uint32_t first = gsm_core_time_to_clocks(p->irq_config) % period;
    bool is_match_in_odd_frame = p->irq_config & GSM_CORE_MICRO_GSM_TIME_RD_ODD_FRAME;
    bool is_match_in_this_frame = ignored_bits || p->is_odd_frame == is_match_in_odd_frame;
    uint32_t clocks = now - p->frame_start;
    uint32_t next = first;

    if (clocks >= first)
        next += ((clocks - first) / period + 1) * period;
    if (is_match_in_this_frame && next < p->frame_length)
        return p->frame_start + next;
    if (first >= GSM_CLOCKS_PER_FRAME)
        return GSM_NO_IRQ;

    uint64_t next_frame_start = p->frame_start + p->frame_length;
    if (!ignored_bits && is_match_in_this_frame)
        next_frame_start += GSM_CLOCKS_PER_FRAME;
    return next_frame_start + first;
}

static int64_t gsm_core_clocks_to_ns(QcomGsmCore *p, uint64_t clocks) {
    if (clocks < p->base_clocks)
        return p->base_ns - muldiv64(p->base_clocks - clocks, NANOSECONDS_PER_SECOND, p->hz);
    return p->base_ns + muldiv64_round_up(clocks - p->base_clocks, NANOSECONDS_PER_SECOND, p->hz);
}

/* The next event is the interrupt, the vocoder frame reference or the start of the next frame. */
static void gsm_core_schedule(QcomGsmCore *p, uint64_t now) {
    bool is_enabled = p->irq_config & GSM_CORE_MICRO_IRQ_CONFIG_RW_EN;
    uint64_t next = MIN(p->vfr_clocks, p->frame_start + p->frame_length);

    p->irq_clocks = is_enabled ? gsm_core_find_match(p, now) : GSM_NO_IRQ;
    if (!p->hz || p->is_asleep) {
        timer_del(p->timer);
        return;
    }

    timer_mod_ns(p->timer, gsm_core_clocks_to_ns(p, MIN(p->irq_clocks, next)));
}

static bool gsm_core_advance_frame(QcomGsmCore *p, uint64_t now) {
    if (now < p->frame_start + p->frame_length)
        return false;
    p->frame_start += p->frame_length;
    p->previous_frame_length = p->frame_length;
    p->frame_length = GSM_CLOCKS_PER_FRAME;

    uint64_t frames = (now - p->frame_start) / GSM_CLOCKS_PER_FRAME;
    if (frames)
        p->previous_frame_length = GSM_CLOCKS_PER_FRAME;
    p->frame_start += frames * GSM_CLOCKS_PER_FRAME;
    p->is_odd_frame ^= !(frames & 1);
    return true;
}

static uint64_t gsm_core_ns_to_clocks(QcomGsmCore *p, int64_t time_ns) {
    int64_t elapsed_ns = MAX(time_ns - p->base_ns, 0);

    if (p->is_asleep)
        return p->base_clocks;
    return p->base_clocks + muldiv64(elapsed_ns, p->hz, NANOSECONDS_PER_SECOND);
}

/* The time stops at the last clock of the frame and goes on from there after the wake-up. */
static uint64_t gsm_core_fall_asleep(QcomGsmCore *p) {
    uint64_t frame_end = p->frame_start + p->frame_length;

    p->sleep_start_ns = gsm_core_clocks_to_ns(p, frame_end);
    p->base_ns = gsm_core_clocks_to_ns(p, frame_end - 1);
    p->base_clocks = frame_end - 1;
    p->is_sleep_pending = false;
    p->is_asleep = true;
    timer_del(p->timer);
    qemu_irq_pulse(p->asleep);
    return p->base_clocks;
}

/* Runs before the frame advances: the alignment is to the end of the frame that has the command. */
static bool gsm_core_advance_vfr(QcomGsmCore *p, uint64_t now) {
    uint64_t frame_end = p->frame_start + p->frame_length;

    if (p->is_vfr_align_pending && now >= frame_end) {
        p->vfr_clocks = frame_end;
        p->is_vfr_align_pending = false;
    }
    if (now < p->vfr_clocks)
        return false;
    p->vfr_clocks += ((now - p->vfr_clocks) / GSM_CLOCKS_PER_VFR + 1) * GSM_CLOCKS_PER_VFR;
    return true;
}

/* Brings the frame and its events up to the present time, which it returns in clocks. */
static uint64_t gsm_core_update(QcomGsmCore *p) {
    uint64_t now = gsm_core_ns_to_clocks(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));

    if (p->is_sleep_pending && now >= p->frame_start + p->frame_length)
        now = gsm_core_fall_asleep(p);

    bool is_vfr = gsm_core_advance_vfr(p, now);
    bool is_new_frame = gsm_core_advance_frame(p, now);
    bool is_irq = now >= p->irq_clocks;

    if (is_new_frame || is_vfr || is_irq)
        gsm_core_schedule(p, now);
    if (is_new_frame)
        qemu_irq_pulse(p->pp_frame);
    if (is_vfr)
        qemu_irq_pulse(p->vfr);
    if (is_irq)
        qemu_irq_pulse(p->irq);
    return now;
}

static void gsm_core_handle_timer(void *opaque) {
    gsm_core_update(opaque);
}

uint32_t qcom_gsm_core_get_time(DeviceState *dev, int64_t time_ns) {
    QcomGsmCore *p = QCOM_GSM_CORE(dev);

    gsm_core_update(p);

    uint64_t time = gsm_core_ns_to_clocks(p, time_ns);
    uint64_t frame_start = p->frame_start;
    uint32_t length = p->previous_frame_length;
    bool is_odd_frame = p->is_odd_frame;
    while (time < frame_start) {
        frame_start -= length;
        length = GSM_CLOCKS_PER_FRAME;
        is_odd_frame = !is_odd_frame;
    }

    uint32_t clocks = time - frame_start;
    return ((clocks % GSM_CLOCKS_PER_QSYMBOL) << GSM_CORE_MICRO_GSM_TIME_RD_PRESCALE_TIME_SHIFT) |
        ((clocks / GSM_CLOCKS_PER_QSYMBOL) << GSM_CORE_MICRO_GSM_TIME_RD_QSYMBOL_SHIFT) |
        (is_odd_frame ? GSM_CORE_MICRO_GSM_TIME_RD_ODD_FRAME : 0);
}

int64_t qcom_gsm_core_get_frame_start_ns(DeviceState *dev) {
    QcomGsmCore *p = QCOM_GSM_CORE(dev);

    return gsm_core_clocks_to_ns(p, p->frame_start);
}

int64_t qcom_gsm_core_get_vfr_ns(DeviceState *dev) {
    QcomGsmCore *p = QCOM_GSM_CORE(dev);

    return gsm_core_clocks_to_ns(p, p->vfr_clocks - GSM_CLOCKS_PER_VFR);
}

int64_t qcom_gsm_core_get_sleep_start_ns(DeviceState *dev) {
    return QCOM_GSM_CORE(dev)->sleep_start_ns;
}

void qcom_gsm_core_wake_up(DeviceState *dev, int64_t time_ns) {
    QcomGsmCore *p = QCOM_GSM_CORE(dev);

    if (!p->is_asleep)
        return;
    p->is_asleep = false;
    p->base_ns = time_ns;
    gsm_core_schedule(p, gsm_core_update(p));
}

const QcomA5Keystream *qcom_gsm_core_get_a5_keystream(DeviceState *dev) {
    return &QCOM_GSM_CORE(dev)->a5_keystream;
}

static void gsm_core_start_a5(QcomGsmCore *p) {
    uint8_t kc[GSM_KC_BYTES];

    if ((p->a5_ctl & GSM_CORE_A5_CTL_ALGORITHM) != GSM_CORE_A5_CTL_ALGORITHM_A5_1) {
        DEBUG_UNIMP(&p->dbg, "A5/2 cipher\n");
        memset(&p->a5_keystream, 0, sizeof(p->a5_keystream));
        return;
    }
    stl_be_p(&kc[0], p->a5_kc_hi);
    stl_be_p(&kc[4], p->a5_kc_lo);
    gsm_a5_keystream(GSM_A5_1, kc, p->a5_count, p->a5_keystream.downlink, p->a5_keystream.uplink);
}

static uint32_t gsm_core_get_next_gea_word(QcomGsmCore *p) {
    uint8_t bytes[4];

    for (size_t i = 0; i < ARRAY_SIZE(bytes); i++)
        bytes[i] = gea_next_byte(&p->gea);
    return ldl_le_p(bytes);
}

static void gsm_core_start_gea(QcomGsmCore *p) {
    uint32_t algorithm = p->gea_config & GSM_CORE_GEA_CONFIG_ALGORITHM;
    uint32_t kc_lo = (p->gea_kc_0 & GSM_CORE_GEA_KC_0_KC) | ((p->gea_config & GSM_CORE_GEA_CONFIG_KC_LSB) != 0);
    uint64_t kc = ((uint64_t) p->gea_kc_1 << 32) | kc_lo;
    bool is_downlink = p->gea_kc_0 & GSM_CORE_GEA_KC_0_DIRECTION;

    if (algorithm != GSM_CORE_GEA_CONFIG_ALGORITHM_GEA1 && algorithm != GSM_CORE_GEA_CONFIG_ALGORITHM_GEA2) {
        DEBUG_GUEST_ERROR(&p->dbg, "unknown GEA algorithm\n");
        return;
    }
    gea_start(&p->gea, algorithm == GSM_CORE_GEA_CONFIG_ALGORITHM_GEA1 ? GEA_ALGORITHM_GEA1 : GEA_ALGORITHM_GEA2,
        p->gea_input, is_downlink, kc);
    for (int i = 0; i < GSM_GEA_KEY_STREAM_WORDS; i++)
        p->gea_key_stream[i] = gsm_core_get_next_gea_word(p);
}

/* The registers are a window that moves along the key stream: a word that has been read makes room for the next one. */
static uint32_t gsm_core_read_gea_key_stream(QcomGsmCore *p, int index) {
    uint32_t value = p->gea_key_stream[index];

    if (p->gea_config & GSM_CORE_GEA_CONFIG_AUTO_CONTINUE)
        p->gea_key_stream[index] = gsm_core_get_next_gea_word(p);
    return value;
}

static void gsm_core_set_irq_config(QcomGsmCore *p, uint32_t value) {
    uint64_t now = gsm_core_update(p);

    p->irq_config = value;
    gsm_core_schedule(p, now);
}

static void gsm_core_adjust_frame(QcomGsmCore *p, uint32_t value) {
    uint64_t now = gsm_core_update(p);
    uint32_t length = GSM_CLOCKS_PER_FRAME;

    if (value & GSM_CORE_GSM_TIME_TC_ADJ_CMD_EN)
        length = gsm_core_time_to_clocks(value & GSM_CORE_GSM_TIME_TC_ADJ_CMD_TC) + GSM_TERMINAL_COUNT_CLOCKS;
    if (now >= p->frame_start + length) {
        DEBUG_GUEST_ERROR(&p->dbg, "the frame is already past the terminal count %05X\n", value);
        return;
    }
    p->frame_length = length;
    gsm_core_schedule(p, now);
}

static void gsm_core_restart_time(QcomGsmCore *p) {
    p->base_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    p->base_clocks = 0;
    p->frame_start = 0;
    p->frame_length = GSM_CLOCKS_PER_FRAME;
    p->previous_frame_length = GSM_CLOCKS_PER_FRAME;
    p->is_odd_frame = false;
    p->vfr_clocks = GSM_CLOCKS_PER_VFR;
    p->is_vfr_align_pending = false;
    p->is_sleep_pending = false;
    p->is_asleep = false;
    gsm_core_schedule(p, 0);
}

static void gsm_core_update_clock(QcomGsmCore *p) {
    bool is_in_reset = p->micro_reset & GSM_CORE_MICRO_RESET_GSMCLK;
    uint64_t now = gsm_core_update(p);

    p->base_clocks = now;
    p->base_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    p->hz = is_in_reset ? 0 : clock_get_hz(p->clock);
    qcom_clock_gate_set_open(&p->clock_gate, clock_is_enabled(p->clock));
    gsm_core_schedule(p, now);
}

static void gsm_core_set_reset(QcomGsmCore *p, uint32_t value) {
    p->micro_reset = value;
    gsm_core_update_clock(p);
    if (value & GSM_CORE_MICRO_RESET_GSMCLK)
        gsm_core_restart_time(p);
}

static uint64_t gsm_core_io_read(void *opaque, hwaddr addr, unsigned _size) {
    QcomGsmCore *p = opaque;

    switch (addr) {
        case GSM_CORE_MICRO_GSM_TIME_RD:
            return qcom_gsm_core_get_time(DEVICE(p), qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
        case GSM_CORE_MICRO_IRQ_CONFIG_RW:
            return p->irq_config;
        case GSM_CORE_MICRO_RESET:
            return p->micro_reset;
        case GSM_CORE_A5_CTL:
            return p->a5_ctl;
        case GSM_CORE_A5_COUNT:
            return p->a5_count;
        case GSM_CORE_A5_KC_HI:
            return p->a5_kc_hi;
        case GSM_CORE_A5_KC_LO:
            return p->a5_kc_lo;
        case GSM_CORE_GEA_CONFIG:
            return p->gea_config;
        case GSM_CORE_GEA_KC_1:
            return p->gea_kc_1;
        case GSM_CORE_GEA_KC_0:
            return p->gea_kc_0;
        case GSM_CORE_GEA_INPUT:
            return p->gea_input;
        case GSM_CORE_GEA_KEY_STREAM0 ... GSM_CORE_GEA_KEY_STREAM6:
            return gsm_core_read_gea_key_stream(p, (addr - GSM_CORE_GEA_KEY_STREAM0) / 4);
        default:
            return 0;
    }
}

static void gsm_core_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    QcomGsmCore *p = opaque;

    switch (addr) {
        case GSM_CORE_MICRO_IRQ_CONFIG_RW:
            gsm_core_set_irq_config(p, value);
            break;
        case GSM_CORE_GSM_TIME_TC_ADJ_CMD:
            gsm_core_adjust_frame(p, value);
            break;
        case GSM_CORE_VFR_IRQ_ALIGN_CMD:
            gsm_core_update(p);
            if (value & GSM_CORE_VFR_IRQ_ALIGN_CMD_VFR_IRQ_FRAME_ALIGN)
                p->is_vfr_align_pending = true;
            break;
        case GSM_CORE_GO_TO_SLEEP_CMD:
            gsm_core_update(p);
            p->is_sleep_pending = value & GSM_CORE_GO_TO_SLEEP_CMD_GEN_GO_TO_SLEEP;
            break;
        case GSM_CORE_MICRO_RESET:
            gsm_core_set_reset(p, value);
            break;
        case GSM_CORE_A5_CTL:
            p->a5_ctl = value;
            gsm_core_start_a5(p);
            break;
        case GSM_CORE_A5_COUNT:
            p->a5_count = value;
            break;
        case GSM_CORE_A5_KC_HI:
            p->a5_kc_hi = value;
            break;
        case GSM_CORE_A5_KC_LO:
            p->a5_kc_lo = value;
            break;
        case GSM_CORE_GEA_CONFIG:
            p->gea_config = value;
            if (value & GSM_CORE_GEA_CONFIG_START)
                gsm_core_start_gea(p);
            break;
        case GSM_CORE_GEA_INPUT:
            p->gea_input = value;
            break;
        case GSM_CORE_GEA_KC_1:
            p->gea_kc_1 = value;
            break;
        case GSM_CORE_GEA_KC_0:
            p->gea_kc_0 = value;
            break;
        default:
            break;
    }
}

static const MemoryRegionOps gsm_core_io_ops = {
    .read = gsm_core_io_read,
    .write = gsm_core_io_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void gsm_core_handle_clock(void *opaque, ClockEvent _event) {
    QcomGsmCore *p = opaque;

    if (DEVICE(p)->realized)
        gsm_core_update_clock(p);
}

static void gsm_core_init(Object *obj) {
    QcomGsmCore *p = QCOM_GSM_CORE(obj);

    memory_region_init_io(&p->mmio, obj, &gsm_core_io_ops, p, TYPE_QCOM_GSM_CORE, GSM_CORE_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq);
    qdev_init_gpio_out_named(DEVICE(obj), &p->pp_frame, "PP_FRAME", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->asleep, "ASLEEP", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->vfr, "VFR", 1);
    p->clock = qdev_init_clock_in(DEVICE(obj), "GSM_CLK", gsm_core_handle_clock, p, ClockUpdate);
    p->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, gsm_core_handle_timer, p);
}

static void gsm_core_realize(DeviceState *dev, Error **_errp) {
    QcomGsmCore *p = QCOM_GSM_CORE(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &qcom_gsm_core_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    qcom_clock_gate_init(&p->clock_gate, &p->dbg, &p->mmio, p->clock, HWADDR_MAX);
}

static void gsm_core_finalize(Object *obj) {
    timer_free(QCOM_GSM_CORE(obj)->timer);
}

static void gsm_core_reset(DeviceState *dev) {
    QcomGsmCore *p = QCOM_GSM_CORE(dev);

    p->irq_config = 0;
    p->a5_ctl = 0;
    p->a5_count = 0;
    p->a5_kc_hi = 0;
    p->a5_kc_lo = 0;
    memset(&p->a5_keystream, 0, sizeof(p->a5_keystream));
    p->gea_config = 0;
    p->gea_kc_0 = 0;
    p->gea_kc_1 = 0;
    p->gea_input = 0;
    memset(p->gea_key_stream, 0, sizeof(p->gea_key_stream));
    memset(&p->gea, 0, sizeof(p->gea));
    gsm_core_restart_time(p);
    gsm_core_set_reset(p, GSM_CORE_MICRO_RESET_GSMCLK | GSM_CORE_MICRO_RESET_MDSPCLK |
        GSM_CORE_MICRO_RESET_ENCRYPTCLK);
}

static void gsm_core_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = gsm_core_realize;
    device_class_set_legacy_reset(dc, gsm_core_reset);
}

static const TypeInfo gsm_core_types[] = {
    {
        .name = TYPE_QCOM_GSM_CORE,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(QcomGsmCore),
        .instance_init = gsm_core_init,
        .instance_finalize = gsm_core_finalize,
        .class_init = gsm_core_class_init,
    },
};

DEFINE_TYPES(gsm_core_types)
