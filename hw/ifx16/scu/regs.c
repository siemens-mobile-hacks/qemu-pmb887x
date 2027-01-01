#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField scu_id_fields[] = {
    {"REV",     MOD16_ID_REV,       MOD16_ID_REV_SHIFT,     NULL,   0},
    {"NUMBER",  MOD16_ID_NUMBER,    MOD16_ID_NUMBER_SHIFT,  NULL,   0},
};

static const DebugRegValue scu_scu_emu_id_value_values[] = {
    {"QEMU",    SCU_EMU_ID_VALUE_QEMU},
};

static const DebugRegField scu_emu_id_fields[] = {
    {"VALUE",   SCU_EMU_ID_VALUE,   SCU_EMU_ID_VALUE_SHIFT, scu_scu_emu_id_value_values,    ARRAY_SIZE(scu_scu_emu_id_value_values)},
};

static const DebugRegValue scu_scu_idmem2_type_values[] = {
    {"ROMLESS",     SCU_IDMEM2_TYPE_ROMLESS},
    {"MASK_ROM",    SCU_IDMEM2_TYPE_MASK_ROM},
    {"EPROM",       SCU_IDMEM2_TYPE_EPROM},
    {"FLASH",       SCU_IDMEM2_TYPE_FLASH},
    {"OTP",         SCU_IDMEM2_TYPE_OTP},
};

static const DebugRegField scu_idmem2_fields[] = {
    {"SIZE",    SCU_IDMEM2_SIZE,    SCU_IDMEM2_SIZE_SHIFT,  NULL,                       0},
    {"TYPE",    SCU_IDMEM2_TYPE,    SCU_IDMEM2_TYPE_SHIFT,  scu_scu_idmem2_type_values, ARRAY_SIZE(scu_scu_idmem2_type_values)},
};

static const DebugRegValue scu_scu_idmem_type_values[] = {
    {"ROMLESS",     SCU_IDMEM_TYPE_ROMLESS},
    {"MASK_ROM",    SCU_IDMEM_TYPE_MASK_ROM},
    {"EPROM",       SCU_IDMEM_TYPE_EPROM},
    {"FLASH",       SCU_IDMEM_TYPE_FLASH},
    {"OTP",         SCU_IDMEM_TYPE_OTP},
};

static const DebugRegField scu_idmem_fields[] = {
    {"SIZE",    SCU_IDMEM_SIZE, SCU_IDMEM_SIZE_SHIFT,   NULL,                       0},
    {"TYPE",    SCU_IDMEM_TYPE, SCU_IDMEM_TYPE_SHIFT,   scu_scu_idmem_type_values,  ARRAY_SIZE(scu_scu_idmem_type_values)},
};

static const DebugRegField scu_idchip_fields[] = {
    {"REVISION",    SCU_IDCHIP_REVISION,    SCU_IDCHIP_REVISION_SHIFT,  NULL,   0},
    {"CHIPID",      SCU_IDCHIP_CHIPID,      SCU_IDCHIP_CHIPID_SHIFT,    NULL,   0},
};

static const DebugRegField scu_idmanuf_fields[] = {
    {"DEPT",    SCU_IDMANUF_DEPT,   SCU_IDMANUF_DEPT_SHIFT,     NULL,   0},
    {"MANUF",   SCU_IDMANUF_MANUF,  SCU_IDMANUF_MANUF_SHIFT,    NULL,   0},
};

static const DebugRegField scu_scuslc_fields[] = {
    {"COMMAND", SCU_SCUSLC_COMMAND, SCU_SCUSLC_COMMAND_SHIFT,   NULL,   0},
};

static const DebugRegValue scu_scu_scusls_sl_values[] = {
    {"UNPROTECTED",     SCU_SCUSLS_SL_UNPROTECTED},
    {"LOW_PROTECTED",   SCU_SCUSLS_SL_LOW_PROTECTED},
    {"WRITE_PROTECTED", SCU_SCUSLS_SL_WRITE_PROTECTED},
};

static const DebugRegValue scu_scu_scusls_state_values[] = {
    {"WAIT_COMMAND0",   SCU_SCUSLS_STATE_WAIT_COMMAND0},
    {"WAIT_COMMAND1",   SCU_SCUSLS_STATE_WAIT_COMMAND1},
    {"WAIT_COMMAND2",   SCU_SCUSLS_STATE_WAIT_COMMAND2},
    {"WAIT_COMMAND3",   SCU_SCUSLS_STATE_WAIT_COMMAND3},
    {"UNLOCKED",        SCU_SCUSLS_STATE_UNLOCKED},
};

static const DebugRegField scu_scusls_fields[] = {
    {"PASSWORD",    SCU_SCUSLS_PASSWORD,    SCU_SCUSLS_PASSWORD_SHIFT,  NULL,                           0},
    {"SL",          SCU_SCUSLS_SL,          SCU_SCUSLS_SL_SHIFT,        scu_scu_scusls_sl_values,       ARRAY_SIZE(scu_scu_scusls_sl_values)},
    {"STATE",       SCU_SCUSLS_STATE,       SCU_SCUSLS_STATE_SHIFT,     scu_scu_scusls_state_values,    ARRAY_SIZE(scu_scu_scusls_state_values)},
};

static const DebugRegField scu_rp0h_fields[] = {
    {"WRC",     SCU_RP0H_WRC,       SCU_RP0H_WRC_SHIFT,     NULL,   0},
    {"CSSEL",   SCU_RP0H_CSSEL,     SCU_RP0H_CSSEL_SHIFT,   NULL,   0},
    {"SALSEL",  SCU_RP0H_SALSEL,    SCU_RP0H_SALSEL_SHIFT,  NULL,   0},
};

static const DebugRegField scu_rp0l_fields[] = {
    {"BUSTYP",  SCU_RP0L_BUSTYP,    SCU_RP0L_BUSTYP_SHIFT,  NULL,   0},
};

static const DebugRegValue scu_scu_exicon_exi0es_values[] = {
    {"DISABLED",    SCU_EXICON_EXI0ES_DISABLED},
    {"RISING_EDGE", SCU_EXICON_EXI0ES_RISING_EDGE},
};

static const DebugRegValue scu_scu_exicon_exi1es_values[] = {
    {"DISABLED",    SCU_EXICON_EXI1ES_DISABLED},
    {"RISING_EDGE", SCU_EXICON_EXI1ES_RISING_EDGE},
};

static const DebugRegValue scu_scu_exicon_exi2es_values[] = {
    {"DISABLED",    SCU_EXICON_EXI2ES_DISABLED},
    {"RISING_EDGE", SCU_EXICON_EXI2ES_RISING_EDGE},
};

static const DebugRegValue scu_scu_exicon_exi3es_values[] = {
    {"DISABLED",    SCU_EXICON_EXI3ES_DISABLED},
    {"RISING_EDGE", SCU_EXICON_EXI3ES_RISING_EDGE},
};

static const DebugRegValue scu_scu_exicon_exi4es_values[] = {
    {"DISABLED",        SCU_EXICON_EXI4ES_DISABLED},
    {"RISING_EDGE",     SCU_EXICON_EXI4ES_RISING_EDGE},
    {"FALLING_EDGE",    SCU_EXICON_EXI4ES_FALLING_EDGE},
    {"BOTH_EDGES",      SCU_EXICON_EXI4ES_BOTH_EDGES},
};

static const DebugRegValue scu_scu_exicon_exi5es_values[] = {
    {"DISABLED",        SCU_EXICON_EXI5ES_DISABLED},
    {"RISING_EDGE",     SCU_EXICON_EXI5ES_RISING_EDGE},
    {"FALLING_EDGE",    SCU_EXICON_EXI5ES_FALLING_EDGE},
    {"BOTH_EDGES",      SCU_EXICON_EXI5ES_BOTH_EDGES},
};

static const DebugRegValue scu_scu_exicon_exi6es_values[] = {
    {"DISABLED",        SCU_EXICON_EXI6ES_DISABLED},
    {"RISING_EDGE",     SCU_EXICON_EXI6ES_RISING_EDGE},
    {"FALLING_EDGE",    SCU_EXICON_EXI6ES_FALLING_EDGE},
    {"BOTH_EDGES",      SCU_EXICON_EXI6ES_BOTH_EDGES},
};

static const DebugRegValue scu_scu_exicon_exi7es_values[] = {
    {"DISABLED",        SCU_EXICON_EXI7ES_DISABLED},
    {"RISING_EDGE",     SCU_EXICON_EXI7ES_RISING_EDGE},
    {"FALLING_EDGE",    SCU_EXICON_EXI7ES_FALLING_EDGE},
    {"BOTH_EDGES",      SCU_EXICON_EXI7ES_BOTH_EDGES},
};

static const DebugRegField scu_exicon_fields[] = {
    {"EXI0ES",  SCU_EXICON_EXI0ES,  SCU_EXICON_EXI0ES_SHIFT,    scu_scu_exicon_exi0es_values,   ARRAY_SIZE(scu_scu_exicon_exi0es_values)},
    {"EXI1ES",  SCU_EXICON_EXI1ES,  SCU_EXICON_EXI1ES_SHIFT,    scu_scu_exicon_exi1es_values,   ARRAY_SIZE(scu_scu_exicon_exi1es_values)},
    {"EXI2ES",  SCU_EXICON_EXI2ES,  SCU_EXICON_EXI2ES_SHIFT,    scu_scu_exicon_exi2es_values,   ARRAY_SIZE(scu_scu_exicon_exi2es_values)},
    {"EXI3ES",  SCU_EXICON_EXI3ES,  SCU_EXICON_EXI3ES_SHIFT,    scu_scu_exicon_exi3es_values,   ARRAY_SIZE(scu_scu_exicon_exi3es_values)},
    {"EXI4ES",  SCU_EXICON_EXI4ES,  SCU_EXICON_EXI4ES_SHIFT,    scu_scu_exicon_exi4es_values,   ARRAY_SIZE(scu_scu_exicon_exi4es_values)},
    {"EXI5ES",  SCU_EXICON_EXI5ES,  SCU_EXICON_EXI5ES_SHIFT,    scu_scu_exicon_exi5es_values,   ARRAY_SIZE(scu_scu_exicon_exi5es_values)},
    {"EXI6ES",  SCU_EXICON_EXI6ES,  SCU_EXICON_EXI6ES_SHIFT,    scu_scu_exicon_exi6es_values,   ARRAY_SIZE(scu_scu_exicon_exi6es_values)},
    {"EXI7ES",  SCU_EXICON_EXI7ES,  SCU_EXICON_EXI7ES_SHIFT,    scu_scu_exicon_exi7es_values,   ARRAY_SIZE(scu_scu_exicon_exi7es_values)},
};

static const DebugRegValue scu_scu_exisel_exi0ss_values[] = {
    {"A",       SCU_EXISEL_EXI0SS_A},
    {"B",       SCU_EXISEL_EXI0SS_B},
    {"A_OR_B",  SCU_EXISEL_EXI0SS_A_OR_B},
    {"A_AND_B", SCU_EXISEL_EXI0SS_A_AND_B},
};

static const DebugRegValue scu_scu_exisel_exi1ss_values[] = {
    {"A",       SCU_EXISEL_EXI1SS_A},
    {"B",       SCU_EXISEL_EXI1SS_B},
    {"A_OR_B",  SCU_EXISEL_EXI1SS_A_OR_B},
    {"A_AND_B", SCU_EXISEL_EXI1SS_A_AND_B},
};

static const DebugRegValue scu_scu_exisel_exi2ss_values[] = {
    {"A",       SCU_EXISEL_EXI2SS_A},
    {"B",       SCU_EXISEL_EXI2SS_B},
    {"A_OR_B",  SCU_EXISEL_EXI2SS_A_OR_B},
    {"A_AND_B", SCU_EXISEL_EXI2SS_A_AND_B},
};

static const DebugRegValue scu_scu_exisel_exi3ss_values[] = {
    {"A",       SCU_EXISEL_EXI3SS_A},
    {"B",       SCU_EXISEL_EXI3SS_B},
    {"A_OR_B",  SCU_EXISEL_EXI3SS_A_OR_B},
    {"A_AND_B", SCU_EXISEL_EXI3SS_A_AND_B},
};

static const DebugRegValue scu_scu_exisel_exi4ss_values[] = {
    {"A",       SCU_EXISEL_EXI4SS_A},
    {"B",       SCU_EXISEL_EXI4SS_B},
    {"A_OR_B",  SCU_EXISEL_EXI4SS_A_OR_B},
    {"A_AND_B", SCU_EXISEL_EXI4SS_A_AND_B},
};

static const DebugRegValue scu_scu_exisel_exi5ss_values[] = {
    {"A",       SCU_EXISEL_EXI5SS_A},
    {"B",       SCU_EXISEL_EXI5SS_B},
    {"A_OR_B",  SCU_EXISEL_EXI5SS_A_OR_B},
    {"A_AND_B", SCU_EXISEL_EXI5SS_A_AND_B},
};

static const DebugRegValue scu_scu_exisel_exi6ss_values[] = {
    {"A",       SCU_EXISEL_EXI6SS_A},
    {"B",       SCU_EXISEL_EXI6SS_B},
    {"A_OR_B",  SCU_EXISEL_EXI6SS_A_OR_B},
    {"A_AND_B", SCU_EXISEL_EXI6SS_A_AND_B},
};

static const DebugRegValue scu_scu_exisel_exi7ss_values[] = {
    {"A",       SCU_EXISEL_EXI7SS_A},
    {"B",       SCU_EXISEL_EXI7SS_B},
    {"A_OR_B",  SCU_EXISEL_EXI7SS_A_OR_B},
    {"A_AND_B", SCU_EXISEL_EXI7SS_A_AND_B},
};

static const DebugRegField scu_exisel_fields[] = {
    {"EXI0SS",  SCU_EXISEL_EXI0SS,  SCU_EXISEL_EXI0SS_SHIFT,    scu_scu_exisel_exi0ss_values,   ARRAY_SIZE(scu_scu_exisel_exi0ss_values)},
    {"EXI1SS",  SCU_EXISEL_EXI1SS,  SCU_EXISEL_EXI1SS_SHIFT,    scu_scu_exisel_exi1ss_values,   ARRAY_SIZE(scu_scu_exisel_exi1ss_values)},
    {"EXI2SS",  SCU_EXISEL_EXI2SS,  SCU_EXISEL_EXI2SS_SHIFT,    scu_scu_exisel_exi2ss_values,   ARRAY_SIZE(scu_scu_exisel_exi2ss_values)},
    {"EXI3SS",  SCU_EXISEL_EXI3SS,  SCU_EXISEL_EXI3SS_SHIFT,    scu_scu_exisel_exi3ss_values,   ARRAY_SIZE(scu_scu_exisel_exi3ss_values)},
    {"EXI4SS",  SCU_EXISEL_EXI4SS,  SCU_EXISEL_EXI4SS_SHIFT,    scu_scu_exisel_exi4ss_values,   ARRAY_SIZE(scu_scu_exisel_exi4ss_values)},
    {"EXI5SS",  SCU_EXISEL_EXI5SS,  SCU_EXISEL_EXI5SS_SHIFT,    scu_scu_exisel_exi5ss_values,   ARRAY_SIZE(scu_scu_exisel_exi5ss_values)},
    {"EXI6SS",  SCU_EXISEL_EXI6SS,  SCU_EXISEL_EXI6SS_SHIFT,    scu_scu_exisel_exi6ss_values,   ARRAY_SIZE(scu_scu_exisel_exi6ss_values)},
    {"EXI7SS",  SCU_EXISEL_EXI7SS,  SCU_EXISEL_EXI7SS_SHIFT,    scu_scu_exisel_exi7ss_values,   ARRAY_SIZE(scu_scu_exisel_exi7ss_values)},
};

static const DebugRegValue scu_scu_syscon1_sleepcon_values[] = {
    {"IDLE",    SCU_SYSCON1_SLEEPCON_IDLE},
    {"SLEEP",   SCU_SYSCON1_SLEEPCON_SLEEP},
};

static const DebugRegValue scu_scu_syscon1_pdclkdiv_values[] = {
    {"DIV1",    SCU_SYSCON1_PDCLKDIV_DIV1},
    {"DIV2",    SCU_SYSCON1_PDCLKDIV_DIV2},
    {"DIV4",    SCU_SYSCON1_PDCLKDIV_DIV4},
    {"DIV8",    SCU_SYSCON1_PDCLKDIV_DIV8},
    {"DIV16",   SCU_SYSCON1_PDCLKDIV_DIV16},
};

static const DebugRegField scu_syscon1_fields[] = {
    {"SLEEPCON",    SCU_SYSCON1_SLEEPCON,   SCU_SYSCON1_SLEEPCON_SHIFT, scu_scu_syscon1_sleepcon_values,    ARRAY_SIZE(scu_scu_syscon1_sleepcon_values)},
    {"ALEDIS",      SCU_SYSCON1_ALEDIS,     SCU_SYSCON1_ALEDIS_SHIFT,   NULL,                               0},
    {"PDCLKDIV",    SCU_SYSCON1_PDCLKDIV,   SCU_SYSCON1_PDCLKDIV_SHIFT, scu_scu_syscon1_pdclkdiv_values,    ARRAY_SIZE(scu_scu_syscon1_pdclkdiv_values)},
};

static const DebugRegValue scu_scu_rstcon_rstlen_values[] = {
    {"TCL1024", SCU_RSTCON_RSTLEN_TCL1024},
    {"TCL2048", SCU_RSTCON_RSTLEN_TCL2048},
    {"TCL4096", SCU_RSTCON_RSTLEN_TCL4096},
};

static const DebugRegField scu_rstcon_fields[] = {
    {"RSTLEN",  SCU_RSTCON_RSTLEN,  SCU_RSTCON_RSTLEN_SHIFT,    scu_scu_rstcon_rstlen_values,   ARRAY_SIZE(scu_scu_rstcon_rstlen_values)},
};

static const DebugRegValue scu_scu_focon_foss_values[] = {
    {"TOGGLE_LATCH",    SCU_FOCON_FOSS_TOGGLE_LATCH},
    {"COUNTER",         SCU_FOCON_FOSS_COUNTER},
};

static const DebugRegField scu_focon_fields[] = {
    {"FOCNT",   SCU_FOCON_FOCNT,    SCU_FOCON_FOCNT_SHIFT,  NULL,                       0},
    {"FOTL",    SCU_FOCON_FOTL,     SCU_FOCON_FOTL_SHIFT,   NULL,                       0},
    {"FORV",    SCU_FOCON_FORV,     SCU_FOCON_FORV_SHIFT,   NULL,                       0},
    {"FOSS",    SCU_FOCON_FOSS,     SCU_FOCON_FOSS_SHIFT,   scu_scu_focon_foss_values,  ARRAY_SIZE(scu_scu_focon_foss_values)},
    {"FOEN",    SCU_FOCON_FOEN,     SCU_FOCON_FOEN_SHIFT,   NULL,                       0},
};

static const DebugReg scu_regs[] = {
    {"ID",      SCU_ID,         scu_id_fields,      ARRAY_SIZE(scu_id_fields)},
    {"IDRT",    SCU_IDRT,       NULL,               0},
    {"EMU_ID",  SCU_EMU_ID,     scu_emu_id_fields,  ARRAY_SIZE(scu_emu_id_fields)},
    {"IDMEM2",  SCU_IDMEM2,     scu_idmem2_fields,  ARRAY_SIZE(scu_idmem2_fields)},
    {"IDPROG",  SCU_IDPROG,     NULL,               0},
    {"IDMEM",   SCU_IDMEM,      scu_idmem_fields,   ARRAY_SIZE(scu_idmem_fields)},
    {"IDCHIP",  SCU_IDCHIP,     scu_idchip_fields,  ARRAY_SIZE(scu_idchip_fields)},
    {"IDMANUF", SCU_IDMANUF,    scu_idmanuf_fields, ARRAY_SIZE(scu_idmanuf_fields)},
    {"SCUSLC",  SCU_SCUSLC,     scu_scuslc_fields,  ARRAY_SIZE(scu_scuslc_fields)},
    {"SCUSLS",  SCU_SCUSLS,     scu_scusls_fields,  ARRAY_SIZE(scu_scusls_fields)},
    {"RP0H",    SCU_RP0H,       scu_rp0h_fields,    ARRAY_SIZE(scu_rp0h_fields)},
    {"RP0L",    SCU_RP0L,       scu_rp0l_fields,    ARRAY_SIZE(scu_rp0l_fields)},
    {"EXICON",  SCU_EXICON,     scu_exicon_fields,  ARRAY_SIZE(scu_exicon_fields)},
    {"SYSCON2", SCU_SYSCON2,    NULL,               0},
    {"SYSCON3", SCU_SYSCON3,    NULL,               0},
    {"EXISEL",  SCU_EXISEL,     scu_exisel_fields,  ARRAY_SIZE(scu_exisel_fields)},
    {"SYSCON1", SCU_SYSCON1,    scu_syscon1_fields, ARRAY_SIZE(scu_syscon1_fields)},
    {"RSTCON",  SCU_RSTCON,     scu_rstcon_fields,  ARRAY_SIZE(scu_rstcon_fields)},
    {"FOCON",   SCU_FOCON,      scu_focon_fields,   ARRAY_SIZE(scu_focon_fields)},
};

const DebugRegs c166_scu_debug_regs = {
    .regs = scu_regs,
    .count = ARRAY_SIZE(scu_regs),
    .reg_size = 2,
    .addr_digits = 8,
};
