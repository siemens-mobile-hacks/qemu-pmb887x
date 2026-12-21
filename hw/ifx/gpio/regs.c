#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField gpio_clc_fields[] = {
    {"DISR",    MOD_CLC_DISR,   MOD_CLC_DISR_SHIFT, NULL,   0},
    {"DISS",    MOD_CLC_DISS,   MOD_CLC_DISS_SHIFT, NULL,   0},
    {"SPEN",    MOD_CLC_SPEN,   MOD_CLC_SPEN_SHIFT, NULL,   0},
    {"EDIS",    MOD_CLC_EDIS,   MOD_CLC_EDIS_SHIFT, NULL,   0},
    {"SBWE",    MOD_CLC_SBWE,   MOD_CLC_SBWE_SHIFT, NULL,   0},
    {"FSOE",    MOD_CLC_FSOE,   MOD_CLC_FSOE_SHIFT, NULL,   0},
    {"RMC",     MOD_CLC_RMC,    MOD_CLC_RMC_SHIFT,  NULL,   0},
};

static const DebugRegField gpio_id_fields[] = {
    {"REV",     MOD_ID_REV,     MOD_ID_REV_SHIFT,       NULL,   0},
    {"32B",     MOD_ID_32B,     MOD_ID_32B_SHIFT,       NULL,   0},
    {"NUMBER",  MOD_ID_NUMBER,  MOD_ID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugRegValue gpio_gpio_mon_cr1_pdpu_values[] = {
    {"NONE",        GPIO_MON_CR1_PDPU_NONE},
    {"PULLUP",      GPIO_MON_CR1_PDPU_PULLUP},
    {"PULLDOWN",    GPIO_MON_CR1_PDPU_PULLDOWN},
};

static const DebugRegValue gpio_gpio_mon_cr1_enaq_values[] = {
    {"OUTPUT_ENABLED",  GPIO_MON_CR1_ENAQ_OUTPUT_ENABLED},
    {"TRISTATE",        GPIO_MON_CR1_ENAQ_TRISTATE},
};

static const DebugRegField gpio_mon_cr1_fields[] = {
    {"SIGNAL_SELECT",   GPIO_MON_CR1_SIGNAL_SELECT, GPIO_MON_CR1_SIGNAL_SELECT_SHIFT,   NULL,                           0},
    {"BLOCK_SELECT",    GPIO_MON_CR1_BLOCK_SELECT,  GPIO_MON_CR1_BLOCK_SELECT_SHIFT,    NULL,                           0},
    {"PDPU",            GPIO_MON_CR1_PDPU,          GPIO_MON_CR1_PDPU_SHIFT,            gpio_gpio_mon_cr1_pdpu_values,  ARRAY_SIZE(gpio_gpio_mon_cr1_pdpu_values)},
    {"ENAQ",            GPIO_MON_CR1_ENAQ,          GPIO_MON_CR1_ENAQ_SHIFT,            gpio_gpio_mon_cr1_enaq_values,  ARRAY_SIZE(gpio_gpio_mon_cr1_enaq_values)},
};

static const DebugRegValue gpio_gpio_mon_cr2_pdpu_values[] = {
    {"NONE",        GPIO_MON_CR2_PDPU_NONE},
    {"PULLUP",      GPIO_MON_CR2_PDPU_PULLUP},
    {"PULLDOWN",    GPIO_MON_CR2_PDPU_PULLDOWN},
};

static const DebugRegValue gpio_gpio_mon_cr2_enaq_values[] = {
    {"OUTPUT_ENABLED",  GPIO_MON_CR2_ENAQ_OUTPUT_ENABLED},
    {"TRISTATE",        GPIO_MON_CR2_ENAQ_TRISTATE},
};

static const DebugRegField gpio_mon_cr2_fields[] = {
    {"SIGNAL_SELECT",   GPIO_MON_CR2_SIGNAL_SELECT, GPIO_MON_CR2_SIGNAL_SELECT_SHIFT,   NULL,                           0},
    {"BLOCK_SELECT",    GPIO_MON_CR2_BLOCK_SELECT,  GPIO_MON_CR2_BLOCK_SELECT_SHIFT,    NULL,                           0},
    {"PDPU",            GPIO_MON_CR2_PDPU,          GPIO_MON_CR2_PDPU_SHIFT,            gpio_gpio_mon_cr2_pdpu_values,  ARRAY_SIZE(gpio_gpio_mon_cr2_pdpu_values)},
    {"ENAQ",            GPIO_MON_CR2_ENAQ,          GPIO_MON_CR2_ENAQ_SHIFT,            gpio_gpio_mon_cr2_enaq_values,  ARRAY_SIZE(gpio_gpio_mon_cr2_enaq_values)},
};

static const DebugRegValue gpio_gpio_mon_cr3_pdpu_values[] = {
    {"NONE",        GPIO_MON_CR3_PDPU_NONE},
    {"PULLUP",      GPIO_MON_CR3_PDPU_PULLUP},
    {"PULLDOWN",    GPIO_MON_CR3_PDPU_PULLDOWN},
};

static const DebugRegValue gpio_gpio_mon_cr3_enaq_values[] = {
    {"OUTPUT_ENABLED",  GPIO_MON_CR3_ENAQ_OUTPUT_ENABLED},
    {"TRISTATE",        GPIO_MON_CR3_ENAQ_TRISTATE},
};

static const DebugRegField gpio_mon_cr3_fields[] = {
    {"SIGNAL_SELECT",   GPIO_MON_CR3_SIGNAL_SELECT, GPIO_MON_CR3_SIGNAL_SELECT_SHIFT,   NULL,                           0},
    {"BLOCK_SELECT",    GPIO_MON_CR3_BLOCK_SELECT,  GPIO_MON_CR3_BLOCK_SELECT_SHIFT,    NULL,                           0},
    {"PDPU",            GPIO_MON_CR3_PDPU,          GPIO_MON_CR3_PDPU_SHIFT,            gpio_gpio_mon_cr3_pdpu_values,  ARRAY_SIZE(gpio_gpio_mon_cr3_pdpu_values)},
    {"ENAQ",            GPIO_MON_CR3_ENAQ,          GPIO_MON_CR3_ENAQ_SHIFT,            gpio_gpio_mon_cr3_enaq_values,  ARRAY_SIZE(gpio_gpio_mon_cr3_enaq_values)},
};

static const DebugRegValue gpio_gpio_mon_cr4_pdpu_values[] = {
    {"NONE",        GPIO_MON_CR4_PDPU_NONE},
    {"PULLUP",      GPIO_MON_CR4_PDPU_PULLUP},
    {"PULLDOWN",    GPIO_MON_CR4_PDPU_PULLDOWN},
};

static const DebugRegValue gpio_gpio_mon_cr4_enaq_values[] = {
    {"OUTPUT_ENABLED",  GPIO_MON_CR4_ENAQ_OUTPUT_ENABLED},
    {"TRISTATE",        GPIO_MON_CR4_ENAQ_TRISTATE},
};

static const DebugRegField gpio_mon_cr4_fields[] = {
    {"SIGNAL_SELECT",   GPIO_MON_CR4_SIGNAL_SELECT, GPIO_MON_CR4_SIGNAL_SELECT_SHIFT,   NULL,                           0},
    {"BLOCK_SELECT",    GPIO_MON_CR4_BLOCK_SELECT,  GPIO_MON_CR4_BLOCK_SELECT_SHIFT,    NULL,                           0},
    {"PDPU",            GPIO_MON_CR4_PDPU,          GPIO_MON_CR4_PDPU_SHIFT,            gpio_gpio_mon_cr4_pdpu_values,  ARRAY_SIZE(gpio_gpio_mon_cr4_pdpu_values)},
    {"ENAQ",            GPIO_MON_CR4_ENAQ,          GPIO_MON_CR4_ENAQ_SHIFT,            gpio_gpio_mon_cr4_enaq_values,  ARRAY_SIZE(gpio_gpio_mon_cr4_enaq_values)},
};

static const DebugRegValue gpio_gpio_is_values[] = {
    {"NONE",    GPIO_IS_NONE},
    {"ALT0",    GPIO_IS_ALT0},
    {"ALT1",    GPIO_IS_ALT1},
    {"ALT2",    GPIO_IS_ALT2},
    {"ALT3",    GPIO_IS_ALT3},
    {"ALT4",    GPIO_IS_ALT4},
    {"ALT5",    GPIO_IS_ALT5},
    {"ALT6",    GPIO_IS_ALT6},
};

static const DebugRegValue gpio_gpio_os_values[] = {
    {"NONE",    GPIO_OS_NONE},
    {"ALT0",    GPIO_OS_ALT0},
    {"ALT1",    GPIO_OS_ALT1},
    {"ALT2",    GPIO_OS_ALT2},
    {"ALT3",    GPIO_OS_ALT3},
    {"ALT4",    GPIO_OS_ALT4},
    {"ALT5",    GPIO_OS_ALT5},
    {"ALT6",    GPIO_OS_ALT6},
};

static const DebugRegValue gpio_gpio_ps_values[] = {
    {"ALT",     GPIO_PS_ALT},
    {"MANUAL",  GPIO_PS_MANUAL},
};

static const DebugRegValue gpio_gpio_data_values[] = {
    {"LOW",     GPIO_DATA_LOW},
    {"HIGH",    GPIO_DATA_HIGH},
};

static const DebugRegValue gpio_gpio_dir_values[] = {
    {"IN",  GPIO_DIR_IN},
    {"OUT", GPIO_DIR_OUT},
};

static const DebugRegValue gpio_gpio_ppen_values[] = {
    {"PUSHPULL",    GPIO_PPEN_PUSHPULL},
    {"OPENDRAIN",   GPIO_PPEN_OPENDRAIN},
};

static const DebugRegValue gpio_gpio_pdpu_values[] = {
    {"NONE",        GPIO_PDPU_NONE},
    {"PULLUP",      GPIO_PDPU_PULLUP},
    {"PULLDOWN",    GPIO_PDPU_PULLDOWN},
};

static const DebugRegValue gpio_gpio_enaq_values[] = {
    {"OFF",             GPIO_ENAQ_OFF},
    {"OUTPUT_ENABLED",  GPIO_ENAQ_OUTPUT_ENABLED},
    {"ON",              GPIO_ENAQ_ON},
    {"TRISTATE",        GPIO_ENAQ_TRISTATE},
};

static const DebugRegField gpio_pin_fields[] = {
    {"IS",      GPIO_IS,    GPIO_IS_SHIFT,      gpio_gpio_is_values,    ARRAY_SIZE(gpio_gpio_is_values)},
    {"OS",      GPIO_OS,    GPIO_OS_SHIFT,      gpio_gpio_os_values,    ARRAY_SIZE(gpio_gpio_os_values)},
    {"PS",      GPIO_PS,    GPIO_PS_SHIFT,      gpio_gpio_ps_values,    ARRAY_SIZE(gpio_gpio_ps_values)},
    {"DATA",    GPIO_DATA,  GPIO_DATA_SHIFT,    gpio_gpio_data_values,  ARRAY_SIZE(gpio_gpio_data_values)},
    {"DIR",     GPIO_DIR,   GPIO_DIR_SHIFT,     gpio_gpio_dir_values,   ARRAY_SIZE(gpio_gpio_dir_values)},
    {"PPEN",    GPIO_PPEN,  GPIO_PPEN_SHIFT,    gpio_gpio_ppen_values,  ARRAY_SIZE(gpio_gpio_ppen_values)},
    {"PDPU",    GPIO_PDPU,  GPIO_PDPU_SHIFT,    gpio_gpio_pdpu_values,  ARRAY_SIZE(gpio_gpio_pdpu_values)},
    {"ENAQ",    GPIO_ENAQ,  GPIO_ENAQ_SHIFT,    gpio_gpio_enaq_values,  ARRAY_SIZE(gpio_gpio_enaq_values)},
};

static const DebugReg gpio_regs[] = {
    {"CLC",     GPIO_CLC,       gpio_clc_fields,        ARRAY_SIZE(gpio_clc_fields)},
    {"ID",      GPIO_ID,        gpio_id_fields,         ARRAY_SIZE(gpio_id_fields)},
    {"MON_CR1", GPIO_MON_CR1,   gpio_mon_cr1_fields,    ARRAY_SIZE(gpio_mon_cr1_fields)},
    {"MON_CR2", GPIO_MON_CR2,   gpio_mon_cr2_fields,    ARRAY_SIZE(gpio_mon_cr2_fields)},
    {"MON_CR3", GPIO_MON_CR3,   gpio_mon_cr3_fields,    ARRAY_SIZE(gpio_mon_cr3_fields)},
    {"MON_CR4", GPIO_MON_CR4,   gpio_mon_cr4_fields,    ARRAY_SIZE(gpio_mon_cr4_fields)},
    {"PIN0",    GPIO_PIN0,      gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN1",    GPIO_PIN1,      gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN2",    GPIO_PIN2,      gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN3",    GPIO_PIN3,      gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN4",    GPIO_PIN4,      gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN5",    GPIO_PIN5,      gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN6",    GPIO_PIN6,      gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN7",    GPIO_PIN7,      gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN8",    GPIO_PIN8,      gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN9",    GPIO_PIN9,      gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN10",   GPIO_PIN10,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN11",   GPIO_PIN11,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN12",   GPIO_PIN12,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN13",   GPIO_PIN13,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN14",   GPIO_PIN14,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN15",   GPIO_PIN15,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN16",   GPIO_PIN16,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN17",   GPIO_PIN17,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN18",   GPIO_PIN18,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN19",   GPIO_PIN19,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN20",   GPIO_PIN20,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN21",   GPIO_PIN21,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN22",   GPIO_PIN22,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN23",   GPIO_PIN23,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN24",   GPIO_PIN24,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN25",   GPIO_PIN25,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN26",   GPIO_PIN26,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN27",   GPIO_PIN27,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN28",   GPIO_PIN28,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN29",   GPIO_PIN29,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN30",   GPIO_PIN30,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN31",   GPIO_PIN31,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN32",   GPIO_PIN32,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN33",   GPIO_PIN33,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN34",   GPIO_PIN34,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN35",   GPIO_PIN35,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN36",   GPIO_PIN36,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN37",   GPIO_PIN37,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN38",   GPIO_PIN38,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN39",   GPIO_PIN39,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN40",   GPIO_PIN40,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN41",   GPIO_PIN41,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN42",   GPIO_PIN42,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN43",   GPIO_PIN43,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN44",   GPIO_PIN44,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN45",   GPIO_PIN45,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN46",   GPIO_PIN46,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN47",   GPIO_PIN47,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN48",   GPIO_PIN48,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN49",   GPIO_PIN49,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN50",   GPIO_PIN50,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN51",   GPIO_PIN51,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN52",   GPIO_PIN52,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN53",   GPIO_PIN53,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN54",   GPIO_PIN54,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN55",   GPIO_PIN55,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN56",   GPIO_PIN56,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN57",   GPIO_PIN57,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN58",   GPIO_PIN58,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN59",   GPIO_PIN59,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN60",   GPIO_PIN60,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN61",   GPIO_PIN61,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN62",   GPIO_PIN62,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN63",   GPIO_PIN63,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN64",   GPIO_PIN64,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN65",   GPIO_PIN65,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN66",   GPIO_PIN66,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN67",   GPIO_PIN67,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN68",   GPIO_PIN68,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN69",   GPIO_PIN69,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN70",   GPIO_PIN70,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN71",   GPIO_PIN71,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN72",   GPIO_PIN72,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN73",   GPIO_PIN73,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN74",   GPIO_PIN74,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN75",   GPIO_PIN75,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN76",   GPIO_PIN76,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN77",   GPIO_PIN77,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN78",   GPIO_PIN78,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN79",   GPIO_PIN79,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN80",   GPIO_PIN80,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN81",   GPIO_PIN81,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN82",   GPIO_PIN82,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN83",   GPIO_PIN83,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN84",   GPIO_PIN84,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN85",   GPIO_PIN85,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN86",   GPIO_PIN86,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN87",   GPIO_PIN87,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN88",   GPIO_PIN88,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN89",   GPIO_PIN89,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN90",   GPIO_PIN90,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN91",   GPIO_PIN91,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN92",   GPIO_PIN92,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN93",   GPIO_PIN93,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN94",   GPIO_PIN94,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN95",   GPIO_PIN95,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN96",   GPIO_PIN96,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN97",   GPIO_PIN97,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN98",   GPIO_PIN98,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN99",   GPIO_PIN99,     gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN100",  GPIO_PIN100,    gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN101",  GPIO_PIN101,    gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN102",  GPIO_PIN102,    gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN103",  GPIO_PIN103,    gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN104",  GPIO_PIN104,    gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN105",  GPIO_PIN105,    gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN106",  GPIO_PIN106,    gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN107",  GPIO_PIN107,    gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN108",  GPIO_PIN108,    gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN109",  GPIO_PIN109,    gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN110",  GPIO_PIN110,    gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN111",  GPIO_PIN111,    gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN112",  GPIO_PIN112,    gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
    {"PIN113",  GPIO_PIN113,    gpio_pin_fields,        ARRAY_SIZE(gpio_pin_fields)},
};

const DebugRegs ifx_gpio_debug_regs = {
    .regs = gpio_regs,
    .count = ARRAY_SIZE(gpio_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
