/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX16_SOC_H
#define HW_IFX16_SOC_H

#include "hw/core/clock.h"
#include "hw/core/sysbus.h"

/*
 * A chip with a C166 core of the type "cpu-type". Its modules are children
 * named as in the chip description. The clock inputs "FCPU" and "FGPT" drive
 * them, the input "NMI" is the pin.
 */
#define TYPE_C166_SOC "c166-soc"
OBJECT_DECLARE_TYPE(C166Soc, C166SocClass, C166_SOC)

#define TYPE_C167_SOC "c167-soc"
#define TYPE_PMB7850_SOC "pmb7850-soc"
#define TYPE_PMB7860_SOC "pmb7860-soc"
#define TYPE_PMB7870_SOC "pmb7870-soc"
#define TYPE_PMB7880_SOC "pmb7880-soc"
#define TYPE_PMB78XX_SOC "pmb78xx-soc"
#define TYPE_SUPER10_SOC "super10-soc"

/* The internal memory and all registers, at their data addresses. */
MemoryRegion *c166_soc_get_internal(C166Soc *soc);

#endif
