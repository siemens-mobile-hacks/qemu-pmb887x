#include "qemu/osdep.h"
#include "regs.h"

static const DebugRegField capcom_clc_fields[] = {
    {"DISR",    MOD_CLC_DISR,   MOD_CLC_DISR_SHIFT, NULL,   0},
    {"DISS",    MOD_CLC_DISS,   MOD_CLC_DISS_SHIFT, NULL,   0},
    {"SPEN",    MOD_CLC_SPEN,   MOD_CLC_SPEN_SHIFT, NULL,   0},
    {"EDIS",    MOD_CLC_EDIS,   MOD_CLC_EDIS_SHIFT, NULL,   0},
    {"SBWE",    MOD_CLC_SBWE,   MOD_CLC_SBWE_SHIFT, NULL,   0},
    {"FSOE",    MOD_CLC_FSOE,   MOD_CLC_FSOE_SHIFT, NULL,   0},
    {"RMC",     MOD_CLC_RMC,    MOD_CLC_RMC_SHIFT,  NULL,   0},
};

static const DebugRegField capcom_pisel_fields[] = {
    {"C1C0IS",  CAPCOM_PISEL_C1C0IS,    CAPCOM_PISEL_C1C0IS_SHIFT,  NULL,   0},
    {"C3C2IS",  CAPCOM_PISEL_C3C2IS,    CAPCOM_PISEL_C3C2IS_SHIFT,  NULL,   0},
    {"C5C4IS",  CAPCOM_PISEL_C5C4IS,    CAPCOM_PISEL_C5C4IS_SHIFT,  NULL,   0},
    {"C7C6IS",  CAPCOM_PISEL_C7C6IS,    CAPCOM_PISEL_C7C6IS_SHIFT,  NULL,   0},
    {"T0INIS",  CAPCOM_PISEL_T0INIS,    CAPCOM_PISEL_T0INIS_SHIFT,  NULL,   0},
    {"T1INIS",  CAPCOM_PISEL_T1INIS,    CAPCOM_PISEL_T1INIS_SHIFT,  NULL,   0},
};

static const DebugRegField capcom_id_fields[] = {
    {"REV",     MOD_ID_REV,     MOD_ID_REV_SHIFT,       NULL,   0},
    {"32B",     MOD_ID_32B,     MOD_ID_32B_SHIFT,       NULL,   0},
    {"NUMBER",  MOD_ID_NUMBER,  MOD_ID_NUMBER_SHIFT,    NULL,   0},
};

static const DebugRegValue capcom_capcom_t01con_t0i_values[] = {
    {"OVERFLOW_UNDERFLOW",  CAPCOM_T01CON_T0I_OVERFLOW_UNDERFLOW},
    {"RISING_EDGE",         CAPCOM_T01CON_T0I_RISING_EDGE},
    {"FALLING_EDGE",        CAPCOM_T01CON_T0I_FALLING_EDGE},
    {"BOTH_EDGES",          CAPCOM_T01CON_T0I_BOTH_EDGES},
};

static const DebugRegValue capcom_capcom_t01con_t0m_values[] = {
    {"TIMER",   CAPCOM_T01CON_T0M_TIMER},
    {"COUNTER", CAPCOM_T01CON_T0M_COUNTER},
};

static const DebugRegValue capcom_capcom_t01con_t0r_values[] = {
    {"DISABLED",    CAPCOM_T01CON_T0R_DISABLED},
    {"ENABLED",     CAPCOM_T01CON_T0R_ENABLED},
};

static const DebugRegValue capcom_capcom_t01con_t1i_values[] = {
    {"OVERFLOW_UNDERFLOW",  CAPCOM_T01CON_T1I_OVERFLOW_UNDERFLOW},
    {"RISING_EDGE",         CAPCOM_T01CON_T1I_RISING_EDGE},
    {"FALLING_EDGE",        CAPCOM_T01CON_T1I_FALLING_EDGE},
    {"BOTH_EDGES",          CAPCOM_T01CON_T1I_BOTH_EDGES},
};

static const DebugRegValue capcom_capcom_t01con_t1m_values[] = {
    {"TIMER",   CAPCOM_T01CON_T1M_TIMER},
    {"COUNTER", CAPCOM_T01CON_T1M_COUNTER},
};

static const DebugRegValue capcom_capcom_t01con_t1r_values[] = {
    {"DISABLED",    CAPCOM_T01CON_T1R_DISABLED},
    {"ENABLED",     CAPCOM_T01CON_T1R_ENABLED},
};

static const DebugRegField capcom_t01con_fields[] = {
    {"T0I", CAPCOM_T01CON_T0I,  CAPCOM_T01CON_T0I_SHIFT,    capcom_capcom_t01con_t0i_values,    ARRAY_SIZE(capcom_capcom_t01con_t0i_values)},
    {"T0M", CAPCOM_T01CON_T0M,  CAPCOM_T01CON_T0M_SHIFT,    capcom_capcom_t01con_t0m_values,    ARRAY_SIZE(capcom_capcom_t01con_t0m_values)},
    {"T0R", CAPCOM_T01CON_T0R,  CAPCOM_T01CON_T0R_SHIFT,    capcom_capcom_t01con_t0r_values,    ARRAY_SIZE(capcom_capcom_t01con_t0r_values)},
    {"T1I", CAPCOM_T01CON_T1I,  CAPCOM_T01CON_T1I_SHIFT,    capcom_capcom_t01con_t1i_values,    ARRAY_SIZE(capcom_capcom_t01con_t1i_values)},
    {"T1M", CAPCOM_T01CON_T1M,  CAPCOM_T01CON_T1M_SHIFT,    capcom_capcom_t01con_t1m_values,    ARRAY_SIZE(capcom_capcom_t01con_t1m_values)},
    {"T1R", CAPCOM_T01CON_T1R,  CAPCOM_T01CON_T1R_SHIFT,    capcom_capcom_t01con_t1r_values,    ARRAY_SIZE(capcom_capcom_t01con_t1r_values)},
};

static const DebugRegValue capcom_capcom_ccm0_mod0_values[] = {
    {"DISABLE",         CAPCOM_CCM0_MOD0_DISABLE},
    {"RISING_EDGE",     CAPCOM_CCM0_MOD0_RISING_EDGE},
    {"FALLING_EDGE",    CAPCOM_CCM0_MOD0_FALLING_EDGE},
    {"BOTH_EDGES",      CAPCOM_CCM0_MOD0_BOTH_EDGES},
    {"MODE0",           CAPCOM_CCM0_MOD0_MODE0},
    {"MODE1",           CAPCOM_CCM0_MOD0_MODE1},
    {"MODE2",           CAPCOM_CCM0_MOD0_MODE2},
    {"MODE3",           CAPCOM_CCM0_MOD0_MODE3},
};

static const DebugRegValue capcom_capcom_ccm0_acc0_values[] = {
    {"T0",  CAPCOM_CCM0_ACC0_T0},
    {"T1",  CAPCOM_CCM0_ACC0_T1},
};

static const DebugRegValue capcom_capcom_ccm0_mod1_values[] = {
    {"DISABLE",         CAPCOM_CCM0_MOD1_DISABLE},
    {"RISING_EDGE",     CAPCOM_CCM0_MOD1_RISING_EDGE},
    {"FALLING_EDGE",    CAPCOM_CCM0_MOD1_FALLING_EDGE},
    {"BOTH_EDGES",      CAPCOM_CCM0_MOD1_BOTH_EDGES},
    {"MODE0",           CAPCOM_CCM0_MOD1_MODE0},
    {"MODE1",           CAPCOM_CCM0_MOD1_MODE1},
    {"MODE2",           CAPCOM_CCM0_MOD1_MODE2},
    {"MODE3",           CAPCOM_CCM0_MOD1_MODE3},
};

static const DebugRegValue capcom_capcom_ccm0_acc1_values[] = {
    {"T0",  CAPCOM_CCM0_ACC1_T0},
    {"T1",  CAPCOM_CCM0_ACC1_T1},
};

static const DebugRegValue capcom_capcom_ccm0_mod2_values[] = {
    {"DISABLE",         CAPCOM_CCM0_MOD2_DISABLE},
    {"RISING_EDGE",     CAPCOM_CCM0_MOD2_RISING_EDGE},
    {"FALLING_EDGE",    CAPCOM_CCM0_MOD2_FALLING_EDGE},
    {"BOTH_EDGES",      CAPCOM_CCM0_MOD2_BOTH_EDGES},
    {"MODE0",           CAPCOM_CCM0_MOD2_MODE0},
    {"MODE1",           CAPCOM_CCM0_MOD2_MODE1},
    {"MODE2",           CAPCOM_CCM0_MOD2_MODE2},
    {"MODE3",           CAPCOM_CCM0_MOD2_MODE3},
};

static const DebugRegValue capcom_capcom_ccm0_acc2_values[] = {
    {"T0",  CAPCOM_CCM0_ACC2_T0},
    {"T1",  CAPCOM_CCM0_ACC2_T1},
};

static const DebugRegValue capcom_capcom_ccm0_mod3_values[] = {
    {"DISABLE",         CAPCOM_CCM0_MOD3_DISABLE},
    {"RISING_EDGE",     CAPCOM_CCM0_MOD3_RISING_EDGE},
    {"FALLING_EDGE",    CAPCOM_CCM0_MOD3_FALLING_EDGE},
    {"BOTH_EDGES",      CAPCOM_CCM0_MOD3_BOTH_EDGES},
    {"MODE0",           CAPCOM_CCM0_MOD3_MODE0},
    {"MODE1",           CAPCOM_CCM0_MOD3_MODE1},
    {"MODE2",           CAPCOM_CCM0_MOD3_MODE2},
    {"MODE3",           CAPCOM_CCM0_MOD3_MODE3},
};

static const DebugRegValue capcom_capcom_ccm0_acc3_values[] = {
    {"T0",  CAPCOM_CCM0_ACC3_T0},
    {"T1",  CAPCOM_CCM0_ACC3_T1},
};

static const DebugRegField capcom_ccm0_fields[] = {
    {"MOD0",    CAPCOM_CCM0_MOD0,   CAPCOM_CCM0_MOD0_SHIFT, capcom_capcom_ccm0_mod0_values, ARRAY_SIZE(capcom_capcom_ccm0_mod0_values)},
    {"ACC0",    CAPCOM_CCM0_ACC0,   CAPCOM_CCM0_ACC0_SHIFT, capcom_capcom_ccm0_acc0_values, ARRAY_SIZE(capcom_capcom_ccm0_acc0_values)},
    {"MOD1",    CAPCOM_CCM0_MOD1,   CAPCOM_CCM0_MOD1_SHIFT, capcom_capcom_ccm0_mod1_values, ARRAY_SIZE(capcom_capcom_ccm0_mod1_values)},
    {"ACC1",    CAPCOM_CCM0_ACC1,   CAPCOM_CCM0_ACC1_SHIFT, capcom_capcom_ccm0_acc1_values, ARRAY_SIZE(capcom_capcom_ccm0_acc1_values)},
    {"MOD2",    CAPCOM_CCM0_MOD2,   CAPCOM_CCM0_MOD2_SHIFT, capcom_capcom_ccm0_mod2_values, ARRAY_SIZE(capcom_capcom_ccm0_mod2_values)},
    {"ACC2",    CAPCOM_CCM0_ACC2,   CAPCOM_CCM0_ACC2_SHIFT, capcom_capcom_ccm0_acc2_values, ARRAY_SIZE(capcom_capcom_ccm0_acc2_values)},
    {"MOD3",    CAPCOM_CCM0_MOD3,   CAPCOM_CCM0_MOD3_SHIFT, capcom_capcom_ccm0_mod3_values, ARRAY_SIZE(capcom_capcom_ccm0_mod3_values)},
    {"ACC3",    CAPCOM_CCM0_ACC3,   CAPCOM_CCM0_ACC3_SHIFT, capcom_capcom_ccm0_acc3_values, ARRAY_SIZE(capcom_capcom_ccm0_acc3_values)},
};

static const DebugRegValue capcom_capcom_ccm1_mod4_values[] = {
    {"DISABLE",         CAPCOM_CCM1_MOD4_DISABLE},
    {"RISING_EDGE",     CAPCOM_CCM1_MOD4_RISING_EDGE},
    {"FALLING_EDGE",    CAPCOM_CCM1_MOD4_FALLING_EDGE},
    {"BOTH_EDGES",      CAPCOM_CCM1_MOD4_BOTH_EDGES},
    {"MODE0",           CAPCOM_CCM1_MOD4_MODE0},
    {"MODE1",           CAPCOM_CCM1_MOD4_MODE1},
    {"MODE2",           CAPCOM_CCM1_MOD4_MODE2},
    {"MODE3",           CAPCOM_CCM1_MOD4_MODE3},
};

static const DebugRegValue capcom_capcom_ccm1_acc4_values[] = {
    {"T0",  CAPCOM_CCM1_ACC4_T0},
    {"T1",  CAPCOM_CCM1_ACC4_T1},
};

static const DebugRegValue capcom_capcom_ccm1_mod5_values[] = {
    {"DISABLE",         CAPCOM_CCM1_MOD5_DISABLE},
    {"RISING_EDGE",     CAPCOM_CCM1_MOD5_RISING_EDGE},
    {"FALLING_EDGE",    CAPCOM_CCM1_MOD5_FALLING_EDGE},
    {"BOTH_EDGES",      CAPCOM_CCM1_MOD5_BOTH_EDGES},
    {"MODE0",           CAPCOM_CCM1_MOD5_MODE0},
    {"MODE1",           CAPCOM_CCM1_MOD5_MODE1},
    {"MODE2",           CAPCOM_CCM1_MOD5_MODE2},
    {"MODE3",           CAPCOM_CCM1_MOD5_MODE3},
};

static const DebugRegValue capcom_capcom_ccm1_acc5_values[] = {
    {"T0",  CAPCOM_CCM1_ACC5_T0},
    {"T1",  CAPCOM_CCM1_ACC5_T1},
};

static const DebugRegValue capcom_capcom_ccm1_mod6_values[] = {
    {"DISABLE",         CAPCOM_CCM1_MOD6_DISABLE},
    {"RISING_EDGE",     CAPCOM_CCM1_MOD6_RISING_EDGE},
    {"FALLING_EDGE",    CAPCOM_CCM1_MOD6_FALLING_EDGE},
    {"BOTH_EDGES",      CAPCOM_CCM1_MOD6_BOTH_EDGES},
    {"MODE0",           CAPCOM_CCM1_MOD6_MODE0},
    {"MODE1",           CAPCOM_CCM1_MOD6_MODE1},
    {"MODE2",           CAPCOM_CCM1_MOD6_MODE2},
    {"MODE3",           CAPCOM_CCM1_MOD6_MODE3},
};

static const DebugRegValue capcom_capcom_ccm1_acc6_values[] = {
    {"T0",  CAPCOM_CCM1_ACC6_T0},
    {"T1",  CAPCOM_CCM1_ACC6_T1},
};

static const DebugRegValue capcom_capcom_ccm1_mod7_values[] = {
    {"DISABLE",         CAPCOM_CCM1_MOD7_DISABLE},
    {"RISING_EDGE",     CAPCOM_CCM1_MOD7_RISING_EDGE},
    {"FALLING_EDGE",    CAPCOM_CCM1_MOD7_FALLING_EDGE},
    {"BOTH_EDGES",      CAPCOM_CCM1_MOD7_BOTH_EDGES},
    {"MODE0",           CAPCOM_CCM1_MOD7_MODE0},
    {"MODE1",           CAPCOM_CCM1_MOD7_MODE1},
    {"MODE2",           CAPCOM_CCM1_MOD7_MODE2},
    {"MODE3",           CAPCOM_CCM1_MOD7_MODE3},
};

static const DebugRegValue capcom_capcom_ccm1_acc7_values[] = {
    {"T0",  CAPCOM_CCM1_ACC7_T0},
    {"T1",  CAPCOM_CCM1_ACC7_T1},
};

static const DebugRegField capcom_ccm1_fields[] = {
    {"MOD4",    CAPCOM_CCM1_MOD4,   CAPCOM_CCM1_MOD4_SHIFT, capcom_capcom_ccm1_mod4_values, ARRAY_SIZE(capcom_capcom_ccm1_mod4_values)},
    {"ACC4",    CAPCOM_CCM1_ACC4,   CAPCOM_CCM1_ACC4_SHIFT, capcom_capcom_ccm1_acc4_values, ARRAY_SIZE(capcom_capcom_ccm1_acc4_values)},
    {"MOD5",    CAPCOM_CCM1_MOD5,   CAPCOM_CCM1_MOD5_SHIFT, capcom_capcom_ccm1_mod5_values, ARRAY_SIZE(capcom_capcom_ccm1_mod5_values)},
    {"ACC5",    CAPCOM_CCM1_ACC5,   CAPCOM_CCM1_ACC5_SHIFT, capcom_capcom_ccm1_acc5_values, ARRAY_SIZE(capcom_capcom_ccm1_acc5_values)},
    {"MOD6",    CAPCOM_CCM1_MOD6,   CAPCOM_CCM1_MOD6_SHIFT, capcom_capcom_ccm1_mod6_values, ARRAY_SIZE(capcom_capcom_ccm1_mod6_values)},
    {"ACC6",    CAPCOM_CCM1_ACC6,   CAPCOM_CCM1_ACC6_SHIFT, capcom_capcom_ccm1_acc6_values, ARRAY_SIZE(capcom_capcom_ccm1_acc6_values)},
    {"MOD7",    CAPCOM_CCM1_MOD7,   CAPCOM_CCM1_MOD7_SHIFT, capcom_capcom_ccm1_mod7_values, ARRAY_SIZE(capcom_capcom_ccm1_mod7_values)},
    {"ACC7",    CAPCOM_CCM1_ACC7,   CAPCOM_CCM1_ACC7_SHIFT, capcom_capcom_ccm1_acc7_values, ARRAY_SIZE(capcom_capcom_ccm1_acc7_values)},
};

static const DebugRegField capcom_out_fields[] = {
    {"O0",  CAPCOM_OUT_O0,  CAPCOM_OUT_O0_SHIFT,    NULL,   0},
    {"O1",  CAPCOM_OUT_O1,  CAPCOM_OUT_O1_SHIFT,    NULL,   0},
    {"O2",  CAPCOM_OUT_O2,  CAPCOM_OUT_O2_SHIFT,    NULL,   0},
    {"O3",  CAPCOM_OUT_O3,  CAPCOM_OUT_O3_SHIFT,    NULL,   0},
    {"O4",  CAPCOM_OUT_O4,  CAPCOM_OUT_O4_SHIFT,    NULL,   0},
    {"O5",  CAPCOM_OUT_O5,  CAPCOM_OUT_O5_SHIFT,    NULL,   0},
    {"O6",  CAPCOM_OUT_O6,  CAPCOM_OUT_O6_SHIFT,    NULL,   0},
    {"O7",  CAPCOM_OUT_O7,  CAPCOM_OUT_O7_SHIFT,    NULL,   0},
};

static const DebugRegValue capcom_capcom_ioc_pds_values[] = {
    {"OUT", CAPCOM_IOC_PDS_OUT},
    {"IN",  CAPCOM_IOC_PDS_IN},
};

static const DebugRegField capcom_ioc_fields[] = {
    {"PL",      CAPCOM_IOC_PL,      CAPCOM_IOC_PL_SHIFT,    NULL,                           0},
    {"STAG",    CAPCOM_IOC_STAG,    CAPCOM_IOC_STAG_SHIFT,  NULL,                           0},
    {"PDS",     CAPCOM_IOC_PDS,     CAPCOM_IOC_PDS_SHIFT,   capcom_capcom_ioc_pds_values,   ARRAY_SIZE(capcom_capcom_ioc_pds_values)},
};

static const DebugRegField capcom_sem_fields[] = {
    {"SEM0",    CAPCOM_SEM_SEM0,    CAPCOM_SEM_SEM0_SHIFT,  NULL,   0},
    {"SEM1",    CAPCOM_SEM_SEM1,    CAPCOM_SEM_SEM1_SHIFT,  NULL,   0},
    {"SEM2",    CAPCOM_SEM_SEM2,    CAPCOM_SEM_SEM2_SHIFT,  NULL,   0},
    {"SEM3",    CAPCOM_SEM_SEM3,    CAPCOM_SEM_SEM3_SHIFT,  NULL,   0},
    {"SEM4",    CAPCOM_SEM_SEM4,    CAPCOM_SEM_SEM4_SHIFT,  NULL,   0},
    {"SEM5",    CAPCOM_SEM_SEM5,    CAPCOM_SEM_SEM5_SHIFT,  NULL,   0},
    {"SEM6",    CAPCOM_SEM_SEM6,    CAPCOM_SEM_SEM6_SHIFT,  NULL,   0},
    {"SEM7",    CAPCOM_SEM_SEM7,    CAPCOM_SEM_SEM7_SHIFT,  NULL,   0},
};

static const DebugRegField capcom_see_fields[] = {
    {"SEE0",    CAPCOM_SEE_SEE0,    CAPCOM_SEE_SEE0_SHIFT,  NULL,   0},
    {"SEE1",    CAPCOM_SEE_SEE1,    CAPCOM_SEE_SEE1_SHIFT,  NULL,   0},
    {"SEE2",    CAPCOM_SEE_SEE2,    CAPCOM_SEE_SEE2_SHIFT,  NULL,   0},
    {"SEE3",    CAPCOM_SEE_SEE3,    CAPCOM_SEE_SEE3_SHIFT,  NULL,   0},
    {"SEE4",    CAPCOM_SEE_SEE4,    CAPCOM_SEE_SEE4_SHIFT,  NULL,   0},
    {"SEE5",    CAPCOM_SEE_SEE5,    CAPCOM_SEE_SEE5_SHIFT,  NULL,   0},
    {"SEE6",    CAPCOM_SEE_SEE6,    CAPCOM_SEE_SEE6_SHIFT,  NULL,   0},
    {"SEE7",    CAPCOM_SEE_SEE7,    CAPCOM_SEE_SEE7_SHIFT,  NULL,   0},
};

static const DebugRegValue capcom_capcom_drm_dr0m_values[] = {
    {"CON", CAPCOM_DRM_DR0M_CON},
    {"DIS", CAPCOM_DRM_DR0M_DIS},
    {"EN",  CAPCOM_DRM_DR0M_EN},
    {"RES", CAPCOM_DRM_DR0M_RES},
};

static const DebugRegValue capcom_capcom_drm_dr1m_values[] = {
    {"CON", CAPCOM_DRM_DR1M_CON},
    {"DIS", CAPCOM_DRM_DR1M_DIS},
    {"EN",  CAPCOM_DRM_DR1M_EN},
    {"RES", CAPCOM_DRM_DR1M_RES},
};

static const DebugRegValue capcom_capcom_drm_dr2m_values[] = {
    {"CON", CAPCOM_DRM_DR2M_CON},
    {"DIS", CAPCOM_DRM_DR2M_DIS},
    {"EN",  CAPCOM_DRM_DR2M_EN},
    {"RES", CAPCOM_DRM_DR2M_RES},
};

static const DebugRegValue capcom_capcom_drm_dr3m_values[] = {
    {"CON", CAPCOM_DRM_DR3M_CON},
    {"DIS", CAPCOM_DRM_DR3M_DIS},
    {"EN",  CAPCOM_DRM_DR3M_EN},
    {"RES", CAPCOM_DRM_DR3M_RES},
};

static const DebugRegField capcom_drm_fields[] = {
    {"DR0M",    CAPCOM_DRM_DR0M,    CAPCOM_DRM_DR0M_SHIFT,  capcom_capcom_drm_dr0m_values,  ARRAY_SIZE(capcom_capcom_drm_dr0m_values)},
    {"DR1M",    CAPCOM_DRM_DR1M,    CAPCOM_DRM_DR1M_SHIFT,  capcom_capcom_drm_dr1m_values,  ARRAY_SIZE(capcom_capcom_drm_dr1m_values)},
    {"DR2M",    CAPCOM_DRM_DR2M,    CAPCOM_DRM_DR2M_SHIFT,  capcom_capcom_drm_dr2m_values,  ARRAY_SIZE(capcom_capcom_drm_dr2m_values)},
    {"DR3M",    CAPCOM_DRM_DR3M,    CAPCOM_DRM_DR3M_SHIFT,  capcom_capcom_drm_dr3m_values,  ARRAY_SIZE(capcom_capcom_drm_dr3m_values)},
};

static const DebugRegValue capcom_capcom_whbssee_setsee0_values[] = {
    {"NOE", CAPCOM_WHBSSEE_SETSEE0_NOE},
    {"SET", CAPCOM_WHBSSEE_SETSEE0_SET},
};

static const DebugRegValue capcom_capcom_whbssee_setsee1_values[] = {
    {"NOE", CAPCOM_WHBSSEE_SETSEE1_NOE},
    {"SET", CAPCOM_WHBSSEE_SETSEE1_SET},
};

static const DebugRegValue capcom_capcom_whbssee_setsee2_values[] = {
    {"NOE", CAPCOM_WHBSSEE_SETSEE2_NOE},
    {"SET", CAPCOM_WHBSSEE_SETSEE2_SET},
};

static const DebugRegValue capcom_capcom_whbssee_setsee3_values[] = {
    {"NOE", CAPCOM_WHBSSEE_SETSEE3_NOE},
    {"SET", CAPCOM_WHBSSEE_SETSEE3_SET},
};

static const DebugRegValue capcom_capcom_whbssee_setsee4_values[] = {
    {"NOE", CAPCOM_WHBSSEE_SETSEE4_NOE},
    {"SET", CAPCOM_WHBSSEE_SETSEE4_SET},
};

static const DebugRegValue capcom_capcom_whbssee_setsee5_values[] = {
    {"NOE", CAPCOM_WHBSSEE_SETSEE5_NOE},
    {"SET", CAPCOM_WHBSSEE_SETSEE5_SET},
};

static const DebugRegValue capcom_capcom_whbssee_setsee6_values[] = {
    {"NOE", CAPCOM_WHBSSEE_SETSEE6_NOE},
    {"SET", CAPCOM_WHBSSEE_SETSEE6_SET},
};

static const DebugRegValue capcom_capcom_whbssee_setsee7_values[] = {
    {"NOE", CAPCOM_WHBSSEE_SETSEE7_NOE},
    {"SET", CAPCOM_WHBSSEE_SETSEE7_SET},
};

static const DebugRegField capcom_whbssee_fields[] = {
    {"SETSEE0", CAPCOM_WHBSSEE_SETSEE0, CAPCOM_WHBSSEE_SETSEE0_SHIFT,   capcom_capcom_whbssee_setsee0_values,   ARRAY_SIZE(capcom_capcom_whbssee_setsee0_values)},
    {"SETSEE1", CAPCOM_WHBSSEE_SETSEE1, CAPCOM_WHBSSEE_SETSEE1_SHIFT,   capcom_capcom_whbssee_setsee1_values,   ARRAY_SIZE(capcom_capcom_whbssee_setsee1_values)},
    {"SETSEE2", CAPCOM_WHBSSEE_SETSEE2, CAPCOM_WHBSSEE_SETSEE2_SHIFT,   capcom_capcom_whbssee_setsee2_values,   ARRAY_SIZE(capcom_capcom_whbssee_setsee2_values)},
    {"SETSEE3", CAPCOM_WHBSSEE_SETSEE3, CAPCOM_WHBSSEE_SETSEE3_SHIFT,   capcom_capcom_whbssee_setsee3_values,   ARRAY_SIZE(capcom_capcom_whbssee_setsee3_values)},
    {"SETSEE4", CAPCOM_WHBSSEE_SETSEE4, CAPCOM_WHBSSEE_SETSEE4_SHIFT,   capcom_capcom_whbssee_setsee4_values,   ARRAY_SIZE(capcom_capcom_whbssee_setsee4_values)},
    {"SETSEE5", CAPCOM_WHBSSEE_SETSEE5, CAPCOM_WHBSSEE_SETSEE5_SHIFT,   capcom_capcom_whbssee_setsee5_values,   ARRAY_SIZE(capcom_capcom_whbssee_setsee5_values)},
    {"SETSEE6", CAPCOM_WHBSSEE_SETSEE6, CAPCOM_WHBSSEE_SETSEE6_SHIFT,   capcom_capcom_whbssee_setsee6_values,   ARRAY_SIZE(capcom_capcom_whbssee_setsee6_values)},
    {"SETSEE7", CAPCOM_WHBSSEE_SETSEE7, CAPCOM_WHBSSEE_SETSEE7_SHIFT,   capcom_capcom_whbssee_setsee7_values,   ARRAY_SIZE(capcom_capcom_whbssee_setsee7_values)},
};

static const DebugRegValue capcom_capcom_whbcsee_clrsee0_values[] = {
    {"NOE", CAPCOM_WHBCSEE_CLRSEE0_NOE},
    {"CLR", CAPCOM_WHBCSEE_CLRSEE0_CLR},
};

static const DebugRegValue capcom_capcom_whbcsee_clrsee1_values[] = {
    {"NOE", CAPCOM_WHBCSEE_CLRSEE1_NOE},
    {"CLR", CAPCOM_WHBCSEE_CLRSEE1_CLR},
};

static const DebugRegValue capcom_capcom_whbcsee_clrsee2_values[] = {
    {"NOE", CAPCOM_WHBCSEE_CLRSEE2_NOE},
    {"CLR", CAPCOM_WHBCSEE_CLRSEE2_CLR},
};

static const DebugRegValue capcom_capcom_whbcsee_clrsee3_values[] = {
    {"NOE", CAPCOM_WHBCSEE_CLRSEE3_NOE},
    {"CLR", CAPCOM_WHBCSEE_CLRSEE3_CLR},
};

static const DebugRegValue capcom_capcom_whbcsee_clrsee4_values[] = {
    {"NOE", CAPCOM_WHBCSEE_CLRSEE4_NOE},
    {"CLR", CAPCOM_WHBCSEE_CLRSEE4_CLR},
};

static const DebugRegValue capcom_capcom_whbcsee_clrsee5_values[] = {
    {"NOE", CAPCOM_WHBCSEE_CLRSEE5_NOE},
    {"CLR", CAPCOM_WHBCSEE_CLRSEE5_CLR},
};

static const DebugRegValue capcom_capcom_whbcsee_clrsee6_values[] = {
    {"NOE", CAPCOM_WHBCSEE_CLRSEE6_NOE},
    {"CLR", CAPCOM_WHBCSEE_CLRSEE6_CLR},
};

static const DebugRegValue capcom_capcom_whbcsee_clrsee7_values[] = {
    {"NOE", CAPCOM_WHBCSEE_CLRSEE7_NOE},
    {"CLR", CAPCOM_WHBCSEE_CLRSEE7_CLR},
};

static const DebugRegField capcom_whbcsee_fields[] = {
    {"CLRSEE0", CAPCOM_WHBCSEE_CLRSEE0, CAPCOM_WHBCSEE_CLRSEE0_SHIFT,   capcom_capcom_whbcsee_clrsee0_values,   ARRAY_SIZE(capcom_capcom_whbcsee_clrsee0_values)},
    {"CLRSEE1", CAPCOM_WHBCSEE_CLRSEE1, CAPCOM_WHBCSEE_CLRSEE1_SHIFT,   capcom_capcom_whbcsee_clrsee1_values,   ARRAY_SIZE(capcom_capcom_whbcsee_clrsee1_values)},
    {"CLRSEE2", CAPCOM_WHBCSEE_CLRSEE2, CAPCOM_WHBCSEE_CLRSEE2_SHIFT,   capcom_capcom_whbcsee_clrsee2_values,   ARRAY_SIZE(capcom_capcom_whbcsee_clrsee2_values)},
    {"CLRSEE3", CAPCOM_WHBCSEE_CLRSEE3, CAPCOM_WHBCSEE_CLRSEE3_SHIFT,   capcom_capcom_whbcsee_clrsee3_values,   ARRAY_SIZE(capcom_capcom_whbcsee_clrsee3_values)},
    {"CLRSEE4", CAPCOM_WHBCSEE_CLRSEE4, CAPCOM_WHBCSEE_CLRSEE4_SHIFT,   capcom_capcom_whbcsee_clrsee4_values,   ARRAY_SIZE(capcom_capcom_whbcsee_clrsee4_values)},
    {"CLRSEE5", CAPCOM_WHBCSEE_CLRSEE5, CAPCOM_WHBCSEE_CLRSEE5_SHIFT,   capcom_capcom_whbcsee_clrsee5_values,   ARRAY_SIZE(capcom_capcom_whbcsee_clrsee5_values)},
    {"CLRSEE6", CAPCOM_WHBCSEE_CLRSEE6, CAPCOM_WHBCSEE_CLRSEE6_SHIFT,   capcom_capcom_whbcsee_clrsee6_values,   ARRAY_SIZE(capcom_capcom_whbcsee_clrsee6_values)},
    {"CLRSEE7", CAPCOM_WHBCSEE_CLRSEE7, CAPCOM_WHBCSEE_CLRSEE7_SHIFT,   capcom_capcom_whbcsee_clrsee7_values,   ARRAY_SIZE(capcom_capcom_whbcsee_clrsee7_values)},
};

static const DebugRegValue capcom_capcom_t0_ovf0_values[] = {
    {"CLEARED", CAPCOM_T0_OVF0_CLEARED},
    {"SET",     CAPCOM_T0_OVF0_SET},
};

static const DebugRegField capcom_t0_fields[] = {
    {"T0",      CAPCOM_T0_T0,   CAPCOM_T0_T0_SHIFT,     NULL,                           0},
    {"OVF0",    CAPCOM_T0_OVF0, CAPCOM_T0_OVF0_SHIFT,   capcom_capcom_t0_ovf0_values,   ARRAY_SIZE(capcom_capcom_t0_ovf0_values)},
};

static const DebugRegField capcom_t0rel_fields[] = {
    {"T0REL",   CAPCOM_T0REL_T0REL, CAPCOM_T0REL_T0REL_SHIFT,   NULL,   0},
};

static const DebugRegValue capcom_capcom_t1_ovf1_values[] = {
    {"CLEARED", CAPCOM_T1_OVF1_CLEARED},
    {"SET",     CAPCOM_T1_OVF1_SET},
};

static const DebugRegField capcom_t1_fields[] = {
    {"T1",      CAPCOM_T1_T1,   CAPCOM_T1_T1_SHIFT,     NULL,                           0},
    {"OVF1",    CAPCOM_T1_OVF1, CAPCOM_T1_OVF1_SHIFT,   capcom_capcom_t1_ovf1_values,   ARRAY_SIZE(capcom_capcom_t1_ovf1_values)},
};

static const DebugRegField capcom_t1rel_fields[] = {
    {"T1REL",   CAPCOM_T1REL_T1REL, CAPCOM_T1REL_T1REL_SHIFT,   NULL,   0},
};

static const DebugRegValue capcom_capcom_t01ocr_ct0_values[] = {
    {"NOC", CAPCOM_T01OCR_CT0_NOC},
    {"CSR", CAPCOM_T01OCR_CT0_CSR},
};

static const DebugRegValue capcom_capcom_t01ocr_ct1_values[] = {
    {"NOC", CAPCOM_T01OCR_CT1_NOC},
    {"CSR", CAPCOM_T01OCR_CT1_CSR},
};

static const DebugRegField capcom_t01ocr_fields[] = {
    {"CT0", CAPCOM_T01OCR_CT0,  CAPCOM_T01OCR_CT0_SHIFT,    capcom_capcom_t01ocr_ct0_values,    ARRAY_SIZE(capcom_capcom_t01ocr_ct0_values)},
    {"CT1", CAPCOM_T01OCR_CT1,  CAPCOM_T01OCR_CT1_SHIFT,    capcom_capcom_t01ocr_ct1_values,    ARRAY_SIZE(capcom_capcom_t01ocr_ct1_values)},
};

static const DebugRegField capcom_whbsout_fields[] = {
    {"SET0O",   CAPCOM_WHBSOUT_SET0O,   CAPCOM_WHBSOUT_SET0O_SHIFT, NULL,   0},
    {"SET1O",   CAPCOM_WHBSOUT_SET1O,   CAPCOM_WHBSOUT_SET1O_SHIFT, NULL,   0},
    {"SET2O",   CAPCOM_WHBSOUT_SET2O,   CAPCOM_WHBSOUT_SET2O_SHIFT, NULL,   0},
    {"SET3O",   CAPCOM_WHBSOUT_SET3O,   CAPCOM_WHBSOUT_SET3O_SHIFT, NULL,   0},
    {"SET4O",   CAPCOM_WHBSOUT_SET4O,   CAPCOM_WHBSOUT_SET4O_SHIFT, NULL,   0},
    {"SET5O",   CAPCOM_WHBSOUT_SET5O,   CAPCOM_WHBSOUT_SET5O_SHIFT, NULL,   0},
    {"SET6O",   CAPCOM_WHBSOUT_SET6O,   CAPCOM_WHBSOUT_SET6O_SHIFT, NULL,   0},
    {"SET7O",   CAPCOM_WHBSOUT_SET7O,   CAPCOM_WHBSOUT_SET7O_SHIFT, NULL,   0},
};

static const DebugRegField capcom_whbcout_fields[] = {
    {"CLR0O",   CAPCOM_WHBCOUT_CLR0O,   CAPCOM_WHBCOUT_CLR0O_SHIFT, NULL,   0},
    {"CLR1O",   CAPCOM_WHBCOUT_CLR1O,   CAPCOM_WHBCOUT_CLR1O_SHIFT, NULL,   0},
    {"CLR2O",   CAPCOM_WHBCOUT_CLR2O,   CAPCOM_WHBCOUT_CLR2O_SHIFT, NULL,   0},
    {"CLR3O",   CAPCOM_WHBCOUT_CLR3O,   CAPCOM_WHBCOUT_CLR3O_SHIFT, NULL,   0},
    {"CLR4O",   CAPCOM_WHBCOUT_CLR4O,   CAPCOM_WHBCOUT_CLR4O_SHIFT, NULL,   0},
    {"CLR5O",   CAPCOM_WHBCOUT_CLR5O,   CAPCOM_WHBCOUT_CLR5O_SHIFT, NULL,   0},
    {"CLR6O",   CAPCOM_WHBCOUT_CLR6O,   CAPCOM_WHBCOUT_CLR6O_SHIFT, NULL,   0},
    {"CLR7O",   CAPCOM_WHBCOUT_CLR7O,   CAPCOM_WHBCOUT_CLR7O_SHIFT, NULL,   0},
};

static const DebugRegField capcom_cc7_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField capcom_cc6_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField capcom_cc5_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField capcom_cc4_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField capcom_cc3_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField capcom_cc2_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField capcom_cc1_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField capcom_cc0_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField capcom_t1_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugRegField capcom_t0_src_fields[] = {
    {"SRPN",    MOD_SRC_SRPN,   MOD_SRC_SRPN_SHIFT, NULL,   0},
    {"TOS",     MOD_SRC_TOS,    MOD_SRC_TOS_SHIFT,  NULL,   0},
    {"SRE",     MOD_SRC_SRE,    MOD_SRC_SRE_SHIFT,  NULL,   0},
    {"SRR",     MOD_SRC_SRR,    MOD_SRC_SRR_SHIFT,  NULL,   0},
    {"CLRR",    MOD_SRC_CLRR,   MOD_SRC_CLRR_SHIFT, NULL,   0},
    {"SETR",    MOD_SRC_SETR,   MOD_SRC_SETR_SHIFT, NULL,   0},
};

static const DebugReg capcom_regs[] = {
    {"CLC",     CAPCOM_CLC,     capcom_clc_fields,      ARRAY_SIZE(capcom_clc_fields)},
    {"PISEL",   CAPCOM_PISEL,   capcom_pisel_fields,    ARRAY_SIZE(capcom_pisel_fields)},
    {"ID",      CAPCOM_ID,      capcom_id_fields,       ARRAY_SIZE(capcom_id_fields)},
    {"T01CON",  CAPCOM_T01CON,  capcom_t01con_fields,   ARRAY_SIZE(capcom_t01con_fields)},
    {"CCM0",    CAPCOM_CCM0,    capcom_ccm0_fields,     ARRAY_SIZE(capcom_ccm0_fields)},
    {"CCM1",    CAPCOM_CCM1,    capcom_ccm1_fields,     ARRAY_SIZE(capcom_ccm1_fields)},
    {"OUT",     CAPCOM_OUT,     capcom_out_fields,      ARRAY_SIZE(capcom_out_fields)},
    {"IOC",     CAPCOM_IOC,     capcom_ioc_fields,      ARRAY_SIZE(capcom_ioc_fields)},
    {"SEM",     CAPCOM_SEM,     capcom_sem_fields,      ARRAY_SIZE(capcom_sem_fields)},
    {"SEE",     CAPCOM_SEE,     capcom_see_fields,      ARRAY_SIZE(capcom_see_fields)},
    {"DRM",     CAPCOM_DRM,     capcom_drm_fields,      ARRAY_SIZE(capcom_drm_fields)},
    {"WHBSSEE", CAPCOM_WHBSSEE, capcom_whbssee_fields,  ARRAY_SIZE(capcom_whbssee_fields)},
    {"WHBCSEE", CAPCOM_WHBCSEE, capcom_whbcsee_fields,  ARRAY_SIZE(capcom_whbcsee_fields)},
    {"T0",      CAPCOM_T0,      capcom_t0_fields,       ARRAY_SIZE(capcom_t0_fields)},
    {"T0REL",   CAPCOM_T0REL,   capcom_t0rel_fields,    ARRAY_SIZE(capcom_t0rel_fields)},
    {"T1",      CAPCOM_T1,      capcom_t1_fields,       ARRAY_SIZE(capcom_t1_fields)},
    {"T1REL",   CAPCOM_T1REL,   capcom_t1rel_fields,    ARRAY_SIZE(capcom_t1rel_fields)},
    {"CC0",     CAPCOM_CC0,     NULL,                   0},
    {"CC1",     CAPCOM_CC1,     NULL,                   0},
    {"CC2",     CAPCOM_CC2,     NULL,                   0},
    {"CC3",     CAPCOM_CC3,     NULL,                   0},
    {"CC4",     CAPCOM_CC4,     NULL,                   0},
    {"CC5",     CAPCOM_CC5,     NULL,                   0},
    {"CC6",     CAPCOM_CC6,     NULL,                   0},
    {"CC7",     CAPCOM_CC7,     NULL,                   0},
    {"T01OCR",  CAPCOM_T01OCR,  capcom_t01ocr_fields,   ARRAY_SIZE(capcom_t01ocr_fields)},
    {"WHBSOUT", CAPCOM_WHBSOUT, capcom_whbsout_fields,  ARRAY_SIZE(capcom_whbsout_fields)},
    {"WHBCOUT", CAPCOM_WHBCOUT, capcom_whbcout_fields,  ARRAY_SIZE(capcom_whbcout_fields)},
    {"CC7_SRC", CAPCOM_CC7_SRC, capcom_cc7_src_fields,  ARRAY_SIZE(capcom_cc7_src_fields)},
    {"CC6_SRC", CAPCOM_CC6_SRC, capcom_cc6_src_fields,  ARRAY_SIZE(capcom_cc6_src_fields)},
    {"CC5_SRC", CAPCOM_CC5_SRC, capcom_cc5_src_fields,  ARRAY_SIZE(capcom_cc5_src_fields)},
    {"CC4_SRC", CAPCOM_CC4_SRC, capcom_cc4_src_fields,  ARRAY_SIZE(capcom_cc4_src_fields)},
    {"CC3_SRC", CAPCOM_CC3_SRC, capcom_cc3_src_fields,  ARRAY_SIZE(capcom_cc3_src_fields)},
    {"CC2_SRC", CAPCOM_CC2_SRC, capcom_cc2_src_fields,  ARRAY_SIZE(capcom_cc2_src_fields)},
    {"CC1_SRC", CAPCOM_CC1_SRC, capcom_cc1_src_fields,  ARRAY_SIZE(capcom_cc1_src_fields)},
    {"CC0_SRC", CAPCOM_CC0_SRC, capcom_cc0_src_fields,  ARRAY_SIZE(capcom_cc0_src_fields)},
    {"T1_SRC",  CAPCOM_T1_SRC,  capcom_t1_src_fields,   ARRAY_SIZE(capcom_t1_src_fields)},
    {"T0_SRC",  CAPCOM_T0_SRC,  capcom_t0_src_fields,   ARRAY_SIZE(capcom_t0_src_fields)},
};

const DebugRegs ifx_capcom_debug_regs = {
    .regs = capcom_regs,
    .count = ARRAY_SIZE(capcom_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
