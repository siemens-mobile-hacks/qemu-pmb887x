#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegValue camera_camera_ctrlclock_foscmod_values[] = {
    {"CLK_12MHZ",   CAMERA_CTRLCLOCK_FOSCMOD_CLK_12MHZ},
    {"CLK_6MHZ",    CAMERA_CTRLCLOCK_FOSCMOD_CLK_6MHZ},
    {"CLK_9_6MHZ",  CAMERA_CTRLCLOCK_FOSCMOD_CLK_9_6MHZ},
    {"CLK_24MHZ",   CAMERA_CTRLCLOCK_FOSCMOD_CLK_24MHZ},
    {"CLK_8MHZ",    CAMERA_CTRLCLOCK_FOSCMOD_CLK_8MHZ},
};

static const DebugRegValue camera_camera_ctrlclock_polclk_values[] = {
    {"RISING",  CAMERA_CTRLCLOCK_POLCLK_RISING},
    {"FALLING", CAMERA_CTRLCLOCK_POLCLK_FALLING},
};

static const DebugRegField camera_ctrlclock_fields[] = {
    {"FOSCMOD",     CAMERA_CTRLCLOCK_FOSCMOD,       CAMERA_CTRLCLOCK_FOSCMOD_SHIFT,     camera_camera_ctrlclock_foscmod_values, ARRAY_SIZE(camera_camera_ctrlclock_foscmod_values)},
    {"POLCLK",      CAMERA_CTRLCLOCK_POLCLK,        CAMERA_CTRLCLOCK_POLCLK_SHIFT,      camera_camera_ctrlclock_polclk_values,  ARRAY_SIZE(camera_camera_ctrlclock_polclk_values)},
    {"CAMEXCLK_EN", CAMERA_CTRLCLOCK_CAMEXCLK_EN,   CAMERA_CTRLCLOCK_CAMEXCLK_EN_SHIFT, NULL,                                   0},
    {"MCLK_EN",     CAMERA_CTRLCLOCK_MCLK_EN,       CAMERA_CTRLCLOCK_MCLK_EN_SHIFT,     NULL,                                   0},
    {"DPLL_EN",     CAMERA_CTRLCLOCK_DPLL_EN,       CAMERA_CTRLCLOCK_DPLL_EN_SHIFT,     NULL,                                   0},
    {"LCLK_EN",     CAMERA_CTRLCLOCK_LCLK_EN,       CAMERA_CTRLCLOCK_LCLK_EN_SHIFT,     NULL,                                   0},
};

static const DebugRegField camera_it_status_fields[] = {
    {"V_UP",            CAMERA_IT_STATUS_V_UP,          CAMERA_IT_STATUS_V_UP_SHIFT,            NULL,   0},
    {"V_DOWN",          CAMERA_IT_STATUS_V_DOWN,        CAMERA_IT_STATUS_V_DOWN_SHIFT,          NULL,   0},
    {"H_UP",            CAMERA_IT_STATUS_H_UP,          CAMERA_IT_STATUS_H_UP_SHIFT,            NULL,   0},
    {"H_DOWN",          CAMERA_IT_STATUS_H_DOWN,        CAMERA_IT_STATUS_H_DOWN_SHIFT,          NULL,   0},
    {"FIFO_FULL",       CAMERA_IT_STATUS_FIFO_FULL,     CAMERA_IT_STATUS_FIFO_FULL_SHIFT,       NULL,   0},
    {"DATA_TRANSFER",   CAMERA_IT_STATUS_DATA_TRANSFER, CAMERA_IT_STATUS_DATA_TRANSFER_SHIFT,   NULL,   0},
};

static const DebugRegValue camera_camera_mode_ordercamd_values[] = {
    {"NOT_SWAPPED", CAMERA_MODE_ORDERCAMD_NOT_SWAPPED},
    {"SWAPPED",     CAMERA_MODE_ORDERCAMD_SWAPPED},
};

static const DebugRegField camera_mode_fields[] = {
    {"ORDERCAMD",       CAMERA_MODE_ORDERCAMD,      CAMERA_MODE_ORDERCAMD_SHIFT,    camera_camera_mode_ordercamd_values,    ARRAY_SIZE(camera_camera_mode_ordercamd_values)},
    {"EN_V_UP",         CAMERA_MODE_EN_V_UP,        CAMERA_MODE_EN_V_UP_SHIFT,      NULL,                                   0},
    {"EN_V_DOWN",       CAMERA_MODE_EN_V_DOWN,      CAMERA_MODE_EN_V_DOWN_SHIFT,    NULL,                                   0},
    {"EN_H_UP",         CAMERA_MODE_EN_H_UP,        CAMERA_MODE_EN_H_UP_SHIFT,      NULL,                                   0},
    {"EN_H_DOWN",       CAMERA_MODE_EN_H_DOWN,      CAMERA_MODE_EN_H_DOWN_SHIFT,    NULL,                                   0},
    {"DMA",             CAMERA_MODE_DMA,            CAMERA_MODE_DMA_SHIFT,          NULL,                                   0},
    {"THRESHOLD",       CAMERA_MODE_THRESHOLD,      CAMERA_MODE_THRESHOLD_SHIFT,    NULL,                                   0},
    {"EN_NIRQ",         CAMERA_MODE_EN_NIRQ,        CAMERA_MODE_EN_NIRQ_SHIFT,      NULL,                                   0},
    {"EN_FIFO_FULL",    CAMERA_MODE_EN_FIFO_FULL,   CAMERA_MODE_EN_FIFO_FULL_SHIFT, NULL,                                   0},
    {"RAZ_FIFO",        CAMERA_MODE_RAZ_FIFO,       CAMERA_MODE_RAZ_FIFO_SHIFT,     NULL,                                   0},
};

static const DebugRegField camera_status_fields[] = {
    {"VSTATUS", CAMERA_STATUS_VSTATUS,  CAMERA_STATUS_VSTATUS_SHIFT,    NULL,   0},
    {"HSTATUS", CAMERA_STATUS_HSTATUS,  CAMERA_STATUS_HSTATUS_SHIFT,    NULL,   0},
};

static const DebugRegField camera_gpio_fields[] = {
    {"CAM_RST", CAMERA_GPIO_CAM_RST,    CAMERA_GPIO_CAM_RST_SHIFT,  NULL,   0},
};

static const DebugRegField camera_peak_counter_fields[] = {
    {"PEAK_COUNTER",    CAMERA_PEAK_COUNTER_PEAK_COUNTER,   CAMERA_PEAK_COUNTER_PEAK_COUNTER_SHIFT, NULL,   0},
};

static const DebugReg camera_regs[] = {
    {"CTRLCLOCK",       CAMERA_CTRLCLOCK,       camera_ctrlclock_fields,    ARRAY_SIZE(camera_ctrlclock_fields)},
    {"IT_STATUS",       CAMERA_IT_STATUS,       camera_it_status_fields,    ARRAY_SIZE(camera_it_status_fields)},
    {"MODE",            CAMERA_MODE,            camera_mode_fields,         ARRAY_SIZE(camera_mode_fields)},
    {"STATUS",          CAMERA_STATUS,          camera_status_fields,       ARRAY_SIZE(camera_status_fields)},
    {"CAMDATA",         CAMERA_CAMDATA,         NULL,                       0},
    {"GPIO",            CAMERA_GPIO,            camera_gpio_fields,         ARRAY_SIZE(camera_gpio_fields)},
    {"PEAK_COUNTER",    CAMERA_PEAK_COUNTER,    camera_peak_counter_fields, ARRAY_SIZE(camera_peak_counter_fields)},
};

const DebugRegs ti_camera_debug_regs = {
    .regs = camera_regs,
    .count = ARRAY_SIZE(camera_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
