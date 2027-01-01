/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/sysbus.h"
#include "system/memory.h"
#include "qapi/error.h"
#include "qemu/timer.h"
#include "system/runstate.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/qdev-clock.h"

#include "regs-v1.h"
#include "regs-v2.h"
#include "hw/ifx/mod.h"
#include "hw/ifx/dsp.h"
#include "hw/amba/pl080-dmac.h"
#include "hw/ifx/sccu.h"

#define TYPE_IFX_SCU    "ifx-scu"
#define TYPE_IFX_SCU_V1 "ifx-scu-v1"
#define TYPE_IFX_SCU_V2 "ifx-scu-v2"
OBJECT_DECLARE_TYPE(IfxScu, IfxScuClass, IFX_SCU)

#define SCU_ID_BASE 0xF040C000
#define SCU_RTCIF_OPEN  0xAA

typedef struct IfxScuVersion IfxScuVersion;

struct IfxScuVersion {
    const DebugRegs *regs;
    uint32_t exti_count;
    uint32_t pm_int_edge_shift;
    bool stops_modules_on_wfi;
};

typedef struct IfxScuModuleReset IfxScuModuleReset;

struct IfxScuModuleReset {
    const char *name;
    uint32_t request;
};

static const IfxScuModuleReset SCU_MODULE_RESETS[] = {
    { "DSP_RESET",      SCUv2_RST_REQ_DSP },
    { "RTC_RESET",      SCUv2_RST_REQ_RTC },
    { "USART0_RESET",   SCUv2_RST_REQ_USART0 },
    { "SSC0_RESET",     SCUv2_RST_REQ_SSC0 },
    { "SIM_RESET",      SCUv2_RST_REQ_SIM },
    { "USART1_RESET",   SCUv2_RST_REQ_USART1 },
    { "SSC1_RESET",     SCUv2_RST_REQ_SSC1 },
    { "MMCI_RESET",     SCUv2_RST_REQ_MMCI },
    { "DISP_RESET",     SCUv2_RST_REQ_DISP },
    { "USB_RESET",      SCUv2_RST_REQ_USB },
    { "DMA1_RESET",     SCUv2_RST_REQ_DMA1 },
    { "DMA2_RESET",     SCUv2_RST_REQ_DMA2 },
    { "DMA3_RESET",     SCUv2_RST_REQ_DMA3 },
    { "FIRDA_RESET",    SCUv2_RST_REQ_FIRDA },
    { "I2C_RESET",      SCUv2_RST_REQ_I2C },
};

struct IfxScuClass {
    SysBusDeviceClass parent_class;
    const IfxScuVersion *version;
};

struct IfxScu {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    uint32_t module_id;

    IfxSrc service_src[5];
    IfxSrc unk_src[5];
    IfxSrc exti_src[8];

    qemu_irq exti_irq[8];
    qemu_irq exti_wakeup;
    qemu_irq module_sleep;
    qemu_irq service_irq[5];
    qemu_irq unk_irq[5];
    qemu_irq module_reset[ARRAY_SIZE(SCU_MODULE_RESETS)];
    qemu_irq ebu_sync;
    qemu_irq rtc_interface;
    qemu_irq reset_request;
    qemu_irq reset_out;
    qemu_irq dsp_request[IFX_DSP_INT_COUNT];

    uint32_t cpu_uid[3];
    uint32_t chip_id;
    const IfxScuVersion *version;

    uint32_t exti_edge;
    uint32_t exti_filter;
    bool exti_level[8];
    bool pm_int;
    uint32_t wdtcon0;
    uint32_t wdtcon1;
    uint32_t wdt_status;
    uint16_t wdt_counter;
    uint32_t wdt_frequency;
    int64_t wdt_start;
    uint32_t rst_status;
    uint32_t pending_reset_cause;
    bool stop_on_watchdog;
    uint32_t romamcr;
    uint32_t ebuclc;
    uint32_t ebuclc1;
    uint32_t ebuclc2;
    uint32_t rtcif;
    uint32_t boot_flag;
    uint32_t dmars;
    uint32_t rst_con;
    uint32_t rst_req;
    uint32_t boot_cfg;
    uint32_t dsp_int;
    uint32_t sleep_req;
    bool modules_asleep;

    Pl080Dmac *dmac;
    Clock *clock;
    struct IfxSccu *sccu;
    MemoryRegion *brom_mount;
    QEMUTimer *wdt_timer;
};

static uint32_t scu_wdt_get_frequency(IfxScu *p) {
    uint32_t multiplier = (p->wdt_status & SCUv2_WDT_SR_WDTIS) ? 64 : 1;
    return clock_get_hz(p->clock) * multiplier;
}

static uint16_t scu_wdt_get_counter(IfxScu *p) {
    if ((p->wdt_status & SCUv2_WDT_SR_WDTDS) || !p->wdt_frequency)
        return p->wdt_counter;

    uint64_t elapsed = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) - p->wdt_start;
    uint64_t ticks = muldiv64(elapsed, p->wdt_frequency, NANOSECONDS_PER_SECOND);
    return p->wdt_counter + ticks;
}

static void scu_wdt_schedule(IfxScu *p) {
    timer_del(p->wdt_timer);
    if ((p->wdt_status & SCUv2_WDT_SR_WDTDS) || !p->wdt_frequency)
        return;

    uint32_t ticks = 0x10000 - p->wdt_counter;
    int64_t duration = (int64_t) muldiv64(ticks, NANOSECONDS_PER_SECOND, p->wdt_frequency) + 1;

    p->wdt_start = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    timer_mod(p->wdt_timer, p->wdt_start + duration);
    DEBUG_LOG(&p->dbg, "watchdog scheduled counter=%04X frequency=%u duration=%"PRId64" ns start=%"PRId64"\n",
        p->wdt_counter, p->wdt_frequency, duration, p->wdt_start);
}

static void scu_wdt_update_frequency(void *opaque, ClockEvent event) {
    IfxScu *p = opaque;
    (void) event;

    p->wdt_counter = scu_wdt_get_counter(p);
    p->wdt_frequency = scu_wdt_get_frequency(p);
    scu_wdt_schedule(p);
}

static void scu_wdt_enter_timeout(IfxScu *p) {
    p->wdt_counter = 0xFFFC;
    p->wdt_status = (p->wdt_status & SCUv2_WDT_SR_WDTIS) | SCUv2_WDT_SR_WDTTO;
    scu_wdt_schedule(p);
}

static void scu_wdt_enter_requested_mode(IfxScu *p) {
    p->wdt_status = 0;
    if ((p->wdtcon1 & SCUv2_WDTCON1_WDTIR))
        p->wdt_status |= SCUv2_WDT_SR_WDTIS;

    if ((p->wdtcon1 & SCUv2_WDTCON1_WDTDR)) {
        p->wdt_status |= SCUv2_WDT_SR_WDTDS;
    } else {
        p->wdt_counter = (p->wdtcon0 & SCUv2_WDTCON0_WDTREL) >> SCUv2_WDTCON0_WDTREL_SHIFT;
    }
    p->wdt_frequency = scu_wdt_get_frequency(p);
    DEBUG_LOG(&p->dbg, "watchdog %s counter=%04X frequency=%u\n",
        (p->wdt_status & SCUv2_WDT_SR_WDTDS) ? "disabled" : "enabled",
        p->wdt_counter, p->wdt_frequency);
    scu_wdt_schedule(p);
}

static void scu_wdt_enter_prewarning(IfxScu *p, uint32_t error) {
    p->wdt_status |= error | SCUv2_WDT_SR_WDTPR;
    p->wdt_status &= ~SCUv2_WDT_SR_WDTDS;
    p->wdt_counter = 0xFFFC;
    scu_wdt_schedule(p);
}

static void scu_wdt_timer_reset(void *opaque) {
    IfxScu *p = opaque;
    DEBUG_LOG(&p->dbg, "watchdog timer fired elapsed=%"PRId64" ns\n",
        qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) - p->wdt_start);

    if ((p->wdt_status & SCUv2_WDT_SR_WDTPR)) {
        DEBUG_LOG(&p->dbg, "watchdog reset\n");
        p->pending_reset_cause = SCUv2_RST_SR_WDTRST;
        if (p->stop_on_watchdog) {
            qemu_system_shutdown_request(SHUTDOWN_CAUSE_GUEST_SHUTDOWN);
            return;
        }
        qemu_system_reset_request(SHUTDOWN_CAUSE_GUEST_RESET);
    } else {
        DEBUG_LOG(&p->dbg, "watchdog overflow\n");
        scu_wdt_enter_prewarning(p, SCUv2_WDT_SR_WDTOE);
    }
}

static bool scu_wdt_password_is_valid(IfxScu *p, uint32_t value) {
    uint32_t config = SCUv2_WDTCON0_ENDINIT | SCUv2_WDTCON0_WDTPW | SCUv2_WDTCON0_WDTREL;
    uint32_t expected = (
        (p->wdtcon0 & config) |
        SCUv2_WDTCON0_WDTHPW1 |
        (p->wdtcon1 & (SCUv2_WDTCON1_WDTIR | SCUv2_WDTCON1_WDTDR))
    );
    return value == expected;
}

static bool scu_wdt_modify_is_valid(uint32_t value) {
    uint32_t guards = SCUv2_WDTCON0_WDTLCK | SCUv2_WDTCON0_WDTHPW0 | SCUv2_WDTCON0_WDTHPW1;
    return (value & guards) == (SCUv2_WDTCON0_WDTLCK | SCUv2_WDTCON0_WDTHPW1);
}

static void scu_wdt_write_con0(IfxScu *p, uint32_t value) {
    if ((p->wdt_status & SCUv2_WDT_SR_WDTPR)) {
        if (!scu_wdt_password_is_valid(p, value) && !scu_wdt_modify_is_valid(value))
            p->wdt_status |= SCUv2_WDT_SR_WDTAE;
        return;
    }

    if ((p->wdtcon0 & SCUv2_WDTCON0_WDTLCK)) {
        if (!scu_wdt_password_is_valid(p, value)) {
            scu_wdt_enter_prewarning(p, SCUv2_WDT_SR_WDTAE);
            return;
        }

        p->wdtcon0 &= ~SCUv2_WDTCON0_WDTLCK;
        if (!(p->wdt_status & SCUv2_WDT_SR_WDTTO))
            scu_wdt_enter_timeout(p);
        return;
    }

    if (!scu_wdt_modify_is_valid(value)) {
        scu_wdt_enter_prewarning(p, SCUv2_WDT_SR_WDTAE);
        return;
    }

    p->wdtcon0 = (
        (value & (SCUv2_WDTCON0_ENDINIT | SCUv2_WDTCON0_WDTPW | SCUv2_WDTCON0_WDTREL)) |
        SCUv2_WDTCON0_WDTLCK
    );
    if ((p->wdtcon0 & SCUv2_WDTCON0_ENDINIT))
        scu_wdt_enter_requested_mode(p);
}

static void scu_update_state(IfxScu *p) {
    memory_region_set_enabled(p->brom_mount, (p->romamcr & SCUv2_ROMAMCR_MOUNT_BROM) != 0);
}

static int get_src_index_by_addr(hwaddr haddr) {
    switch (haddr) {
        case SCUv2_EXTI0_SRC:       return 0;
        case SCUv2_EXTI1_SRC:       return 1;
        case SCUv2_EXTI2_SRC:       return 2;
        case SCUv2_EXTI3_SRC:       return 3;
        case SCUv2_EXTI4_SRC:       return 4;
        case SCUv2_EXTI5_SRC:       return 5;
        case SCUv2_EXTI6_SRC:       return 6;
        case SCUv2_EXTI7_SRC:       return 7;

        case SCUv2_PM_INT_SRC:      return 0;
        case SCUv2_DSP_SRC0:        return 1;
        case SCUv2_DSP_SRC1:        return 2;
        case SCUv2_DSP_SRC2:        return 3;
        case SCUv2_DSP_SRC3:        return 4;

        case SCUv2_UNK0_SRC:        return 0;
        case SCUv2_UNK1_SRC:        return 1;
        case SCUv2_UNK2_SRC:        return 2;
        case SCUv2_UNK3_SRC:        return 3;
        case SCUv2_UNK4_SRC:        return 4;

        default:                abort();
    }
}

static void scu_request_module_resets(IfxScu *p, uint32_t requests) {
    for (size_t i = 0; i < ARRAY_SIZE(SCU_MODULE_RESETS); i++)
        qemu_set_irq(p->module_reset[i], (requests & SCU_MODULE_RESETS[i].request) != 0);
}

static uint64_t scu_io_read(void *opaque, hwaddr haddr, unsigned size) {
    IfxScu *p = opaque;

    uint64_t value = 0;

    switch (haddr) {
        case SCUv2_CLC:
            value = ifx_sccu_clc_get(p->sccu) | MOD_CLC_EDIS;
            break;

        case SCUv2_ID:
            value = p->module_id;
            break;

        case SCUv2_MANID:
            value = 0x1823;
            break;

        case SCUv2_CHIPID:
            value = p->chip_id;
            break;

        case SCUv2_RST_REQ:
            value = p->rst_req;
            break;

        case SCUv2_RST_SR:
            value = p->rst_status;
            break;

        case SCUv2_RST_CON:
            value = p->rst_con;
            break;

        case SCUv2_WDT_SR:
            value = p->wdt_status | ((uint32_t) scu_wdt_get_counter(p) << SCUv2_WDT_SR_WDTTIM_SHIFT);
            break;

        case SCUv2_WDTCON0:
            value = p->wdtcon0;
            break;

        case SCUv2_WDTCON1:
            value = p->wdtcon1;
            break;

        case SCUv2_EBUCLC:
            value = p->ebuclc;
            break;

        case SCUv2_EBUCLC1:
            value = p->ebuclc1 | SCUv2_EBUCLC1_READY;
            break;

        case SCUv2_EBUCLC2:
            value = p->ebuclc2 | SCUv2_EBUCLC2_READY;
            break;

        case SCUv2_RTCIF:
            value = p->rtcif;
            break;

        case SCUv2_ROMAMCR:
            value = p->romamcr;
            break;

        case SCUv2_BOOT_FLAG:
            value = p->boot_flag;
            break;

        case SCUv2_RTID:
            value = 0;
            break;

        case SCUv2_DMARS:
            value = pl080_dmac_get_sel(p->dmac);
            break;

        case SCUv2_UID0 ... SCUv2_UID2:
            value = p->cpu_uid[(haddr - SCUv2_UID0) / 4];
            break;

        case SCUv2_EXTI_FILTER:
            value = p->exti_filter;
            break;

        case SCUv2_EXTI_EDGE:
            value = p->exti_edge;
            break;

        case SCUv2_DSP_INT:
            value = p->dsp_int;
            break;

        case SCUv2_EXTI0_SRC:
        case SCUv2_EXTI1_SRC:
        case SCUv2_EXTI2_SRC:
        case SCUv2_EXTI3_SRC:
        case SCUv2_EXTI4_SRC:
        case SCUv2_EXTI5_SRC:
        case SCUv2_EXTI6_SRC:
        case SCUv2_EXTI7_SRC:
            if (get_src_index_by_addr(haddr) >= p->version->exti_count) {
                DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
                break;
            }
            value = ifx_src_get(&p->exti_src[get_src_index_by_addr(haddr)]);
            break;

        case SCUv2_PM_INT_SRC:
        case SCUv2_DSP_SRC0:
        case SCUv2_DSP_SRC1:
        case SCUv2_DSP_SRC2:
        case SCUv2_DSP_SRC3:
            value = ifx_src_get(&p->service_src[get_src_index_by_addr(haddr)]);
            break;

        case SCUv2_UNK0_SRC:
        case SCUv2_UNK1_SRC:
        case SCUv2_UNK2_SRC:
        case SCUv2_UNK3_SRC:
        case SCUv2_UNK4_SRC:
            value = ifx_src_get(&p->unk_src[get_src_index_by_addr(haddr)]);
            break;

        case SCUv2_SLEEP_REQ:
            value = p->sleep_req;
            break;

        case SCUv2_EMU_ID:
            value = SCUv2_EMU_ID_VALUE_QEMU;
            break;

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02"PRIX64"\n", haddr);
            break;
    }

    return value;
}

static void scu_io_write(void *opaque, hwaddr haddr, uint64_t value, unsigned _size) {
    IfxScu *p = opaque;

    switch (haddr) {
        case SCUv2_CLC:
            ifx_sccu_clc_set(p->sccu, value);
        break;

        case SCUv2_RST_CON:
            if ((p->wdtcon0 & SCUv2_WDTCON0_ENDINIT))
                break;

            p->rst_con = value & (SCUv2_RST_CON_SWCFG | SCUv2_RST_CON_SWBRKIN | SCUv2_RST_CON_SWBOOT);
            p->pending_reset_cause = SCUv2_RST_SR_HDRST;
            qemu_system_reset_request(SHUTDOWN_CAUSE_GUEST_RESET);
        break;

        case SCUv2_RST_REQ:
            p->rst_req = value;
            scu_request_module_resets(p, p->rtcif == SCU_RTCIF_OPEN ? value : value & ~SCUv2_RST_REQ_RTC);
            break;

        case SCUv2_WDTCON0:
            scu_wdt_write_con0(p, value);
        break;

        case SCUv2_WDTCON1:
            if (!(p->wdtcon0 & SCUv2_WDTCON0_ENDINIT) && !(p->wdt_status & SCUv2_WDT_SR_WDTPR))
                p->wdtcon1 = value & (SCUv2_WDTCON1_WDTIR | SCUv2_WDTCON1_WDTDR);
        break;

        case SCUv2_EBUCLC:
            p->ebuclc = value;
        break;

        case SCUv2_EBUCLC1:
            p->ebuclc1 = value;
        break;

        case SCUv2_EBUCLC2:
            p->ebuclc2 = value;
            qemu_set_irq(p->ebu_sync, (value & SCUv2_EBUCLC2_FLAG1) != 0);
        break;

        case SCUv2_RTCIF:
            p->rtcif = value;
            qemu_set_irq(p->rtc_interface, value == SCU_RTCIF_OPEN);
        break;

        case SCUv2_ROMAMCR:
            p->romamcr = value;
        break;

        case SCUv2_BOOT_FLAG:
            p->boot_flag = value;
        break;

        case SCUv2_DMARS:
            pl080_dmac_set_sel(p->dmac, value);
        break;

        case SCUv2_EXTI_FILTER:
            p->exti_filter = value & (
                SCUv2_EXTI_FILTER_EXT0 | SCUv2_EXTI_FILTER_EXT1 | SCUv2_EXTI_FILTER_EXT2 |
                SCUv2_EXTI_FILTER_EXT3 | SCUv2_EXTI_FILTER_EXT4 | SCUv2_EXTI_FILTER_EXT5 |
                SCUv2_EXTI_FILTER_EXT6 | SCUv2_EXTI_FILTER_EXT7 | SCUv2_EXTI_FILTER_PM_INT
            );
            break;

        case SCUv2_EXTI_EDGE: {
            p->exti_edge = value & (
                SCUv2_EXTI_EDGE_EXT0 | SCUv2_EXTI_EDGE_EXT1 | SCUv2_EXTI_EDGE_EXT2 |
                SCUv2_EXTI_EDGE_EXT3 | SCUv2_EXTI_EDGE_EXT4 | SCUv2_EXTI_EDGE_EXT5 |
                SCUv2_EXTI_EDGE_EXT6 | SCUv2_EXTI_EDGE_EXT7 | SCUv2_EXTI_EDGE_PM_INT
            );
            DEBUG_LOG(&p->dbg, "EXTI_EDGE=%08X\n", p->exti_edge);
            for (uint32_t i = 0; i < p->version->exti_count; i++) {
                uint32_t rising = p->exti_edge & (1 << (i * 2)) ? 1 : 0;
                uint32_t falling = p->exti_edge & (1 << (i * 2 + 1)) ? 1 : 0;

                if (falling && rising) {
                    DEBUG_LOG(&p->dbg, "EXTI_%d: FALLING | RISING\n", i);
                } else if (falling) {
                    DEBUG_LOG(&p->dbg, "EXTI_%d: FALLING\n", i);
                } else if (rising) {
                    DEBUG_LOG(&p->dbg, "EXTI_%d: RISING\n", i);
                }
            }
            break;
        }

        case SCUv2_DSP_INT:
            p->dsp_int = value & SCUv2_DSP_INT_REQ;
            for (int i = 0; i < ARRAY_SIZE(p->dsp_request); i++)
                qemu_set_irq(p->dsp_request[i], p->dsp_int & BIT(i));
        break;

        case SCUv2_EXTI0_SRC:
        case SCUv2_EXTI1_SRC:
        case SCUv2_EXTI2_SRC:
        case SCUv2_EXTI3_SRC:
        case SCUv2_EXTI4_SRC:
        case SCUv2_EXTI5_SRC:
        case SCUv2_EXTI6_SRC:
        case SCUv2_EXTI7_SRC:
            if (get_src_index_by_addr(haddr) >= p->version->exti_count) {
                DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08"PRIX64"\n", haddr, value);
                break;
            }
            ifx_src_set(&p->exti_src[get_src_index_by_addr(haddr)], value);
        break;

        case SCUv2_PM_INT_SRC:
        case SCUv2_DSP_SRC0:
        case SCUv2_DSP_SRC1:
        case SCUv2_DSP_SRC2:
        case SCUv2_DSP_SRC3:
            ifx_src_set(&p->service_src[get_src_index_by_addr(haddr)], value);
        break;

        case SCUv2_UNK0_SRC:
        case SCUv2_UNK1_SRC:
        case SCUv2_UNK2_SRC:
        case SCUv2_UNK3_SRC:
        case SCUv2_UNK4_SRC:
            ifx_src_set(&p->unk_src[get_src_index_by_addr(haddr)], value);
        break;

        case SCUv2_SLEEP_REQ:
            p->sleep_req = value & SCUv2_SLEEP_REQ_REQ;
            break;
        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02"PRIX64" = %08"PRIX64"\n", haddr, value);
            break;
    }

    scu_update_state(p);
}

static void scu_handle_exti_change(IfxScu *p, unsigned id, int level) {
    bool input_level = level != 0;
    bool previous_level = p->exti_level[id];
    p->exti_level[id] = input_level;
    if (input_level == previous_level)
        return;

    uint32_t edge_mode = (p->exti_edge >> (id * 2)) & SCUv2_EXTI_EDGE_EXT0;
    uint32_t edge = input_level ? SCUv2_EXTI_EDGE_EXT0_RISING : SCUv2_EXTI_EDGE_EXT0_FALLING;
    DEBUG_LOG(&p->dbg, "EXTI%u %s edge\n", id, input_level ? "rising" : "falling");
    if (edge_mode & edge) {
        ifx_src_update(&p->exti_src[id], 0, MOD_SRC_SETR);
        qemu_irq_pulse(p->exti_wakeup);
    }
}

static void scu_input_exti0_handler(void *opaque, int id, int level) {
    scu_handle_exti_change(opaque, 0, level);
}

static void scu_input_exti1_handler(void *opaque, int id, int level) {
    scu_handle_exti_change(opaque, 1, level);
}

static void scu_input_exti2_handler(void *opaque, int id, int level) {
    scu_handle_exti_change(opaque, 2, level);
}

static void scu_input_exti3_handler(void *opaque, int id, int level) {
    scu_handle_exti_change(opaque, 3, level);
}

static void scu_input_exti4_handler(void *opaque, int id, int level) {
    scu_handle_exti_change(opaque, 4, level);
}

static void scu_input_exti5_handler(void *opaque, int id, int level) {
    scu_handle_exti_change(opaque, 5, level);
}

static void scu_input_exti6_handler(void *opaque, int id, int level) {
    scu_handle_exti_change(opaque, 6, level);
}

static void scu_input_exti7_handler(void *opaque, int id, int level) {
    scu_handle_exti_change(opaque, 7, level);
}

static const qemu_irq_handler EXTI_INPUT_HANDLERS[] = {
    scu_input_exti0_handler,
    scu_input_exti1_handler,
    scu_input_exti2_handler,
    scu_input_exti3_handler,
    scu_input_exti4_handler,
    scu_input_exti5_handler,
    scu_input_exti6_handler,
    scu_input_exti7_handler,
};

static void scu_set_modules_asleep(IfxScu *p, bool asleep) {
    p->modules_asleep = asleep;
    qemu_set_irq(p->module_sleep, asleep);
}

static void scu_handle_standbywfi(void *opaque, int _line, int level) {
    IfxScu *p = opaque;

    if (level) {
        if (p->sleep_req && p->version->stops_modules_on_wfi)
            scu_set_modules_asleep(p, true);
    } else if (p->modules_asleep) {
        scu_set_modules_asleep(p, false);
        p->sleep_req = 0;
    }
}

static void scu_pm_int_changed(void *opaque, int _id, int level) {
    IfxScu *p = opaque;
    if (p->pm_int == (level != 0))
        return;

    p->pm_int = level;
    uint32_t edge = level ? SCUv2_EXTI_EDGE_EXT0_RISING : SCUv2_EXTI_EDGE_EXT0_FALLING;
    if ((p->exti_edge >> p->version->pm_int_edge_shift) & edge)
        ifx_src_update(&p->service_src[0], 0, MOD_SRC_SETR);
}

static void scu_input_dsp_handler(void *opaque, int id, int level) {
    IfxScu *p = opaque;

    if (level)
        ifx_src_update(&p->service_src[id + 1], 0, MOD_SRC_SETR);
}

static const MemoryRegionOps io_ops = {
    .read           = scu_io_read,
    .write          = scu_io_write,
    .endianness     = DEVICE_NATIVE_ENDIAN,
    .valid          = {
        .min_access_size    = 1,
        .max_access_size    = 4
    }
};

static void scu_handle_reset_pin(void *opaque, int _n, int level) {
    IfxScu *p = opaque;
    qemu_set_irq(p->reset_out, level);
    qemu_set_irq(p->reset_request, level);
}

static void scu_init(Object *obj) {
    DeviceState *dev = DEVICE(obj);
    IfxScu *p = IFX_SCU(obj);
    p->version = IFX_SCU_GET_CLASS(obj)->version;
    p->clock = qdev_init_clock_in(dev, "clk", scu_wdt_update_frequency, p, ClockUpdate);
    memory_region_init_io(&p->mmio, obj, &io_ops, p, "ifx-scu", SCUv2_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);

    for (size_t i = 0; i < p->version->exti_count; i++)
        sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->exti_irq[i]);

    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->service_irq[0]);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->service_irq[1]);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->service_irq[2]);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->service_irq[3]);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->service_irq[4]);

    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->unk_irq[0]);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->unk_irq[1]);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->unk_irq[2]);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->unk_irq[3]);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->unk_irq[4]);

    qdev_init_gpio_out_named(dev, &p->exti_wakeup, "WAKEUP", 1);
    qdev_init_gpio_out_named(dev, &p->module_sleep, "SLEEP", 1);
    qdev_init_gpio_in_named(dev, scu_handle_standbywfi, "STANDBYWFI", 1);
    for (size_t i = 0; i < p->version->exti_count; i++) {
        g_autofree char *name = g_strdup_printf("EXTI%zu", i);
        qdev_init_gpio_in_named(dev, EXTI_INPUT_HANDLERS[i], name, 1);
    }
    qdev_init_gpio_in_named(dev, scu_pm_int_changed, "PM_INT", 1);
    qdev_init_gpio_in_named(dev, scu_input_dsp_handler, "DSP_TOMCU", IFX_DSP_MCU_INT_COUNT);
    for (size_t i = 0; i < ARRAY_SIZE(SCU_MODULE_RESETS); i++)
        qdev_init_gpio_out_named(dev, &p->module_reset[i], SCU_MODULE_RESETS[i].name, 1);
    qdev_init_gpio_out_named(dev, &p->ebu_sync, "EBU_SYNC", 1);
    qdev_init_gpio_out_named(dev, &p->rtc_interface, "RTCIF", 1);
    qdev_init_gpio_in_named(dev, scu_handle_reset_pin, "RESET", 1);
    qdev_init_gpio_out_named(dev, &p->reset_out, "RSTOUT", 1);
    qdev_init_gpio_out_named(dev, &p->reset_request, "RESET_REQUEST", 1);
    qdev_init_gpio_out_named(dev, p->dsp_request, "DSP_INT", ARRAY_SIZE(p->dsp_request));
}

static void scu_reset(DeviceState *dev) {
    IfxScu *p = IFX_SCU(dev);
    uint32_t reset_cause = p->pending_reset_cause ? p->pending_reset_cause : SCUv2_RST_SR_PWDRST;

    timer_del(p->wdt_timer);

    for (size_t i = 0; i < ARRAY_SIZE(p->exti_src); i++)
        ifx_src_reset(&p->exti_src[i]);
    for (size_t i = 0; i < ARRAY_SIZE(p->service_src); i++)
        ifx_src_reset(&p->service_src[i]);
    for (size_t i = 0; i < ARRAY_SIZE(p->unk_src); i++)
        ifx_src_reset(&p->unk_src[i]);

    p->exti_edge = 0;
    p->exti_filter = 0;

    p->wdtcon0 = SCUv2_WDTCON0_WDTLCK | (0xFFFC << SCUv2_WDTCON0_WDTREL_SHIFT);
    p->wdtcon1 = 0;
    p->wdt_counter = 0xFFFC;
    p->wdt_status = SCUv2_WDT_SR_WDTDS | SCUv2_WDT_SR_WDTTO;
    p->wdt_frequency = scu_wdt_get_frequency(p);
    p->wdt_start = 0;

    p->rst_status = (
        SCUv2_RST_SR_RSSTM |
        SCUv2_RST_SR_RSEXT |
        reset_cause
    );
    p->rst_req = 0;
    scu_request_module_resets(p, 0);
    p->rst_con = 0;

    p->ebuclc = 0;
    p->ebuclc1 = 0;
    p->ebuclc2 = 0;
    qemu_set_irq(p->ebu_sync, 0);
    p->rtcif = 0;
    qemu_set_irq(p->rtc_interface, 0);
    p->boot_flag = 0;
    p->dmars = 0;
    p->boot_cfg = 0;
    p->dsp_int = 0;
    for (int i = 0; i < ARRAY_SIZE(p->dsp_request); i++)
        qemu_set_irq(p->dsp_request[i], 0);
    scu_set_modules_asleep(p, false);
    p->sleep_req = 0;
    p->pending_reset_cause = 0;

    DEBUG_LOG(&p->dbg, "watchdog disabled (reset)\n");
    p->romamcr = SCUv2_ROMAMCR_MOUNT_BROM;

    scu_update_state(p);
}

static void scu_realize(DeviceState *dev, Error **errp) {
    IfxScu *p = IFX_SCU(dev);
    g_assert((p->module_id & ~MOD_ID_REV) == SCU_ID_BASE);
    ifx_mod_debug_init(&p->dbg, dev, &p->mmio, p->version->regs);
    ifx_sccu_clc_guard_scu(p->sccu, &p->dbg, &p->mmio, SCUv2_CLC);

    if (!clock_has_source(p->clock)) {
        error_setg(errp, "ifx-scu: clk input is not connected");
        return;
    }

    for (size_t i = 0; i < p->version->exti_count; i++)
        ifx_src_init(&p->exti_src[i], p->exti_irq[i]);

    for (size_t i = 0; i < ARRAY_SIZE(p->service_src); i++)
        ifx_src_init(&p->service_src[i], p->service_irq[i]);

    for (size_t i = 0; i < ARRAY_SIZE(p->unk_src); i++) {
        if (p->unk_irq[i])
            ifx_src_init(&p->unk_src[i], p->unk_irq[i]);
    }

    p->wdt_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, scu_wdt_timer_reset, p);
}

static const Property scu_properties[] = {
    DEFINE_PROP_UINT32("module-id", IfxScu, module_id, SCU_ID_BASE),
    DEFINE_PROP_UINT32("chip-id", IfxScu, chip_id, 0),
    DEFINE_PROP_UINT32("cpu-uid0", IfxScu, cpu_uid[0], 0),
    DEFINE_PROP_UINT32("cpu-uid1", IfxScu, cpu_uid[1], 0),
    DEFINE_PROP_UINT32("cpu-uid2", IfxScu, cpu_uid[2], 0),
    DEFINE_PROP_BOOL("stop-on-watchdog", IfxScu, stop_on_watchdog, false),
    DEFINE_PROP_LINK("sccu", IfxScu, sccu, "ifx-sccu", struct IfxSccu *),
    DEFINE_PROP_LINK("dmac", IfxScu, dmac, "pl080-dmac", Pl080Dmac *),
    DEFINE_PROP_LINK("brom-mount", IfxScu, brom_mount, TYPE_MEMORY_REGION, MemoryRegion *),
};

static const IfxScuVersion SCU_V1 = {
    .regs                   = &ifx_scuv1_debug_regs,
    .exti_count             = 5,
    .pm_int_edge_shift      = SCUv1_EXTI_EDGE_PM_INT_SHIFT,
    .stops_modules_on_wfi   = false,
};

static const IfxScuVersion SCU_V2 = {
    .regs                   = &ifx_scuv2_debug_regs,
    .exti_count             = 8,
    .pm_int_edge_shift      = SCUv2_EXTI_EDGE_PM_INT_SHIFT,
    .stops_modules_on_wfi   = true,
};

static void scu_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    device_class_set_props(dc, scu_properties);
    device_class_set_legacy_reset(dc, scu_reset);
    dc->realize = scu_realize;
}

static void scu_version_class_init(ObjectClass *klass, const void *data) {
    IFX_SCU_CLASS(klass)->version = data;
}

static const TypeInfo scu_types[] = {
    {
        .name           = TYPE_IFX_SCU,
        .parent         = TYPE_SYS_BUS_DEVICE,
        .abstract       = true,
        .instance_size  = sizeof(IfxScu),
        .instance_init  = scu_init,
        .class_size     = sizeof(IfxScuClass),
        .class_init     = scu_class_init,
    },
    {
        .name           = TYPE_IFX_SCU_V1,
        .parent         = TYPE_IFX_SCU,
        .class_init     = scu_version_class_init,
        .class_data     = &SCU_V1,
    },
    {
        .name           = TYPE_IFX_SCU_V2,
        .parent         = TYPE_IFX_SCU,
        .class_init     = scu_version_class_init,
        .class_data     = &SCU_V2,
    },
};

DEFINE_TYPES(scu_types)
