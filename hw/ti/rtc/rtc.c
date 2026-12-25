/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/timer.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/sysbus.h"
#include "hw/ti/tipb.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_TI_RTC "ti-rtc"
OBJECT_DECLARE_SIMPLE_TYPE(TiRtc, TI_RTC)

/* SPRU687 Figure 3: the time and calendar registers update when the 32-kHz counter wraps from 32767 to 0. */
#define RTC_TICKS_PER_SECOND 32768
#define RTC_COUNTER_MASK 0x7FFF

#define RTC_EVENTS (RTC_STATUS_REG_1S_EVENT | RTC_STATUS_REG_1M_EVENT | RTC_STATUS_REG_1H_EVENT | \
    RTC_STATUS_REG_1D_EVENT)

enum RtcField {
    RTC_SECOND,
    RTC_MINUTE,
    RTC_HOUR,
    RTC_DAY,
    RTC_MONTH,
    RTC_YEAR,
    RTC_FIELD_COUNT,
};

struct TiRtc {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    TiTipbPort tipb;
    Clock *clk;
    qemu_irq timer_irq;
    qemu_irq alarm_irq;
    QEMUTimer *update_timer;

    uint8_t time[RTC_FIELD_COUNT];
    uint8_t week;
    uint8_t alarm[RTC_FIELD_COUNT];
    uint8_t ctrl;
    uint8_t status;
    uint8_t interrupts;
    uint8_t comp_lsb;
    uint8_t comp_msb;

    bool is_running;
    int64_t second_start_ns;
    uint32_t frozen_counter;
};

/* SPRU687 Tables 4-9 and 11-16: the tens digit of each time and calendar register. */
static const uint8_t rtc_tens_masks[RTC_FIELD_COUNT] = {
    [RTC_SECOND] = RTC_SECONDS_REG_SEC1,
    [RTC_MINUTE] = RTC_MINUTES_REG_MIN1,
    [RTC_HOUR] = RTC_HOURS_REG_HOUR1,
    [RTC_DAY] = RTC_DAYS_REG_DAY1,
    [RTC_MONTH] = RTC_MONTHS_REG_MONTH1,
    [RTC_YEAR] = RTC_YEARS_REG_YEAR1,
};

/* SPRU687 Table 1, reset values in Tables 4-9 and 11-16. */
static const uint8_t rtc_reset_time[RTC_FIELD_COUNT] = { 0, 0, 0, 1, 1, 0 };

/* SPRU687 Table 19: the event that ends each EVERY period. */
static const uint8_t rtc_period_events[] = {
    [RTC_INTERRUPTS_REG_EVERY_SECOND] = RTC_STATUS_REG_1S_EVENT,
    [RTC_INTERRUPTS_REG_EVERY_MINUTE] = RTC_STATUS_REG_1M_EVENT,
    [RTC_INTERRUPTS_REG_EVERY_HOUR] = RTC_STATUS_REG_1H_EVENT,
    [RTC_INTERRUPTS_REG_EVERY_DAY] = RTC_STATUS_REG_1D_EVENT,
};

static uint8_t rtc_bcd_to_bin(uint8_t value, enum RtcField field) {
    return ((value & rtc_tens_masks[field]) >> 4) * 10 + (value & 0xF);
}

static uint8_t rtc_bin_to_bcd(uint8_t value) {
    return ((value / 10) << 4) | (value % 10);
}

/* SPRU687 Table 1: a year divisible by 4 is a leap year. */
static uint8_t rtc_days_in_month(uint8_t month, uint8_t year) {
    static const uint8_t days[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

    if (month == 2 && !(year % 4))
        return 29;
    return days[(month - 1) % ARRAY_SIZE(days)];
}

static void rtc_advance_day(TiRtc *p) {
    p->week = (p->week + 1) % 7;
    if (++p->time[RTC_DAY] <= rtc_days_in_month(p->time[RTC_MONTH], p->time[RTC_YEAR]))
        return;
    p->time[RTC_DAY] = 1;
    if (++p->time[RTC_MONTH] <= 12)
        return;
    p->time[RTC_MONTH] = 1;
    p->time[RTC_YEAR] = (p->time[RTC_YEAR] + 1) % 100;
}

static uint8_t rtc_advance_minute(TiRtc *p) {
    if (++p->time[RTC_MINUTE] < 60)
        return RTC_STATUS_REG_1M_EVENT;
    p->time[RTC_MINUTE] = 0;
    if (++p->time[RTC_HOUR] < 24)
        return RTC_STATUS_REG_1M_EVENT | RTC_STATUS_REG_1H_EVENT;
    p->time[RTC_HOUR] = 0;
    rtc_advance_day(p);
    return RTC_EVENTS & ~RTC_STATUS_REG_1S_EVENT;
}

/* SPRU687 section 1.2.5: ROUND_30S replaces the next second update by rounding to the closest minute. */
static uint8_t rtc_advance_second(TiRtc *p) {
    uint8_t events = RTC_STATUS_REG_1S_EVENT;

    if (p->ctrl & RTC_CTRL_REG_ROUND_30S) {
        p->ctrl &= ~RTC_CTRL_REG_ROUND_30S;
        if (p->time[RTC_SECOND] >= 30)
            events |= rtc_advance_minute(p);
        p->time[RTC_SECOND] = 0;
    } else if (++p->time[RTC_SECOND] == 60) {
        p->time[RTC_SECOND] = 0;
        events |= rtc_advance_minute(p);
    }
    return events;
}

/*
 * SPRU687 sections 1.2.7 and 1.2.8: STATUS[5:2] report the events of each periodic interrupt (Table 2); the alarm
 * keeps its line active until the MPU writes 1 to STATUS.ALARM.
 */
static void rtc_update(TiRtc *p) {
    uint8_t events = rtc_advance_second(p);

    if (events & rtc_period_events[p->interrupts & RTC_INTERRUPTS_REG_EVERY]) {
        p->status = (p->status & ~RTC_EVENTS) | events;
        if (p->interrupts & RTC_INTERRUPTS_REG_IT_TIMER)
            qemu_irq_pulse(p->timer_irq);
    }

    bool is_alarm_time = !memcmp(p->time, p->alarm, sizeof(p->time));
    if (is_alarm_time && (p->interrupts & RTC_INTERRUPTS_REG_IT_ALARM)) {
        p->status |= RTC_STATUS_REG_ALARM;
        qemu_irq_raise(p->alarm_irq);
    }
}

static int64_t rtc_get_second_ns(TiRtc *p) {
    return clock_ticks_to_ns(p->clk, RTC_TICKS_PER_SECOND);
}

/* Runs every update that is due by now at its own guest time, so register accesses never see a late update. */
static void rtc_catch_up(TiRtc *p) {
    if (!p->is_running)
        return;

    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    int64_t second_ns = rtc_get_second_ns(p);
    while (now >= p->second_start_ns + second_ns) {
        p->second_start_ns += second_ns;
        rtc_update(p);
    }
    timer_mod(p->update_timer, p->second_start_ns + second_ns);
}

static uint32_t rtc_get_counter(TiRtc *p) {
    if (!p->is_running)
        return p->frozen_counter;
    return clock_ns_to_ticks(p->clk, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) - p->second_start_ns);
}

static bool rtc_should_run(TiRtc *p) {
    bool is_enabled = (p->ctrl & RTC_CTRL_REG_STOP_RTC) && !(p->ctrl & (RTC_CTRL_REG_SET_32_COUNTER |
        RTC_CTRL_REG_RTC_DISABLE));
    return is_enabled && clock_get_hz(p->clk);
}

static void rtc_set_running(TiRtc *p, bool is_running) {
    if (is_running == p->is_running)
        return;

    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    if (is_running) {
        p->second_start_ns = now - clock_ticks_to_ns(p->clk, p->frozen_counter);
        p->is_running = true;
        rtc_catch_up(p);
    } else {
        p->frozen_counter = rtc_get_counter(p);
        p->is_running = false;
        timer_del(p->update_timer);
    }
}

static void rtc_update_timer_expire(void *opaque) {
    rtc_catch_up(opaque);
}

static void rtc_clock_update(void *opaque, ClockEvent event) {
    TiRtc *p = opaque;

    if (event == ClockPreUpdate) {
        rtc_catch_up(p);
        rtc_set_running(p, false);
    } else {
        rtc_set_running(p, rtc_should_run(p));
    }
}

/* SPRU687 Table 17: SET_32_COUNTER holds the counter at COMP_REG[14:0] while it is set. */
static void rtc_hold_counter(TiRtc *p) {
    if (p->ctrl & RTC_CTRL_REG_SET_32_COUNTER)
        p->frozen_counter = (p->comp_lsb | (p->comp_msb << 8)) & RTC_COUNTER_MASK;
}

/* SPRU687 Table 17: the MPU can only write 1 to ROUND_30S; the RTC clears it. */
static void rtc_write_ctrl(TiRtc *p, uint8_t value) {
    p->ctrl = value | (p->ctrl & RTC_CTRL_REG_ROUND_30S);
    rtc_set_running(p, rtc_should_run(p));
    rtc_hold_counter(p);
}

/* SPRU687 Table 18: POWER_UP and ALARM clear on a write of 1; ALARM then releases the alarm line. */
static void rtc_write_status(TiRtc *p, uint8_t value) {
    p->status &= ~(value & (RTC_STATUS_REG_POWER_UP | RTC_STATUS_REG_ALARM));
    if (value & RTC_STATUS_REG_ALARM)
        qemu_irq_lower(p->alarm_irq);
}

/* SPRU687 Figure 5: BUSY is high during the last 32-kHz period before an update. */
static uint8_t rtc_read_status(TiRtc *p) {
    uint8_t status = p->status;

    if (p->is_running)
        status |= RTC_STATUS_REG_RUN;
    if (p->is_running && rtc_get_counter(p) >= RTC_TICKS_PER_SECOND - 1)
        status |= RTC_STATUS_REG_BUSY;
    return status;
}

static uint64_t rtc_io_read(void *opaque, hwaddr addr, unsigned _size) {
    TiRtc *p = opaque;

    /* SPRU687 Table 3: every register sits at a multiple of 4. */
    if (addr % 4)
        return 0;

    rtc_catch_up(p);
    switch (addr) {
        case RTC_SECONDS_REG ... RTC_YEARS_REG:
            return rtc_bin_to_bcd(p->time[addr / 4]);
        case RTC_WEEK_REG:
            return p->week;
        case RTC_ALARM_SECOND_REG ... RTC_ALARM_YEARS_REG:
            return rtc_bin_to_bcd(p->alarm[(addr - RTC_ALARM_SECOND_REG) / 4]);
        case RTC_CTRL_REG:
            return p->ctrl;
        case RTC_STATUS_REG:
            return rtc_read_status(p);
        case RTC_INTERRUPTS_REG:
            return p->interrupts;
        case RTC_COMP_LSB_REG:
            return p->comp_lsb;
        case RTC_COMP_MSB_REG:
            return p->comp_msb;
        default:
            return 0;
    }
}

static void rtc_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    TiRtc *p = opaque;

    if (addr % 4)
        return;

    rtc_catch_up(p);
    switch (addr) {
        case RTC_SECONDS_REG ... RTC_YEARS_REG:
            p->time[addr / 4] = rtc_bcd_to_bin(value, addr / 4);
            break;
        case RTC_WEEK_REG:
            p->week = value & RTC_WEEK_REG_WEEK;
            break;
        case RTC_ALARM_SECOND_REG ... RTC_ALARM_YEARS_REG: {
            enum RtcField field = (addr - RTC_ALARM_SECOND_REG) / 4;
            p->alarm[field] = rtc_bcd_to_bin(value, field);
            break;
        }
        case RTC_CTRL_REG:
            rtc_write_ctrl(p, value);
            break;
        case RTC_STATUS_REG:
            rtc_write_status(p, value);
            break;
        case RTC_INTERRUPTS_REG:
            p->interrupts = value;
            break;
        case RTC_COMP_LSB_REG:
            p->comp_lsb = value;
            rtc_hold_counter(p);
            break;
        case RTC_COMP_MSB_REG:
            p->comp_msb = value;
            rtc_hold_counter(p);
            break;
        default:
            break;
    }
}

static const MemoryRegionOps rtc_io_ops = {
    .read = rtc_io_read,
    .write = rtc_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void rtc_init(Object *obj) {
    TiRtc *p = TI_RTC(obj);

    memory_region_init_io(&p->mmio, obj, &rtc_io_ops, p, TYPE_TI_RTC, RTC_IO_SIZE);
    ti_tipb_port_init(&p->tipb, &p->mmio, &p->dbg);
    ti_tipb_port_add_clock(&p->tipb, DEVICE(obj), "TIPB_CK");
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->timer_irq);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->alarm_irq);
    p->clk = qdev_init_clock_in(DEVICE(obj), "clk", rtc_clock_update, p, ClockPreUpdate | ClockUpdate);
    p->update_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, rtc_update_timer_expire, p);
}

static void rtc_realize(DeviceState *dev, Error **_errp) {
    TiRtc *p = TI_RTC(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &ti_rtc_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    ti_tipb_port_realize(&p->tipb);
}

/* SPRU687 Tables 4-21: the RTC resets frozen at 01-01-00 00:00:00 with POWER_UP set. */
static void rtc_reset_hold(Object *obj, ResetType _type) {
    TiRtc *p = TI_RTC(obj);

    memcpy(p->time, rtc_reset_time, sizeof(p->time));
    memcpy(p->alarm, rtc_reset_time, sizeof(p->alarm));
    p->week = 0;
    p->ctrl = 0;
    p->status = RTC_STATUS_REG_POWER_UP;
    p->interrupts = 0;
    p->comp_lsb = 0;
    p->comp_msb = 0;
    p->is_running = false;
    p->frozen_counter = 0;
    timer_del(p->update_timer);
    qemu_irq_lower(p->alarm_irq);
}

static void rtc_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = rtc_realize;
    RESETTABLE_CLASS(klass)->phases.hold = rtc_reset_hold;
}

static const TypeInfo rtc_types[] = {
    {
        .name = TYPE_TI_RTC,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiRtc),
        .instance_init = rtc_init,
        .class_init = rtc_class_init,
    },
};

DEFINE_TYPES(rtc_types)
