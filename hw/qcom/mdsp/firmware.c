/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include <zlib.h>
#include "hw/core/irq.h"
#include "qemu/timer.h"

#include "firmware-bluetooth.h"
#include "firmware-gsm.h"
#include "firmware-wcdma.h"
#include "firmware.h"

#define MDSP_START_DELAY_NS (100 * SCALE_US)
#define MDSP_CONTROL_DELAY_NS (20 * SCALE_US)

/* Shared memory of the master controller, offsets in the window of the module. */
#define MDSP_CELL_HALT 0x200000
#define MDSP_CELL_STARTED 0x20625A
#define MDSP_CELL_CONTROL_COMMAND 0x206310
#define MDSP_CELL_ACTIVE_MODULES 0x40B37C
#define MDSP_CELL_REQUESTED_MODULES 0x40B380

enum MdspFirmwareState {
    MDSP_FIRMWARE_STOPPED,
    MDSP_FIRMWARE_STARTING,
    MDSP_FIRMWARE_RUNNING,
};

enum MdspControlCommand {
    MDSP_CONTROL_NONE = 0,
    MDSP_CONTROL_SET_MODULES = 1,
    MDSP_CONTROL_SUSPEND = 4,
    MDSP_CONTROL_RESUME = 5,
};

/* Bits of the module masks. */
#define MDSP_MODULE_BLUETOOTH BIT(2)
#define MDSP_MODULE_GSM BIT(5)
#define MDSP_MODULE_WCDMA BIT(6)

typedef struct MdspProgram MdspProgram;

/* A known program: the checksum of its largest segment. */
struct MdspProgram {
    const char *name;
    uint32_t segment_addr;
    uint32_t segment_size;
    uint32_t segment_crc;
};

struct MdspFirmware {
    QcomMdsp *dsp;
    QEMUTimer *timer;
    enum MdspFirmwareState state;
    bool is_control_pending;
    uint32_t active_modules;
    MdspBluetooth *bluetooth;
    MdspGsm *gsm;
    MdspWcdma *wcdma;
};

static const MdspProgram mdsp_programs[] = {
    { "0430 2005-06-01 09:35", 0x80AAB0, 0x1038, 0x71E30CAC },
};

static const MdspProgram *firmware_find_program(MdspFirmware *fw) {
    for (size_t i = 0; i < ARRAY_SIZE(mdsp_programs); i++) {
        const MdspProgram *program = &mdsp_programs[i];
        const void *segment = mdsp_get_memory(fw->dsp, program->segment_addr, program->segment_size);
        uint32_t crc = crc32(0, segment, program->segment_size);

        if (crc == program->segment_crc)
            return program;
        DEBUG_LOG(&fw->dsp->dbg, "segment %06X has the checksum %08X\n", program->segment_addr, crc);
    }
    return NULL;
}

static void firmware_schedule(MdspFirmware *fw) {
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    if (timer_pending(fw->timer))
        return;
    if (fw->state == MDSP_FIRMWARE_STARTING) {
        timer_mod_ns(fw->timer, now + MDSP_START_DELAY_NS);
    } else if (fw->state == MDSP_FIRMWARE_RUNNING && fw->is_control_pending) {
        timer_mod_ns(fw->timer, now + MDSP_CONTROL_DELAY_NS);
    }
}

static void firmware_run_program(MdspFirmware *fw) {
    const MdspProgram *program = firmware_find_program(fw);

    if (!program) {
        DEBUG_UNIMP(&fw->dsp->dbg, "unknown program, the DSP does not answer\n");
        fw->state = MDSP_FIRMWARE_STOPPED;
        return;
    }

    DEBUG_LOG(&fw->dsp->dbg, "program %s\n", program->name);
    fw->state = MDSP_FIRMWARE_RUNNING;
    mdsp_write16(fw->dsp, MDSP_CELL_HALT, 0);
    mdsp_write16(fw->dsp, MDSP_CELL_STARTED, 1);
}

static void firmware_set_modules(MdspFirmware *fw, uint32_t modules) {
    uint32_t started = modules & ~fw->active_modules;
    uint32_t stopped = fw->active_modules & ~modules;
    uint32_t unknown_modules = modules & ~(MDSP_MODULE_BLUETOOTH | MDSP_MODULE_GSM | MDSP_MODULE_WCDMA);

    DEBUG_LOG(&fw->dsp->dbg, "modules %02X\n", modules);
    if (unknown_modules)
        DEBUG_UNIMP(&fw->dsp->dbg, "modules %02X do not answer\n", unknown_modules);
    fw->active_modules = modules;
    if (stopped & MDSP_MODULE_BLUETOOTH)
        mdsp_bluetooth_stop(fw->bluetooth);
    if (stopped & MDSP_MODULE_GSM)
        mdsp_gsm_stop(fw->gsm);
    if (stopped & MDSP_MODULE_WCDMA)
        mdsp_wcdma_stop(fw->wcdma);
    if (started & MDSP_MODULE_BLUETOOTH)
        mdsp_bluetooth_start(fw->bluetooth);
    if (started & MDSP_MODULE_GSM)
        mdsp_gsm_start(fw->gsm);
    if (started & MDSP_MODULE_WCDMA)
        mdsp_wcdma_start(fw->wcdma);
    mdsp_write32(fw->dsp, MDSP_CELL_ACTIVE_MODULES, modules);
}

static void firmware_execute_control_command(MdspFirmware *fw) {
    uint16_t command = mdsp_read16(fw->dsp, MDSP_CELL_CONTROL_COMMAND);

    fw->is_control_pending = false;
    switch (command) {
        case MDSP_CONTROL_NONE:
            return;
        case MDSP_CONTROL_SET_MODULES:
            firmware_set_modules(fw, mdsp_read32(fw->dsp, MDSP_CELL_REQUESTED_MODULES));
            break;
        case MDSP_CONTROL_SUSPEND:
        case MDSP_CONTROL_RESUME:
            break;
        default:
            DEBUG_UNIMP(&fw->dsp->dbg, "control command %u\n", command);
            return;
    }
    mdsp_write16(fw->dsp, MDSP_CELL_CONTROL_COMMAND, MDSP_CONTROL_NONE);
    qemu_irq_pulse(fw->dsp->irqs[MDSP_IRQ_INT1]);
}

static void firmware_handle_timer(void *opaque) {
    MdspFirmware *fw = opaque;

    if (fw->state == MDSP_FIRMWARE_STARTING) {
        firmware_run_program(fw);
    } else {
        firmware_execute_control_command(fw);
    }
    firmware_schedule(fw);
}

MdspFirmware *mdsp_firmware_new(QcomMdsp *dsp) {
    MdspFirmware *fw = g_new0(MdspFirmware, 1);

    fw->dsp = dsp;
    fw->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, firmware_handle_timer, fw);
    fw->bluetooth = mdsp_bluetooth_new(dsp);
    fw->gsm = mdsp_gsm_new(dsp);
    fw->wcdma = mdsp_wcdma_new(dsp);
    return fw;
}

void mdsp_firmware_free(MdspFirmware *fw) {
    mdsp_bluetooth_free(fw->bluetooth);
    mdsp_gsm_free(fw->gsm);
    mdsp_wcdma_free(fw->wcdma);
    timer_free(fw->timer);
    g_free(fw);
}

void mdsp_firmware_stop(MdspFirmware *fw) {
    timer_del(fw->timer);
    mdsp_bluetooth_stop(fw->bluetooth);
    mdsp_gsm_stop(fw->gsm);
    mdsp_wcdma_stop(fw->wcdma);
    fw->active_modules = 0;
    fw->state = MDSP_FIRMWARE_STOPPED;
    fw->is_control_pending = false;
}

void mdsp_firmware_start(MdspFirmware *fw) {
    fw->state = MDSP_FIRMWARE_STARTING;
    firmware_schedule(fw);
}

void mdsp_firmware_pause(MdspFirmware *fw) {
    timer_del(fw->timer);
    mdsp_bluetooth_pause(fw->bluetooth);
    mdsp_gsm_pause(fw->gsm);
    mdsp_wcdma_pause(fw->wcdma);
}

void mdsp_firmware_resume(MdspFirmware *fw) {
    firmware_schedule(fw);
    mdsp_bluetooth_resume(fw->bluetooth);
    mdsp_gsm_resume(fw->gsm);
    mdsp_wcdma_resume(fw->wcdma);
}

void mdsp_firmware_handle_command_interrupt(MdspFirmware *fw) {
    if (fw->state != MDSP_FIRMWARE_STOPPED)
        mdsp_wcdma_handle_command_interrupt(fw->wcdma);
}

void mdsp_firmware_handle_interrupts(MdspFirmware *fw, uint32_t sources) {
    if (fw->state == MDSP_FIRMWARE_STOPPED)
        return;
    if (sources & MDSP_DSP_INT_CONTROL) {
        fw->is_control_pending = true;
        firmware_schedule(fw);
    }
    if (sources & MDSP_DSP_INT_SLEEP)
        mdsp_gsm_handle_sleep_interrupt(fw->gsm);
    if (sources & MDSP_DSP_INT_BLUETOOTH)
        mdsp_bluetooth_handle_command_interrupt(fw->bluetooth);
}

void mdsp_firmware_handle_gsm_frame(MdspFirmware *fw) {
    mdsp_gsm_handle_frame(fw->gsm);
}
