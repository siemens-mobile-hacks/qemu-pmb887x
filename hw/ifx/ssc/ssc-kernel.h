/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/core/sysbus.h"
#include "hw/ssi/ssi.h"
#include "qemu/fifo32.h"
#include "qemu/timer.h"
#include "system/debug-channel.h"

#define TYPE_IFX_SSC_KERNEL "ifx-ssc-kernel"
OBJECT_DECLARE_TYPE(IfxSscKernel, IfxSscKernelClass, IFX_SSC_KERNEL)

#define SSC_ID_BASE 0x4500

enum SscEvent {
    SSC_EVENT_TX,
    SSC_EVENT_RX,
    SSC_EVENT_ERR,
    SSC_EVENTS,
};

/* The last request, TMO, has no event in the model. */
#define SSC_REQUESTS (SSC_EVENTS + 1)

struct IfxSscKernel {
    SysBusDevice parent_obj;
    /* The class of the object: a checked cast on every register access is too slow. */
    const IfxSscKernelClass *klass;
    MemoryRegion mmio;
    DebugChannel dbg;
    uint32_t module_id;
    /* The Write Hardware Bits register exists: the error flags of CON change only through it. */
    bool has_whb;
    /* An error sets its flag even when its enable bit is clear. */
    bool has_masked_error_flags;

    uint32_t pisel;
    uint32_t br;
    uint32_t con;
    uint32_t status;
    uint16_t tb;
    uint16_t rb;
    uint32_t rxfcon;
    uint32_t txfcon;

    Fifo32 tx_fifo_buffered;
    Fifo32 rx_fifo_buffered;

    Fifo32 tx_fifo_single;
    Fifo32 rx_fifo_single;

    Fifo32 *rx_fifo;
    Fifo32 *tx_fifo;
    QEMUTimer *transfer_timer;
    int64_t transfer_end_ps;
    int64_t transfer_remaining_ps;
    uint16_t tx_data;
    bool transfer_pending;

    uint32_t mask;
    uint32_t bits;

    SSIBus *bus;
    qemu_irq gpio_sclk;
    qemu_irq gpio_mtsr;
};

/* The device around the module kernel: its clock, interrupt requests and DMA requests. */
struct IfxSscKernelClass {
    SysBusDeviceClass parent_class;

    uint32_t (*get_clock_hz)(IfxSscKernel *p);
    void (*raise_event)(IfxSscKernel *p, enum SscEvent event);
    void (*update_dma)(IfxSscKernel *p);
    /* Return false for an unknown register. */
    bool (*read)(IfxSscKernel *p, uint32_t offset, uint32_t *value);
    bool (*write)(IfxSscKernel *p, uint32_t offset, uint32_t value);
};

bool ifx_ssc_kernel_read(IfxSscKernel *p, uint32_t offset, uint32_t *value);
bool ifx_ssc_kernel_write(IfxSscKernel *p, uint32_t offset, uint32_t value);
void ifx_ssc_kernel_reset(IfxSscKernel *p);
/* Follows a change of the clock. */
void ifx_ssc_kernel_update(IfxSscKernel *p);
bool ifx_ssc_kernel_has_transmit_request(IfxSscKernel *p);
bool ifx_ssc_kernel_has_receive_request(IfxSscKernel *p);
