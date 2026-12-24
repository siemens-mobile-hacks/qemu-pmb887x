#include "qemu/osdep.h"
#include "semaphore-regs.h"

static const DebugRegField semaphore_semaphore_fields[] = {
    {"LOCKED",  SEMAPHORE_SEMAPHORE_LOCKED, SEMAPHORE_SEMAPHORE_LOCKED_SHIFT,   NULL,   0},
    {"UNK1",    SEMAPHORE_SEMAPHORE_UNK1,   SEMAPHORE_SEMAPHORE_UNK1_SHIFT,     NULL,   0},
};

static const DebugReg semaphore_regs[] = {
    {"SEMAPHORE0",  SEMAPHORE_SEMAPHORE0,   semaphore_semaphore_fields, ARRAY_SIZE(semaphore_semaphore_fields)},
    {"SEMAPHORE1",  SEMAPHORE_SEMAPHORE1,   semaphore_semaphore_fields, ARRAY_SIZE(semaphore_semaphore_fields)},
    {"SEMAPHORE2",  SEMAPHORE_SEMAPHORE2,   semaphore_semaphore_fields, ARRAY_SIZE(semaphore_semaphore_fields)},
    {"SEMAPHORE3",  SEMAPHORE_SEMAPHORE3,   semaphore_semaphore_fields, ARRAY_SIZE(semaphore_semaphore_fields)},
    {"SEMAPHORE4",  SEMAPHORE_SEMAPHORE4,   semaphore_semaphore_fields, ARRAY_SIZE(semaphore_semaphore_fields)},
    {"SEMAPHORE5",  SEMAPHORE_SEMAPHORE5,   semaphore_semaphore_fields, ARRAY_SIZE(semaphore_semaphore_fields)},
    {"SEMAPHORE6",  SEMAPHORE_SEMAPHORE6,   semaphore_semaphore_fields, ARRAY_SIZE(semaphore_semaphore_fields)},
    {"SEMAPHORE7",  SEMAPHORE_SEMAPHORE7,   semaphore_semaphore_fields, ARRAY_SIZE(semaphore_semaphore_fields)},
    {"SEMAPHORE8",  SEMAPHORE_SEMAPHORE8,   semaphore_semaphore_fields, ARRAY_SIZE(semaphore_semaphore_fields)},
    {"SEMAPHORE9",  SEMAPHORE_SEMAPHORE9,   semaphore_semaphore_fields, ARRAY_SIZE(semaphore_semaphore_fields)},
    {"SEMAPHORE10", SEMAPHORE_SEMAPHORE10,  semaphore_semaphore_fields, ARRAY_SIZE(semaphore_semaphore_fields)},
    {"SEMAPHORE11", SEMAPHORE_SEMAPHORE11,  semaphore_semaphore_fields, ARRAY_SIZE(semaphore_semaphore_fields)},
    {"SEMAPHORE12", SEMAPHORE_SEMAPHORE12,  semaphore_semaphore_fields, ARRAY_SIZE(semaphore_semaphore_fields)},
    {"SEMAPHORE13", SEMAPHORE_SEMAPHORE13,  semaphore_semaphore_fields, ARRAY_SIZE(semaphore_semaphore_fields)},
    {"SEMAPHORE14", SEMAPHORE_SEMAPHORE14,  semaphore_semaphore_fields, ARRAY_SIZE(semaphore_semaphore_fields)},
    {"SEMAPHORE15", SEMAPHORE_SEMAPHORE15,  semaphore_semaphore_fields, ARRAY_SIZE(semaphore_semaphore_fields)},
};

const DebugRegs ati_dsp_semaphore_debug_regs = {
    .regs = semaphore_regs,
    .count = ARRAY_SIZE(semaphore_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
