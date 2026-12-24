#include "qemu/osdep.h"
#include "mailbox-regs.h"

static const DebugRegField mailbox_mailbox_fields[] = {
    {"DATA",    MAILBOX_MAILBOX_DATA,   MAILBOX_MAILBOX_DATA_SHIFT, NULL,   0},
};

static const DebugReg mailbox_regs[] = {
    {"MAILBOX0",    MAILBOX_MAILBOX0,   mailbox_mailbox_fields, ARRAY_SIZE(mailbox_mailbox_fields)},
    {"MAILBOX1",    MAILBOX_MAILBOX1,   mailbox_mailbox_fields, ARRAY_SIZE(mailbox_mailbox_fields)},
    {"MAILBOX2",    MAILBOX_MAILBOX2,   mailbox_mailbox_fields, ARRAY_SIZE(mailbox_mailbox_fields)},
    {"MAILBOX3",    MAILBOX_MAILBOX3,   mailbox_mailbox_fields, ARRAY_SIZE(mailbox_mailbox_fields)},
    {"MAILBOX4",    MAILBOX_MAILBOX4,   mailbox_mailbox_fields, ARRAY_SIZE(mailbox_mailbox_fields)},
    {"MAILBOX5",    MAILBOX_MAILBOX5,   mailbox_mailbox_fields, ARRAY_SIZE(mailbox_mailbox_fields)},
    {"MAILBOX6",    MAILBOX_MAILBOX6,   mailbox_mailbox_fields, ARRAY_SIZE(mailbox_mailbox_fields)},
    {"MAILBOX7",    MAILBOX_MAILBOX7,   mailbox_mailbox_fields, ARRAY_SIZE(mailbox_mailbox_fields)},
};

const DebugRegs ati_dsp_mailbox_debug_regs = {
    .regs = mailbox_regs,
    .count = ARRAY_SIZE(mailbox_regs),
    .reg_size = 4,
    .addr_digits = 8,
};
