/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef TARGET_XTENSA_DEVICE_CPU_H
#define TARGET_XTENSA_DEVICE_CPU_H

#include "accel/tcg/device-cpu.h"
#include "cpu.h"

/* The word of insn_start with the cycles that the translated instruction counts for its memory access */
#define XTENSA_INSN_START_ACCESS_CYCLES 1

/* CCOUNT and CCOMPARE of a core inside a device follow the cycles that it executes. */
extern const TCGDeviceCPUOps xtensa_device_cpu_ops;

void xtensa_device_cpu_update_ccount(CPUXtensaState *env);
void xtensa_device_cpu_write_ccount(CPUXtensaState *env, uint32_t value);
void xtensa_device_cpu_update_ccompare(CPUXtensaState *env, unsigned timer);

#endif
