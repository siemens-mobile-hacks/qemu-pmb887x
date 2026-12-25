/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "exec/cpu-interrupt.h"
#include "hw/core/cpu.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "qemu/timer.h"
#include "system/debug-channel.h"
#include "system/runstate.h"

#include "regs.h"

#define TYPE_TI_CLKM "ti-clkm"
OBJECT_DECLARE_SIMPLE_TYPE(TiClkm, TI_CLKM)

/* SPRU678A Figure 5: the watchdog timer clock is CLKIN / 14. */
#define CLKM_MPUWD_DIVIDER 14
/*
 * SPRU678A section 3.2.1: the sleep request reaches the MPU at least four reference clocks and two MPU clocks
 * after the SETARM_IDLE write, and the MPU acknowledges it three MPU clocks later.
 */
#define CLKM_IDLE_REQUEST_CLKIN_CYCLES 4
#define CLKM_IDLE_REQUEST_ARM_CYCLES (2 + 3)

/* SPRS197D Table 3-47 */
#define CLKM_ARM_CKCTL_RESET    0x3000
#define CLKM_ARM_IDLECT1_RESET  0x0400
#define CLKM_ARM_IDLECT2_RESET  0x0100
#define CLKM_ARM_EWUPCT_RESET   0x003F
#define CLKM_ARM_SYSST_RESET    0x0038

#define CLKM_ARM_SYSST_RESET_FLAGS (CLKM_ARM_SYSST_POR | CLKM_ARM_SYSST_EXT_RST | CLKM_ARM_SYSST_ARM_MCRST | \
    CLKM_ARM_SYSST_ARM_WDRST | CLKM_ARM_SYSST_GLOB_SWRST | CLKM_ARM_SYSST_DSP_WDRST)

typedef enum ClkmInterrupt {
    CLKM_INTERRUPT_IRQ,
    CLKM_INTERRUPT_FIQ,
    CLKM_INTERRUPTS,
} ClkmInterrupt;

/* The clocks a domain delivers; each gate combines the ARM_IDLECT2 enable and the ARM_IDLECT1 idle stop. */
typedef struct ClkmGates {
    bool arm;
    bool tc;
    bool mpuper;
    bool mpuxor;
    bool mputim;
    bool mpuwd;
    bool gpio;
    bool lcd;
} ClkmGates;

struct TiClkm {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    CPUState *cpu;

    Clock *clkin;
    Clock *ck_gen1;
    Clock *arm_ck;
    Clock *mpuper_ck;
    Clock *perclk;
    Clock *mpuxor_ck;
    Clock *mputim_ck;
    Clock *mpuwd_ck;
    Clock *tc_ck;
    Clock *lcd_ck;
    Clock *tipb_ck;
    Clock *arm_gpio_ck;
    Clock *dsp_ck;
    Clock *dspmmu_ck;

    qemu_irq arm_interrupts[CLKM_INTERRUPTS];
    qemu_irq dpll_idle;
    qemu_irq chip_idle;
    qemu_irq wakeup_nreq;
    qemu_irq mpuper_nrst;
    QEMUTimer *idle_request_timer;

    bool inth_interrupts[CLKM_INTERRUPTS];
    bool is_standby_wfi;
    bool is_chip_nwakeup;
    bool wdt_watchdog;
    bool is_mpu_idle;
    bool is_dpll_idle;
    bool is_chip_idle;

    uint16_t arm_ckctl;
    uint16_t arm_idlect1;
    uint16_t arm_idlect2;
    uint16_t arm_ewupct;
    uint16_t arm_rstct1;
    uint16_t arm_rstct2;
    /* The reset flags survive a warm reset; only power-on sets the reset value. */
    uint16_t arm_sysst;
    bool is_powered;
};

static uint64_t clkm_divide(uint64_t hz, uint16_t ckctl, uint16_t field, unsigned shift) {
    return hz >> ((ckctl & field) >> shift);
}

static bool clkm_has_interrupt(TiClkm *p) {
    return p->inth_interrupts[CLKM_INTERRUPT_IRQ] || p->inth_interrupts[CLKM_INTERRUPT_FIQ];
}

/* SPRU678A section 3.2 and Tables 10-11: in MPU idle mode an IDLxxx bit stops the clock that EN_xxx enables. */
static ClkmGates clkm_get_gates(TiClkm *p) {
    uint16_t enabled = p->arm_idlect2;
    uint16_t idle_stops = p->is_mpu_idle ? p->arm_idlect1 : 0;

    return (ClkmGates) {
        .arm = !p->is_mpu_idle,
        .tc = !(idle_stops & CLKM_ARM_IDLECT1_IDLIF_ARM),
        .mpuper = (enabled & CLKM_ARM_IDLECT2_EN_PERCK) && !(idle_stops & CLKM_ARM_IDLECT1_IDLPER_ARM),
        .mpuxor = (enabled & CLKM_ARM_IDLECT2_EN_XORPCK) && !(idle_stops & CLKM_ARM_IDLECT1_IDLXORP_ARM),
        .mputim = (enabled & CLKM_ARM_IDLECT2_EN_TIMCK) && !(idle_stops & CLKM_ARM_IDLECT1_IDLTIM_ARM),
        /* SPRU678A section 2.4: MPUWD_CK cannot be disabled while the timer is in watchdog mode. */
        .mpuwd = ((enabled & CLKM_ARM_IDLECT2_EN_WDTCK) && !(idle_stops & CLKM_ARM_IDLECT1_IDLWDT_ARM)) ||
            p->wdt_watchdog,
        /* SPRU678A section 2.4: EN_GPIOCK alone gates MPU_GPIO_CLK (ARM_GPIO_CK in Figure 5); no idle stop. */
        .gpio = enabled & CLKM_ARM_IDLECT2_EN_GPIOCK,
        /* SPRU678A sections 2.6 and 3.3: LCD_CK stops with the traffic controller; ARM_IDLECT1 has no IDLLCD_ARM. */
        .lcd = (enabled & CLKM_ARM_IDLECT2_EN_LCDCK) && !(idle_stops & CLKM_ARM_IDLECT1_IDLIF_ARM),
    };
}

/* SPRU678A section 3.2.2: DPLL1 idles once no clock domain uses it and no interrupt is pending. */
static bool clkm_can_idle_dpll(TiClkm *p, const ClkmGates *gates) {
    bool is_mputim_from_dpll = p->arm_ckctl & CLKM_ARM_CKCTL_ARM_TIMXO;

    if (!p->is_mpu_idle || !(p->arm_idlect1 & CLKM_ARM_IDLECT1_IDLDPLL_ARM))
        return false;
    return !gates->tc && !gates->mpuper && !(is_mputim_from_dpll && gates->mputim);
}

/* SPRU678A section 3.4: the chip idles once DPLL1 idles and no peripheral uses CLKIN. */
static bool clkm_can_idle_chip(TiClkm *p, const ClkmGates *gates) {
    return p->is_dpll_idle && !gates->mpuxor && !gates->mputim && !gates->mpuwd;
}

static void clkm_set_clock(TiClkm *p, Clock *clock, uint64_t hz) {
    if (clock_get_hz(clock) == hz)
        return;
    DEBUG_LOG(&p->dbg, "%s %"PRIu64" Hz\n", object_get_canonical_path_component(OBJECT(clock)), hz);
    clock_update_hz(clock, hz);
}

/* SPRU678A Figure 5, Tables 2 and 5: in both clocking schemes the CLKM dividers apply to the DPLL1 output. */
static void clkm_update_clocks(TiClkm *p) {
    ClkmGates gates = clkm_get_gates(p);
    uint64_t clkin_hz = clock_get_hz(p->clkin);
    uint64_t ck_gen_hz = clock_get_hz(p->ck_gen1);
    uint16_t ckctl = p->arm_ckctl;

    uint64_t arm_hz = clkm_divide(ck_gen_hz, ckctl, CLKM_ARM_CKCTL_ARMDIV, CLKM_ARM_CKCTL_ARMDIV_SHIFT);
    clkm_set_clock(p, p->arm_ck, gates.arm ? arm_hz : 0);

    uint64_t tc_hz = clkm_divide(ck_gen_hz, ckctl, CLKM_ARM_CKCTL_TCDIV, CLKM_ARM_CKCTL_TCDIV_SHIFT);
    clkm_set_clock(p, p->tc_ck, gates.tc ? tc_hz : 0);
    /* SPRU678A Figure 2: CLKM3 also clocks the MPU TIPB bridges; IDLIF_ARM stops both. */
    clkm_set_clock(p, p->tipb_ck, gates.tc ? tc_hz : 0);

    uint64_t lcd_hz = clkm_divide(ck_gen_hz, ckctl, CLKM_ARM_CKCTL_LCDDIV, CLKM_ARM_CKCTL_LCDDIV_SHIFT);
    clkm_set_clock(p, p->lcd_ck, gates.lcd ? lcd_hz : 0);

    uint64_t mpuper_hz = clkm_divide(ck_gen_hz, ckctl, CLKM_ARM_CKCTL_PERDIV, CLKM_ARM_CKCTL_PERDIV_SHIFT);
    clkm_set_clock(p, p->mpuper_ck, gates.mpuper ? mpuper_hz : 0);
    /* SPRU680 section 1.3: PERCLK of the MMC/SD controller runs free while the system is awake. */
    clkm_set_clock(p, p->perclk, mpuper_hz);
    clkm_set_clock(p, p->mpuxor_ck, gates.mpuxor ? clkin_hz : 0);

    uint64_t mputim_hz = (ckctl & CLKM_ARM_CKCTL_ARM_TIMXO) ? ck_gen_hz : clkin_hz;
    clkm_set_clock(p, p->mputim_ck, gates.mputim ? mputim_hz : 0);
    clkm_set_clock(p, p->mpuwd_ck, gates.mpuwd ? clkin_hz / CLKM_MPUWD_DIVIDER : 0);
    clkm_set_clock(p, p->arm_gpio_ck, gates.gpio ? ck_gen_hz : 0);

    /* SPRU678A section 2.5: CK_GEN2 is the DPLL1 output; EN_DSPCK runs DSP_CK while the DSP is in reset. */
    bool is_dsp_clocked = (p->arm_rstct1 & CLKM_ARM_RSTCT1_DSP_EN) || (ckctl & CLKM_ARM_CKCTL_EN_DSPCK);
    uint64_t dsp_hz = clkm_divide(ck_gen_hz, ckctl, CLKM_ARM_CKCTL_DSPDIV, CLKM_ARM_CKCTL_DSPDIV_SHIFT);
    uint64_t dspmmu_hz = clkm_divide(ck_gen_hz, ckctl, CLKM_ARM_CKCTL_DSPMMUDIV, CLKM_ARM_CKCTL_DSPMMUDIV_SHIFT);
    clkm_set_clock(p, p->dsp_ck, is_dsp_clocked ? dsp_hz : 0);
    clkm_set_clock(p, p->dspmmu_ck, is_dsp_clocked ? dspmmu_hz : 0);
}

/*
 * SPRU678A section 3.4.3: an interrupt ends the MPU idle mode and clears SETARM_IDLE. After chip idle with
 * WKUP_MODE = 0, the MPU waits for the ULPD to report CHIP_nWAKEUP active.
 */
static bool clkm_can_wake_mpu(TiClkm *p) {
    bool is_ulpd_wakeup = (p->arm_idlect1 & CLKM_ARM_IDLECT1_WKUP_MODE) || !p->is_chip_nwakeup;

    return p->is_mpu_idle && clkm_has_interrupt(p) && (!p->is_chip_idle || is_ulpd_wakeup);
}

static void clkm_set_level(TiClkm *p, bool *state, qemu_irq line, bool level, const char *name) {
    if (*state == level)
        return;
    DEBUG_LOG(&p->dbg, "%s %d\n", name, level);
    *state = level;
    qemu_set_irq(line, level);
}

/*
 * SPRU678A sections 3.2 and 3.4: one pass over the MPU, DPLL and chip idle modes in their dependency order. The
 * ULPD answers CHIP_IDLE synchronously, so every step reads the state again.
 */
static void clkm_update(TiClkm *p) {
    if (clkm_can_wake_mpu(p)) {
        DEBUG_LOG(&p->dbg, "MPU wake-up\n");
        p->is_mpu_idle = false;
        p->arm_idlect1 &= ~CLKM_ARM_IDLECT1_SETARM_IDLE;
    }

    ClkmGates gates = clkm_get_gates(p);
    bool is_dpll_idle = clkm_can_idle_dpll(p, &gates) && (p->is_dpll_idle || !clkm_has_interrupt(p));
    clkm_set_level(p, &p->is_dpll_idle, p->dpll_idle, is_dpll_idle, "DPLL idle");

    gates = clkm_get_gates(p);
    bool is_chip_idle = clkm_can_idle_chip(p, &gates) && (p->is_chip_idle || !clkm_has_interrupt(p));
    clkm_set_level(p, &p->is_chip_idle, p->chip_idle, is_chip_idle, "CHIP_IDLE");

    qemu_set_irq(p->wakeup_nreq, !clkm_has_interrupt(p));
    clkm_update_clocks(p);

    bool is_mpu_clocked = !p->is_mpu_idle && clock_get_hz(p->arm_ck);
    for (int i = 0; i < CLKM_INTERRUPTS; i++)
        qemu_set_irq(p->arm_interrupts[i], is_mpu_clocked && p->inth_interrupts[i]);
}

static void clkm_enter_mpu_idle(TiClkm *p) {
    DEBUG_LOG(&p->dbg, "MPU idle\n");
    p->is_mpu_idle = true;
    clkm_update(p);
}

static void clkm_handle_idle_request(void *opaque) {
    TiClkm *p = opaque;

    cpu_interrupt(p->cpu, CPU_INTERRUPT_HALT);
    clkm_enter_mpu_idle(p);
}

static void clkm_request_mpu_idle(TiClkm *p) {
    uint64_t clkin_hz = clock_get_hz(p->clkin);
    uint64_t arm_hz = clock_get_hz(p->arm_ck);
    int64_t delay_ns = muldiv64(CLKM_IDLE_REQUEST_CLKIN_CYCLES, NANOSECONDS_PER_SECOND, clkin_hz) +
        muldiv64(CLKM_IDLE_REQUEST_ARM_CYCLES, NANOSECONDS_PER_SECOND, arm_hz);

    timer_mod_ns(p->idle_request_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + delay_ns);
}

static void clkm_write_idlect1(TiClkm *p, uint16_t value) {
    bool is_idle_request = (value & ~p->arm_idlect1) & CLKM_ARM_IDLECT1_SETARM_IDLE;

    p->arm_idlect1 = value;
    if (is_idle_request)
        clkm_request_mpu_idle(p);
    clkm_update(p);
}

static void clkm_request_reset(TiClkm *p, uint16_t flag) {
    DEBUG_LOG(&p->dbg, "reset request, ARM_SYSST flag %04X\n", flag);
    p->arm_sysst |= flag;
    qemu_system_reset_request(SHUTDOWN_CAUSE_GUEST_RESET);
}

/* SPRU678A Table 13: SW_RST, or ARM_RST with DSP_EN = 0, is a global software reset; both bits read 0. */
static void clkm_write_rstct1(TiClkm *p, uint16_t value) {
    bool is_arm_reset = value & CLKM_ARM_RSTCT1_ARM_RST;
    bool is_global_reset = (value & CLKM_ARM_RSTCT1_SW_RST) || (is_arm_reset && !(value & CLKM_ARM_RSTCT1_DSP_EN));

    p->arm_rstct1 = value & ~(CLKM_ARM_RSTCT1_SW_RST | CLKM_ARM_RSTCT1_ARM_RST);
    if (is_global_reset) {
        clkm_request_reset(p, CLKM_ARM_SYSST_GLOB_SWRST);
    } else if (is_arm_reset) {
        clkm_request_reset(p, CLKM_ARM_SYSST_ARM_MCRST);
    }
    clkm_update(p);
}

/* SPRU678A Table 14: PER_EN releases MPUPER_nRST of the MPU TIPB peripherals. */
static void clkm_write_rstct2(TiClkm *p, uint16_t value) {
    p->arm_rstct2 = value;
    qemu_set_irq(p->mpuper_nrst, value & CLKM_ARM_RSTCT2_PER_EN);
}

static uint64_t clkm_io_read(void *opaque, hwaddr addr, unsigned _size) {
    TiClkm *p = opaque;

    switch (addr) {
        case CLKM_ARM_CKCTL:
            return p->arm_ckctl;
        case CLKM_ARM_IDLECT1:
            return p->arm_idlect1;
        case CLKM_ARM_IDLECT2:
            return p->arm_idlect2;
        case CLKM_ARM_EWUPCT:
            return p->arm_ewupct;
        case CLKM_ARM_RSTCT1:
            return p->arm_rstct1;
        case CLKM_ARM_RSTCT2:
            return p->arm_rstct2;
        case CLKM_ARM_SYSST:
            return p->arm_sysst;
        default:
            return 0;
    }
}

static void clkm_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    TiClkm *p = opaque;

    switch (addr) {
        case CLKM_ARM_CKCTL:
            p->arm_ckctl = value;
            clkm_update(p);
            break;
        case CLKM_ARM_IDLECT1:
            clkm_write_idlect1(p, value);
            break;
        case CLKM_ARM_IDLECT2:
            p->arm_idlect2 = value;
            clkm_update(p);
            break;
        case CLKM_ARM_EWUPCT:
            p->arm_ewupct = value;
            break;
        case CLKM_ARM_RSTCT1:
            clkm_write_rstct1(p, value);
            break;
        case CLKM_ARM_RSTCT2:
            clkm_write_rstct2(p, value);
            break;
        case CLKM_ARM_SYSST:
            p->arm_sysst = (value & ~CLKM_ARM_SYSST_RESET_FLAGS) | (p->arm_sysst & value & CLKM_ARM_SYSST_RESET_FLAGS);
            break;
        default:
            break;
    }
}

static const MemoryRegionOps clkm_io_ops = {
    .read = clkm_io_read,
    .write = clkm_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void clkm_handle_inth(void *opaque, int n, int level) {
    TiClkm *p = opaque;

    p->inth_interrupts[n] = level;
    clkm_update(p);
}

/* SPRU678A section 3.2.1: the wait-for-interrupt instruction idles the MPU like SETARM_IDLE. */
static void clkm_handle_standby_wfi(void *opaque, int _n, int level) {
    TiClkm *p = opaque;

    if (p->is_standby_wfi == level)
        return;
    p->is_standby_wfi = level;
    if (level) {
        clkm_enter_mpu_idle(p);
    } else if (p->is_mpu_idle && !(p->arm_idlect1 & CLKM_ARM_IDLECT1_SETARM_IDLE)) {
        p->is_mpu_idle = false;
        clkm_update(p);
    }
}

static void clkm_handle_chip_nwakeup(void *opaque, int _n, int level) {
    TiClkm *p = opaque;

    p->is_chip_nwakeup = level;
    clkm_update(p);
}

static void clkm_handle_wdt_watchdog(void *opaque, int _n, int level) {
    TiClkm *p = opaque;

    p->wdt_watchdog = level;
    clkm_update(p);
}

static void clkm_handle_wdt_reset(void *opaque, int _n, int level) {
    if (level)
        clkm_request_reset(opaque, CLKM_ARM_SYSST_ARM_WDRST);
}

static void clkm_input_update(void *opaque, ClockEvent _event) {
    clkm_update(opaque);
}

static void clkm_init(Object *obj) {
    TiClkm *p = TI_CLKM(obj);
    DeviceState *dev = DEVICE(obj);

    memory_region_init_io(&p->mmio, obj, &clkm_io_ops, p, TYPE_TI_CLKM, CLKM_IO_SIZE);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);

    p->clkin = qdev_init_clock_in(dev, "CLKIN", clkm_input_update, p, ClockUpdate);
    p->ck_gen1 = qdev_init_clock_in(dev, "CK_GEN1", clkm_input_update, p, ClockUpdate);
    p->arm_ck = qdev_init_clock_out(dev, "ARM_CK");
    p->mpuper_ck = qdev_init_clock_out(dev, "MPUPER_CK");
    p->perclk = qdev_init_clock_out(dev, "PERCLK");
    p->mpuxor_ck = qdev_init_clock_out(dev, "MPUXOR_CK");
    p->mputim_ck = qdev_init_clock_out(dev, "MPUTIM_CK");
    p->mpuwd_ck = qdev_init_clock_out(dev, "MPUWD_CK");
    p->tc_ck = qdev_init_clock_out(dev, "TC_CK");
    p->lcd_ck = qdev_init_clock_out(dev, "LCD_CK");
    p->tipb_ck = qdev_init_clock_out(dev, "TIPB_CK");
    p->arm_gpio_ck = qdev_init_clock_out(dev, "ARM_GPIO_CK");
    p->dsp_ck = qdev_init_clock_out(dev, "DSP_CK");
    p->dspmmu_ck = qdev_init_clock_out(dev, "DSPMMU_CK");

    qdev_init_gpio_in_named(dev, clkm_handle_inth, "INTH", CLKM_INTERRUPTS);
    qdev_init_gpio_in_named(dev, clkm_handle_standby_wfi, "STANDBYWFI", 1);
    qdev_init_gpio_in_named(dev, clkm_handle_chip_nwakeup, "CHIP_nWAKEUP", 1);
    qdev_init_gpio_in_named(dev, clkm_handle_wdt_watchdog, "WDT_WATCHDOG", 1);
    qdev_init_gpio_in_named(dev, clkm_handle_wdt_reset, "WDT_RESET", 1);
    qdev_init_gpio_out_named(dev, p->arm_interrupts, "MPU", CLKM_INTERRUPTS);
    qdev_init_gpio_out_named(dev, &p->dpll_idle, "DPLL_IDLE", 1);
    qdev_init_gpio_out_named(dev, &p->chip_idle, "CHIP_IDLE", 1);
    qdev_init_gpio_out_named(dev, &p->wakeup_nreq, "WAKEUP_nREQ", 1);
    qdev_init_gpio_out_named(dev, &p->mpuper_nrst, "MPUPER_nRST", 1);
    p->idle_request_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, clkm_handle_idle_request, p);
}

static void clkm_realize(DeviceState *dev, Error **_errp) {
    TiClkm *p = TI_CLKM(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &ti_clkm_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
}

/* The interrupt, WFI, CHIP_nWAKEUP and watchdog inputs are levels driven by other modules; reset keeps them. */
static void clkm_reset_hold(Object *obj, ResetType _type) {
    TiClkm *p = TI_CLKM(obj);

    timer_del(p->idle_request_timer);
    /* SPRU678A section 2.2 gives the fully synchronous scheme after power-up; a warm reset is assumed to restore it. */
    p->arm_ckctl = CLKM_ARM_CKCTL_RESET;
    p->arm_idlect1 = CLKM_ARM_IDLECT1_RESET;
    p->arm_idlect2 = CLKM_ARM_IDLECT2_RESET;
    p->arm_ewupct = CLKM_ARM_EWUPCT_RESET;
    p->arm_rstct1 = 0;
    clkm_write_rstct2(p, 0);
    if (p->is_powered) {
        p->arm_sysst &= CLKM_ARM_SYSST_RESET_FLAGS;
    } else {
        p->arm_sysst = CLKM_ARM_SYSST_RESET;
        p->is_powered = true;
    }
    p->is_mpu_idle = false;
    clkm_update(p);
}

static const Property clkm_properties[] = {
    DEFINE_PROP_LINK("cpu", TiClkm, cpu, TYPE_CPU, CPUState *),
};

static void clkm_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_props(dc, clkm_properties);
    dc->realize = clkm_realize;
    RESETTABLE_CLASS(klass)->phases.hold = clkm_reset_hold;
}

static const TypeInfo clkm_types[] = {
    {
        .name = TYPE_TI_CLKM,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiClkm),
        .instance_init = clkm_init,
        .class_init = clkm_class_init,
    },
};

DEFINE_TYPES(clkm_types)
