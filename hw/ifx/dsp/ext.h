/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_IFX_DSP_EXT_H
#define HW_IFX_DSP_EXT_H

#include "hw/core/clock.h"
#include "hw/core/irq.h"
#include "hw/core/qdev.h"
#include "hw/ifx/dsp.h"
#include "hw/ifx/dsp/time.h"

#define TYPE_IFX_DSP_EXT "ifx-dsp-ext"
OBJECT_DECLARE_SIMPLE_TYPE(IfxDspExt, IFX_DSP_EXT)

#define DSP_EXT_REQUEST_COUNT   4
#define DSP_EXT_INPUT_COUNT     2
#define DSP_EXT_OUTPUT_COUNT    3
#define DSP_EXT_GSM_LINE_COUNT  12

typedef struct DspClocks DspClocks;

struct DspClocks {
    uint32_t core_hz;
    uint32_t peripheral_hz;
    uint32_t afe_hz;
    uint32_t baseband_hz;
};

/*
 * The boundary of the DSP, the device EXT in the wires.  Inside the DSP it drives the time, the clocks and the signals
 * from outside, and the buses of the DSP device and the memory of the MCU are its children.  In the other direction it
 * passes the signals of the blocks to the lines of the DSP device.
 */
struct IfxDspExt {
    DeviceState parent_obj;
    DspTime *time;
    Clock *peripheral_clock;
    Clock *afe_clock;
    Clock *baseband_clock;
    Clock *ms_clock;
    qemu_irq requests[DSP_EXT_REQUEST_COUNT];
    qemu_irq inputs[DSP_EXT_INPUT_COUNT];
    qemu_irq chip_reset;
    qemu_irq gsm_lines[DSP_EXT_GSM_LINE_COUNT];
    uint16_t input_levels;
    uint16_t gsm_levels;
    qemu_irq *mcu_interrupts;
    qemu_irq *outputs;
};

extern const char *const dsp_gsm_line_names[DSP_EXT_GSM_LINE_COUNT];

/* mcu_memory can be NULL.  The lines stay with the DSP device, which can connect them later. */
IfxDspExt *dsp_ext_create(DeviceState *dsp, MemoryRegion *mcu_memory, qemu_irq *mcu_interrupts, qemu_irq *outputs);
void dsp_ext_set_clocks(IfxDspExt *ext, const DspClocks *clocks);

/* The lines keep their levels over a reset of the DSP, and the blocks see only changes. */
void dsp_ext_set_input(IfxDspExt *ext, size_t index, bool level);
void dsp_ext_set_gsm_line(IfxDspExt *ext, size_t index, bool level);

#endif
