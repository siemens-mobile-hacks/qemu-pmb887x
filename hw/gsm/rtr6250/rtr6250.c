/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"

#include <math.h>

#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"
#include "hw/gsm/gsm-air.h"
#include "hw/power/power-pin.h"
#include "hw/ssi/sbi-bus.h"
#include "qemu/timer.h"
#include "system/debug-channel.h"

#include "regs.h"

#define TYPE_RTR6250 "rtr6250"
OBJECT_DECLARE_SIMPLE_TYPE(Rtr6250, RTR6250)

#define RTR6250_SBI_ADDRESS 0x0A
#define RTR6250_REGS 128
#define RTR6250_GAIN_MODES 4

#define RTR6250_LOW_BAND_STEP_HZ 50000
#define RTR6250_HIGH_BAND_STEP_HZ 100000

#define RTR6250_SIGNAL_LEVEL_DBM (-60)
/*
 * The amplitude is in units of the baseband converter behind the chip. The receiver calibration values of two handsets
 * with an MSM6250 are the gain below plus 77 to 80 dB, in all bands and gain modes.
 */
#define RTR6250_CONVERTER_OFFSET_DB 79

typedef struct Rtr6250Receiver Rtr6250Receiver;

struct Rtr6250Receiver {
    uint8_t band_path;
    uint32_t step_hz;
    uint8_t gain_codes[RTR6250_GAIN_MODES];
    double gains_db[RTR6250_GAIN_MODES];
};

typedef struct Rtr6250Transmitter Rtr6250Transmitter;

struct Rtr6250Transmitter {
    uint8_t band_path;
    uint32_t step_hz;
};

struct Rtr6250 {
    SysBusDevice parent_obj;
    DebugChannel dbg;
    SbiSlavePort sbi_port;
    IQSourcePort rx_port;
    IQSourcePort tx_port;
    GSMAir air;
    PowerInput vddm;
    PowerInput vdda1;
    PowerInput vdda14;

    uint8_t mode_ctl;
    uint8_t plln1_tx1;
    uint8_t plln2_tx1;
    uint8_t rx_gain;
    /* The other registers only keep their values. */
    uint8_t settings[RTR6250_REGS];
};

static const Rtr6250Transmitter rtr6250_transmitters[] = {
    { RTR6250_MODE_CTL_BAND_PATH_GSM850_TX, RTR6250_LOW_BAND_STEP_HZ },
    { RTR6250_MODE_CTL_BAND_PATH_GSM900_TX, RTR6250_LOW_BAND_STEP_HZ },
    { RTR6250_MODE_CTL_BAND_PATH_DCS1800_TX, RTR6250_HIGH_BAND_STEP_HZ },
    { RTR6250_MODE_CTL_BAND_PATH_PCS1900_TX, RTR6250_HIGH_BAND_STEP_HZ },
};

/* The gain modes 0 to 3 with the typical gains of the chip specification. */
static const Rtr6250Receiver rtr6250_receivers[] = {
    {
        .band_path = RTR6250_MODE_CTL_BAND_PATH_GSM850_RX,
        .step_hz = RTR6250_LOW_BAND_STEP_HZ,
        .gain_codes = { 0x7C, 0x76, 0x66, 0x46 },
        .gains_db = { 47, 33, 16, 0.5 },
    }, {
        .band_path = RTR6250_MODE_CTL_BAND_PATH_GSM900_RX,
        .step_hz = RTR6250_LOW_BAND_STEP_HZ,
        .gain_codes = { 0x7C, 0x76, 0x66, 0x46 },
        .gains_db = { 47, 33, 16, 0.5 },
    }, {
        .band_path = RTR6250_MODE_CTL_BAND_PATH_DCS1800_RX,
        .step_hz = RTR6250_HIGH_BAND_STEP_HZ,
        .gain_codes = { 0x5C, 0x36, 0x26, 0x47 },
        .gains_db = { 47, 32, 16, 3 },
    }, {
        .band_path = RTR6250_MODE_CTL_BAND_PATH_PCS1900_RX,
        .step_hz = RTR6250_HIGH_BAND_STEP_HZ,
        .gain_codes = { 0x5C, 0x36, 0x26, 0x47 },
        .gains_db = { 47, 33, 16.5, 3 },
    },
};

static const Rtr6250Receiver *rtr6250_get_receiver(const Rtr6250 *p) {
    for (size_t i = 0; i < ARRAY_SIZE(rtr6250_receivers); i++) {
        if (rtr6250_receivers[i].band_path == (p->mode_ctl & RTR6250_MODE_CTL_BAND_PATH))
            return &rtr6250_receivers[i];
    }
    return NULL;
}

static const Rtr6250Transmitter *rtr6250_get_transmitter(const Rtr6250 *p) {
    for (size_t i = 0; i < ARRAY_SIZE(rtr6250_transmitters); i++) {
        if (rtr6250_transmitters[i].band_path == (p->mode_ctl & RTR6250_MODE_CTL_BAND_PATH))
            return &rtr6250_transmitters[i];
    }
    return NULL;
}

static double rtr6250_get_gain_db(const Rtr6250 *p, const Rtr6250Receiver *receiver) {
    for (size_t i = 0; i < RTR6250_GAIN_MODES; i++) {
        if (receiver->gain_codes[i] == p->rx_gain)
            return receiver->gains_db[i];
    }
    return receiver->gains_db[RTR6250_GAIN_MODES - 1];
}

static int32_t rtr6250_get_amplitude(const Rtr6250 *p, const Rtr6250Receiver *receiver) {
    double level_db = RTR6250_SIGNAL_LEVEL_DBM + rtr6250_get_gain_db(p, receiver) + RTR6250_CONVERTER_OFFSET_DB;

    return lround(pow(10, level_db / 20));
}

static void rtr6250_tune(Rtr6250 *p, int64_t time_ns) {
    const Rtr6250Receiver *receiver = rtr6250_get_receiver(p);
    const Rtr6250Transmitter *transmitter = rtr6250_get_transmitter(p);
    bool is_powered = power_input_is_on(&p->vddm) && power_input_is_on(&p->vdda1) && power_input_is_on(&p->vdda14);
    bool is_gsm = is_powered && (p->mode_ctl & RTR6250_MODE_CTL_STATE) == RTR6250_MODE_CTL_STATE_GSM;
    uint32_t divider = (p->plln1_tx1 << 8) | p->plln2_tx1;

    if (is_gsm && receiver) {
        gsm_air_tune(&p->air, GSM_AIR_PATH_RECEIVE, divider * receiver->step_hz, rtr6250_get_amplitude(p, receiver),
            time_ns);
    } else if (is_gsm && transmitter) {
        gsm_air_tune(&p->air, GSM_AIR_PATH_TRANSMIT, divider * transmitter->step_hz, 0, time_ns);
    } else {
        gsm_air_tune(&p->air, GSM_AIR_PATH_OFF, 0, 0, time_ns);
    }
}

static uint8_t rtr6250_get_reg(const Rtr6250 *p, uint8_t reg) {
    switch (reg) {
        case RTR6250_ID:
            return RTR6250_SBI_ADDRESS;
        case RTR6250_PLLN1_TX1:
            return p->plln1_tx1;
        case RTR6250_PLLN2_TX1:
            return p->plln2_tx1;
        case RTR6250_MODE_CTL:
            return p->mode_ctl;
        case RTR6250_LOCK_STATUS:
            return RTR6250_LOCK_STATUS_PLL1 | RTR6250_LOCK_STATUS_PLL2;
        case RTR6250_RX_GAIN:
            return p->rx_gain;
        default:
            return p->settings[reg];
    }
}

static uint8_t rtr6250_read(SbiSlave *slave, uint8_t reg, int64_t _end_ns) {
    Rtr6250 *p = RTR6250(slave);
    uint8_t value = power_input_is_on(&p->vddm) ? rtr6250_get_reg(p, reg) : 0;

    DEBUG_IO_READ(&p->dbg, reg, 1, value);
    return value;
}

static void rtr6250_clear_regs(Rtr6250 *p) {
    p->mode_ctl = 0;
    p->plln1_tx1 = 0;
    p->plln2_tx1 = 0;
    p->rx_gain = 0;
    memset(p->settings, 0, sizeof(p->settings));
}

static void rtr6250_write(SbiSlave *slave, uint8_t reg, uint8_t value, int64_t end_ns) {
    Rtr6250 *p = RTR6250(slave);

    DEBUG_IO_WRITE(&p->dbg, reg, 1, value);
    if (!power_input_is_on(&p->vddm))
        return;

    switch (reg) {
        case RTR6250_RESET:
            if (value == 0)
                rtr6250_clear_regs(p);
            break;
        case RTR6250_PLLN1_TX1:
            p->plln1_tx1 = value;
            break;
        case RTR6250_PLLN2_TX1:
            p->plln2_tx1 = value;
            break;
        case RTR6250_MODE_CTL:
            p->mode_ctl = value;
            break;
        case RTR6250_RX_GAIN:
            p->rx_gain = value;
            break;
        default:
            p->settings[reg] = value;
            return;
    }
    rtr6250_tune(p, end_ns);
}

static IQSample rtr6250_read_iq(IQSource *source, int64_t timestamp, uint64_t _sample_index) {
    return gsm_air_read_iq(&RTR6250(source)->air, timestamp);
}

static void rtr6250_transmit(IQSource *source, int64_t timestamp, bool symbol) {
    gsm_air_transmit(&RTR6250(source)->air, timestamp, symbol);
}

static void rtr6250_transmit_until(IQSource *source, int64_t timestamp) {
    gsm_air_transmit_until(&RTR6250(source)->air, timestamp);
}

static void rtr6250_reset(DeviceState *dev) {
    Rtr6250 *p = RTR6250(dev);

    rtr6250_clear_regs(p);
    gsm_air_reset(&p->air);
}

/*
 * RTR6250 Device Specification, tables 3-1 and 3-2. The analog pins have no names of their own there: VDDA1 stands for
 * the pins 4, 7, 10, 15, 23, 26, 36, 39, 41, 48, 50, 52, 54 and 56, VDDA14 is pin 5.
 */
static const PowerInputSpec rtr6250_vddm = {
    .name = "VDDM",
    .min_mv = 1800,
    .max_mv = 3000,
    .absolute_max_mv = 3200,
};

static const PowerInputSpec rtr6250_vdda1 = {
    .name = "VDDA1",
    .min_mv = 2700,
    .max_mv = 3000,
    .absolute_max_mv = 3200,
};

static const PowerInputSpec rtr6250_vdda14 = {
    .name = "VDDA14",
    .min_mv = 2700,
    .max_mv = 3000,
    .absolute_max_mv = 3200,
};

static void rtr6250_handle_supply(PowerInput *input) {
    Rtr6250 *p = RTR6250(input->dev);

    if (!power_input_is_on(&p->vddm))
        rtr6250_clear_regs(p);
    rtr6250_tune(p, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

static void rtr6250_init(Object *obj) {
    Rtr6250 *p = RTR6250(obj);
    DeviceState *dev = DEVICE(obj);

    sbi_slave_port_init(&p->sbi_port, dev, "SBI", SBI_SLAVE(obj));
    sbi_slave_port_add_pins(&p->sbi_port, "SBCK", "SBST", "SBDT");
    iq_source_port_init(&p->rx_port, dev, "RX", IQ_SOURCE(obj));
    iq_source_port_add_pins(&p->rx_port, "RX_IP", "RX_IN", "RX_QP", "RX_QN");
    iq_source_port_init(&p->tx_port, dev, "TX", IQ_SOURCE(obj));
    iq_source_port_add_pins(&p->tx_port, "TX_IP", "TX_IN", "TX_QP", "TX_QN");
    gsm_air_init_uplink(&p->air);
    power_input_init(&p->vddm, dev, &rtr6250_vddm, rtr6250_handle_supply);
    power_input_init(&p->vdda1, dev, &rtr6250_vdda1, rtr6250_handle_supply);
    power_input_init(&p->vdda14, dev, &rtr6250_vdda14, rtr6250_handle_supply);
}

static void rtr6250_finalize(Object *obj) {
    gsm_air_cleanup_uplink(&RTR6250(obj)->air);
}

static void rtr6250_realize(DeviceState *dev, Error **_errp) {
    debug_channel_init_device_regs(&RTR6250(dev)->dbg, dev, &rtr6250_debug_regs);
}

static const Property rtr6250_properties[] = {
    DEFINE_PROP_LINK("gsm-network", Rtr6250, air.network, TYPE_GSM_NETWORK, GSMNetwork *),
};

static void rtr6250_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    SbiSlaveClass *sc = SBI_SLAVE_CLASS(klass);
    IQSourceClass *ic = IQ_SOURCE_CLASS(klass);

    dc->realize = rtr6250_realize;
    device_class_set_legacy_reset(dc, rtr6250_reset);
    device_class_set_props(dc, rtr6250_properties);
    sc->address = RTR6250_SBI_ADDRESS;
    sc->read = rtr6250_read;
    sc->write = rtr6250_write;
    ic->read = rtr6250_read_iq;
    ic->transmit = rtr6250_transmit;
    ic->transmit_until = rtr6250_transmit_until;
}

static const TypeInfo rtr6250_types[] = {
    {
        .name = TYPE_RTR6250,
        .parent = TYPE_SYS_BUS_DEVICE,
        .instance_size = sizeof(Rtr6250),
        .instance_init = rtr6250_init,
        .instance_finalize = rtr6250_finalize,
        .class_init = rtr6250_class_init,
        .interfaces = (const InterfaceInfo[]) {
            { TYPE_SBI_SLAVE },
            { TYPE_IQ_SOURCE },
            { NULL },
        },
    },
};

DEFINE_TYPES(rtr6250_types)
