/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX_DSP_TCG_H
#define HW_IFX_DSP_TCG_H

#include "hw/ifx/dsp/core.h"

void teak_tcg_request_interrupt(TeakTcgCore *core, uint8_t interrupt);
void teak_tcg_set_interrupt(TeakTcgCore *core, uint8_t interrupt, bool level);
void teak_tcg_update_irq_lines(TeakTcgCore *core, uint8_t lines);
void teak_tcg_request_exit(TeakTcgCore *core);
void teak_tcg_set_program_context(TeakTcgCore *core, uint32_t context);
void teak_tcg_set_program_bank(TeakTcgCore *core, uint32_t bank, uint32_t bank_base);
bool teak_tcg_service_interrupt(TeakTcgCore *core);
size_t teak_tcg_precompile_entry(TeakTcgCore *core, uint32_t entry);
void teak_tcg_invalidate_program(TeakTcgCore *core, uint32_t address);
void teak_tcg_invalidate_program_range(TeakTcgCore *core, uint32_t address, size_t words);
void teak_tcg_invalidate_all(TeakTcgCore *core);
bool teak_tcg_execute_block(TeakTcgCore *core);
bool teak_tcg_execute_slice(TeakTcgCore *core, size_t max_cycles);

#endif
