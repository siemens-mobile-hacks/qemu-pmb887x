/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include <math.h>
#include "qemu/timer.h"
#include "qapi/error.h"
#include "hw/core/irq.h"
#include "hw/core/sysbus.h"
#include "hw/core/qdev-properties.h"
#include "hw/audio/audio-input.h"
#include "hw/audio/audio-router.h"
#include "hw/audio/i2s.h"
#include "hw/i2c/i2c.h"
#include "hw/timer/pwm-bus.h"
#include "system/debug-channel.h"
#include "regs.h"

#define TYPE_D1094XX "d1094xx"
OBJECT_DECLARE_SIMPLE_TYPE(D1094XXState, D1094XX)

#define D1094XX_WDOG_MIN_NS (372LL * SCALE_MS)
#define D1094XX_WDOG_PERIOD_NS (2954LL * SCALE_MS)

#define D1094XX_AUDIO_RATE_HZ 48000
#define D1094XX_RING_BATCH_MS 5
#define D1094XX_RING_DC_CUTOFF_HZ 20
#define D1094XX_CLICK_WAKE_NS (2500 * SCALE_US)
#define D1094XX_CLICK_IDLE_NS (950 * SCALE_MS)
#define D1094XX_CLICK_BATCH_MS 2
#define D1094XX_CLICK_BUFFER_MS (2 * D1094XX_CLICK_BATCH_MS)
#define D1094XX_STREAM_BUFFER_MS 60

#define D1094XX_REG_COUNT (UINT8_MAX + 1)
#define D1094XX_GAIN_MUTE 0x39
#define D1094XX_GAIN_MAX_MB 1300
/* At the same gain code the ringer and the key click are louder than the DAC, measured on the MONO output. */
#define D1094XX_RINGIN_GAIN_MAX_MB (D1094XX_GAIN_MAX_MB + 1450)
#define D1094XX_CLICK_GAIN_MAX_MB (D1094XX_GAIN_MAX_MB + 750)
#define D1094XX_GAIN_STEP_MB 150
/* MIC1 full scale is the ADC input at the highest gain codes; each lower code attenuates by one step. */
#define D1094XX_MIC_PP_MAX_CODE 4
#define D1094XX_MIC_PP_STEP_MB 600
#define D1094XX_MIC_ROUTE_MAX_CODE 8
#define D1094XX_MIC_ROUTE_STEP_MB 300
/* Measured: about 1.5 LSB RMS of ADC noise at the lowest gain code; without it a weak tone only toggles the LSB. */
#define D1094XX_ADC_NOISE_Q16 (3 * (1 << 16) / 2)
#define D1094XX_ADC_NOISE_SEED 0x2545F491
#define D1094XX_ADC_NOISE_UNIFORMS 12
#define D1094XX_UNITY_GAIN_Q16 (1 << 16)

typedef enum D1094XXInput D1094XXInput;
typedef enum D1094XXOutput D1094XXOutput;
typedef enum D1094XXSupply D1094XXSupply;
typedef enum D1094XXEnableInput D1094XXEnableInput;
typedef struct D1094XXRouteValue D1094XXRouteValue;
typedef struct D1094XXSupplyInfo D1094XXSupplyInfo;
typedef struct D1094XXSupplyState D1094XXSupplyState;
typedef struct D1094XXEnablePin D1094XXEnablePin;

enum D1094XXInput {
    D1094XX_INPUT_DAC_MONO,
    D1094XX_INPUT_DAC_STEREO,
    D1094XX_INPUT_LINE,
    D1094XX_INPUT_CLICK,
    D1094XX_INPUT_RINGIN,
    D1094XX_INPUT_COUNT,
};

enum D1094XXOutput {
    D1094XX_OUTPUT_MONO,
    D1094XX_OUTPUT_STEREO,
    D1094XX_OUTPUT_COUNT,
};

enum D1094XXSupply {
    D1094XX_SUPPLY_VREG1,
    D1094XX_SUPPLY_VREG2A,
    D1094XX_SUPPLY_VREG2B,
    D1094XX_SUPPLY_VREG3,
    D1094XX_SUPPLY_VREGMEM1,
    D1094XX_SUPPLY_VREGMEM2,
    D1094XX_SUPPLY_VSIMREGA,
    D1094XX_SUPPLY_VSIMREGB,
    D1094XX_SUPPLY_VAUDREGA,
    D1094XX_SUPPLY_VAUDREGB,
    D1094XX_SUPPLY_VREGUSB,
    D1094XX_SUPPLY_USBHS1,
    D1094XX_SUPPLY_BOOST_OUT,
    D1094XX_SUPPLY_VBUCK,
    D1094XX_SUPPLY_MICBIAS,
    D1094XX_SUPPLY_VIBRA,
    D1094XX_SUPPLY_VRF1,
    D1094XX_SUPPLY_VRF2,
    D1094XX_SUPPLY_VRF3,
    D1094XX_SUPPLY_COUNT,
};

enum D1094XXEnableInput {
    D1094XX_ENABLE_SLEEP1_N,
    D1094XX_ENABLE_SLEEP2_N,
    D1094XX_ENABLE_RF2EN,
    D1094XX_ENABLE_RF3EN,
    D1094XX_ENABLE_COUNT,
};

#define D1094XX_ROUTE_MONO BIT(D1094XX_OUTPUT_MONO)
#define D1094XX_ROUTE_STEREO BIT(D1094XX_OUTPUT_STEREO)

struct D1094XXRouteValue {
    uint8_t value;
    uint8_t outputs;
};

struct D1094XXSupplyInfo {
    const char *name;
    uint8_t level_reg;
    uint8_t level_mask;
    uint8_t level_shift;
    uint16_t level_mv[8];
};

struct D1094XXSupplyState {
    bool on;
    uint8_t level;
    bool register_control;
};

struct D1094XXEnablePin {
    D1094XXState *s;
    bool level;
};

static const D1094XXSupplyInfo D1094XX_SUPPLIES[D1094XX_SUPPLY_COUNT] = {
    [D1094XX_SUPPLY_VREG1] = {
        "VREG1", D1094XX_SUPPLY_VOLTAGE_1, D1094XX_SUPPLY_VOLTAGE_1_VREG1, D1094XX_SUPPLY_VOLTAGE_1_VREG1_SHIFT,
        { 2650, 2900 },
    },
    [D1094XX_SUPPLY_VREG2A] = {
        "VREG2A", D1094XX_SUPPLY_VOLTAGE_1, D1094XX_SUPPLY_VOLTAGE_1_VREG2A, D1094XX_SUPPLY_VOLTAGE_1_VREG2A_SHIFT,
        { 0, 1300, 1400, 1500 },
    },
    [D1094XX_SUPPLY_VREG2B] = {
        "VREG2B", D1094XX_SUPPLY_VOLTAGE_1, D1094XX_SUPPLY_VOLTAGE_1_VREG2B, D1094XX_SUPPLY_VOLTAGE_1_VREG2B_SHIFT,
        { 0, 1300, 1400, 1500 },
    },
    [D1094XX_SUPPLY_VREG3] = {
        "VREG3", D1094XX_SUPPLY_VOLTAGE_1, D1094XX_SUPPLY_VOLTAGE_1_VREG3, D1094XX_SUPPLY_VOLTAGE_1_VREG3_SHIFT,
        { 2500, 2650 },
    },
    [D1094XX_SUPPLY_VREGMEM1] = {
        "VREGMEM1", D1094XX_SUPPLY_VOLTAGE_2, D1094XX_SUPPLY_VOLTAGE_2_VREGMEM1,
        D1094XX_SUPPLY_VOLTAGE_2_VREGMEM1_SHIFT, { 1800, 2500 },
    },
    [D1094XX_SUPPLY_VREGMEM2] = { "VREGMEM2" },
    [D1094XX_SUPPLY_VSIMREGA] = {
        "VSIMREGA", D1094XX_SUPPLY_VOLTAGE_2, D1094XX_SUPPLY_VOLTAGE_2_VSIMREGA,
        D1094XX_SUPPLY_VOLTAGE_2_VSIMREGA_SHIFT, { 1800, 2900 },
    },
    [D1094XX_SUPPLY_VSIMREGB] = {
        "VSIMREGB", D1094XX_SUPPLY_VOLTAGE_2, D1094XX_SUPPLY_VOLTAGE_2_VSIMREGB,
        D1094XX_SUPPLY_VOLTAGE_2_VSIMREGB_SHIFT, { 1800, 2900 },
    },
    [D1094XX_SUPPLY_VAUDREGA] = { "VAUDREGA" },
    [D1094XX_SUPPLY_VAUDREGB] = { "VAUDREGB" },
    [D1094XX_SUPPLY_VREGUSB] = { "VREGUSB" },
    [D1094XX_SUPPLY_USBHS1] = { "USBHS1" },
    [D1094XX_SUPPLY_BOOST_OUT] = { "BOOST_OUT" },
    [D1094XX_SUPPLY_VBUCK] = {
        "VBUCK", D1094XX_SUPPLY_VOLTAGE_2, D1094XX_SUPPLY_VOLTAGE_2_VBUCK, D1094XX_SUPPLY_VOLTAGE_2_VBUCK_SHIFT,
        { 1500, 2100 },
    },
    [D1094XX_SUPPLY_MICBIAS] = { "MICBIAS" },
    [D1094XX_SUPPLY_VIBRA] = { "VIBRA" },
    [D1094XX_SUPPLY_VRF1] = {
        "VRF1", D1094XX_SUPPLY_VOLTAGE_3, D1094XX_SUPPLY_VOLTAGE_3_VRF1, D1094XX_SUPPLY_VOLTAGE_3_VRF1_SHIFT,
        { 2500, 2700, 2850 },
    },
    [D1094XX_SUPPLY_VRF2] = {
        "VRF2", D1094XX_SUPPLY_VOLTAGE_3, D1094XX_SUPPLY_VOLTAGE_3_VRF2, D1094XX_SUPPLY_VOLTAGE_3_VRF2_SHIFT,
        { 1500, 2700, 2850 },
    },
    [D1094XX_SUPPLY_VRF3] = {
        "VRF3", D1094XX_SUPPLY_VOLTAGE_3, D1094XX_SUPPLY_VOLTAGE_3_VRF3, D1094XX_SUPPLY_VOLTAGE_3_VRF3_SHIFT,
        { 1800, 2700, 2850 },
    },
};

static const char *const D1094XX_ENABLE_INPUT_NAMES[D1094XX_ENABLE_COUNT] = {
    [D1094XX_ENABLE_SLEEP1_N] = "SLEEP1_N",
    [D1094XX_ENABLE_SLEEP2_N] = "SLEEP2_N",
    [D1094XX_ENABLE_RF2EN] = "RF2EN",
    [D1094XX_ENABLE_RF3EN] = "RF3EN",
};

/* No datasheet: only register values written by firmware route scripts are known, not their bits. */
static const D1094XXRouteValue D1094XX_MONO_CONTROL_VALUES[] = {
    { 0x00, 0 },
    { 0x01, D1094XX_ROUTE_MONO },
    { 0x02, D1094XX_ROUTE_MONO },
};

static const D1094XXRouteValue D1094XX_STEREO_CONTROL_VALUES[] = {
    { 0x00, 0 },
    { 0x01, D1094XX_ROUTE_STEREO },
    { 0x02, D1094XX_ROUTE_STEREO },
    { 0x21, D1094XX_ROUTE_STEREO },
    { 0x22, D1094XX_ROUTE_STEREO },
};

static const D1094XXRouteValue D1094XX_LINE_ROUTE_VALUES[] = {
    { 0x00, 0 },
    { 0x03, D1094XX_ROUTE_MONO },
    { 0x05, D1094XX_ROUTE_MONO },
    { 0x18, D1094XX_ROUTE_STEREO },
    { 0x1B, D1094XX_ROUTE_MONO | D1094XX_ROUTE_STEREO },
};

static const D1094XXRouteValue D1094XX_DAC_STEREO_ROUTE_VALUES[] = {
    { 0x00, 0 },
    { 0x03, D1094XX_ROUTE_STEREO },
    { 0x05, D1094XX_ROUTE_STEREO },
    { 0x0A, D1094XX_ROUTE_STEREO },
    { 0x0C, D1094XX_ROUTE_STEREO },
    { 0x11, D1094XX_ROUTE_STEREO },
    { 0x18, D1094XX_ROUTE_STEREO },
    { 0x21, D1094XX_ROUTE_STEREO },
};

static const uint8_t D1094EC_RESET_REGS[D1094XX_REG_COUNT] = {
    0x94, 0x00, 0x00, 0x00, 0x00, 0x08, 0x2F, 0x09, 0x00, 0xFF, 0x0E, 0x01, 0x06, 0x00, 0x10, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x22, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xA5, 0x44, 0x0C,
    0x00, 0x00, 0x00, 0x20, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x94, 0x00, 0x00, 0x00, 0x00, 0x00, 0x2F, 0x09, 0x00, 0xFF, 0x0E, 0x01, 0x06, 0x00, 0x10, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x22, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xA5, 0x44, 0x0C,
    0x00, 0x00, 0x00, 0x20, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

static const uint8_t D1094ED_RESET_REGS[D1094XX_REG_COUNT] = {
    0x85, 0x00, 0x00, 0x00, 0x00, 0x20, 0x2F, 0x09, 0x00, 0xFF, 0x06, 0x01, 0x06, 0x00, 0x10, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x22, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xB3, 0x80, 0x0C,
    0x00, 0x00, 0x00, 0x20, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x85, 0x00, 0x00, 0x00, 0x00, 0x00, 0x2F, 0x09, 0x00, 0xFF, 0x06, 0x01, 0x06, 0x00, 0x10, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x22, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xB3, 0x80, 0x0C,
    0x00, 0x00, 0x00, 0x20, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

static const uint8_t D1601AA_RESET_REGS[D1094XX_REG_COUNT] = {
    0x86, 0x00, 0x00, 0x00, 0x00, 0x04, 0x2F, 0x09, 0x00, 0xFF, 0x06, 0x01, 0x06, 0x00, 0x10, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x22, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x82, 0x45, 0x0C,
    0x00, 0x00, 0x00, 0x20, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x86, 0x00, 0x00, 0x00, 0x00, 0x00, 0x2F, 0x09, 0x00, 0xFF, 0x06, 0x01, 0x06, 0x00, 0x10, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x22, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x82, 0x45, 0x0C,
    0x00, 0x00, 0x00, 0x20, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

static const uint8_t D1094DB_RESET_REGS[D1094XX_REG_COUNT] = {
    0xFC, 0x00, 0x00, 0x00, 0x00, 0x01, 0x2F, 0x09, 0x00, 0xFF, 0x0E, 0x01, 0x06, 0x00, 0x10, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x22, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x77, 0xD1, 0x04,
    0x00, 0x00, 0x00, 0x20, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xFC, 0x00, 0x00, 0x00, 0x00, 0x00, 0x2F, 0x09, 0x00, 0xFF, 0x0E, 0x01, 0x06, 0x00, 0x10, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x22, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x77, 0xD1, 0x04,
    0x00, 0x00, 0x00, 0x20, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

static const uint8_t D1094BB_RESET_REGS[D1094XX_REG_COUNT] = {
    0x9C, 0x04, 0x00, 0x00, 0x00, 0x00, 0x2F, 0x09, 0x00, 0xFF, 0x0E, 0x01, 0x06, 0x00, 0x10, 0x00,
    0x20, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7A, 0x4A, 0x00,
    0x00, 0x00, 0x00, 0x20, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x9C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x2F, 0x09, 0x00, 0xFF, 0x0E, 0x01, 0x06, 0x00, 0x10, 0x00,
    0x20, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7A, 0x4A, 0x00,
    0x00, 0x00, 0x00, 0x20, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

static const uint32_t D1094XX_CLICK_FREQUENCIES[] = { 1460, 2881, 4377, 5762 };

typedef struct D1094XXClick D1094XXClick;

struct D1094XXClick {
    QEMUTimer timer;
    int64_t epoch_ns;
    uint32_t frame;
    int64_t start_ns;
    int64_t end_ns;
    int64_t phase_ncycles;
    int64_t limit_ncycles;
};

typedef struct D1094XXRinger D1094XXRinger;

struct D1094XXRinger {
    QEMUTimer timer;
    PWMSinkPort input;
    PWMSignal signal;
    int64_t frame_start_ns;
    int64_t last_ns;
    uint32_t remainder;
    uint32_t high_ns;
    bool dc_primed;
    int32_t dc_last_level;
    double dc_output;
};

struct D1094XXState {
    SysBusDevice parent_obj;
    DebugChannel dbg;
    I2CTargetPort i2c_port;
    I2SSinkPort i2s_rx_port;
    I2SSourcePort i2s_tx_port;
    AudioRouterInput line_input;
    AudioLineBus *output_buses[D1094XX_OUTPUT_COUNT];
    AudioRouter router;
    uint8_t reg;
    uint8_t wcycle;
    uint8_t regs[D1094XX_REG_COUNT];
    uint32_t revision;
    uint32_t i2c_address;
    uint8_t mono_control_outputs;
    uint8_t stereo_control_outputs;
    uint8_t line_outputs;
    uint8_t dac_mono_slots;
    uint32_t i2s_channels;
    uint8_t dac_stereo_outputs;
    uint8_t output_gains[D1094XX_OUTPUT_COUNT];
    AudioInputBus *mic1;
    uint32_t capture_channels;
    int64_t mic_gain_q16;
    bool adc_enabled;
    uint32_t adc_noise_state;
    bool on_pressed;
    qemu_irq on_off_out;
    qemu_irq power_on;
    qemu_irq supplies[D1094XX_SUPPLY_COUNT];
    D1094XXSupplyState supply_states[D1094XX_SUPPLY_COUNT];
    bool supplies_logged;
    bool powered;
    D1094XXEnablePin enable_pins[D1094XX_ENABLE_COUNT];
    qemu_irq outport;
    qemu_irq pm_int;
    bool vbus;
    bool vbus_event;
    bool charger;
    bool charger_status;
    bool charger_event;
    qemu_irq reset_n;
    D1094XXClick click;
    D1094XXRinger ringer;
    QEMUTimer watchdog;
    int64_t watchdog_edge_ns;
    bool watchdog_level;
};

static bool d1094xx_output_is_enabled(const D1094XXState *s, D1094XXOutput output) {
    uint8_t enabled_outputs = s->mono_control_outputs | s->stereo_control_outputs;

    if ((enabled_outputs & BIT(output)) == 0)
        return false;
    return s->output_gains[output] != D1094XX_GAIN_MUTE;
}

static void d1094xx_routes_update(D1094XXState *s) {
    for (D1094XXOutput output = 0; output < D1094XX_OUTPUT_COUNT; output++) {
        bool enabled = d1094xx_output_is_enabled(s, output);
        int gain = D1094XX_GAIN_MAX_MB - D1094XX_GAIN_STEP_MB * s->output_gains[output];
        bool mono = output == D1094XX_OUTPUT_MONO;
        bool line = enabled && (s->line_outputs & BIT(output));
        bool dac = enabled && (mono ? s->dac_mono_slots : s->dac_stereo_outputs);
        audio_router_set_route(&s->router, output, D1094XX_INPUT_LINE, line, gain);
        audio_router_set_route(&s->router, output, mono ? D1094XX_INPUT_DAC_MONO : D1094XX_INPUT_DAC_STEREO, dac, gain);
    }
    audio_router_update(&s->router);
}

static uint8_t d1094xx_route_decode(
    D1094XXState *s,
    uint8_t reg,
    uint8_t value,
    const D1094XXRouteValue *values,
    size_t value_count
) {
    for (size_t i = 0; i < value_count; i++) {
        if (values[i].value == value)
            return values[i].outputs;
    }
    DEBUG_UNIMP(&s->dbg, "audio register %02X value %02X\n", reg, value);
    return 0;
}

/* The output of the ringer modulator has no DC level: an idle pin is silent. */
static int16_t d1094xx_ringer_remove_dc(D1094XXRinger *ringer, int32_t level) {
    const double pole = 1.0 - 2.0 * M_PI * D1094XX_RING_DC_CUTOFF_HZ / D1094XX_AUDIO_RATE_HZ;

    if (!ringer->dc_primed) {
        ringer->dc_primed = true;
        ringer->dc_last_level = level;
        ringer->dc_output = 0;
    }
    ringer->dc_output = level - ringer->dc_last_level + pole * ringer->dc_output;
    ringer->dc_last_level = level;
    return lround(MIN(MAX(ringer->dc_output, INT16_MIN), INT16_MAX));
}

static void d1094xx_ringer_render(D1094XXState *s, int64_t now) {
    D1094XXRinger *ringer = &s->ringer;
    int16_t frames[D1094XX_AUDIO_RATE_HZ * D1094XX_RING_BATCH_MS / 1000];
    bool audible = s->regs[D1094XX_AMPLIFIER_GAIN_0] < D1094XX_GAIN_MUTE;
    uint64_t high_ns = pwm_signal_high_time_ns(&ringer->signal, ringer->last_ns);
    size_t count = 0;
    while (ringer->last_ns < now) {
        uint32_t duration = NANOSECONDS_PER_SECOND + ringer->remainder;
        uint32_t frame_ns = duration / D1094XX_AUDIO_RATE_HZ;
        int64_t end_ns = ringer->frame_start_ns + frame_ns;
        ringer->last_ns = MIN(now, end_ns);
        uint64_t total_ns = pwm_signal_high_time_ns(&ringer->signal, ringer->last_ns);
        ringer->high_ns += total_ns - high_ns;
        high_ns = total_ns;
        if (now < end_ns)
            break;

        int32_t level = audible ? (int64_t) INT16_MAX * ringer->high_ns / frame_ns : 0;
        frames[count++] = d1094xx_ringer_remove_dc(ringer, level);
        ringer->frame_start_ns = end_ns;
        ringer->remainder = duration % D1094XX_AUDIO_RATE_HZ;
        ringer->high_ns = 0;
        if (count == ARRAY_SIZE(frames)) {
            audio_router_write(&s->router, D1094XX_INPUT_RINGIN, 0, frames, count);
            count = 0;
        }
    }
    if (count)
        audio_router_write(&s->router, D1094XX_INPUT_RINGIN, 0, frames, count);
}

static void d1094xx_ringer_tick(void *opaque) {
    D1094XXState *s = opaque;
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    d1094xx_ringer_render(s, now);
    timer_mod_ns(&s->ringer.timer, now + D1094XX_RING_BATCH_MS * SCALE_MS);
}

static void d1094xx_ringin_update(PWMSinkPort *port, const PWMSignal *signal, int64_t now_ns) {
    D1094XXState *s = D1094XX(port->parent.dev);
    if (timer_pending(&s->ringer.timer))
        d1094xx_ringer_render(s, now_ns);
    s->ringer.signal = *signal;
}

static void d1094xx_ringer_update(D1094XXState *s) {
    D1094XXRinger *ringer = &s->ringer;
    bool mono = s->regs[D1094XX_MONO_CONTROL] & D1094XX_MONO_CONTROL_RINGIN;
    bool stereo = s->regs[D1094XX_STEREO_CONTROL] & D1094XX_STEREO_CONTROL_RINGIN;
    int gain = D1094XX_RINGIN_GAIN_MAX_MB - D1094XX_GAIN_STEP_MB * s->regs[D1094XX_AMPLIFIER_GAIN_0];
    audio_router_set_route(&s->router, D1094XX_OUTPUT_MONO, D1094XX_INPUT_RINGIN, mono, gain);
    audio_router_set_route(&s->router, D1094XX_OUTPUT_STEREO, D1094XX_INPUT_RINGIN, stereo, gain);

    if (!mono && !stereo) {
        if (timer_pending(&ringer->timer)) {
            timer_del(&ringer->timer);
            audio_router_stop(&s->router, D1094XX_INPUT_RINGIN, 0);
        }
    } else if (!timer_pending(&ringer->timer)) {
        AudioLineFormat format = {
            .sample_rate_hz = D1094XX_AUDIO_RATE_HZ,
            .channels = 1,
            .packet_ms = D1094XX_RING_BATCH_MS,
            .buffer_ms = D1094XX_STREAM_BUFFER_MS,
        };
        ringer->last_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
        ringer->frame_start_ns = ringer->last_ns;
        ringer->remainder = D1094XX_AUDIO_RATE_HZ - 1;
        ringer->high_ns = 0;
        ringer->dc_primed = false;
        audio_router_start(&s->router, D1094XX_INPUT_RINGIN, 0, &format);
        timer_mod_ns(&ringer->timer, ringer->last_ns + D1094XX_RING_BATCH_MS * SCALE_MS);
    }
}

static void d1094xx_audio_register_write(D1094XXState *s, uint8_t reg, uint8_t value) {
    switch (reg) {
        case D1094XX_MONO_CONTROL:
            d1094xx_ringer_update(s);
            s->mono_control_outputs = d1094xx_route_decode(s, reg,
                value & ~(D1094XX_MONO_CONTROL_RINGIN | D1094XX_MONO_CONTROL_KEY_CLICK_EN),
                D1094XX_MONO_CONTROL_VALUES, ARRAY_SIZE(D1094XX_MONO_CONTROL_VALUES));
            break;

        case D1094XX_STEREO_CONTROL:
            d1094xx_ringer_update(s);
            s->stereo_control_outputs = d1094xx_route_decode(s, reg, value & ~D1094XX_STEREO_CONTROL_RINGIN,
                D1094XX_STEREO_CONTROL_VALUES, ARRAY_SIZE(D1094XX_STEREO_CONTROL_VALUES));
            break;

        case D1094XX_AMPLIFIER_GAIN_0:
            d1094xx_ringer_update(s);
            audio_router_update(&s->router);
            return;

        case D1094XX_SWITCH_MUX_3:
            s->line_outputs = d1094xx_route_decode(s, reg, value,
                D1094XX_LINE_ROUTE_VALUES, ARRAY_SIZE(D1094XX_LINE_ROUTE_VALUES));
            break;

        case D1094XX_SWITCH_MUX_4:
            s->dac_mono_slots = value & (D1094XX_SWITCH_MUX_4_FIRST_WORD | D1094XX_SWITCH_MUX_4_SECOND_WORD |
                D1094XX_SWITCH_MUX_4_SECOND_WORD_MUX);
            if (value != s->dac_mono_slots)
                DEBUG_UNIMP(&s->dbg, "audio register %02X value %02X\n", reg, value);
            break;

        case D1094XX_SWITCH_MUX_5:
            s->dac_stereo_outputs = d1094xx_route_decode(s, reg, value & ~D1094XX_SWITCH_MUX_5_SECOND_EN,
                D1094XX_DAC_STEREO_ROUTE_VALUES, ARRAY_SIZE(D1094XX_DAC_STEREO_ROUTE_VALUES));
            break;

        case D1094XX_AMPLIFIER_GAIN_4_5:
            if ((value & D1094XX_AMPLIFIER_GAIN_4_5_PATH_4_SELECT) == 0)
                return;
            s->output_gains[D1094XX_OUTPUT_MONO] = value & D1094XX_AMPLIFIER_GAIN_4_5_GAIN;
            break;

        case D1094XX_AMPLIFIER_GAIN_7_8:
            if ((value & D1094XX_AMPLIFIER_GAIN_7_8_PATH_7_SELECT) == 0)
                return;
            s->output_gains[D1094XX_OUTPUT_STEREO] = value & D1094XX_AMPLIFIER_GAIN_7_8_GAIN;
            break;

        default:
            return;
    }
    d1094xx_routes_update(s);
}

static int16_t d1094xx_click_sample(int64_t phase, int64_t limit, int64_t step, int duty) {
    int64_t from = MAX(phase, 0);
    int64_t to = MIN(phase + step, limit);
    if (from >= to)
        return 0;

    int64_t width = to - from;
    phase = from % NANOSECONDS_PER_SECOND;
    int64_t high = duty * NANOSECONDS_PER_SECOND / 8;
    int64_t end = phase + width;
    int64_t pulse = MIN(end, high) - MIN(phase, high);
    if (end > NANOSECONDS_PER_SECOND)
        pulse += MIN(end - NANOSECONDS_PER_SECOND, high);

    return (INT16_MAX * pulse + INT16_MIN * (width - pulse)) / step;
}

static void d1094xx_click_stop(D1094XXState *s, int64_t end_ns) {
    s->click.end_ns = end_ns;
    s->regs[D1094XX_MONO_CONTROL] &= ~D1094XX_MONO_CONTROL_KEY_CLICK_EN;
    timer_del(&s->click.timer);
    audio_router_stop(&s->router, D1094XX_INPUT_CLICK, 0);
}

static void d1094xx_click_render(D1094XXState *s, int64_t now) {
    D1094XXClick *click = &s->click;
    uint8_t gain = s->regs[D1094XX_AMPLIFIER_GAIN_2];
    int hz = D1094XX_CLICK_FREQUENCIES[gain >> D1094XX_AMPLIFIER_GAIN_2_TONE_LEVEL_SHIFT];
    int duty = 1 + (s->regs[D1094XX_TONE_CONTROL] >> D1094XX_TONE_CONTROL_MODULATION_SHIFT);
    int64_t step = hz * NANOSECONDS_PER_SECOND / D1094XX_AUDIO_RATE_HZ;
    int64_t elapsed_ns = MIN(now, click->end_ns) - click->epoch_ns;
    uint32_t last = DIV_ROUND_UP(elapsed_ns * D1094XX_AUDIO_RATE_HZ, NANOSECONDS_PER_SECOND);
    bool audible = (s->regs[D1094XX_MONO_CONTROL] & D1094XX_MONO_CONTROL_KEY_CLICK_EN) &&
        (gain & D1094XX_AMPLIFIER_GAIN_2_GAIN) < D1094XX_GAIN_MUTE;

    while (click->frame < last) {
        int16_t frames[D1094XX_AUDIO_RATE_HZ * D1094XX_CLICK_BATCH_MS / 1000] = { 0 };
        size_t count = MIN(last - click->frame, ARRAY_SIZE(frames));
        if (audible) {
            for (size_t i = 0; i < count; i++) {
                int64_t offset_ns = muldiv64(click->frame + i, NANOSECONDS_PER_SECOND, D1094XX_AUDIO_RATE_HZ);
                int64_t phase = click->phase_ncycles + (click->epoch_ns + offset_ns - click->start_ns) * hz;
                frames[i] = d1094xx_click_sample(phase, click->limit_ncycles, step, duty);
            }
        }
        audio_router_write(&s->router, D1094XX_INPUT_CLICK, 0, frames, count);
        click->frame += count;
    }

    if (now >= click->end_ns)
        d1094xx_click_stop(s, click->end_ns);
}

static void d1094xx_click_tick(void *opaque) {
    D1094XXState *s = opaque;
    D1094XXClick *click = &s->click;
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    d1094xx_click_render(s, now);
    if (now < click->end_ns)
        timer_mod_ns(&click->timer, MIN(now + D1094XX_CLICK_BATCH_MS * SCALE_MS, click->end_ns));
}

static uint8_t d1094xx_click_write(D1094XXState *s, uint8_t reg, uint8_t value) {
    D1094XXClick *click = &s->click;
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    if (timer_pending(&click->timer))
        d1094xx_click_render(s, now);
    if (reg == D1094XX_TONE_CONTROL)
        return value & (D1094XX_TONE_CONTROL_MODULATION | D1094XX_TONE_CONTROL_DURATION);

    bool active = s->regs[D1094XX_MONO_CONTROL] & D1094XX_MONO_CONTROL_KEY_CLICK_EN;
    uint8_t gain = s->regs[D1094XX_AMPLIFIER_GAIN_2];
    if (reg == D1094XX_MONO_CONTROL) {
        if (!(value & D1094XX_MONO_CONTROL_KEY_CLICK_EN)) {
            if (active)
                d1094xx_click_stop(s, now);
            return value;
        }
        if (active)
            return value;

        int cycles = s->regs[D1094XX_TONE_CONTROL] & D1094XX_TONE_CONTROL_DURATION;
        if (!cycles)
            return value & ~D1094XX_MONO_CONTROL_KEY_CLICK_EN;

        bool cold = !click->end_ns || now - click->end_ns >= D1094XX_CLICK_IDLE_NS;
        click->start_ns = now + (cold ? D1094XX_CLICK_WAKE_NS : 0);
        click->phase_ncycles = 0;
        click->limit_ncycles = cycles * NANOSECONDS_PER_SECOND;
        click->epoch_ns = now;
        click->frame = 0;
        AudioLineFormat format = {
            .sample_rate_hz = D1094XX_AUDIO_RATE_HZ,
            .channels = 1,
            .burst = true,
            .buffer_ms = D1094XX_CLICK_BUFFER_MS,
        };
        audio_router_start(&s->router, D1094XX_INPUT_CLICK, 0, &format);
    } else {
        if (!active)
            return value;
        if (now > click->start_ns) {
            int old_hz = D1094XX_CLICK_FREQUENCIES[gain >> D1094XX_AMPLIFIER_GAIN_2_TONE_LEVEL_SHIFT];
            click->phase_ncycles += (now - click->start_ns) * old_hz;
            click->start_ns = now;
        }
        gain = value;
    }

    int code = gain & D1094XX_AMPLIFIER_GAIN_2_GAIN;
    int hz = D1094XX_CLICK_FREQUENCIES[gain >> D1094XX_AMPLIFIER_GAIN_2_TONE_LEVEL_SHIFT];
    audio_router_set_gain(&s->router, D1094XX_INPUT_CLICK, 0, D1094XX_CLICK_GAIN_MAX_MB - code * D1094XX_GAIN_STEP_MB);
    click->end_ns = click->start_ns + DIV_ROUND_UP(click->limit_ncycles - click->phase_ncycles, hz);
    timer_mod_ns(&click->timer, MIN(now + D1094XX_CLICK_BATCH_MS * SCALE_MS, click->end_ns));
    return value;
}

static void d1094xx_on_off_handler(void *opaque, int _n, int level) {
    D1094XXState *s = opaque;

    s->on_pressed = level == 0;
    qemu_set_irq(s->on_off_out, !s->on_pressed);
}

static void d1094xx_i2s_configure(I2SSink *sink, const I2SFormat *format) {
    D1094XXState *s = D1094XX(OBJECT(sink));

    if (!format->sample_rate_hz || (format->channels != 1 && format->channels != 2)) {
        s->i2s_channels = 0;
        audio_router_stop(&s->router, D1094XX_INPUT_DAC_MONO, 0);
        audio_router_stop(&s->router, D1094XX_INPUT_DAC_STEREO, 0);
        return;
    }
    s->i2s_channels = format->channels;
    AudioLineFormat line = {
        .sample_rate_hz = format->sample_rate_hz,
        .channels = 1,
        .buffer_ms = D1094XX_STREAM_BUFFER_MS,
    };
    audio_router_start(&s->router, D1094XX_INPUT_DAC_MONO, 0, &line);
    line.channels = format->channels;
    audio_router_start(&s->router, D1094XX_INPUT_DAC_STEREO, 0, &line);
}

static void d1094xx_i2s_write(I2SSink *sink, const int16_t *samples, size_t frame_count) {
    D1094XXState *s = D1094XX(OBJECT(sink));
    if (!s->i2s_channels)
        return;

    uint8_t dac_control = s->regs[D1094XX_DAC_CONTROL];
    bool both_words_enabled = dac_control & D1094XX_DAC_CONTROL_EN;
    bool second_word_enabled = both_words_enabled || ((dac_control & D1094XX_DAC_CONTROL_SECOND_EN) &&
        (s->regs[D1094XX_SWITCH_MUX_5] & D1094XX_SWITCH_MUX_5_SECOND_EN));
    if (!second_word_enabled) {
        static const int16_t silence[512];
        size_t capacity = ARRAY_SIZE(silence) / s->i2s_channels;
        while (frame_count) {
            size_t count = MIN(frame_count, capacity);
            if (s->dac_stereo_outputs)
                audio_router_write(&s->router, D1094XX_INPUT_DAC_STEREO, 0, silence, count);
            if (s->dac_mono_slots)
                audio_router_write(&s->router, D1094XX_INPUT_DAC_MONO, 0, silence, count);
            frame_count -= count;
        }
        return;
    }

    if (s->dac_stereo_outputs)
        audio_router_write(&s->router, D1094XX_INPUT_DAC_STEREO, 0, samples, frame_count);
    if (!s->dac_mono_slots)
        return;

    bool first = both_words_enabled && (s->dac_mono_slots & D1094XX_SWITCH_MUX_4_FIRST_WORD);
    bool second = s->dac_mono_slots & D1094XX_SWITCH_MUX_4_SECOND_WORD;
    bool second_mux = (s->dac_mono_slots & D1094XX_SWITCH_MUX_4_SECOND_WORD_MUX) &&
        s->regs[D1094XX_MUX_INPUT] == D1094XX_MUX_INPUT_VALUE_SECOND_WORD;
    int second_paths = second + second_mux;
    while (frame_count) {
        int16_t mono[256];
        size_t count = MIN(frame_count, ARRAY_SIZE(mono));
        for (size_t i = 0; i < count; i++) {
            const int16_t *frame = samples + i * s->i2s_channels;
            int sum = first ? frame[0] : 0;
            sum += second_paths * frame[s->i2s_channels - 1];
            mono[i] = MIN(MAX(sum, INT16_MIN), INT16_MAX);
        }
        audio_router_write(&s->router, D1094XX_INPUT_DAC_MONO, 0, mono, count);
        samples += count * s->i2s_channels;
        frame_count -= count;
    }
}

/* With TX_EXT_CLOCK clear the PMIC drives TXCLO and TXWAO at the rate of the ADC. */
static void d1094xx_update_capture_clock(D1094XXState *s) {
    static const uint16_t SAMPLE_RATES_HZ[] = { 8000, 11025, 12000, 16000, 22050, 24000, 32000, 44100, 48000 };
    uint32_t rate_code = s->regs[D1094XX_SAMPLE_RATE] & D1094XX_SAMPLE_RATE_ADC;
    bool is_master = s->powered && (s->regs[D1094XX_ADC_CONTROL] & D1094XX_ADC_CONTROL_EN) &&
        !(s->regs[D1094XX_STEREO_MODE] & D1094XX_STEREO_MODE_TX_EXT_CLOCK) &&
        rate_code < ARRAY_SIZE(SAMPLE_RATES_HZ);

    i2s_source_port_set_clock(&s->i2s_tx_port, is_master ? SAMPLE_RATES_HZ[rate_code] : 0);
}

static void d1094xx_capture_configure(I2SSource *source, const I2SFormat *format) {
    D1094XXState *s = D1094XX(OBJECT(source));

    if (!format->sample_rate_hz || (format->channels != 1 && format->channels != 2)) {
        if (s->capture_channels)
            audio_input_stop(s->mic1);
        s->capture_channels = 0;
        return;
    }
    s->capture_channels = format->channels;
    audio_input_start(s->mic1, format->sample_rate_hz);
}

static int64_t d1094xx_adc_noise_q16(D1094XXState *s) {
    int64_t sum = 0;
    for (int i = 0; i < D1094XX_ADC_NOISE_UNIFORMS; i++) {
        uint32_t x = s->adc_noise_state;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        s->adc_noise_state = x;
        sum += (int32_t) (x >> 16) - 0x8000;
    }
    return (sum * D1094XX_ADC_NOISE_Q16) >> 16;
}

static size_t d1094xx_capture_read(I2SSource *source, int16_t *samples, size_t frame_capacity) {
    D1094XXState *s = D1094XX(OBJECT(source));
    if (!s->capture_channels)
        return 0;

    for (size_t done = 0; done < frame_capacity;) {
        int16_t mic[256];
        size_t count = MIN(frame_capacity - done, ARRAY_SIZE(mic));
        audio_input_read(s->mic1, mic, count);
        for (size_t i = 0; i < count; i++) {
            int64_t sample = 0;
            if (s->adc_enabled) {
                int64_t value_q16 = (mic[i] * s->mic_gain_q16) + d1094xx_adc_noise_q16(s);
                sample = MIN(MAX((value_q16 + (1 << 15)) >> 16, INT16_MIN), INT16_MAX);
            }
            for (uint32_t channel = 0; channel < s->capture_channels; channel++)
                samples[(done + i) * s->capture_channels + channel] = sample;
        }
        done += count;
    }
    return frame_capacity;
}

static const uint8_t *d1094xx_get_reset_regs(uint32_t revision) {
    switch (revision) {
        case 0xEC:
            return D1094EC_RESET_REGS;
        case 0xED:
            return D1094ED_RESET_REGS;
        case 0xDB:
            return D1094DB_RESET_REGS;
        case 0xBB:
            return D1094BB_RESET_REGS;
        case 0xAA:
            return D1601AA_RESET_REGS;
        default:
            return NULL;
    }
}

static bool d1094xx_supply_has_register_control(const D1094XXState *s, D1094XXSupply supply) {
    uint8_t control = s->regs[D1094XX_SUPPLY_ENABLE_3];
    switch (supply) {
        case D1094XX_SUPPLY_VRF1:
            return (control & D1094XX_SUPPLY_ENABLE_3_VRF1_CONTROL) == D1094XX_SUPPLY_ENABLE_3_VRF1_CONTROL_REGISTER;
        case D1094XX_SUPPLY_VRF2:
            return (control & D1094XX_SUPPLY_ENABLE_3_VRF2_CONTROL) == D1094XX_SUPPLY_ENABLE_3_VRF2_CONTROL_REGISTER;
        case D1094XX_SUPPLY_VRF3:
            return (control & D1094XX_SUPPLY_ENABLE_3_VRF3_CONTROL) == D1094XX_SUPPLY_ENABLE_3_VRF3_CONTROL_REGISTER;
        default:
            return true;
    }
}

static bool d1094xx_supply_is_on(const D1094XXState *s, D1094XXSupply supply) {
    uint8_t enable_1 = s->regs[D1094XX_SUPPLY_ENABLE_1];
    uint8_t enable_2 = s->regs[D1094XX_SUPPLY_ENABLE_2];
    uint8_t enable_3 = s->regs[D1094XX_SUPPLY_ENABLE_3];

    if (!s->powered)
        return false;

    switch (supply) {
        case D1094XX_SUPPLY_VREG1:
            return enable_1 & D1094XX_SUPPLY_ENABLE_1_VREG1_EN;
        case D1094XX_SUPPLY_VREG2A:
        case D1094XX_SUPPLY_VREG3:
            return true;
        case D1094XX_SUPPLY_VREG2B:
            return enable_1 & D1094XX_SUPPLY_ENABLE_1_VREG2B_EN;
        case D1094XX_SUPPLY_VREGMEM1:
            return enable_1 & D1094XX_SUPPLY_ENABLE_1_VREGMEM1_EN;
        case D1094XX_SUPPLY_VREGMEM2:
            return enable_1 & D1094XX_SUPPLY_ENABLE_1_VREGMEM2_EN;
        case D1094XX_SUPPLY_VSIMREGA:
            return enable_1 & D1094XX_SUPPLY_ENABLE_1_VSIMREGA_EN;
        case D1094XX_SUPPLY_VSIMREGB:
            return enable_1 & D1094XX_SUPPLY_ENABLE_1_VSIMREGB_EN;
        case D1094XX_SUPPLY_VAUDREGA:
            return enable_1 & D1094XX_SUPPLY_ENABLE_1_VAUDREGA_EN;
        case D1094XX_SUPPLY_VAUDREGB:
            return enable_1 & D1094XX_SUPPLY_ENABLE_1_VAUDREGB_EN;
        case D1094XX_SUPPLY_VREGUSB:
            return enable_2 & D1094XX_SUPPLY_ENABLE_2_VREGUSB_EN;
        case D1094XX_SUPPLY_USBHS1:
            return enable_2 & D1094XX_SUPPLY_ENABLE_2_USBHS1_EN;
        case D1094XX_SUPPLY_BOOST_OUT:
            return s->revision == 0xAA && (enable_2 & D1094XX_SUPPLY_ENABLE_2_VBOOST_EN);
        case D1094XX_SUPPLY_VBUCK:
            return enable_2 & D1094XX_SUPPLY_ENABLE_2_VBUCK_EN;
        case D1094XX_SUPPLY_MICBIAS:
            if (s->revision == 0xDB)
                return enable_2 & D1094XX_SUPPLY_ENABLE_2_MICBIAS_EN;
            return s->regs[D1094XX_SWITCH_MUX_2] & D1094XX_SWITCH_MUX_2_MICBIAS_EN;
        case D1094XX_SUPPLY_VIBRA:
            return s->regs[D1094XX_VIBRA] != 0;
        case D1094XX_SUPPLY_VRF1:
            if (d1094xx_supply_has_register_control(s, supply))
                return enable_3 & D1094XX_SUPPLY_ENABLE_3_VRF1_EN;
            return s->enable_pins[D1094XX_ENABLE_SLEEP1_N].level ||
                s->enable_pins[D1094XX_ENABLE_SLEEP2_N].level;
        case D1094XX_SUPPLY_VRF2:
            if (d1094xx_supply_has_register_control(s, supply))
                return enable_3 & D1094XX_SUPPLY_ENABLE_3_VRF2_EN;
            return s->enable_pins[D1094XX_ENABLE_RF2EN].level;
        case D1094XX_SUPPLY_VRF3:
            if (d1094xx_supply_has_register_control(s, supply))
                return enable_3 & D1094XX_SUPPLY_ENABLE_3_VRF3_EN;
            return s->enable_pins[D1094XX_ENABLE_RF3EN].level;
        default:
            g_assert_not_reached();
    }
}

static void d1094xx_supply_log(D1094XXState *s, D1094XXSupply supply) {
    const D1094XXSupplyInfo *info = &D1094XX_SUPPLIES[supply];
    const D1094XXSupplyState *state = &s->supply_states[supply];
    const char *control = "";
    if (supply == D1094XX_SUPPLY_VRF1 || supply == D1094XX_SUPPLY_VRF2 || supply == D1094XX_SUPPLY_VRF3)
        control = state->register_control ? ", register control" : ", pin control";

    if (!info->level_mask) {
        DEBUG_LOG(&s->dbg, "supply %s: %s%s\n", info->name, state->on ? "on" : "off", control);
        return;
    }

    uint16_t level_mv = info->level_mv[state->level];
    if (level_mv) {
        DEBUG_LOG(&s->dbg, "supply %s: %s, %u mV%s\n", info->name, state->on ? "on" : "off", level_mv, control);
    } else {
        DEBUG_LOG(&s->dbg, "supply %s: %s, code %u%s\n", info->name, state->on ? "on" : "off", state->level, control);
    }
}

static void d1094xx_mic_update(D1094XXState *s) {
    uint8_t amplifier = s->regs[D1094XX_PP_AMPLIFIER_1];
    uint8_t input = s->regs[D1094XX_SWITCH_MUX_1] & D1094XX_SWITCH_MUX_1_PATH_1_INPUT;
    s->adc_enabled = s->regs[D1094XX_ADC_CONTROL] & D1094XX_ADC_CONTROL_EN;
    bool path_enabled = (amplifier & D1094XX_PP_AMPLIFIER_1_PATH_1_EN) &&
        input == D1094XX_SWITCH_MUX_1_PATH_1_INPUT_MIC1 &&
        s->adc_enabled &&
        s->supply_states[D1094XX_SUPPLY_MICBIAS].on;

    int64_t gain_q16 = 0;
    if (path_enabled) {
        int amplifier_code =
            (amplifier & D1094XX_PP_AMPLIFIER_1_PATH_1_GAIN) >> D1094XX_PP_AMPLIFIER_1_PATH_1_GAIN_SHIFT;
        int route_code = s->regs[D1094XX_PP_ROUTE_1] & D1094XX_PP_ROUTE_1_VALUE;
        int gain_mb = ((amplifier_code - D1094XX_MIC_PP_MAX_CODE) * D1094XX_MIC_PP_STEP_MB) +
            ((route_code - D1094XX_MIC_ROUTE_MAX_CODE) * D1094XX_MIC_ROUTE_STEP_MB);
        gain_q16 = lround(D1094XX_UNITY_GAIN_Q16 * pow(10.0, gain_mb / 2000.0));
    }
    if (gain_q16 == s->mic_gain_q16)
        return;

    s->mic_gain_q16 = gain_q16;
    DEBUG_LOG(&s->dbg, "microphone: %s, gain %.1f dB\n", path_enabled ? "on" : "off",
        gain_q16 ? 20.0 * log10((double) gain_q16 / D1094XX_UNITY_GAIN_Q16) : 0.0);
}

static void d1094xx_supplies_update(D1094XXState *s) {
    for (D1094XXSupply supply = 0; supply < D1094XX_SUPPLY_COUNT; supply++) {
        const D1094XXSupplyInfo *info = &D1094XX_SUPPLIES[supply];
        D1094XXSupplyState state = {
            .on = d1094xx_supply_is_on(s, supply),
            .level = (s->regs[info->level_reg] & info->level_mask) >> info->level_shift,
            .register_control = d1094xx_supply_has_register_control(s, supply),
        };
        D1094XXSupplyState *last = &s->supply_states[supply];
        bool changed = last->on != state.on || last->level != state.level ||
            last->register_control != state.register_control;
        if (s->supplies_logged && !changed)
            continue;

        *last = state;
        qemu_set_irq(s->supplies[supply], state.on);
        d1094xx_supply_log(s, supply);
    }
    s->supplies_logged = true;
    d1094xx_mic_update(s);
    d1094xx_update_capture_clock(s);
}

static void d1094xx_enable_input(void *opaque, int _id, int level) {
    D1094XXEnablePin *pin = opaque;
    pin->level = level != 0;
    if (!device_is_in_reset(DEVICE(pin->s)))
        d1094xx_supplies_update(pin->s);
}

static void d1094xx_power_off(D1094XXState *s, uint8_t reason) {
    timer_del(&s->watchdog);
    s->regs[D1094XX_TURNOFF_REASON] |= reason;
    DEBUG_LOG(&s->dbg, "power-off reason=%02X\n", reason);
    s->powered = false;
    qemu_irq_lower(s->power_on);
    d1094xx_supplies_update(s);
    qemu_irq_lower(s->reset_n);
}

static void d1094xx_watchdog_expire(void *opaque) {
    d1094xx_power_off(opaque, D1094XX_TURNOFF_REASON_WATCHDOG_LATE);
}

static void d1094xx_watchdog_schedule(D1094XXState *s) {
    uint8_t code = s->regs[D1094XX_POWER] & D1094XX_POWER_WDT_TIME;
    timer_mod_ns(&s->watchdog, s->watchdog_edge_ns + (D1094XX_WDOG_PERIOD_NS << code));
}

static void d1094xx_watchdog_input(void *opaque, int _id, int level) {
    D1094XXState *s = opaque;
    if (s->watchdog_level == (level != 0))
        return;

    s->watchdog_level = level != 0;
    if (device_is_in_reset(DEVICE(s)))
        return;

    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    if (timer_pending(&s->watchdog)) {
        if (now >= timer_expire_time_ns(&s->watchdog)) {
            d1094xx_power_off(s, D1094XX_TURNOFF_REASON_WATCHDOG_LATE);
            return;
        }
        if (now - s->watchdog_edge_ns < D1094XX_WDOG_MIN_NS) {
            d1094xx_power_off(s, D1094XX_TURNOFF_REASON_WATCHDOG_EARLY);
            return;
        }
    }

    s->watchdog_edge_ns = now;
    d1094xx_watchdog_schedule(s);
}

static void d1094xx_update_pm_int(D1094XXState *s) {
    qemu_set_irq(s->pm_int, s->charger_event || s->vbus_event);
}

static void d1094xx_update_charger_event(D1094XXState *s) {
    if (s->regs[D1094XX_IRQ_MASK_1] & D1094XX_IRQ_STATUS_1_CHARGER) {
        s->charger_status = s->charger;
        s->charger_event = false;
    } else if (!s->charger_event && s->charger_status != s->charger) {
        s->charger_status = s->charger;
        s->charger_event = true;
    }
    d1094xx_update_pm_int(s);
}

static void d1094xx_set_vbus(void *opaque, int _id, int level) {
    D1094XXState *s = opaque;
    if (s->vbus == (level != 0))
        return;
    s->vbus = level;
    if (!(s->regs[D1094XX_IRQ_MASK_2] & D1094XX_IRQ_STATUS_2_USB_PRESENT))
        s->vbus_event = true;
    d1094xx_update_pm_int(s);
}

static bool d1094xx_get_charger(Object *obj, Error **_errp) {
    return D1094XX(obj)->charger;
}

static void d1094xx_set_charger(Object *obj, bool connected, Error **_errp) {
    D1094XXState *s = D1094XX(obj);
    if (s->charger == connected)
        return;
    s->charger = connected;
    d1094xx_update_charger_event(s);
}

static int d1094xx_event(I2CTarget *target, enum i2c_event _event) {
    D1094XX(OBJECT(target))->wcycle = 0;
    return 0;
}

static uint8_t d1094xx_recv(I2CTarget *target) {
    D1094XXState *s = D1094XX(OBJECT(target));
    uint8_t data = s->regs[s->reg];

    switch (s->reg) {
        case D1094XX_IRQ_STATUS_1:
            if (s->charger_status)
                data |= D1094XX_IRQ_STATUS_1_CHARGER;
            s->charger_event = false;
            d1094xx_update_pm_int(s);
            d1094xx_update_charger_event(s);
            break;
        case D1094XX_IRQ_STATUS_2:
            if (s->vbus)
                data |= D1094XX_IRQ_STATUS_2_USB_PRESENT;
            s->vbus_event = false;
            d1094xx_update_pm_int(s);
            break;
        case D1094XX_TURNOFF_REASON:
            s->regs[s->reg] = 0;
            break;
    }
    DEBUG_IO_READ(&s->dbg, s->reg, 1, data);
    s->reg++;
    return data;
}

static void d1094xx_update_outport(D1094XXState *s) {
    uint8_t control = s->regs[D1094XX_OUTPORT_CONTROL];
    bool output = (control & D1094XX_OUTPORT_CONTROL_MODE) == D1094XX_OUTPORT_CONTROL_MODE_OUTPUT;
    qemu_set_irq(s->outport, output && (control & D1094XX_OUTPORT_CONTROL_LEVEL));
}

static int d1094xx_send(I2CTarget *target, uint8_t data) {
    D1094XXState *s = D1094XX(OBJECT(target));

    if (s->wcycle == 0) {
        s->reg = data;
    } else {
        DEBUG_IO_WRITE(&s->dbg, s->reg, 1, data);
        switch (s->reg) {
            case D1094XX_MONO_CONTROL:
            case D1094XX_AMPLIFIER_GAIN_2:
            case D1094XX_TONE_CONTROL:
                data = d1094xx_click_write(s, s->reg, data);
                break;
        }
        switch (s->reg) {
            case D1094XX_MONO_CONTROL:
            case D1094XX_STEREO_CONTROL:
            case D1094XX_AMPLIFIER_GAIN_0:
                if (timer_pending(&s->ringer.timer))
                    d1094xx_ringer_render(s, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
                break;
        }
        s->regs[s->reg] = data;
        switch (s->reg) {
            case D1094XX_POWER:
                if (data & D1094XX_POWER_POWEROFF) {
                    d1094xx_power_off(s, D1094XX_TURNOFF_REASON_POWEROFF);
                } else if (timer_pending(&s->watchdog)) {
                    d1094xx_watchdog_schedule(s);
                }
                break;
            case D1094XX_IRQ_MASK_1:
                d1094xx_update_charger_event(s);
                break;
            case D1094XX_SUPPLY_ENABLE_1:
            case D1094XX_SUPPLY_ENABLE_2:
            case D1094XX_SUPPLY_ENABLE_3:
            case D1094XX_SUPPLY_VOLTAGE_1:
            case D1094XX_SUPPLY_VOLTAGE_2:
            case D1094XX_SUPPLY_VOLTAGE_3:
            case D1094XX_SWITCH_MUX_2:
            case D1094XX_VIBRA:
                d1094xx_supplies_update(s);
                break;
            case D1094XX_OUTPORT_CONTROL:
                d1094xx_update_outport(s);
                break;
            case D1094XX_PP_AMPLIFIER_1:
            case D1094XX_SWITCH_MUX_1:
            case D1094XX_PP_ROUTE_1:
                d1094xx_mic_update(s);
                break;
            case D1094XX_ADC_CONTROL:
                d1094xx_mic_update(s);
                d1094xx_update_capture_clock(s);
                break;
            case D1094XX_SAMPLE_RATE:
            case D1094XX_STEREO_MODE:
                d1094xx_update_capture_clock(s);
                break;
        }
        d1094xx_audio_register_write(s, s->reg, data);
        s->reg++;
    }
    s->wcycle++;

    return 0;
}

static void d1094xx_reset(DeviceState *dev) {
    D1094XXState *s = D1094XX(dev);

    qemu_set_irq(s->on_off_out, !s->on_pressed);
    s->charger_status = s->charger;
    s->charger_event = false;
    s->vbus_event = false;
    d1094xx_update_pm_int(s);
    s->reg = 0;
    s->wcycle = 0;
    s->i2s_channels = 0;
    if (s->capture_channels)
        audio_input_stop(s->mic1);
    s->capture_channels = 0;
    s->adc_noise_state = D1094XX_ADC_NOISE_SEED;
    timer_del(&s->click.timer);
    s->click.end_ns = 0;
    timer_del(&s->ringer.timer);
    audio_router_reset(&s->router);
    audio_router_set_route(&s->router, D1094XX_OUTPUT_MONO, D1094XX_INPUT_CLICK, true, 0);

    timer_del(&s->watchdog);
    uint8_t reason = s->regs[D1094XX_TURNOFF_REASON];
    memcpy(s->regs, d1094xx_get_reset_regs(s->revision), sizeof(s->regs));
    s->regs[D1094XX_TURNOFF_REASON] = reason;
    qemu_irq_raise(s->reset_n);
    d1094xx_update_outport(s);
    s->powered = true;
    qemu_irq_raise(s->power_on);
    s->supplies_logged = false;
    d1094xx_supplies_update(s);
    s->output_gains[D1094XX_OUTPUT_MONO] = D1094XX_GAIN_MUTE;
    s->output_gains[D1094XX_OUTPUT_STEREO] = D1094XX_GAIN_MUTE;
    for (size_t reg = 0; reg < ARRAY_SIZE(s->regs); reg++)
        d1094xx_audio_register_write(s, reg, s->regs[reg]);
}

static void d1094xx_realize(DeviceState *dev, Error **errp) {
    D1094XXState *s = D1094XX(dev);

    if (!d1094xx_get_reset_regs(s->revision)) {
        error_setg(errp, "Unknown PMIC revision %02X", s->revision);
        return;
    }

    s->regs[D1094XX_TURNOFF_REASON] = d1094xx_get_reset_regs(s->revision)[D1094XX_TURNOFF_REASON];
    debug_channel_init_device_regs(&s->dbg, dev, &d1094xx_debug_regs);
    DEBUG_LOG(&s->dbg, "PMIC revision: %02X\n", s->revision);
}

static void d1094xx_unrealize(DeviceState *dev) {
    D1094XXState *s = D1094XX(dev);
    timer_del(&s->click.timer);
    timer_del(&s->ringer.timer);
    timer_del(&s->watchdog);
    debug_channel_cleanup(&s->dbg);
}

static const Property d1094xx_properties[] = {
    DEFINE_PROP_UINT32("addr", D1094XXState, i2c_address, D1094XX_I2C_ADDR),
    DEFINE_PROP_UINT32("revision", D1094XXState, revision, 0xAA),
};

static void d1094xx_init(Object *obj) {
    DeviceState *dev = DEVICE(obj);
    D1094XXState *s = D1094XX(obj);

    timer_init_ns(&s->ringer.timer, QEMU_CLOCK_VIRTUAL, d1094xx_ringer_tick, s);
    pwm_sink_port_init(&s->ringer.input, dev, "RINGIN", d1094xx_ringin_update);
    pwm_sink_port_add_pin(&s->ringer.input, "RINGIN");
    timer_init_ns(&s->click.timer, QEMU_CLOCK_VIRTUAL, d1094xx_click_tick, s);
    timer_init_ns(&s->watchdog, QEMU_CLOCK_VIRTUAL, d1094xx_watchdog_expire, s);
    qdev_init_gpio_in_named(dev, d1094xx_watchdog_input, "WDOG", 1);
    qdev_init_gpio_out_named(dev, &s->reset_n, "RESET_N", 1);
    qdev_init_gpio_in_named(dev, d1094xx_on_off_handler, "ON_OFF", 1);
    qdev_init_gpio_in_named(dev, d1094xx_set_vbus, "VBUS", 1);
    qdev_init_gpio_out_named(dev, &s->pm_int, "PM_INT", 1);
    qdev_init_gpio_out_named(dev, &s->outport, "OUTPORT", 1);
    qdev_init_gpio_out_named(dev, &s->power_on, "POWER_ON", 1);
    for (D1094XXSupply supply = 0; supply < D1094XX_SUPPLY_COUNT; supply++)
        qdev_init_gpio_out_named(dev, &s->supplies[supply], D1094XX_SUPPLIES[supply].name, 1);
    for (D1094XXEnableInput input = 0; input < D1094XX_ENABLE_COUNT; input++) {
        D1094XXEnablePin *pin = &s->enable_pins[input];
        pin->s = s;
        pin->level = input == D1094XX_ENABLE_SLEEP1_N || input == D1094XX_ENABLE_SLEEP2_N;
        qdev_init_gpio_in_named_with_opaque(dev, d1094xx_enable_input, pin, D1094XX_ENABLE_INPUT_NAMES[input], 1);
    }
    qdev_init_gpio_out_named(dev, &s->on_off_out, "ON_OFF_OUT", 1);
    i2c_target_port_init(&s->i2c_port, dev, "I2C", I2C_TARGET(obj), &s->i2c_address);
    i2c_target_port_add_pins(&s->i2c_port, "SCL", "SDA");
    i2s_sink_port_init(&s->i2s_rx_port, dev, "I2S_RX", I2S_SINK(obj));
    i2s_source_port_init(&s->i2s_tx_port, dev, "I2S_TX", I2S_SOURCE(obj));
    i2s_sink_port_add_pin(&s->i2s_rx_port, "I2S_RX");
    i2s_source_port_add_pin(&s->i2s_tx_port, "I2S_TX");
    s->mic1 = audio_input_bus_init(dev, "MIC1");
    audio_input_bus_add_pins(s->mic1, "MIC1A", "MIC1B");
    s->output_buses[D1094XX_OUTPUT_MONO] = audio_line_bus_init(dev, "MONO");
    s->output_buses[D1094XX_OUTPUT_STEREO] = audio_line_bus_init(dev, "STEREO");
    audio_line_bus_add_pins(s->output_buses[D1094XX_OUTPUT_MONO], "MONO1_OUT", "MONO2_OUT");
    audio_line_bus_add_pins(s->output_buses[D1094XX_OUTPUT_STEREO], "STEREO1_OUT", "STEREO2_OUT");
    audio_router_init(&s->router, s->output_buses, D1094XX_OUTPUT_COUNT, D1094XX_INPUT_COUNT, &s->dbg);
    audio_router_input_init(&s->line_input, dev, "LINE", &s->router, D1094XX_INPUT_LINE);
    audio_line_sink_port_add_pins(&s->line_input.port, "LINEA", "LINEB");
}

static void d1094xx_finalize(Object *obj) {
    D1094XXState *s = D1094XX(obj);
    timer_deinit(&s->ringer.timer);
    timer_deinit(&s->click.timer);
    timer_deinit(&s->watchdog);
    audio_router_cleanup(&s->router);
}

static void d1094xx_class_init(ObjectClass *klass, const void *_data) {
    DeviceClass *dc = DEVICE_CLASS(klass);
    I2CTargetClass *target_class = I2C_TARGET_CLASS(klass);
    I2SSinkClass *sink_class = I2S_SINK_CLASS(klass);
    I2SSourceClass *source_class = I2S_SOURCE_CLASS(klass);

    device_class_set_props(dc, d1094xx_properties);
    object_class_property_add_bool(klass, "charger", d1094xx_get_charger, d1094xx_set_charger);
    dc->realize = d1094xx_realize;
    dc->unrealize = d1094xx_unrealize;
    device_class_set_legacy_reset(dc, d1094xx_reset);
    target_class->event = d1094xx_event;
    target_class->recv = d1094xx_recv;
    target_class->send = d1094xx_send;
    sink_class->configure = d1094xx_i2s_configure;
    sink_class->write = d1094xx_i2s_write;
    source_class->configure = d1094xx_capture_configure;
    source_class->read = d1094xx_capture_read;
    audio_router_sink_class_init(AUDIO_LINE_SINK_CLASS(klass));
}

static const TypeInfo d1094xx_info = {
    .name = TYPE_D1094XX,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(D1094XXState),
    .instance_init = d1094xx_init,
    .instance_finalize = d1094xx_finalize,
    .class_init = d1094xx_class_init,
    .interfaces = (const InterfaceInfo[]) {
        { TYPE_I2C_TARGET },
        { TYPE_I2S_SINK },
        { TYPE_I2S_SOURCE },
        { TYPE_AUDIO_LINE_SINK },
        { NULL },
    },
};

static void d1094xx_register_types(void) {
    type_register_static(&d1094xx_info);
}
type_init(d1094xx_register_types)
