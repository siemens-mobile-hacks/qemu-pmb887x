/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "hw/qcom/gsm-core.h"
#include "hw/qcom/mod.h"
#include "hw/qcom/stmr.h"
#include "qapi/error.h"
#include "qemu/host-utils.h"
#include "qemu/timer.h"
#include "system/debug-channel.h"

#include "regs.h"

OBJECT_DECLARE_SIMPLE_TYPE(QcomStmr, QCOM_STMR)

#define STMR_TICKS_PER_CHIP 8
#define STMR_TICKS_PER_STEP (256 * STMR_TICKS_PER_CHIP)
#define STMR_TICKS_PER_FRAME (150 * STMR_TICKS_PER_STEP)

#define STMR_INTERRUPTS 3
#define STMR_MAX_EVENTS 16

typedef struct StmrInterrupt StmrInterrupt;

struct StmrInterrupt {
    qemu_irq irq;
    int events_count;
    uint32_t ref_count_source;
    uint32_t ctl;
    uint32_t status;
    uint32_t event_times[STMR_MAX_EVENTS];
};

/*
 * The transmit time and the combiner counters are ticks % STMR_TICKS_PER_FRAME: only the DSP moves them apart. The
 * frame reference counter is ref_offset ahead of them.
 */
struct QcomStmr {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    QcomClockGate clock_gate;
    Clock *clock;
    DeviceState *gsm_core;
    QEMUTimer *timer;

    uint32_t hz;
    int64_t base_ns;
    uint64_t base_ticks;
    uint64_t next_event_ticks;
    uint32_t ref_offset;

    StmrInterrupt interrupts[STMR_INTERRUPTS];
    uint32_t st_event_ctl;
    uint32_t wall_time_cmd;
    uint32_t sample_ram_cmd;
    uint32_t wall_time_modifier;
    uint32_t status_dump_cmd;
    uint32_t dumped_ref_time;
    uint32_t dumped_time;
    uint32_t gsm_count;
    uint32_t clk_ena;
};

static uint32_t stmr_get_ref_time(QcomStmr *p, uint64_t ticks) {
    return (ticks + p->ref_offset) % STMR_TICKS_PER_FRAME;
}

static uint32_t stmr_get_interrupt_time(QcomStmr *p, StmrInterrupt *interrupt, uint64_t ticks) {
    uint32_t source = interrupt->ctl & STMR_PROG_INT0_CTL_REF_SEL;
    uint32_t steps = (interrupt->ctl & STMR_PROG_INT0_CTL_OFFSET) >> STMR_PROG_INT0_CTL_OFFSET_SHIFT;

    if (source == interrupt->ref_count_source)
        ticks += p->ref_offset;
    return (ticks + steps * STMR_TICKS_PER_STEP) % STMR_TICKS_PER_FRAME;
}

static uint32_t stmr_get_event_time(StmrInterrupt *interrupt, int event) {
    uint32_t step = (interrupt->event_times[event] & STMR_PROG_INT0_EVENT_TIME) >> STMR_PROG_INT0_EVENT_TIME_SHIFT;

    return step * STMR_TICKS_PER_STEP;
}

static uint32_t stmr_get_st_event_time(QcomStmr *p) {
    return (p->st_event_ctl & STMR_ST_EVENT_CTL_EVENT_TIME) * STMR_TICKS_PER_CHIP;
}

static uint32_t stmr_get_distance(uint32_t from, uint32_t to) {
    return (to + STMR_TICKS_PER_FRAME - from) % STMR_TICKS_PER_FRAME;
}

/* Finds the first event at @ticks or later. The start of a transmit frame is always one. */
static uint64_t stmr_find_event(QcomStmr *p, uint64_t ticks) {
    uint32_t distance = stmr_get_distance(ticks % STMR_TICKS_PER_FRAME, 0);

    for (size_t i = 0; i < ARRAY_SIZE(p->interrupts); i++) {
        StmrInterrupt *interrupt = &p->interrupts[i];
        uint32_t time = stmr_get_interrupt_time(p, interrupt, ticks);

        for (int event = 0; event < interrupt->events_count; event++) {
            if (interrupt->ctl & (1 << event))
                distance = MIN(distance, stmr_get_distance(time, stmr_get_event_time(interrupt, event)));
        }
    }
    if (p->st_event_ctl & STMR_ST_EVENT_CTL_ARM_ST_EVENT)
        distance = MIN(distance, stmr_get_distance(stmr_get_ref_time(p, ticks), stmr_get_st_event_time(p)));
    return ticks + distance;
}

static int64_t stmr_ticks_to_ns(QcomStmr *p, uint64_t ticks) {
    return p->base_ns + muldiv64_round_up(ticks - p->base_ticks, NANOSECONDS_PER_SECOND, p->hz);
}

static void stmr_schedule(QcomStmr *p) {
    if (!p->hz) {
        timer_del(p->timer);
        return;
    }
    timer_mod_ns(p->timer, stmr_ticks_to_ns(p, p->next_event_ticks));
}

static void stmr_dump_status(QcomStmr *p, uint64_t ticks) {
    p->status_dump_cmd = STMR_STATUS_DUMP_CMD_STATUS_DUMP_NONE;
    p->dumped_ref_time = stmr_get_ref_time(p, ticks);
    p->dumped_time = ticks % STMR_TICKS_PER_FRAME;
}

static void stmr_load_wall_time(QcomStmr *p, uint64_t ticks) {
    uint32_t time = (p->wall_time_modifier & STMR_WALL_TIME_MODIFIER_TIME) % STMR_TICKS_PER_FRAME;

    p->wall_time_cmd = 0;
    p->ref_offset = stmr_get_distance(ticks % STMR_TICKS_PER_FRAME, time);
}

static void stmr_start_sample_ram(QcomStmr *p, uint64_t ticks) {
    p->sample_ram_cmd = STMR_TIME_CMD_SAMPLE_RAM_CMD_NONE;
    if (p->status_dump_cmd == STMR_STATUS_DUMP_CMD_STATUS_DUMP_SAMPLE_RAM_START)
        stmr_dump_status(p, ticks);
    if (p->wall_time_cmd == STMR_TIME_CMD_WALL_TIME_CMD_SAMPLE_RAM_START)
        stmr_load_wall_time(p, ticks);
}

static void stmr_handle_st_event(QcomStmr *p, uint64_t ticks) {
    p->st_event_ctl &= ~STMR_ST_EVENT_CTL_ARM_ST_EVENT;
    if (p->status_dump_cmd == STMR_STATUS_DUMP_CMD_STATUS_DUMP_ST_EVENT)
        stmr_dump_status(p, ticks);
    if (p->sample_ram_cmd == STMR_TIME_CMD_SAMPLE_RAM_CMD_ST_EVENT)
        stmr_start_sample_ram(p, ticks);
    if (p->wall_time_cmd == STMR_TIME_CMD_WALL_TIME_CMD_ST_EVENT)
        stmr_load_wall_time(p, ticks);
}

static void stmr_handle_events(QcomStmr *p, uint64_t ticks) {
    for (size_t i = 0; i < ARRAY_SIZE(p->interrupts); i++) {
        StmrInterrupt *interrupt = &p->interrupts[i];
        uint32_t time = stmr_get_interrupt_time(p, interrupt, ticks);

        for (int event = 0; event < interrupt->events_count; event++) {
            if ((interrupt->ctl & (1 << event)) && time == stmr_get_event_time(interrupt, event))
                interrupt->status |= 1 << event;
        }
        qemu_set_irq(interrupt->irq, interrupt->status != 0);
    }
    if (ticks % STMR_TICKS_PER_FRAME == 0)
        p->gsm_count = qcom_gsm_core_get_time(p->gsm_core, stmr_ticks_to_ns(p, ticks));

    bool is_armed = p->st_event_ctl & STMR_ST_EVENT_CTL_ARM_ST_EVENT;
    if (is_armed && stmr_get_ref_time(p, ticks) == stmr_get_st_event_time(p))
        stmr_handle_st_event(p, ticks);
}

/* Handles all events up to the present time, which it returns in ticks. */
static uint64_t stmr_update(QcomStmr *p) {
    int64_t elapsed_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) - p->base_ns;
    uint64_t now = p->base_ticks + muldiv64(elapsed_ns, p->hz, NANOSECONDS_PER_SECOND);

    if (now < p->next_event_ticks)
        return now;
    while (p->next_event_ticks <= now) {
        uint64_t ticks = p->next_event_ticks;

        stmr_handle_events(p, ticks);
        p->next_event_ticks = stmr_find_event(p, ticks + 1);
    }
    stmr_schedule(p);
    return now;
}

static void stmr_handle_timer(void *opaque) {
    stmr_update(opaque);
}

uint32_t qcom_stmr_get_ref_count(DeviceState *dev) {
    QcomStmr *p = QCOM_STMR(dev);
    uint64_t now = stmr_update(p);

    return stmr_get_ref_time(p, now) / STMR_TICKS_PER_CHIP;
}

static void stmr_write_time_cmd(QcomStmr *p, uint32_t value, uint64_t now) {
    uint32_t wall_time_cmd = value & STMR_TIME_CMD_WALL_TIME_CMD;
    uint32_t sample_ram_cmd = value & STMR_TIME_CMD_SAMPLE_RAM_CMD;

    if (wall_time_cmd >= STMR_TIME_CMD_WALL_TIME_CMD_NOW)
        p->wall_time_cmd = wall_time_cmd;
    if (sample_ram_cmd != STMR_TIME_CMD_SAMPLE_RAM_CMD_NONE)
        p->sample_ram_cmd = sample_ram_cmd;

    bool is_load_on_line = wall_time_cmd == STMR_TIME_CMD_WALL_TIME_CMD_ON_LINE_START;
    bool is_start_on_line = sample_ram_cmd == STMR_TIME_CMD_SAMPLE_RAM_CMD_ON_LINE_START;
    if (is_load_on_line || is_start_on_line)
        DEBUG_UNIMP(&p->dbg, "ON_LINE_START of the sleep controller\n");

    if (p->sample_ram_cmd == STMR_TIME_CMD_SAMPLE_RAM_CMD_NOW)
        stmr_start_sample_ram(p, now);
    if (p->wall_time_cmd == STMR_TIME_CMD_WALL_TIME_CMD_NOW)
        stmr_load_wall_time(p, now);
}

static void stmr_write_status_dump_cmd(QcomStmr *p, uint32_t value, uint64_t now) {
    uint32_t cmd = value & STMR_STATUS_DUMP_CMD_STATUS_DUMP;

    if (cmd != STMR_STATUS_DUMP_CMD_STATUS_DUMP_NONE)
        p->status_dump_cmd = cmd;
    if (cmd == STMR_STATUS_DUMP_CMD_STATUS_DUMP_NOW)
        stmr_dump_status(p, now);
}

static void stmr_clear_interrupt(StmrInterrupt *interrupt, uint32_t events) {
    interrupt->status &= ~events;
    qemu_set_irq(interrupt->irq, interrupt->status != 0);
}

static void stmr_update_clock(QcomStmr *p) {
    uint64_t now = stmr_update(p);

    p->base_ticks = now;
    p->base_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    p->hz = (p->clk_ena & STMR_CLK_ENA_EN) ? clock_get_hz(p->clock) : 0;
    qcom_clock_gate_set_open(&p->clock_gate, p->hz);
    stmr_schedule(p);
}

static uint64_t stmr_io_read(void *opaque, hwaddr addr, unsigned _size) {
    QcomStmr *p = opaque;
    uint64_t now = stmr_update(p);

    switch (addr) {
        case STMR_ST_EVENT_CTL:
            return p->st_event_ctl;
        case STMR_REF_COUNT:
            return qcom_stmr_get_ref_count(DEVICE(p));
        case STMR_COMBINER_COUNT:
            return now % STMR_TICKS_PER_FRAME / STMR_TICKS_PER_STEP * 0x01010101;
        case STMR_REF_COUNT_STATUS:
            return p->dumped_ref_time;
        case STMR_TX_TIME_STATUS:
        case STMR_COMBINER_COUNT_STATUS0 ... STMR_COMBINER_COUNT_STATUS3:
            return p->dumped_time;
        case STMR_PROG_INT0_STATUS:
        case STMR_PROG_INT1_STATUS:
        case STMR_PROG_INT2_STATUS:
            return p->interrupts[(addr - STMR_PROG_INT0_STATUS) / 4].status;
        case STMR_PROG_INT0_CTL:
        case STMR_PROG_INT1_CTL:
        case STMR_PROG_INT2_CTL:
            return p->interrupts[(addr - STMR_PROG_INT0_CTL) / 4].ctl;
        case STMR_PROG_INT0_EVENT0 ... STMR_PROG_INT0_EVENT15:
            return p->interrupts[0].event_times[(addr - STMR_PROG_INT0_EVENT0) / 4];
        case STMR_PROG_INT1_EVENT0 ... STMR_PROG_INT1_EVENT7:
            return p->interrupts[1].event_times[(addr - STMR_PROG_INT1_EVENT0) / 4];
        case STMR_PROG_INT2_EVENT0 ... STMR_PROG_INT2_EVENT7:
            return p->interrupts[2].event_times[(addr - STMR_PROG_INT2_EVENT0) / 4];
        case STMR_GSM_COUNT:
            return p->gsm_count;
        case STMR_CLK_ENA:
            return p->clk_ena;
        default:
            return 0;
    }
}

static void stmr_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    QcomStmr *p = opaque;
    uint64_t now = stmr_update(p);

    switch (addr) {
        case STMR_ST_EVENT_CTL:
            p->st_event_ctl = value;
            break;
        case STMR_TIME_CMD:
            stmr_write_time_cmd(p, value, now);
            break;
        case STMR_WALL_TIME_MODIFIER:
            p->wall_time_modifier = value;
            break;
        case STMR_STATUS_DUMP_CMD:
            stmr_write_status_dump_cmd(p, value, now);
            break;
        case STMR_PROG_INT0_CMD:
        case STMR_PROG_INT1_CMD:
        case STMR_PROG_INT2_CMD:
            stmr_clear_interrupt(&p->interrupts[(addr - STMR_PROG_INT0_CMD) / 4], value);
            break;
        case STMR_PROG_INT0_CTL:
        case STMR_PROG_INT1_CTL:
        case STMR_PROG_INT2_CTL:
            p->interrupts[(addr - STMR_PROG_INT0_CTL) / 4].ctl = value;
            break;
        case STMR_PROG_INT0_EVENT0 ... STMR_PROG_INT0_EVENT15:
            p->interrupts[0].event_times[(addr - STMR_PROG_INT0_EVENT0) / 4] = value;
            break;
        case STMR_PROG_INT1_EVENT0 ... STMR_PROG_INT1_EVENT7:
            p->interrupts[1].event_times[(addr - STMR_PROG_INT1_EVENT0) / 4] = value;
            break;
        case STMR_PROG_INT2_EVENT0 ... STMR_PROG_INT2_EVENT7:
            p->interrupts[2].event_times[(addr - STMR_PROG_INT2_EVENT0) / 4] = value;
            break;
        case STMR_CLK_ENA:
            p->clk_ena = value;
            stmr_update_clock(p);
            return;
        default:
            return;
    }
    p->next_event_ticks = stmr_find_event(p, now + 1);
    stmr_schedule(p);
}

static const MemoryRegionOps stmr_io_ops = {
    .read = stmr_io_read,
    .write = stmr_io_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void stmr_handle_clock(void *opaque, ClockEvent _event) {
    QcomStmr *p = opaque;

    if (DEVICE(p)->realized)
        stmr_update_clock(p);
}

static void stmr_init(Object *obj) {
    QcomStmr *p = QCOM_STMR(obj);

    memory_region_init_io(&p->mmio, obj, &stmr_io_ops, p, TYPE_QCOM_STMR, STMR_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    for (size_t i = 0; i < ARRAY_SIZE(p->interrupts); i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->interrupts[i].irq);

    p->interrupts[0].events_count = 16;
    p->interrupts[0].ref_count_source = STMR_PROG_INT0_CTL_REF_SEL_REF_COUNT;
    p->interrupts[1].events_count = 8;
    p->interrupts[1].ref_count_source = STMR_PROG_INT1_CTL_REF_SEL_REF_COUNT;
    p->interrupts[2].events_count = 8;
    p->interrupts[2].ref_count_source = STMR_PROG_INT2_CTL_REF_SEL;

    p->clock = qdev_init_clock_in(DEVICE(obj), "CHIPX8", stmr_handle_clock, p, ClockUpdate);
    p->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, stmr_handle_timer, p);
}

static void stmr_realize(DeviceState *dev, Error **errp) {
    QcomStmr *p = QCOM_STMR(dev);

    if (!p->gsm_core) {
        error_setg(errp, "link property 'gsm-core' is not set");
        return;
    }
    debug_channel_init_device_regs(&p->dbg, dev, &qcom_stmr_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    qcom_clock_gate_init(&p->clock_gate, &p->dbg, &p->mmio, p->clock, STMR_CLK_ENA);
}

static void stmr_finalize(Object *obj) {
    timer_free(QCOM_STMR(obj)->timer);
}

static void stmr_reset(DeviceState *dev) {
    QcomStmr *p = QCOM_STMR(dev);

    for (size_t i = 0; i < ARRAY_SIZE(p->interrupts); i++) {
        StmrInterrupt *interrupt = &p->interrupts[i];

        interrupt->ctl = 0;
        memset(interrupt->event_times, 0, sizeof(interrupt->event_times));
        stmr_clear_interrupt(interrupt, interrupt->status);
    }
    p->st_event_ctl = 0;
    p->wall_time_cmd = 0;
    p->sample_ram_cmd = 0;
    p->wall_time_modifier = 0;
    p->status_dump_cmd = 0;
    p->dumped_ref_time = 0;
    p->dumped_time = 0;
    p->gsm_count = 0;
    p->clk_ena = 0;

    p->hz = 0;
    p->base_ticks = 0;
    p->ref_offset = 0;
    p->next_event_ticks = stmr_find_event(p, 1);
    stmr_update_clock(p);
}

static const Property stmr_properties[] = {
    DEFINE_PROP_LINK("gsm-core", QcomStmr, gsm_core, TYPE_QCOM_GSM_CORE, DeviceState *),
};

static void stmr_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = stmr_realize;
    device_class_set_props(dc, stmr_properties);
    device_class_set_legacy_reset(dc, stmr_reset);
}

static const TypeInfo stmr_types[] = {
    {
        .name = TYPE_QCOM_STMR,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(QcomStmr),
        .instance_init = stmr_init,
        .instance_finalize = stmr_finalize,
        .class_init = stmr_class_init,
    },
};

DEFINE_TYPES(stmr_types)
