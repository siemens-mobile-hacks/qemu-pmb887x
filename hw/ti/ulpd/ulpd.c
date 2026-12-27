/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "qemu/timer.h"
#include "hw/ti/tipb.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_TI_ULPD "ti-ulpd"
OBJECT_DECLARE_SIMPLE_TYPE(TiUlpd, TI_ULPD)

#define ULPD_REGS_COUNT ((ULPD_POWER_CTRL_REG / 4) + 1)
#define ULPD_UARTS 3
#define ULPD_OSC32K_HZ 32768
/* SPRU678A section 3.6: the APLL multiplies a 1-MHz reference, OSC1 / 12 or OSC1 / 13, by 48. */
#define ULPD_APLL_MULT 48
/* The DPLL lock time and the big-sleep wake-up synchronization are not documented; the values are assumptions. */
#define ULPD_DPLL_LOCK_CLKIN_CYCLES 1000
#define ULPD_SYNC_32K_CYCLES 2

#define ULPD_SOFT_OSC1_REQUESTS (ULPD_SOFT_REQ_REG_SOFT_COM_REQ | ULPD_SOFT_REQ_REG_SOFT_SDW_REQ | \
    ULPD_SOFT_REQ_REG_SOFT_USB_REQ)

/* SPRU678A sections 3.4 and 3.6: OSC1 runs in the awake and big-sleep modes and starts up after deep sleep. */
typedef enum UlpdState {
    ULPD_STATE_AWAKE,
    ULPD_STATE_BIG_SLEEP,
    ULPD_STATE_DEEP_SLEEP,
    ULPD_STATE_OSC1_SETUP,
} UlpdState;

struct TiUlpd {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    DebugChannel dbg;
    TiTipbPort tipb;
    qemu_irq irq;
    qemu_irq chip_nwakeup;
    Clock *clk32k;
    Clock *clkin;
    Clock *uart_mcko;
    Clock *uart_dpll_clk;
    Clock *mmc_dpll_clk;
    Clock *usb_dpll_clk;
    Clock *cam_mcko;
    QEMUTimer *state_timer;
    QEMUTimer *dpll_lock_timer;
    QEMUTimer *apll_lock_timer;
    uint32_t osc1_hz;

    UlpdState state;
    bool is_chip_idle;
    bool is_wakeup_requested;
    uint8_t uart_dpll_requests;
    bool is_mmc_dpll_requested;
    bool is_usb_dpll_requested;
    bool is_cam_dpll_requested;
    bool is_apll_locked;
    int64_t gauging_start_ns;
    uint16_t regs[ULPD_REGS_COUNT];
};

/*
 * SPRS197D Table 3-49; STATUS_REQ_REG is computed. SPRU678A Table 28 gives COUNTER_32_MSB 0x0000 against 0x0001
 * here. APLL_CTRL_REG is undefined after reset, but SPRU678A Table 40 resets SEL to the 12-MHz divider.
 */
static const uint16_t ulpd_reset_values[ULPD_REGS_COUNT] = {
    [ULPD_COUNTER_32_LSB / 4] = 0x0001,
    [ULPD_COUNTER_32_MSB / 4] = 0x0001,
    [ULPD_COUNTER_HIGH_FREQ_LSB / 4] = 0x0001,
    [ULPD_SETUP_ANALOG_CELL3_ULPD1_REG / 4] = 0x03FF,
    [ULPD_COUNTER_32_FIQ_REG / 4] = 0x0001,
    [ULPD_DPLL_CTRL_REG / 4] = 0x2211,
    [ULPD_LOCK_TIME_REGISTER / 4] = 0x0960,
    [ULPD_APLL_CTRL_REG / 4] = ULPD_APLL_CTRL_REG_SEL_DIV12,
    [ULPD_POWER_CTRL_REG / 4] = 0x0008,
};

static const char *const ulpd_state_names[] = {
    [ULPD_STATE_AWAKE] = "awake",
    [ULPD_STATE_BIG_SLEEP] = "big sleep",
    [ULPD_STATE_DEEP_SLEEP] = "deep sleep",
    [ULPD_STATE_OSC1_SETUP] = "OSC1 setup",
};

static int64_t ulpd_cycles_to_ns(uint64_t cycles, uint64_t hz) {
    return muldiv64(cycles, NANOSECONDS_PER_SECOND, hz);
}

static bool ulpd_is_osc1_running(TiUlpd *p) {
    return p->state == ULPD_STATE_AWAKE || p->state == ULPD_STATE_BIG_SLEEP;
}

/* SPRU678A Table 35: USB_REQ_EN passes the USB function request. */
static bool ulpd_is_usb_dpll_requested(TiUlpd *p) {
    return p->is_usb_dpll_requested && (p->regs[ULPD_SOFT_REQ_REG / 4] & ULPD_SOFT_REQ_REG_USB_REQ_EN);
}

/* SPRU678A Table 35: no software request for the 48-MHz DPLL is possible with PLL_ENABLE = 0. */
static bool ulpd_has_48m_request(TiUlpd *p) {
    bool is_soft_request = (p->regs[ULPD_SOFT_REQ_REG / 4] & ULPD_SOFT_REQ_REG_SOFT_DPLL_REQ) &&
        (p->regs[ULPD_DPLL_CTRL_REG / 4] & ULPD_DPLL_CTRL_REG_PLL_ENABLE);
    return p->uart_dpll_requests || p->is_mmc_dpll_requested || ulpd_is_usb_dpll_requested(p) ||
        p->is_cam_dpll_requested || is_soft_request;
}

/* SPRU678A section 3.6.5: the state machine cuts OSC1 only if no device requests its clock. */
static bool ulpd_has_osc1_request(TiUlpd *p) {
    return ulpd_has_48m_request(p) || (p->regs[ULPD_SOFT_REQ_REG / 4] & ULPD_SOFT_OSC1_REQUESTS);
}

/* The 48-MHz DPLL and APLL run while the chip is awake and in big sleep only on request. */
static bool ulpd_is_48m_running(TiUlpd *p) {
    if (p->state == ULPD_STATE_AWAKE)
        return true;
    return p->state == ULPD_STATE_BIG_SLEEP && ulpd_has_48m_request(p);
}

static bool ulpd_is_apll_selected(TiUlpd *p) {
    return p->regs[ULPD_APLL_CTRL_REG / 4] & ULPD_APLL_CTRL_REG_APLL_NDPLL_SWITCH;
}

/* SPRU678A Tables 37 and 40: the DPLL multiplies OSC1 like DPLL1; the APLL has no bypass output. */
static uint64_t ulpd_get_48m_hz(TiUlpd *p) {
    uint16_t dpll = p->regs[ULPD_DPLL_CTRL_REG / 4];

    if (!ulpd_is_48m_running(p))
        return 0;
    if (ulpd_is_apll_selected(p)) {
        bool is_div12 = p->regs[ULPD_APLL_CTRL_REG / 4] & ULPD_APLL_CTRL_REG_SEL;
        return p->is_apll_locked ? (uint64_t) p->osc1_hz / (is_div12 ? 12 : 13) * ULPD_APLL_MULT : 0;
    }
    if (!(dpll & ULPD_DPLL_CTRL_REG_LOCK))
        return p->osc1_hz >> ((dpll & ULPD_DPLL_CTRL_REG_BYPASS_DIV) >> ULPD_DPLL_CTRL_REG_BYPASS_DIV_SHIFT);

    uint32_t mult = (dpll & ULPD_DPLL_CTRL_REG_PLL_MULT) >> ULPD_DPLL_CTRL_REG_PLL_MULT_SHIFT;
    uint32_t div = ((dpll & ULPD_DPLL_CTRL_REG_PLL_DIV) >> ULPD_DPLL_CTRL_REG_PLL_DIV_SHIFT) + 1;
    return (uint64_t) p->osc1_hz * MAX(mult, 1) / div;
}

/* SPRU676 section 2.2: Uart_mcko gives 12 MHz, and 32 kHz in deep sleep when MODEM_32K_EN is set. */
static uint64_t ulpd_get_uart_mcko_hz(TiUlpd *p) {
    if (ulpd_is_osc1_running(p))
        return p->osc1_hz;
    return (p->regs[ULPD_CLOCK_CTRL_REG / 4] & ULPD_CLOCK_CTRL_REG_MODEM_32K_EN) ? ULPD_OSC32K_HZ : 0;
}

static void ulpd_set_clock(TiUlpd *p, Clock *clock, uint64_t hz) {
    if (clock_get_hz(clock) == hz)
        return;
    DEBUG_LOG(&p->dbg, "%s %"PRIu64" Hz\n", object_get_canonical_path_component(OBJECT(clock)), hz);
    clock_update_hz(clock, hz);
}

/* SPRU678A section 3.7: the 32-kHz oscillator is always on. */
static void ulpd_update_clocks(TiUlpd *p) {
    ulpd_set_clock(p, p->clk32k, ULPD_OSC32K_HZ);
    ulpd_set_clock(p, p->clkin, p->state == ULPD_STATE_AWAKE ? p->osc1_hz : 0);
    ulpd_set_clock(p, p->uart_mcko, ulpd_get_uart_mcko_hz(p));
    ulpd_set_clock(p, p->uart_dpll_clk, ulpd_get_48m_hz(p));
    ulpd_set_clock(p, p->mmc_dpll_clk, ulpd_get_48m_hz(p));
    ulpd_set_clock(p, p->usb_dpll_clk, ulpd_get_48m_hz(p));
    ulpd_set_clock(p, p->cam_mcko, ulpd_get_48m_hz(p));
}

/*
 * SPRU678A Table 37: a DPLL_CTRL_REG write switches the DPLL to bypass mode and, with PLL_ENABLE, starts the
 * lock sequence. A stopped DPLL locks again when it restarts.
 */
static void ulpd_start_dpll_lock(TiUlpd *p) {
    p->regs[ULPD_DPLL_CTRL_REG / 4] &= ~ULPD_DPLL_CTRL_REG_LOCK;
    timer_del(p->dpll_lock_timer);
    if (ulpd_is_48m_running(p) && (p->regs[ULPD_DPLL_CTRL_REG / 4] & ULPD_DPLL_CTRL_REG_PLL_ENABLE)) {
        int64_t lock_ns = ulpd_cycles_to_ns(ULPD_DPLL_LOCK_CLKIN_CYCLES, p->osc1_hz);
        timer_mod_ns(p->dpll_lock_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + lock_ns);
    }
}

static void ulpd_handle_dpll_lock(void *opaque) {
    TiUlpd *p = opaque;

    p->regs[ULPD_DPLL_CTRL_REG / 4] |= ULPD_DPLL_CTRL_REG_LOCK;
    ulpd_update_clocks(p);
}

/* SPRU678A Table 39: the APLL locks LOCK_TIME OSC1 periods after it starts. */
static void ulpd_start_apll_lock(TiUlpd *p) {
    p->is_apll_locked = false;
    timer_del(p->apll_lock_timer);
    if (ulpd_is_48m_running(p) && ulpd_is_apll_selected(p)) {
        int64_t lock_ns = ulpd_cycles_to_ns(p->regs[ULPD_LOCK_TIME_REGISTER / 4], p->osc1_hz);
        timer_mod_ns(p->apll_lock_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + lock_ns);
    }
}

static void ulpd_handle_apll_lock(void *opaque) {
    TiUlpd *p = opaque;

    p->is_apll_locked = true;
    ulpd_update_clocks(p);
}

static void ulpd_update_48m(TiUlpd *p, bool was_running) {
    if (ulpd_is_48m_running(p) != was_running) {
        ulpd_start_dpll_lock(p);
        ulpd_start_apll_lock(p);
    }
    ulpd_update_clocks(p);
}

static void ulpd_set_state(TiUlpd *p, UlpdState state) {
    bool was_48m_running = ulpd_is_48m_running(p);

    DEBUG_LOG(&p->dbg, "%s -> %s\n", ulpd_state_names[p->state], ulpd_state_names[state]);
    p->state = state;
    qemu_set_irq(p->chip_nwakeup, state != ULPD_STATE_AWAKE);
    ulpd_update_48m(p, was_48m_running);
}

/* SPRU678A sections 3.4, 3.6.5 and 3.6.7: CHIP_IDLE stops CLKIN, a wake-up request restarts it. */
static void ulpd_update_state(TiUlpd *p) {
    bool is_wakeup = p->is_wakeup_requested || !p->is_chip_idle;
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    switch (p->state) {
        case ULPD_STATE_AWAKE:
            if (!is_wakeup)
                ulpd_set_state(p, ulpd_has_osc1_request(p) ? ULPD_STATE_BIG_SLEEP : ULPD_STATE_DEEP_SLEEP);
            break;
        case ULPD_STATE_BIG_SLEEP:
            if (is_wakeup) {
                if (!timer_pending(p->state_timer))
                    timer_mod_ns(p->state_timer, now + ulpd_cycles_to_ns(ULPD_SYNC_32K_CYCLES, ULPD_OSC32K_HZ));
            } else if (!ulpd_has_osc1_request(p)) {
                ulpd_set_state(p, ULPD_STATE_DEEP_SLEEP);
            }
            break;
        case ULPD_STATE_DEEP_SLEEP:
            if (is_wakeup) {
                uint16_t setup_cycles = p->regs[ULPD_SETUP_ANALOG_CELL3_ULPD1_REG / 4];
                ulpd_set_state(p, ULPD_STATE_OSC1_SETUP);
                timer_mod_ns(p->state_timer, now + ulpd_cycles_to_ns(setup_cycles, ULPD_OSC32K_HZ));
            }
            break;
        case ULPD_STATE_OSC1_SETUP:
            break;
    }
}

static void ulpd_handle_state_timer(void *opaque) {
    ulpd_set_state(opaque, ULPD_STATE_AWAKE);
}

/* SPRU678A section 3.6.2: the counters count 32-kHz and OSC1 periods while gauging is enabled. */
static void ulpd_stop_gauging(TiUlpd *p) {
    int64_t elapsed_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) - p->gauging_start_ns;
    uint64_t count_32k = muldiv64(elapsed_ns, ULPD_OSC32K_HZ, NANOSECONDS_PER_SECOND);
    uint64_t count_hi_freq = muldiv64(elapsed_ns, p->osc1_hz, NANOSECONDS_PER_SECOND);
    uint16_t status = ULPD_IT_STATUS_REG_IT_GAUGING;

    if (count_32k > UINT32_MAX)
        status |= ULPD_IT_STATUS_REG_OVERFLOW_32;
    if (count_hi_freq > UINT32_MAX)
        status |= ULPD_IT_STATUS_REG_OVERFLOW_HI_FREQ;

    p->regs[ULPD_COUNTER_32_LSB / 4] = count_32k;
    p->regs[ULPD_COUNTER_32_MSB / 4] = count_32k >> 16;
    p->regs[ULPD_COUNTER_HIGH_FREQ_LSB / 4] = count_hi_freq;
    p->regs[ULPD_COUNTER_HIGH_FREQ_MSB / 4] = count_hi_freq >> 16;
    p->regs[ULPD_IT_STATUS_REG / 4] |= status;
    qemu_irq_raise(p->irq);
}

static void ulpd_write_gauging_ctrl(TiUlpd *p, uint16_t value) {
    uint16_t old = p->regs[ULPD_GAUGING_CTRL_REG / 4];

    p->regs[ULPD_GAUGING_CTRL_REG / 4] = value;
    if ((value & ~old) & ULPD_GAUGING_CTRL_REG_GAUGING_EN) {
        p->gauging_start_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    } else if ((old & ~value) & ULPD_GAUGING_CTRL_REG_GAUGING_EN) {
        ulpd_stop_gauging(p);
    }
}

/* SPRU678A section 3.6.2: reading the interrupt status clears the gauging interrupts. */
static uint16_t ulpd_read_it_status(TiUlpd *p) {
    uint16_t status = p->regs[ULPD_IT_STATUS_REG / 4];

    p->regs[ULPD_IT_STATUS_REG / 4] = 0;
    qemu_irq_lower(p->irq);
    return status;
}

/* SPRU678A Table 41: RST_HOST_OUT is active low after power-on reset and follows SW_NSHUTDOWN with SW_RST. */
static uint16_t ulpd_read_status_req(TiUlpd *p) {
    uint16_t power_ctrl = p->regs[ULPD_POWER_CTRL_REG / 4];
    bool is_modem_nshutdown = (power_ctrl & ULPD_POWER_CTRL_REG_SW_RST) &&
        (power_ctrl & ULPD_POWER_CTRL_REG_SW_NSHUTDOWN);
    uint16_t uart_requests = p->uart_dpll_requests << ULPD_STATUS_REQ_REG_UART1_DPLL_REQ_SHIFT;
    uint16_t status = ULPD_STATUS_REQ_REG_PERIPH_nREQ | uart_requests;

    if (p->is_mmc_dpll_requested)
        status |= ULPD_STATUS_REQ_REG_MMC_DPLL_REQ;
    if (ulpd_is_usb_dpll_requested(p))
        status |= ULPD_STATUS_REQ_REG_USB_DPLL_MCLK_REQ;
    if (p->is_cam_dpll_requested)
        status |= ULPD_STATUS_REQ_REG_CAM_DPLL_MCLK_REQ;
    if (is_modem_nshutdown)
        status |= ULPD_STATUS_REQ_REG_MODEM_NSHUTDOWN;
    if (!p->is_wakeup_requested)
        status |= ULPD_STATUS_REQ_REG_WAKEUP_nREQ;
    if (p->is_chip_idle)
        status |= ULPD_STATUS_REQ_REG_CHIP_IDLE;
    return status;
}

static uint64_t ulpd_io_read(void *opaque, hwaddr addr, unsigned _size) {
    TiUlpd *p = opaque;

    switch (addr) {
        case ULPD_COUNTER_32_LSB:
        case ULPD_COUNTER_32_MSB:
        case ULPD_COUNTER_HIGH_FREQ_LSB:
        case ULPD_COUNTER_HIGH_FREQ_MSB:
        case ULPD_GAUGING_CTRL_REG:
        case ULPD_SETUP_ANALOG_CELL3_ULPD1_REG:
        case ULPD_CLOCK_CTRL_REG:
        case ULPD_SOFT_REQ_REG:
        case ULPD_COUNTER_32_FIQ_REG:
        case ULPD_DPLL_CTRL_REG:
        case ULPD_LOCK_TIME_REGISTER:
        case ULPD_APLL_CTRL_REG:
        case ULPD_POWER_CTRL_REG:
            return p->regs[addr / 4];
        case ULPD_IT_STATUS_REG:
            return ulpd_read_it_status(p);
        case ULPD_STATUS_REQ_REG:
            return ulpd_read_status_req(p);
        default:
            return 0;
    }
}

static void ulpd_write_soft_req(TiUlpd *p, uint16_t value) {
    bool was_48m_running = ulpd_is_48m_running(p);

    p->regs[ULPD_SOFT_REQ_REG / 4] = value;
    ulpd_update_48m(p, was_48m_running);
    ulpd_update_state(p);
}

static void ulpd_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned _size) {
    TiUlpd *p = opaque;

    switch (addr) {
        case ULPD_SETUP_ANALOG_CELL3_ULPD1_REG:
        case ULPD_COUNTER_32_FIQ_REG:
        case ULPD_LOCK_TIME_REGISTER:
        case ULPD_POWER_CTRL_REG:
            p->regs[addr / 4] = value;
            break;
        case ULPD_GAUGING_CTRL_REG:
            ulpd_write_gauging_ctrl(p, value);
            break;
        case ULPD_CLOCK_CTRL_REG:
            p->regs[addr / 4] = value;
            ulpd_update_clocks(p);
            break;
        case ULPD_SOFT_REQ_REG:
            ulpd_write_soft_req(p, value);
            break;
        case ULPD_DPLL_CTRL_REG:
            p->regs[addr / 4] = (value & ~ULPD_DPLL_CTRL_REG_LOCK) | ULPD_DPLL_CTRL_REG_BREAKLN;
            ulpd_start_dpll_lock(p);
            ulpd_update_clocks(p);
            break;
        case ULPD_APLL_CTRL_REG:
            p->regs[addr / 4] = value;
            ulpd_start_apll_lock(p);
            ulpd_update_clocks(p);
            break;
        default:
            break;
    }
}

static const MemoryRegionOps ulpd_io_ops = {
    .read = ulpd_io_read,
    .write = ulpd_io_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 4,
    },
};

static void ulpd_handle_chip_idle(void *opaque, int _n, int level) {
    TiUlpd *p = opaque;

    p->is_chip_idle = level;
    ulpd_update_state(p);
}

static void ulpd_handle_wakeup_nreq(void *opaque, int _n, int level) {
    TiUlpd *p = opaque;

    p->is_wakeup_requested = !level;
    ulpd_update_state(p);
}

static void ulpd_handle_uart_dpll_req(void *opaque, int n, int level) {
    TiUlpd *p = opaque;
    bool was_48m_running = ulpd_is_48m_running(p);

    p->uart_dpll_requests = deposit32(p->uart_dpll_requests, n, 1, level);
    ulpd_update_48m(p, was_48m_running);
    ulpd_update_state(p);
}

static void ulpd_handle_mmc_dpll_req(void *opaque, int _n, int level) {
    TiUlpd *p = opaque;
    bool was_48m_running = ulpd_is_48m_running(p);

    p->is_mmc_dpll_requested = level;
    ulpd_update_48m(p, was_48m_running);
    ulpd_update_state(p);
}

static void ulpd_handle_usb_dpll_req(void *opaque, int _n, int level) {
    TiUlpd *p = opaque;
    bool was_48m_running = ulpd_is_48m_running(p);

    p->is_usb_dpll_requested = level;
    ulpd_update_48m(p, was_48m_running);
    ulpd_update_state(p);
}

static void ulpd_handle_cam_dpll_req(void *opaque, int _n, int level) {
    TiUlpd *p = opaque;
    bool was_48m_running = ulpd_is_48m_running(p);

    p->is_cam_dpll_requested = level;
    ulpd_update_48m(p, was_48m_running);
    ulpd_update_state(p);
}

static void ulpd_init(Object *obj) {
    TiUlpd *p = TI_ULPD(obj);
    DeviceState *dev = DEVICE(obj);

    memory_region_init_io(&p->mmio, obj, &ulpd_io_ops, p, TYPE_TI_ULPD, ULPD_IO_SIZE);
    ti_tipb_port_init(&p->tipb, &p->mmio, &p->dbg);
    ti_tipb_port_add_clock(&p->tipb, dev, "TIPB_CK");
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &p->mmio);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &p->irq);
    p->clk32k = qdev_init_clock_out(dev, "CLK32K");
    p->clkin = qdev_init_clock_out(dev, "CLKIN");
    p->uart_mcko = qdev_init_clock_out(dev, "UART_MCKO");
    p->uart_dpll_clk = qdev_init_clock_out(dev, "UART_DPLL_CLK");
    p->mmc_dpll_clk = qdev_init_clock_out(dev, "MMC_DPLL_CLK");
    p->usb_dpll_clk = qdev_init_clock_out(dev, "USB_DPLL_CLK");
    p->cam_mcko = qdev_init_clock_out(dev, "CAM_MCKO");
    qdev_init_gpio_in_named(dev, ulpd_handle_chip_idle, "CHIP_IDLE", 1);
    qdev_init_gpio_in_named(dev, ulpd_handle_wakeup_nreq, "WAKEUP_nREQ", 1);
    qdev_init_gpio_in_named(dev, ulpd_handle_uart_dpll_req, "UART_DPLL_REQ", ULPD_UARTS);
    qdev_init_gpio_in_named(dev, ulpd_handle_mmc_dpll_req, "MMC_DPLL_REQ", 1);
    qdev_init_gpio_in_named(dev, ulpd_handle_usb_dpll_req, "USB_DPLL_REQ", 1);
    qdev_init_gpio_in_named(dev, ulpd_handle_cam_dpll_req, "CAM_DPLL_REQ", 1);
    qdev_init_gpio_out_named(dev, &p->chip_nwakeup, "CHIP_nWAKEUP", 1);
    p->state_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, ulpd_handle_state_timer, p);
    p->dpll_lock_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, ulpd_handle_dpll_lock, p);
    p->apll_lock_timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, ulpd_handle_apll_lock, p);
}

static void ulpd_realize(DeviceState *dev, Error **_errp) {
    TiUlpd *p = TI_ULPD(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &ti_ulpd_debug_regs);
    debug_channel_attach_mr(&p->dbg, &p->mmio, 0);
    ti_tipb_port_realize(&p->tipb);
}

/* The CHIP_IDLE, WAKEUP_nREQ and request inputs are levels driven by other modules; reset keeps them. */
static void ulpd_reset_hold(Object *obj, ResetType _type) {
    TiUlpd *p = TI_ULPD(obj);

    timer_del(p->state_timer);
    timer_del(p->dpll_lock_timer);
    timer_del(p->apll_lock_timer);
    memcpy(p->regs, ulpd_reset_values, sizeof(p->regs));
    p->state = ULPD_STATE_AWAKE;
    p->is_apll_locked = false;
    p->gauging_start_ns = 0;
    qemu_irq_lower(p->irq);
    qemu_irq_lower(p->chip_nwakeup);
    ulpd_update_clocks(p);
}

static const Property ulpd_properties[] = {
    DEFINE_PROP_UINT32("osc1-hz", TiUlpd, osc1_hz, 12000000),
};

static void ulpd_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_props(dc, ulpd_properties);
    dc->realize = ulpd_realize;
    RESETTABLE_CLASS(klass)->phases.hold = ulpd_reset_hold;
}

static const TypeInfo ulpd_types[] = {
    {
        .name = TYPE_TI_ULPD,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(TiUlpd),
        .instance_init = ulpd_init,
        .class_init = ulpd_class_init,
    },
};

DEFINE_TYPES(ulpd_types)
