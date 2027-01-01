#include "qemu/osdep.h"
#include "host_regs.h"

static const DebugRegValue w218x_host_index_fields_bam_values[] = {
    { "DWORD",      W218X_HOST_INDEX_BAM_DWORD },
    { "BYTE",       W218X_HOST_INDEX_BAM_BYTE },
    { "PREFETCH",   W218X_HOST_INDEX_BAM_PREFETCH },
    { "RECTANGLE",  W218X_HOST_INDEX_BAM_RECTANGLE },
    { "WRAP",       W218X_HOST_INDEX_BAM_WRAP },
    { "SUSTAIN",    W218X_HOST_INDEX_BAM_SUSTAIN },
    { "WORD",       W218X_HOST_INDEX_BAM_WORD },
};

static const DebugRegField w218x_host_index_fields[] = {
    { "INDEX",              W218X_HOST_INDEX_INDEX,                 W218X_HOST_INDEX_INDEX_SHIFT,               NULL,                               0 },
    { "BAM",                W218X_HOST_INDEX_BAM,                   W218X_HOST_INDEX_BAM_SHIFT,                 w218x_host_index_fields_bam_values, ARRAY_SIZE(w218x_host_index_fields_bam_values) },
    { "INDEX4_RD_DATA_RDY", W218X_HOST_INDEX_INDEX4_RD_DATA_RDY,    W218X_HOST_INDEX_INDEX4_RD_DATA_RDY_SHIFT,  NULL,                               0 },
};

static const DebugReg w218x_host_regs[] = {
    { "INDEX",  W218X_HOST_INDEX,   w218x_host_index_fields,    ARRAY_SIZE(w218x_host_index_fields) },
};

const DebugRegs w218x_host_debug_regs = {
    .regs = w218x_host_regs,
    .count = ARRAY_SIZE(w218x_host_regs),
    .reg_size = 1,
    .addr_digits = 2,
};
