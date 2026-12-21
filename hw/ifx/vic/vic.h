/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once
#include "qemu/osdep.h"

enum {
    IFX_VIC_ACTION_FIRE = 0,
    IFX_VIC_ACTION_ACK,
};

struct IfxVic;
typedef struct IfxVic IfxVic;
typedef void (*IfxVicCallback)(void *user_data, int action, int irq);

IfxVic *ifx_vic_get_self(DeviceState *dev);
void ifx_vic_set_callback(IfxVic *p, int irq, IfxVicCallback callback, void *user_data);
int ifx_vic_get_irq_id(IfxVic *p, qemu_irq irq);
