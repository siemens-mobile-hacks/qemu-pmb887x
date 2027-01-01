/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX16_SOC_H
#define HW_IFX16_SOC_H

#include "hw/core/base-soc.h"
#include "system/memory.h"

/*
 * A chip with a C166 core. Its modules are children named as in the chip
 * description. "cpu-type" is the core where the chip does not define it. The
 * clock inputs "FCPU", "FGPT" and "FASC0" drive a chip without a CGU. The
 * input "NMI" is the pin.
 *
 * The SoC maps the external bus and its own memory. With "machine-memory" the
 * machine provides the memory instead and maps c166_soc_get_internal() itself.
 */
#define TYPE_C166_SOC "c166-soc"
OBJECT_DECLARE_TYPE(C166Soc, C166SocClass, C166_SOC)

#define TYPE_C167_SOC "c167"
#define TYPE_PMB7850_SOC "pmb7850"
#define TYPE_PMB7860_SOC "pmb7860"
#define TYPE_PMB7870_SOC "pmb7870"
#define TYPE_PMB7880_SOC "pmb7880"
#define TYPE_PMB78XX_SOC "pmb78xx"
#define TYPE_SUPER10_SOC "super10"

/* The internal memory and all registers, at their data addresses. */
MemoryRegion *c166_soc_get_internal(C166Soc *soc);

#endif
