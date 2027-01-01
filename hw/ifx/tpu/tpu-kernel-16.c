/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "tpu-kernel.h"
#include "qemu/bitops.h"
#include "regs-16.h"

static uint32_t tpu_get_ram_index(uint32_t offset) {
    if (offset >= TPU_RAM_BASE)
        return TPU_TIMER_RAM_BASE + ((offset - TPU_RAM_BASE) / 2);
    return (offset - TPU_RFRAM_BASE) / 2;
}

static uint32_t tpu_read(IfxTpuKernel *p, uint32_t offset, unsigned size) {
    switch (offset) {
        case TPU_ID:
            return p->module_id;

        case TPU_RFCON1:
        case TPU_RFCON2:
        case TPU_RFSSCTB:
        case TPU_TCOR:
        case TPU_TOVF:
        case TPU_TINT1:
        case TPU_TINT2:
        case TPU_TOFFSET:
        case TPU_TFSKIP:
        case TPU_TCLT:
        case TPU_TCEAP:
        case TPU_TEAPT:
        case TPU_TEAPB:
            return ifx_tpu_kernel_read(p, offset, size);

        case TPU_TGERB:
            return extract32(p->tger, 0, 16);

        case TPU_TGERT:
            return extract32(p->tger, 16, 16);

        case TPU_TPARA:
            return p->param;

        case TPU_TFADE1:
            return extract32(p->fade, 0, 16);

        case TPU_TFADE2:
            return extract32(p->fade, 16, 16);

        case TPU_GSMCLK1B:
            return extract32(p->gsmclk1, 0, 16);

        case TPU_GSMCLK1T:
            return extract32(p->gsmclk1, 16, 16);

        case TPU_GSMCLK2B:
            return extract32(p->gsmclk2, 0, 16);

        case TPU_GSMCLK2T:
            return extract32(p->gsmclk2, 16, 16);

        case TPU_GSMCLK3:
            return p->gsmclk3;

        case TPU_RFRAM_BASE ... (TPU_IO_SIZE - 1):
            return extract32(p->ram[tpu_get_ram_index(offset)], (offset % 2) * 8, size * 8);

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg read: %02X\n", offset);
            return 0;
    }
}

static void tpu_write(IfxTpuKernel *p, uint32_t offset, uint32_t value, unsigned size) {
    switch (offset) {
        case TPU_RFCON1:
        case TPU_RFCON2:
        case TPU_RFSSCTB:
        case TPU_TCOR:
        case TPU_TOVF:
        case TPU_TINT1:
        case TPU_TINT2:
        case TPU_TOFFSET:
        case TPU_TFSKIP:
        case TPU_TCEAP:
        case TPU_TEAPT:
        case TPU_TEAPB:
            ifx_tpu_kernel_write(p, offset, value, size);
            break;

        case TPU_TGERB:
            p->next_tger = deposit32(p->next_tger, 0, 16, value);
            break;

        case TPU_TGERT:
            p->next_tger = deposit32(p->next_tger, 16, 16, value);
            break;

        case TPU_TPARA:
            p->param = value;
            ifx_tpu_kernel_update(p);
            break;

        case TPU_TFADE1:
            p->fade = deposit32(p->fade, 0, 16, value);
            break;

        case TPU_TFADE2:
            p->fade = deposit32(p->fade, 16, 16, value);
            break;

        case TPU_GSMCLK1B:
            p->gsmclk1 = deposit32(p->gsmclk1, 0, 16, value);
            break;

        case TPU_GSMCLK1T:
            p->gsmclk1 = deposit32(p->gsmclk1, 16, 16, value);
            break;

        case TPU_GSMCLK2B:
            p->gsmclk2 = deposit32(p->gsmclk2, 0, 16, value);
            break;

        case TPU_GSMCLK2T:
            p->gsmclk2 = deposit32(p->gsmclk2, 16, 16, value);
            break;

        case TPU_GSMCLK3:
            p->gsmclk3 = value;
            ifx_tpu_kernel_update(p);
            break;

        case TPU_RFRAM_BASE ... (TPU_IO_SIZE - 1): {
            uint32_t index = tpu_get_ram_index(offset);

            ifx_tpu_kernel_write_ram(p, index, deposit32(p->ram[index], (offset % 2) * 8, size * 8, value));
            break;
        }

        default:
            DEBUG_GUEST_ERROR(&p->dbg, "unknown reg write: %02X = %04X\n", offset, value);
            break;
    }
}

const TpuRegisterMap ifx_tpu_register_map_16 = {
    .size = TPU_IO_SIZE,
    .debug_regs = &ifx_tpu_16_debug_regs,
    .read = tpu_read,
    .write = tpu_write,
};
