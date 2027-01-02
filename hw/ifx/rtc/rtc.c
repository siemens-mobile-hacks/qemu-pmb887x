/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/sysbus.h"
#include "system/memory.h"
#include "system/rtc.h"
#include "qapi/error.h"
#include "qemu/timer.h"
#include "qemu/main-loop.h"
#include "qemu/cutils.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/qdev-clock.h"

#include "regs.h"
#include "hw/ifx/mod.h"

#define TYPE_IFX_RTC    "ifx-rtc"
OBJECT_DECLARE_SIMPLE_TYPE(IfxRtc, IFX_RTC)

#define RTC_ID_BASE 0xF049C000
#define RTC_ISNC_ENABLES    (RTC_ISNC_T14IE | RTC_ISNC_RTC0IE | RTC_ISNC_RTC1IE | RTC_ISNC_RTC2IE | RTC_ISNC_RTC3IE | RTC_ISNC_ALARMIE)
#define RTC_ISNC_REQUESTS   (RTC_ISNC_T14IR | RTC_ISNC_RTC0IR | RTC_ISNC_RTC1IR | RTC_ISNC_RTC2IR | RTC_ISNC_RTC3IR | RTC_ISNC_ALARMIR)
#define RTC_ISNRC_CLEARS    (RTC_ISNRC_T14 | RTC_ISNRC_RTC0 | RTC_ISNRC_RTC1 | RTC_ISNRC_RTC2 | \
                             RTC_ISNRC_RTC3 | RTC_ISNRC_ALARM)
#define RTC_ISNRC_SETS      (RTC_ISNRC_T14_SET | RTC_ISNRC_RTC0_SET | RTC_ISNRC_RTC1_SET | RTC_ISNRC_RTC2_SET | \
                             RTC_ISNRC_RTC3_SET | RTC_ISNRC_ALARM_SET)

#define RTC_CNT_SEC_REL     964
#define RTC_CNT_MIN_REL     4
#define RTC_CNT_HOUR_REL    40

struct IfxRtc {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    uint32_t module_id;
    char *cnt_format;

    IfxClc clc;
    IfxSrc src;
    qemu_irq irq;
    qemu_irq wakeup;
    QEMUTimer *timer;

    uint32_t ctrl;
    uint32_t con;
    uint32_t t14;
    uint32_t cnt;
    uint32_t rel;
    uint32_t isnc;
    uint32_t alarm;
    bool is_interface_open;
    bool is_counting;
    int64_t start;
};

static uint32_t rtc_get_freq(IfxRtc *p) {
    uint32_t frtc = clock_get_hz(p->clc.clock);
    return (p->con & RTC_CON_PRE) ? frtc / 8 : frtc;
}

static int64_t rtc_ticks_to_ns(IfxRtc *p, uint64_t ticks) {
    return muldiv64_round_up(ticks, NANOSECONDS_PER_SECOND, rtc_get_freq(p));
}

static bool rtc_has_enabled_request(IfxRtc *p) {
    uint32_t enabled_requests = (p->isnc & RTC_ISNC_ENABLES) << 1;
    return (p->isnc & enabled_requests) != 0;
}

static void rtc_raise_requests(IfxRtc *p, uint32_t requests) {
    bool was_requested = rtc_has_enabled_request(p);
    p->isnc |= requests;

    if (!was_requested && rtc_has_enabled_request(p)) {
        p->ctrl |= RTC_CTRL_RTCINT;
        qemu_irq_pulse(p->wakeup);
        ifx_src_update(&p->src, 0, MOD_SRC_SETR);
    }
}

static void rtc_increment_counter(IfxRtc *p) {
    static const uint8_t shifts[] = { 0, 10, 16, 22 };
    static const uint8_t widths[] = { 10, 6, 6, 10 };
    static const uint32_t requests[] = { RTC_ISNC_RTC0IR, RTC_ISNC_RTC1IR, RTC_ISNC_RTC2IR, RTC_ISNC_RTC3IR };
    bool was_alarm_time = p->cnt == p->alarm;
    uint32_t raised = 0;
    bool carry = true;

    for (int i = 0; i < 4 && carry; i++) {
        uint32_t mask = (1U << widths[i]) - 1;
        uint32_t value = (p->cnt >> shifts[i]) & mask;

        if (value == mask) {
            value = (p->rel >> shifts[i]) & mask;
            raised |= requests[i];
        } else {
            value++;
            carry = false;
        }

        p->cnt = (p->cnt & ~(mask << shifts[i])) | (value << shifts[i]);
    }

    bool is_alarm_raised = (p->module_id & MOD_ID_REV) == 0 ? p->cnt == p->alarm : was_alarm_time;
    if (is_alarm_raised)
        raised |= RTC_ISNC_ALARMIR;
    if (raised)
        rtc_raise_requests(p, raised);
}

static void rtc_t14_overflow(IfxRtc *p) {
    rtc_raise_requests(p, RTC_ISNC_T14IR);
    rtc_increment_counter(p);
}

static void rtc_advance(IfxRtc *p, uint64_t ticks) {
    uint32_t count = (p->t14 & RTC_T14_CNT) >> RTC_T14_CNT_SHIFT;
    uint32_t reload = (p->t14 & RTC_T14_REL) >> RTC_T14_REL_SHIFT;

    if (ticks && (p->con & RTC_CON_T14DEC)) {
        count = (count - 1) & 0xFFFF;
        p->con &= ~RTC_CON_T14DEC;
    }
    if (ticks && (p->con & RTC_CON_T14INC)) {
        if (count != 0xFFFF)
            count++;
        p->con &= ~RTC_CON_T14INC;
    }

    while (ticks) {
        uint64_t distance = 0x10000 - count;
        if (ticks < distance) {
            count += ticks;
            break;
        }

        ticks -= distance;
        count = reload;
        rtc_t14_overflow(p);
    }

    p->t14 = reload | (count << RTC_T14_CNT_SHIFT);
}

static bool rtc_can_count(IfxRtc *p) {
    bool is_oscillator_off = (p->ctrl & (RTC_CTRL_PU32K | RTC_CTRL_CLK32KEN)) == 0;
    if (!(p->con & RTC_CON_RUN) || is_oscillator_off)
        return false;
    if (p->is_interface_open)
        return ifx_clc_get_hz(&p->clc) != 0;
    return (p->ctrl & RTC_CTRL_CLK_SEL) == 0;
}

static void rtc_count_elapsed(IfxRtc *p) {
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    uint64_t elapsed = muldiv64(now - p->start, rtc_get_freq(p), NANOSECONDS_PER_SECOND);
    if (elapsed) {
        rtc_advance(p, elapsed);
        p->start += rtc_ticks_to_ns(p, elapsed);
    }
}

static void rtc_sync(IfxRtc *p) {
    bool was_counting = p->is_counting;
    p->is_counting = rtc_can_count(p);

    if (was_counting) {
        rtc_count_elapsed(p);
    } else {
        p->start = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    }

    if (!p->is_counting) {
        timer_del(p->timer);
        return;
    }

    uint32_t count = (p->t14 & RTC_T14_CNT) >> RTC_T14_CNT_SHIFT;
    uint64_t next = (p->con & (RTC_CON_T14DEC | RTC_CON_T14INC)) ? 1 : 0x10000 - count;
    timer_mod(p->timer, p->start + rtc_ticks_to_ns(p, next));
}

static void rtc_sync_handler(void *opaque) {
    rtc_sync(opaque);
}

static bool rtc_is_interface_register(hwaddr haddr) {
    return haddr == RTC_ID || (haddr >= RTC_CTRL && haddr <= RTC_ALARM);
}

static uint64_t rtc_io_read(void *opaque, hwaddr haddr, unsigned size) {
    IfxRtc *p = opaque;
    if (!p->is_interface_open && rtc_is_interface_register(haddr))
        return 0;

    rtc_sync(p);

    uint64_t value = 0;

    switch (haddr) {
        case RTC_CLC:
            value = ifx_clc_get(&p->clc);
            break;

        case RTC_ID:
            value = p->module_id;
            break;

        case RTC_CTRL:
            value = p->ctrl;
            break;

        case RTC_CON:
            value = p->con | RTC_CON_ACCPOS;
            break;

        case RTC_T14:
            value = p->t14;
            break;

        case RTC_CNT:
            value = p->cnt;
            break;

        case RTC_REL:
            value = p->rel;
            break;

        case RTC_ISNC:
            value = p->isnc;
            break;

        case RTC_ALARM:
            value = p->alarm;
            break;

        case RTC_ISNRC:
            value = 0;
            break;

        case RTC_SRC:
            value = ifx_src_get(&p->src);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
            break;
    }

    return value;
}

static void rtc_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned size) {
    IfxRtc *p = opaque;
    if (!p->is_interface_open && rtc_is_interface_register(haddr))
        return;

    rtc_sync(p);

    switch (haddr) {
        case RTC_CLC:
            ifx_clc_set(&p->clc, value);
            break;

        case RTC_CTRL:
            p->ctrl = (p->ctrl & (RTC_CTRL_RTCINT | RTC_CTRL_RTCBAD)) |
                (value & (RTC_CTRL_RTCOUTEN | RTC_CTRL_CLK32KEN | RTC_CTRL_PU32K | RTC_CTRL_CLK_SEL));
            if (value & RTC_CTRL_CLR_RTCINT)
                p->ctrl &= ~RTC_CTRL_RTCINT;
            if (value & RTC_CTRL_CLR_RTCBAD)
                p->ctrl &= ~RTC_CTRL_RTCBAD;
            break;

        case RTC_CON:
            p->con = value & (RTC_CON_RUN | RTC_CON_PRE | RTC_CON_T14DEC | RTC_CON_T14INC);
            break;

        case RTC_T14:
            p->t14 = value;
            break;

        case RTC_CNT:
            p->cnt = value;
            break;

        case RTC_REL:
            p->rel = value;
            break;

        case RTC_ISNC:
            p->isnc = (value & RTC_ISNC_ENABLES) | (p->isnc & RTC_ISNC_REQUESTS);
            break;

        case RTC_ALARM:
            p->alarm = value;
            break;

        case RTC_ISNRC: {
            uint32_t set = value & RTC_ISNRC_SETS;
            uint32_t clear = (value & RTC_ISNRC_CLEARS) << 1;
            p->isnc &= ~(clear & ~set);
            rtc_raise_requests(p, set & ~clear);
            break;
        }

        case RTC_SRC:
            ifx_src_set(&p->src, value);
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08"PRIX64"\n", haddr, value);
            break;
    }

    rtc_sync(p);
}

static const MemoryRegionOps io_ops = {
    .read           = rtc_io_read,
    .write          = rtc_io_write,
    .endianness     = DEVICE_NATIVE_ENDIAN,
    .valid          = {
        .min_access_size    = 1,
        .max_access_size    = 4
    }
};

static void rtc_handle_module_reset(void *opaque, int _line, int level) {
    IfxRtc *p = opaque;
    if (!level)
        return;

    rtc_sync(p);
    ifx_src_reset(&p->src);
    p->ctrl = RTC_CTRL_RTCBAD;
    p->con = RTC_CON_RUN | RTC_CON_PRE;
    p->t14 = 0;
    p->cnt = 0;
    p->rel = 0;
    p->isnc = 0;
    p->alarm = 0xFFFFFFFF;
    rtc_sync(p);
}

static void rtc_handle_interface(void *opaque, int _line, int level) {
    IfxRtc *p = opaque;
    p->is_interface_open = level != 0;
    rtc_sync(p);
}

static void rtc_init(Object *obj) {
    IfxRtc *p = IFX_RTC(obj);
    ifx_clc_init(&p->clc, DEVICE(obj));
    ifx_clc_set_callback(&p->clc, rtc_sync_handler, p);
    memory_region_init_io(&p->mmio, obj, &io_ops, p, "ifx-rtc", RTC_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq);
    qdev_init_gpio_in_named(DEVICE(obj), rtc_handle_module_reset, "MODULE_RESET", 1);
    qdev_init_gpio_in_named(DEVICE(obj), rtc_handle_interface, "RTCIF", 1);
    qdev_init_gpio_out_named(DEVICE(obj), &p->wakeup, "WAKEUP", 1);
}

static uint32_t rtc_pack_cnt(uint32_t day_rel, uint32_t yday, uint32_t hour, uint32_t min, uint32_t sec) {
    return ((RTC_CNT_SEC_REL + sec) & 0x3FF) |
        (((RTC_CNT_MIN_REL + min) & 0x3F) << 10) |
        (((RTC_CNT_HOUR_REL + hour) & 0x3F) << 16) |
        (((day_rel + yday) & 0x3FF) << 22);
}

/*
 * Power-on seed of CNT/REL, in the layout the firmware expects (the
 * "cnt-format" property, chosen per board):
 *
 *   calendar  sec/min/hour/yday packed into the 10/6/6/10-bit fields so
 *             each wraps like a 60/60/24/365 calendar (LG firmware reads
 *             the fields directly).  REL's day field is not a reload value
 *             to that firmware but the year since 2000: its own Set date
 *             writes it so, and a 0x400 - 365 there made Set date show
 *             2000 and every weekday wrong;
 *   unix      one linear 32-bit seconds counter since the Unix epoch with
 *             REL = 0 so the fields carry into each other (Siemens firmware
 *             adds its own time-zone setting on top).  A calendar seed
 *             here decodes to the year 2091 and jumps +16 min at every
 *             minute wrap (0x3FF -> 0x7C4 is +965).
 *
 * Both honour -rtc base=/clock= through qemu_get_timedate().
 */
static void rtc_init_datetime(IfxRtc *p) {
    struct tm tm;
    qemu_get_timedate(&tm, 0);

    if (p->cnt_format && !strcmp(p->cnt_format, "calendar")) {
        uint32_t year = 1900 + tm.tm_year;
        bool leap = !(year % 4) && ((year % 100) || !(year % 400));
        uint32_t day_rel = 0x400 - (leap ? 366 : 365);

        p->rel = rtc_pack_cnt(year >= 2000 ? year - 2000 : 0, 0, 0, 0, 0);
        p->cnt = rtc_pack_cnt(day_rel, tm.tm_yday, tm.tm_hour, tm.tm_min, tm.tm_sec);
    } else {
        p->rel = 0;
        p->cnt = mktimegm(&tm);
    }
}

static void rtc_init_retained_domain(IfxRtc *p) {
    p->ctrl = RTC_CTRL_PU32K | RTC_CTRL_CLK32KEN;
    p->con = RTC_CON_RUN | RTC_CON_PRE;
    uint32_t t14_start = (UINT16_MAX + 1) - rtc_get_freq(p);
    p->t14 = ((t14_start << RTC_T14_CNT_SHIFT) | (t14_start << RTC_T14_REL_SHIFT));
    p->alarm = 0xFFFFFFFF;
    rtc_init_datetime(p);
}

static void rtc_reset(DeviceState *dev) {
    IfxRtc *p = IFX_RTC(dev);

    ifx_clc_set(&p->clc, MOD_CLC_DISR);
    rtc_sync(p);
    ifx_src_reset(&p->src);
}

static void rtc_realize(DeviceState *dev, Error **errp) {
    IfxRtc *p = IFX_RTC(dev);
    g_assert((p->module_id & ~MOD_ID_REV) == RTC_ID_BASE);
    ifx_mod_debug_init(&p->dbg, dev, &p->mmio, &ifx_rtc_debug_regs);
    ifx_clc_guard_mmio(&p->clc, &p->dbg, &p->mmio, 0);

    if (!p->irq) {
        error_setg(errp, "%s: IRQ is not connected", object_get_typename(OBJECT(dev)));
        return;
    }
    if (p->cnt_format && strcmp(p->cnt_format, "unix") && strcmp(p->cnt_format, "calendar")) {
        error_setg(errp, "ifx-rtc: unknown cnt-format '%s' (unix|calendar)", p->cnt_format);
        return;
    }

    ifx_clc_set(&p->clc, 1U << MOD_CLC_RMC_SHIFT);
    ifx_src_init(&p->src, p->irq);
    p->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, rtc_sync_handler, p);
    rtc_init_retained_domain(p);
    rtc_sync(p);
}

static const Property rtc_properties[] = {
    DEFINE_PROP_UINT32("module-id", IfxRtc, module_id, RTC_ID_BASE),
    DEFINE_PROP_STRING("cnt-format", IfxRtc, cnt_format),
};

static void rtc_class_init(ObjectClass *klass, const void *data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    device_class_set_props(dc, rtc_properties);
    device_class_set_legacy_reset(dc, rtc_reset);
    dc->realize = rtc_realize;
}

static const TypeInfo rtc_info = {
    .name           = TYPE_IFX_RTC,
    .parent         = TYPE_SYS_BUS_DEVICE,
    .instance_size  = sizeof(struct IfxRtc),
    .instance_init  = rtc_init,
    .class_init     = rtc_class_init,
};

static void rtc_register_types(void) {
    type_register_static(&rtc_info);
}
type_init(rtc_register_types)
