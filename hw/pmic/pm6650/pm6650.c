/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/analog/analog-wire.h"
#include "hw/audio/audio-router.h"
#include "hw/char/uart-bus.h"
#include "hw/core/irq.h"
#include "hw/core/pin-net.h"
#include "hw/core/qdev-clock.h"
#include "hw/core/qdev.h"
#include "hw/power/power-pin.h"
#include "qemu/cutils.h"
#include "qemu/timer.h"
#include "system/debug-channel.h"
#include "system/rtc.h"
#include "system/runstate.h"

#include "regs.h"

#define TYPE_PM6650 "pm6650"
OBJECT_DECLARE_SIMPLE_TYPE(Pm6650, PM6650)

#define PM6650_SBI_ADDRESS 0x38
#define PM6650_CHIP_REVISION 7
#define PM6650_IRQ_GROUPS 7
#define PM6650_RT_GROUPS 6
#define PM6650_MPP_COUNT 12
#define PM6650_AMUX_IN_COUNT 2
#define PM6650_MPPS_PER_IRQ_GROUP 8

/* The pairs of multipurpose pins that shift the levels of the RUIM card signals. */
#define PM6650_MPP_RUIM_M_CLK 8
#define PM6650_MPP_RUIM_CLK 9
#define PM6650_MPP_RUIM_M_IO 10
#define PM6650_MPP_RUIM_IO 11

#define PM6650_SMPS_TRIM_COUNT 4
#define PM6650_RTC_DATA_COUNT 4

#define PM6650_PS_HOLD_TIMEOUT_MS 200
#define PM6650_GPS_EPOCH_UNIX_SECONDS 315964800

#define PM6650_VREG_OHMS 0.1
#define PM6650_AMUX_OUT_OHMS 250.0
#define PM6650_AMUX_MIN_VOLTS 0.05
#define PM6650_AMUX_MAX_VOLTS 2.5
#define PM6650_SPEAKER_GAIN_MIN_MB (-1600)
#define PM6650_SPEAKER_GAIN_STEP_MB 400
#define PM6650_VREF_VOLTS 1.25
#define PM6650_DIE_TEMP_25C_VOLTS 1.491

#define PM6650_FRAME_BITS 8
#define PM6650_FRAME_FAST_MODE BIT(6)
#define PM6650_FRAME_READ BIT(7)

typedef enum Pm6650FramePhase Pm6650FramePhase;
typedef enum Pm6650MppDrive Pm6650MppDrive;
typedef struct Pm6650Frame Pm6650Frame;
typedef struct Pm6650Mpp Pm6650Mpp;

enum Pm6650FramePhase {
    FRAME_START,
    FRAME_ADDRESS,
    FRAME_REG,
    FRAME_DATA,
    FRAME_IGNORED,
};

/* The values of MPP.CTRL for a digital output. */
enum Pm6650MppDrive {
    MPP_DRIVE_LOW,
    MPP_DRIVE_HIGH,
    MPP_DRIVE_PAIRED_INPUT,
    MPP_DRIVE_INVERTED_PAIRED_INPUT,
};

struct Pm6650Frame {
    Pm6650FramePhase phase;
    int bits_count;
    uint8_t shift;
    uint8_t reg;
    bool is_read;
};

struct Pm6650Mpp {
    Pm6650 *chip;
    qemu_irq out;
    uint8_t ctrl;
    bool level;
};

struct Pm6650 {
    DeviceState parent_obj;
    DebugChannel dbg;

    AnalogPort vcoin;
    AnalogPort vbat;
    AnalogPort vchg;
    AnalogPort amux_out;
    PowerOutput vreg_msmp_out;
    PowerOutput vreg_msma_out;
    PowerOutput vreg_msme_out;
    PowerOutput vreg_ruim_out;
    PowerOutput vreg_rftx_out;
    PowerOutput vreg_synt_out;
    UARTPort ruim_host_port;
    UARTBus ruim_card_bus;
    Clock *ruim_m_clk;
    Clock *ruim_clk;
    qemu_irq sbdt_out;
    qemu_irq msm_int_n;
    QEMUTimer key_timer;
    QEMUTimer ps_hold_timer;
    QEMUTimer rtc_alarm_timer;

    bool sbck;
    bool sbst;
    bool sbdt;
    bool ps_hold;
    bool is_key_down;
    uint8_t power_on_cause;
    Pm6650Frame frame;

    uint8_t smps_mode;
    uint8_t vreg_pa;
    uint8_t vreg_msme;
    uint8_t vreg_msmc;
    uint8_t vreg_5v;
    uint8_t vreg_msmp;
    uint8_t vreg_msma_ctrl;
    uint8_t vreg_wlan;
    uint8_t vreg_rfrx2;
    uint8_t vreg_rfrx1;
    uint8_t vreg_rftx;
    uint8_t vreg_synt;
    uint8_t vreg_tcxo;
    uint8_t vreg_usb;
    uint8_t vreg_mmc;
    uint8_t vreg_ruim;
    uint8_t vreg_enable_1;
    uint8_t vreg_enable_2;
    uint8_t vreg_enable_3;
    uint8_t unk1b;
    uint8_t power_key;
    uint8_t amux;
    uint8_t charger;
    uint8_t charger_limit;
    uint8_t usb_charger_limit;
    uint8_t charger_voltage;
    uint8_t pulse_charger;
    uint8_t battery_alarm;
    uint8_t battery_alarm_ctrl;
    uint8_t rtc_ctrl;
    uint8_t rtc_data[PM6650_RTC_DATA_COUNT];
    uint8_t rtc_adjust;
    uint32_t rtc_time;
    uint32_t rtc_alarm;
    int64_t rtc_time_ns;
    uint8_t smpl;
    uint8_t tcxo_warmup;
    uint8_t tcxo_ctrl;
    uint8_t smps_clock;
    uint8_t coin_charger;
    uint8_t irq_status[PM6650_IRQ_GROUPS];
    uint8_t irq_mask[PM6650_IRQ_GROUPS];
    uint8_t irq_rt[PM6650_RT_GROUPS];
    uint8_t lcd_kpd_drv;
    uint8_t flash_drv;
    uint8_t vib_drv;
    uint8_t speaker;
    AudioLineBus *speaker_output;
    AudioRouter speaker_router;
    AudioRouterInput speaker_input;
    uint8_t usb_xcvr;
    uint8_t usb_otg;
    uint8_t usb_carkit;
    Pm6650Mpp mpp[PM6650_MPP_COUNT];
    uint8_t smps_trim[PM6650_SMPS_TRIM_COUNT];
    uint8_t charger_cmd;
    uint8_t unk76;
    uint8_t unk79;
    uint8_t power_on_cmd;
    uint8_t cable_pwr_on;
    uint8_t cable_pwr_on_unlock;
};

static void pm6650_update_speaker(Pm6650 *p) {
    bool is_on = (p->speaker & PM6650_SPEAKER_EN) && (p->speaker & PM6650_SPEAKER_UNMUTE);
    int gain_code = (p->speaker & PM6650_SPEAKER_GAIN) >> PM6650_SPEAKER_GAIN_SHIFT;
    int gain_mb = PM6650_SPEAKER_GAIN_MIN_MB + PM6650_SPEAKER_GAIN_STEP_MB * gain_code;

    audio_router_set_route(&p->speaker_router, 0, 0, is_on, gain_mb);
    audio_router_update(&p->speaker_router);
}

static uint8_t pm6650_get_irq_summary(Pm6650 *p) {
    uint8_t summary = 0;

    for (int i = 0; i < PM6650_IRQ_GROUPS; i++) {
        if (p->irq_status[i] & ~p->irq_mask[i])
            summary |= PM6650_IRQ_SUMMARY_STATUS_1 << i;
    }
    return summary;
}

static void pm6650_update_irq(Pm6650 *p) {
    qemu_set_irq(p->msm_int_n, pm6650_get_irq_summary(p) == 0);
}

static void pm6650_latch_irq(Pm6650 *p, uint8_t reg, uint8_t mask) {
    p->irq_status[reg - PM6650_IRQ_STATUS_1] |= mask;
    pm6650_update_irq(p);
}

static bool pm6650_update_key_state(Pm6650 *p) {
    uint8_t *state = &p->irq_rt[PM6650_IRQ_RT_3 - PM6650_IRQ_RT_1];
    uint8_t previous = *state;

    *state &= ~(PM6650_IRQ_RT_3_KPD_PWR_KEY_ON | PM6650_IRQ_RT_3_KPD_PWR_KEY_OFF);
    *state |= p->is_key_down ? PM6650_IRQ_RT_3_KPD_PWR_KEY_ON : PM6650_IRQ_RT_3_KPD_PWR_KEY_OFF;
    return *state != previous;
}

static void pm6650_handle_key_timer(void *opaque) {
    Pm6650 *p = opaque;

    if (pm6650_update_key_state(p)) {
        pm6650_latch_irq(p, PM6650_IRQ_STATUS_3,
            p->is_key_down ? PM6650_IRQ_STATUS_3_KPD_PWR_KEY_ON : PM6650_IRQ_STATUS_3_KPD_PWR_KEY_OFF);
    }
}

static void pm6650_handle_kpdpwr_n(void *opaque, int _n, int level) {
    Pm6650 *p = opaque;
    uint32_t debounce = (p->power_key & PM6650_POWER_KEY_DEBOUNCE) >> PM6650_POWER_KEY_DEBOUNCE_SHIFT;
    int64_t debounce_ms = debounce ? 1 << (debounce - 1) : 0;

    p->is_key_down = !level;
    timer_mod(&p->key_timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + debounce_ms * SCALE_MS);
}

/* Without a cause to start again the chip stays off. */
static uint8_t pm6650_get_restart_cause(Pm6650 *p) {
    if (p->power_key & PM6650_POWER_KEY_WDOG_RESET_EN)
        return PM6650_IRQ_RT_2_WDOG_TOUT;
    return p->smpl & PM6650_SMPL_EN ? PM6650_IRQ_RT_2_SMPL : 0;
}

static void pm6650_power_off(Pm6650 *p) {
    timer_del(&p->ps_hold_timer);
    DEBUG_LOG(&p->dbg, "PS_HOLD is low: power off\n");
    qemu_system_shutdown_request(SHUTDOWN_CAUSE_GUEST_SHUTDOWN);
}

static void pm6650_handle_ps_hold(void *opaque, int _n, int level) {
    Pm6650 *p = opaque;
    bool was_held = p->ps_hold;

    p->ps_hold = level;
    /* The reset releases the line too, pm6650_reset_enter() has handled that. */
    if (device_is_in_reset(DEVICE(p)))
        return;
    if (level) {
        timer_del(&p->ps_hold_timer);
        return;
    }
    if (!was_held)
        return;

    uint8_t cause = pm6650_get_restart_cause(p);
    if (!cause) {
        pm6650_power_off(p);
        return;
    }
    DEBUG_LOG(&p->dbg, "PS_HOLD is low: restart\n");
    p->power_on_cause = cause;
    qemu_system_reset_request(SHUTDOWN_CAUSE_GUEST_RESET);
}

static void pm6650_handle_ps_hold_timer(void *opaque) {
    pm6650_power_off(opaque);
}

static bool pm6650_is_mpp_input(Pm6650 *p, int id) {
    uint8_t type = p->mpp[id].ctrl & PM6650_MPP_TYPE;

    return type == PM6650_MPP_TYPE_DIGITAL_INPUT || type == PM6650_MPP_TYPE_BIDIRECTIONAL;
}

static bool pm6650_get_mpp_input(Pm6650 *p, int id) {
    return pm6650_is_mpp_input(p, id) && p->mpp[id].level;
}

static int pm6650_get_mpp_output(Pm6650 *p, int id) {
    uint8_t ctrl = p->mpp[id].ctrl;

    if ((ctrl & PM6650_MPP_TYPE) == PM6650_MPP_TYPE_BIDIRECTIONAL)
        return PIN_NET_WEAK_HIGH;
    if ((ctrl & PM6650_MPP_TYPE) != PM6650_MPP_TYPE_DIGITAL_OUTPUT)
        return PIN_NET_RELEASED;

    switch (ctrl & PM6650_MPP_CTRL) {
        case MPP_DRIVE_LOW:
            return PIN_NET_LOW;
        case MPP_DRIVE_HIGH:
            return PIN_NET_HIGH;
        case MPP_DRIVE_PAIRED_INPUT:
            return pm6650_get_mpp_input(p, id ^ 1) ? PIN_NET_HIGH : PIN_NET_LOW;
        case MPP_DRIVE_INVERTED_PAIRED_INPUT:
        default:
            return pm6650_get_mpp_input(p, id ^ 1) ? PIN_NET_LOW : PIN_NET_HIGH;
    }
}

static void pm6650_update_ruim_clock(void *opaque, ClockEvent _event) {
    Pm6650 *p = opaque;
    uint8_t ctrl = p->mpp[PM6650_MPP_RUIM_CLK].ctrl;
    uint8_t drive = ctrl & PM6650_MPP_CTRL;
    bool is_output = (ctrl & PM6650_MPP_TYPE) == PM6650_MPP_TYPE_DIGITAL_OUTPUT;
    bool is_following = drive == MPP_DRIVE_PAIRED_INPUT || drive == MPP_DRIVE_INVERTED_PAIRED_INPUT;
    bool is_shifted = is_output && is_following && pm6650_is_mpp_input(p, PM6650_MPP_RUIM_M_CLK);

    clock_update(p->ruim_clk, is_shifted ? clock_get(p->ruim_m_clk) : 0);
}

static bool pm6650_is_ruim_io_shifted(Pm6650 *p) {
    return (p->mpp[PM6650_MPP_RUIM_M_IO].ctrl & PM6650_MPP_TYPE) == PM6650_MPP_TYPE_BIDIRECTIONAL &&
        (p->mpp[PM6650_MPP_RUIM_IO].ctrl & PM6650_MPP_TYPE) == PM6650_MPP_TYPE_BIDIRECTIONAL;
}

static void pm6650_receive_from_host(UARTPort *port, uint8_t byte, uint32_t baud, int64_t frame_end_ns) {
    Pm6650 *p = container_of(port, Pm6650, ruim_host_port);

    if (pm6650_is_ruim_io_shifted(p))
        uart_bus_send(&p->ruim_card_bus, byte, baud, frame_end_ns);
}

static const UARTPortOps pm6650_ruim_host_ops = {
    .receive = pm6650_receive_from_host,
};

static void pm6650_receive_from_card(DeviceState *dev, uint8_t byte, uint32_t baud, int64_t frame_end_ns) {
    Pm6650 *p = PM6650(dev);

    if (pm6650_is_ruim_io_shifted(p))
        uart_port_send(&p->ruim_host_port, byte, baud, frame_end_ns);
}

static bool pm6650_update_mpp(Pm6650 *p, int id) {
    uint8_t *state = &p->irq_rt[PM6650_IRQ_RT_4 - PM6650_IRQ_RT_1 + id / PM6650_MPPS_PER_IRQ_GROUP];
    uint8_t previous = *state;

    *state = deposit32(*state, id % PM6650_MPPS_PER_IRQ_GROUP, 1, pm6650_get_mpp_input(p, id));
    qemu_set_irq(p->mpp[id].out, pm6650_get_mpp_output(p, id));
    qemu_set_irq(p->mpp[id ^ 1].out, pm6650_get_mpp_output(p, id ^ 1));
    return *state != previous;
}

static void pm6650_handle_mpp(void *opaque, int _n, int level) {
    Pm6650Mpp *mpp = opaque;
    Pm6650 *p = mpp->chip;
    int id = mpp - p->mpp;

    mpp->level = level;
    if (pm6650_update_mpp(p, id)) {
        pm6650_latch_irq(p, PM6650_IRQ_STATUS_4 + id / PM6650_MPPS_PER_IRQ_GROUP,
            BIT(id % PM6650_MPPS_PER_IRQ_GROUP));
    }
}

static AnalogLoad pm6650_get_no_load(AnalogPort *_port) {
    return (AnalogLoad) { };
}

static double pm6650_get_port_volts(const AnalogPort *port) {
    AnalogLoad load = analog_port_get_far_load(port);

    return load.conductance > 0 ? load.current / load.conductance : 0;
}

static double pm6650_get_amux_input_volts(Pm6650 *p) {
    switch (p->amux & PM6650_AMUX_INPUT) {
        case PM6650_AMUX_INPUT_VCOIN:
            return pm6650_get_port_volts(&p->vcoin) * 2 / 3;
        case PM6650_AMUX_INPUT_VBAT:
        case PM6650_AMUX_INPUT_VDD:
            return pm6650_get_port_volts(&p->vbat) / 2;
        case PM6650_AMUX_INPUT_VCHG:
            return pm6650_get_port_volts(&p->vchg) / 8;
        case PM6650_AMUX_INPUT_DIE_TEMP:
            return PM6650_DIE_TEMP_25C_VOLTS;
        case PM6650_AMUX_INPUT_VREF_HALF:
            return PM6650_VREF_VOLTS / 2;
        case PM6650_AMUX_INPUT_VREF:
            return PM6650_VREF_VOLTS;
        default:
            DEBUG_UNIMP(&p->dbg, "multiplexer input %02X\n", p->amux);
            return 0;
    }
}

static double pm6650_get_amux_volts(Pm6650 *p) {
    static const struct {
        double offset;
        double gain;
    } scales[] = {
        { 0, 1 }, { 0, 1.25 }, { 0, 1.667 }, { 0, 2.5 }, { 0, 5 },
        { 0.5, 1.25 }, { 0.5, 1.667 }, { 0.5, 2.5 }, { 0.5, 5 },
        { 1, 1.667 }, { 1, 2.5 }, { 1, 5 },
        { 1.5, 2.5 }, { 1.5, 5 },
        { 2, 5 },
        { 0, 1 },
    };
    int scale = (p->amux & PM6650_AMUX_SCALE) >> PM6650_AMUX_SCALE_SHIFT;
    double volts = (pm6650_get_amux_input_volts(p) - scales[scale].offset) * scales[scale].gain;

    return CLAMP(volts, PM6650_AMUX_MIN_VOLTS, PM6650_AMUX_MAX_VOLTS);
}

static AnalogLoad pm6650_get_amux_out_load(AnalogPort *port) {
    Pm6650 *p = container_of(port, Pm6650, amux_out);

    if ((p->amux & PM6650_AMUX_INPUT) == PM6650_AMUX_INPUT_OFF)
        return (AnalogLoad) { };
    return (AnalogLoad) {
        .conductance = 1 / PM6650_AMUX_OUT_OHMS,
        .current = pm6650_get_amux_volts(p) / PM6650_AMUX_OUT_OHMS,
    };
}

static uint32_t pm6650_get_buck_mv(uint8_t control) {
    uint32_t code = control & PM6650_VREG_MSME_VOLTAGE;

    return control & PM6650_VREG_MSME_FINE ? 750 + (code * 25) : 1500 + (code * 50);
}

static uint32_t pm6650_get_linear_mv(uint8_t control) {
    return 1500 + ((control & PM6650_VREG_MSMP_VOLTAGE) * 50);
}

/* The regulators MSMP and MSMA are always on. */
static void pm6650_update_vregs(Pm6650 *p) {
    bool is_msme_on = p->vreg_enable_1 & PM6650_VREG_ENABLE_1_MSME;
    bool is_ruim_on = p->vreg_enable_2 & PM6650_VREG_ENABLE_2_RUIM;
    bool is_rftx_on = p->vreg_enable_3 & PM6650_VREG_ENABLE_3_RFTX;
    bool is_synt_on = p->vreg_enable_3 & PM6650_VREG_ENABLE_3_SYNT;

    power_output_set(&p->vreg_msmp_out, pm6650_get_linear_mv(p->vreg_msmp));
    power_output_set(&p->vreg_msma_out, pm6650_get_linear_mv(p->vreg_msma_ctrl));
    power_output_set(&p->vreg_msme_out, is_msme_on ? pm6650_get_buck_mv(p->vreg_msme) : 0);
    power_output_set(&p->vreg_ruim_out, is_ruim_on ? pm6650_get_linear_mv(p->vreg_ruim) : 0);
    power_output_set(&p->vreg_rftx_out, is_rftx_on ? pm6650_get_linear_mv(p->vreg_rftx) : 0);
    power_output_set(&p->vreg_synt_out, is_synt_on ? pm6650_get_linear_mv(p->vreg_synt) : 0);
}

static uint32_t pm6650_get_rtc_time(Pm6650 *p) {
    if (!(p->rtc_ctrl & PM6650_RTC_CTRL_EN))
        return p->rtc_time;
    return p->rtc_time + (qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) - p->rtc_time_ns) / NANOSECONDS_PER_SECOND;
}

/* The alarm is an exact match, one in the past waits until the counter wraps. */
static void pm6650_schedule_rtc_alarm(Pm6650 *p) {
    uint32_t time = pm6650_get_rtc_time(p);
    uint32_t seconds_left = p->rtc_alarm - time;
    int64_t seconds_elapsed = time - p->rtc_time;

    if ((p->rtc_ctrl & PM6650_RTC_CTRL_EN) && seconds_left) {
        timer_mod(&p->rtc_alarm_timer,
            p->rtc_time_ns + (seconds_elapsed + seconds_left) * NANOSECONDS_PER_SECOND);
    } else {
        timer_del(&p->rtc_alarm_timer);
    }
}

static void pm6650_set_rtc_time(Pm6650 *p, uint32_t time) {
    p->rtc_time = time;
    p->rtc_time_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
}

/* The firmware counts the seconds from the start of the GPS time, 6 January 1980. */
static void pm6650_start_rtc_at_host_time(Pm6650 *p) {
    struct tm now;

    qemu_get_timedate(&now, 0);
    pm6650_set_rtc_time(p, mktimegm(&now) - PM6650_GPS_EPOCH_UNIX_SECONDS);
    p->rtc_ctrl = PM6650_RTC_CTRL_EN;
}

static void pm6650_handle_rtc_alarm_timer(void *opaque) {
    Pm6650 *p = opaque;

    p->rtc_ctrl |= PM6650_RTC_CTRL_ALARM_STATUS;
    p->irq_rt[PM6650_IRQ_RT_2 - PM6650_IRQ_RT_1] |= PM6650_IRQ_RT_2_RTC_ALRM;
    pm6650_latch_irq(p, PM6650_IRQ_STATUS_2, PM6650_IRQ_STATUS_2_RTC_ALRM);
}

static void pm6650_write_rtc_ctrl(Pm6650 *p, uint8_t value) {
    if ((p->rtc_ctrl ^ value) & PM6650_RTC_CTRL_EN)
        pm6650_set_rtc_time(p, pm6650_get_rtc_time(p));
    if (value & PM6650_RTC_CTRL_ALARM_STATUS) {
        p->rtc_ctrl &= ~PM6650_RTC_CTRL_ALARM_STATUS;
        p->irq_rt[PM6650_IRQ_RT_2 - PM6650_IRQ_RT_1] &= ~PM6650_IRQ_RT_2_RTC_ALRM;
    }
    p->rtc_ctrl = (value & ~PM6650_RTC_CTRL_ALARM_STATUS) | (p->rtc_ctrl & PM6650_RTC_CTRL_ALARM_STATUS);

    switch (value & PM6650_RTC_CTRL_COMMAND) {
        case PM6650_RTC_CTRL_COMMAND_WRITE_TIME:
            pm6650_set_rtc_time(p, ldl_be_p(p->rtc_data));
            break;
        case PM6650_RTC_CTRL_COMMAND_WRITE_ALARM:
            p->rtc_alarm = ldl_be_p(p->rtc_data);
            break;
        case PM6650_RTC_CTRL_COMMAND_READ_TIME:
            stl_be_p(p->rtc_data, pm6650_get_rtc_time(p));
            break;
        case PM6650_RTC_CTRL_COMMAND_READ_ALARM:
            stl_be_p(p->rtc_data, p->rtc_alarm);
            break;
    }
    pm6650_schedule_rtc_alarm(p);
}

static uint8_t *pm6650_find_reg(Pm6650 *p, uint8_t reg) {
    switch (reg) {
        case PM6650_SMPS_MODE:
            return &p->smps_mode;
        case PM6650_VREG_PA:
            return &p->vreg_pa;
        case PM6650_VREG_MSME:
            return &p->vreg_msme;
        case PM6650_VREG_MSMC:
            return &p->vreg_msmc;
        case PM6650_VREG_5V:
            return &p->vreg_5v;
        case PM6650_VREG_MSMP:
            return &p->vreg_msmp;
        case PM6650_VREG_MSMA:
            return &p->vreg_msma_ctrl;
        case PM6650_VREG_WLAN:
            return &p->vreg_wlan;
        case PM6650_VREG_RFRX2:
            return &p->vreg_rfrx2;
        case PM6650_VREG_RFRX1:
            return &p->vreg_rfrx1;
        case PM6650_VREG_RFTX:
            return &p->vreg_rftx;
        case PM6650_VREG_SYNT:
            return &p->vreg_synt;
        case PM6650_VREG_TCXO:
            return &p->vreg_tcxo;
        case PM6650_VREG_USB:
            return &p->vreg_usb;
        case PM6650_VREG_MMC:
            return &p->vreg_mmc;
        case PM6650_VREG_RUIM:
            return &p->vreg_ruim;
        case PM6650_VREG_ENABLE_1:
            return &p->vreg_enable_1;
        case PM6650_VREG_ENABLE_2:
            return &p->vreg_enable_2;
        case PM6650_VREG_ENABLE_3:
            return &p->vreg_enable_3;
        case PM6650_UNK1B:
            return &p->unk1b;
        case PM6650_POWER_KEY:
            return &p->power_key;
        case PM6650_AMUX:
            return &p->amux;
        case PM6650_CHARGER:
            return &p->charger;
        case PM6650_CHARGER_LIMIT:
            return &p->charger_limit;
        case PM6650_USB_CHARGER_LIMIT:
            return &p->usb_charger_limit;
        case PM6650_CHARGER_VOLTAGE:
            return &p->charger_voltage;
        case PM6650_PULSE_CHARGER:
            return &p->pulse_charger;
        case PM6650_BATTERY_ALARM:
            return &p->battery_alarm;
        case PM6650_BATTERY_ALARM_CTRL:
            return &p->battery_alarm_ctrl;
        case PM6650_RTC_CTRL:
            return &p->rtc_ctrl;
        case PM6650_RTC_DATA(0) ... PM6650_RTC_DATA(3):
            return &p->rtc_data[reg - PM6650_RTC_DATA(0)];
        case PM6650_RTC_ADJUST:
            return &p->rtc_adjust;
        case PM6650_SMPL:
            return &p->smpl;
        case PM6650_TCXO_WARMUP:
            return &p->tcxo_warmup;
        case PM6650_TCXO_CTRL:
            return &p->tcxo_ctrl;
        case PM6650_SMPS_CLOCK:
            return &p->smps_clock;
        case PM6650_COIN_CHARGER:
            return &p->coin_charger;
        case PM6650_IRQ_STATUS_1 ... PM6650_IRQ_STATUS_7:
            return &p->irq_status[reg - PM6650_IRQ_STATUS_1];
        case PM6650_IRQ_MASK_1 ... PM6650_IRQ_MASK_7:
            return &p->irq_mask[reg - PM6650_IRQ_MASK_1];
        case PM6650_IRQ_RT_1 ... PM6650_IRQ_RT_6:
            return &p->irq_rt[reg - PM6650_IRQ_RT_1];
        case PM6650_LCD_KPD_DRV:
            return &p->lcd_kpd_drv;
        case PM6650_FLASH_DRV:
            return &p->flash_drv;
        case PM6650_VIB_DRV:
            return &p->vib_drv;
        case PM6650_SPEAKER:
            return &p->speaker;
        case PM6650_USB_XCVR:
            return &p->usb_xcvr;
        case PM6650_USB_OTG:
            return &p->usb_otg;
        case PM6650_USB_CARKIT:
            return &p->usb_carkit;
        case PM6650_MPP(0) ... PM6650_MPP(11):
            return &p->mpp[reg - PM6650_MPP(0)].ctrl;
        case PM6650_SMPS_TRIM(0) ... PM6650_SMPS_TRIM(3):
            return &p->smps_trim[reg - PM6650_SMPS_TRIM(0)];
        case PM6650_CHARGER_CMD:
            return &p->charger_cmd;
        case PM6650_UNK76:
            return &p->unk76;
        case PM6650_UNK79:
            return &p->unk79;
        case PM6650_POWER_ON_CMD:
            return &p->power_on_cmd;
        case PM6650_CABLE_PWR_ON:
            return &p->cable_pwr_on;
        case PM6650_CABLE_PWR_ON_UNLOCK:
            return &p->cable_pwr_on_unlock;
        default:
            return NULL;
    }
}

/* These registers keep their values while the phone is off. */
static void pm6650_reset_backed_registers(Pm6650 *p) {
    p->rtc_ctrl = 0;
    memset(p->rtc_data, 0, sizeof(p->rtc_data));
    p->rtc_adjust = 0;
    p->rtc_time = 0;
    p->rtc_alarm = 0;
    timer_del(&p->rtc_alarm_timer);
    p->smpl = 0;
    p->cable_pwr_on = 0;
}

static void pm6650_reset_registers(Pm6650 *p) {
    p->smps_mode = 0;
    p->vreg_pa = 0x06;
    p->vreg_msme = 0x06;
    p->vreg_msmc = 0x39;
    p->vreg_5v = 0x14;
    p->vreg_msmp = 0x16;
    p->vreg_msma_ctrl = 0x16;
    p->vreg_wlan = 0x1B;
    p->vreg_rfrx2 = 0x1B;
    p->vreg_rfrx1 = 0x1B;
    p->vreg_rftx = 0x1B;
    p->vreg_synt = 0x1B;
    p->vreg_tcxo = 0x1B;
    p->vreg_usb = 0x03;
    p->vreg_mmc = 0x1B;
    p->vreg_ruim = 0x1B;
    p->vreg_enable_1 = PM6650_VREG_ENABLE_1_MSME | PM6650_VREG_ENABLE_1_MSMC;
    p->vreg_enable_2 = 0;
    p->vreg_enable_3 = PM6650_VREG_ENABLE_3_TCXO;
    p->unk1b = 0;
    p->power_key = 0;
    p->amux = PM6650_AMUX_INPUT_OFF | PM6650_AMUX_SCALE_BYPASS;
    p->charger = PM6650_CHARGER_VCP_EN;
    p->charger_limit = 0x09;
    p->usb_charger_limit = 0x04;
    p->charger_voltage = 0;
    p->pulse_charger = 0;
    p->battery_alarm = 0xC4;
    p->battery_alarm_ctrl = 0x60;
    p->tcxo_warmup = 0xA4;
    p->tcxo_ctrl = 0;
    p->smps_clock = 0x05;
    p->coin_charger = 0;
    memset(p->irq_status, 0, sizeof(p->irq_status));
    memset(p->irq_mask, 0xFF, sizeof(p->irq_mask));
    p->lcd_kpd_drv = 0;
    p->flash_drv = 0;
    p->vib_drv = 0;
    p->speaker = 0;
    pm6650_update_speaker(p);
    p->usb_xcvr = 0x0C;
    p->usb_otg = 0x30;
    p->usb_carkit = 0x08;
    memset(p->smps_trim, 0, sizeof(p->smps_trim));
    p->charger_cmd = 0;
    p->unk76 = 0;
    p->unk79 = 0;
    p->power_on_cmd = 0;
    p->cable_pwr_on_unlock = 0;

    pm6650_update_vregs(p);
    pm6650_update_irq(p);
    for (int i = 0; i < PM6650_MPP_COUNT; i++)
        p->mpp[i].ctrl = i < PM6650_AMUX_IN_COUNT ? PM6650_MPP_TYPE_ANALOG_INPUT : PM6650_MPP_TYPE_DIGITAL_INPUT;
    for (int i = 0; i < PM6650_MPP_COUNT; i++)
        pm6650_update_mpp(p, i);
    pm6650_update_ruim_clock(p, ClockUpdate);
}

static uint8_t pm6650_read(Pm6650 *p, uint8_t reg) {
    uint8_t *storage = pm6650_find_reg(p, reg);

    switch (reg) {
        case PM6650_ID:
            return PM6650_SBI_ADDRESS;
        case PM6650_REVISION:
            return PM6650_CHIP_REVISION;
        case PM6650_IRQ_SUMMARY:
            return pm6650_get_irq_summary(p);
    }
    if (!storage) {
        DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02X\n", reg);
        return 0;
    }
    return *storage;
}

static void pm6650_write(Pm6650 *p, uint8_t reg, uint8_t value) {
    uint8_t *storage = pm6650_find_reg(p, reg);

    switch (reg) {
        case PM6650_RESET:
            if (value == 0) {
                pm6650_reset_backed_registers(p);
                pm6650_reset_registers(p);
            }
            return;
        case PM6650_RTC_CTRL:
            pm6650_write_rtc_ctrl(p, value);
            return;
        case PM6650_IRQ_STATUS_1 ... PM6650_IRQ_STATUS_7:
            *storage &= ~value;
            pm6650_update_irq(p);
            return;
        case PM6650_IRQ_RT_1 ... PM6650_IRQ_RT_6:
            return;
    }
    if (!storage) {
        DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02X = %02X\n", reg, value);
        return;
    }
    *storage = value;

    switch (reg) {
        case PM6650_VREG_MSME:
        case PM6650_VREG_MSMP:
        case PM6650_VREG_MSMA:
        case PM6650_VREG_RFTX:
        case PM6650_VREG_SYNT:
        case PM6650_VREG_RUIM:
        case PM6650_VREG_ENABLE_1:
        case PM6650_VREG_ENABLE_2:
        case PM6650_VREG_ENABLE_3:
            pm6650_update_vregs(p);
            break;
        case PM6650_IRQ_MASK_1 ... PM6650_IRQ_MASK_7:
            pm6650_update_irq(p);
            break;
        case PM6650_MPP(0) ... PM6650_MPP(11):
            pm6650_update_mpp(p, reg - PM6650_MPP(0));
            pm6650_update_ruim_clock(p, ClockUpdate);
            break;
        case PM6650_SPEAKER:
            pm6650_update_speaker(p);
            break;
    }
}

static void pm6650_begin_frame_byte(Pm6650 *p) {
    Pm6650Frame *frame = &p->frame;

    frame->bits_count = 0;
    switch (frame->phase) {
        case FRAME_START:
            frame->phase = FRAME_ADDRESS;
            break;
        case FRAME_ADDRESS:
        case FRAME_DATA:
            frame->phase = FRAME_REG;
            break;
        case FRAME_REG:
            frame->phase = FRAME_DATA;
            if (frame->is_read) {
                frame->shift = pm6650_read(p, frame->reg);
                DEBUG_IO_READ(&p->dbg, frame->reg, 1, frame->shift);
            }
            break;
        case FRAME_IGNORED:
            break;
    }
}

static void pm6650_finish_frame_byte(Pm6650 *p) {
    Pm6650Frame *frame = &p->frame;

    switch (frame->phase) {
        case FRAME_ADDRESS:
            if (frame->shift != (PM6650_FRAME_FAST_MODE | PM6650_SBI_ADDRESS))
                frame->phase = FRAME_IGNORED;
            break;
        case FRAME_REG:
            frame->is_read = frame->shift & PM6650_FRAME_READ;
            frame->reg = frame->shift & ~PM6650_FRAME_READ;
            break;
        case FRAME_DATA:
            if (!frame->is_read) {
                DEBUG_IO_WRITE(&p->dbg, frame->reg, 1, frame->shift);
                pm6650_write(p, frame->reg, frame->shift);
            }
            break;
        case FRAME_START:
        case FRAME_IGNORED:
            break;
    }
}

static void pm6650_update_sbdt(Pm6650 *p) {
    const Pm6650Frame *frame = &p->frame;
    bool is_driving = frame->phase == FRAME_DATA && frame->is_read && frame->bits_count < PM6650_FRAME_BITS;

    qemu_set_irq(p->sbdt_out, is_driving ? extract32(frame->shift, 7, 1) : PIN_NET_RELEASED);
}

/* Both sides take a bit at the falling edge of SBCK. One more clock precedes every byte. */
static void pm6650_handle_sbck(void *opaque, int _n, int level) {
    Pm6650 *p = opaque;
    Pm6650Frame *frame = &p->frame;
    bool is_falling = p->sbck && !level;

    p->sbck = level;
    if (!is_falling || p->sbst)
        return;

    if (frame->bits_count == PM6650_FRAME_BITS) {
        pm6650_begin_frame_byte(p);
    } else {
        frame->shift = (frame->shift << 1) | p->sbdt;
        if (++frame->bits_count == PM6650_FRAME_BITS)
            pm6650_finish_frame_byte(p);
    }
    pm6650_update_sbdt(p);
}

static void pm6650_reset_frame(Pm6650 *p) {
    p->frame = (Pm6650Frame) { .phase = FRAME_START, .bits_count = PM6650_FRAME_BITS };
    pm6650_update_sbdt(p);
}

static void pm6650_handle_sbst(void *opaque, int _n, int level) {
    Pm6650 *p = opaque;

    p->sbst = level;
    pm6650_reset_frame(p);
}

static void pm6650_handle_sbdt(void *opaque, int _n, int level) {
    PM6650(opaque)->sbdt = level;
}

static void pm6650_init(Object *obj) {
    static const char *const ruim_host_lines[UART_SINGLE_WIRE_PINS] = { [UART_SINGLE_WIRE_PIN_DEVICE] = "MPP11" };
    static const char *const ruim_card_lines[UART_SINGLE_WIRE_PINS] = { [UART_SINGLE_WIRE_PIN_CONTROLLER] = "MPP12" };
    Pm6650 *p = PM6650(obj);
    DeviceState *dev = DEVICE(obj);

    analog_port_init(&p->vcoin, dev, "VCOIN", pm6650_get_no_load);
    analog_port_init(&p->vbat, dev, "VBAT", pm6650_get_no_load);
    analog_port_init(&p->vchg, dev, "VCHG", pm6650_get_no_load);
    analog_port_init(&p->amux_out, dev, "AMUX_OUT", pm6650_get_amux_out_load);
    power_output_init(&p->vreg_msmp_out, dev, "VREG_MSMP", PM6650_VREG_OHMS);
    power_output_init(&p->vreg_msma_out, dev, "VREG_MSMA", PM6650_VREG_OHMS);
    power_output_init(&p->vreg_msme_out, dev, "VREG_MSME", PM6650_VREG_OHMS);
    power_output_init(&p->vreg_ruim_out, dev, "VREG_RUIM", PM6650_VREG_OHMS);
    power_output_init(&p->vreg_rftx_out, dev, "VREG_RFTX", PM6650_VREG_OHMS);
    power_output_init(&p->vreg_synt_out, dev, "VREG_SYNT", PM6650_VREG_OHMS);

    qdev_init_gpio_in_named(dev, pm6650_handle_sbck, "SBCK", 1);
    qdev_init_gpio_in_named(dev, pm6650_handle_sbst, "SBST", 1);
    qdev_init_gpio_in_named(dev, pm6650_handle_sbdt, "SBDT", 1);
    qdev_init_gpio_out_named(dev, &p->sbdt_out, "SBDT", 1);
    qdev_init_gpio_in_named(dev, pm6650_handle_kpdpwr_n, "KPDPWR_N", 1);
    qdev_init_gpio_in_named(dev, pm6650_handle_ps_hold, "PS_HOLD", 1);
    qdev_init_gpio_out_named(dev, &p->msm_int_n, "MSM_INT_N", 1);
    for (int i = 0; i < PM6650_MPP_COUNT; i++) {
        g_autofree char *line = g_strdup_printf("MPP%d", i + 1);

        p->mpp[i].chip = p;
        qdev_init_gpio_in_named_with_opaque(dev, pm6650_handle_mpp, &p->mpp[i], line, 1);
        qdev_init_gpio_out_named(dev, &p->mpp[i].out, line, 1);
    }
    p->ruim_m_clk = qdev_init_clock_in(dev, "MPP9", pm6650_update_ruim_clock, p, ClockUpdate);
    p->ruim_clk = qdev_init_clock_out(dev, "MPP10");
    uart_port_init(dev, &p->ruim_host_port, "RUIM_HOST", &pm6650_ruim_host_ops);
    pin_group_add_port(dev, "RUIM_HOST", &uart_single_wire_pin_protocol, ruim_host_lines, "RUIM_HOST");
    qbus_init(&p->ruim_card_bus, sizeof(p->ruim_card_bus), TYPE_UART_BUS, dev, "RUIM_CARD");
    p->ruim_card_bus.receive = pm6650_receive_from_card;
    pin_group_add_bus(dev, "RUIM_CARD", &uart_single_wire_pin_protocol, ruim_card_lines, BUS(&p->ruim_card_bus));

    p->speaker_output = audio_line_bus_init(dev, "SPKR_OUT");
    audio_line_bus_add_pins(p->speaker_output, "SPKR_OUT_P", "SPKR_OUT_M");
    audio_router_init(&p->speaker_router, &p->speaker_output, 1, 1, &p->dbg);
    audio_router_input_init(&p->speaker_input, dev, "SPKR_IN", &p->speaker_router, 0);
    audio_line_sink_port_add_pins(&p->speaker_input.port, "SPKR_IN_P", "SPKR_IN_M");

    timer_init_ns(&p->key_timer, QEMU_CLOCK_VIRTUAL, pm6650_handle_key_timer, p);
    timer_init_ns(&p->ps_hold_timer, QEMU_CLOCK_VIRTUAL, pm6650_handle_ps_hold_timer, p);
    timer_init_ns(&p->rtc_alarm_timer, QEMU_CLOCK_VIRTUAL, pm6650_handle_rtc_alarm_timer, p);
}

static void pm6650_finalize(Object *obj) {
    Pm6650 *p = PM6650(obj);

    timer_deinit(&p->key_timer);
    timer_deinit(&p->ps_hold_timer);
    timer_deinit(&p->rtc_alarm_timer);
    audio_router_cleanup(&p->speaker_router);
}

static void pm6650_realize(DeviceState *dev, Error **_errp) {
    Pm6650 *p = PM6650(dev);

    debug_channel_init_device_regs(&p->dbg, dev, &pm6650_debug_regs);
    pm6650_reset_backed_registers(p);
    pm6650_start_rtc_at_host_time(p);
    p->power_on_cause = PM6650_IRQ_RT_2_KPD_PWRON_EVENT;
}

/* A reset that starts elsewhere, such as the watchdog of the baseband, also makes PS_HOLD low. */
static void pm6650_reset_enter(Object *obj, ResetType _type) {
    Pm6650 *p = PM6650(obj);

    if (!p->ps_hold)
        return;
    p->power_on_cause = pm6650_get_restart_cause(p);
    if (!p->power_on_cause)
        pm6650_power_off(p);
}

static void pm6650_reset_hold(Object *obj, ResetType _type) {
    Pm6650 *p = PM6650(obj);
    uint8_t *power_on_state = &p->irq_rt[PM6650_IRQ_RT_2 - PM6650_IRQ_RT_1];

    pm6650_reset_frame(p);
    pm6650_reset_registers(p);

    timer_del(&p->key_timer);
    pm6650_update_key_state(p);
    *power_on_state = (*power_on_state & PM6650_IRQ_RT_2_RTC_ALRM) | p->power_on_cause;
    pm6650_latch_irq(p, PM6650_IRQ_STATUS_2, p->power_on_cause);
    p->power_on_cause = PM6650_IRQ_RT_2_KPD_PWRON_EVENT;
    timer_mod(&p->ps_hold_timer,
        qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + PM6650_PS_HOLD_TIMEOUT_MS * SCALE_MS);
}

static void pm6650_class_init(ObjectClass *klass, const void *_data) {
    ResettableClass *rc = RESETTABLE_CLASS(klass);

    DEVICE_CLASS(klass)->realize = pm6650_realize;
    rc->phases.enter = pm6650_reset_enter;
    rc->phases.hold = pm6650_reset_hold;
    audio_router_sink_class_init(AUDIO_LINE_SINK_CLASS(klass));
}

static const TypeInfo pm6650_types[] = {
    {
        .name = TYPE_PM6650,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(Pm6650),
        .instance_init = pm6650_init,
        .instance_finalize = pm6650_finalize,
        .class_init = pm6650_class_init,
        .interfaces = (const InterfaceInfo[]) {
            { TYPE_AUDIO_LINE_SINK },
            { }
        },
    },
};

DEFINE_TYPES(pm6650_types)
