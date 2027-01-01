/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX16_PEC_H
#define HW_IFX16_PEC_H

#include "qom/object.h"

#define PEC_CHANNEL_NONE (-1)

enum PecTransferResult {
    PEC_TRANSFER_SERVED,
    /*
     * The request stays pending: the channel has no transfers left for it, so the interrupt service of the same level
     * follows, or the core cancelled the move.
     */
    PEC_TRANSFER_FINISHED,
};

#define TYPE_IFX16_PEC_UNIT "ifx16-pec-unit"
typedef struct Ifx16PecUnit Ifx16PecUnit;
typedef struct Ifx16PecUnitClass Ifx16PecUnitClass;
DECLARE_CLASS_CHECKERS(Ifx16PecUnitClass, IFX16_PEC_UNIT, TYPE_IFX16_PEC_UNIT)
#define IFX16_PEC_UNIT(obj) INTERFACE_CHECK(Ifx16PecUnit, (obj), TYPE_IFX16_PEC_UNIT)

/* The unit pulses its output "UPDATE" when a channel can start or stop. */
struct Ifx16PecUnitClass {
    InterfaceClass parent_class;

    /* The group is GPX:GLVL of the interrupt node. */
    int (*find_channel)(Ifx16PecUnit *unit, uint32_t level, uint32_t group);
    /* Reports a word transfer with an odd pointer in is_misaligned. */
    enum PecTransferResult (*transfer)(Ifx16PecUnit *unit, int channel, bool *is_misaligned);
};

#endif
