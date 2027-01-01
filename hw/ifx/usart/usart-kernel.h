/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "hw/char/uart-bus.h"
#include "hw/core/sysbus.h"
#include "qemu/fifo32.h"
#include "system/debug-channel.h"

#define TYPE_IFX_USART_KERNEL "ifx-usart-kernel"
OBJECT_DECLARE_TYPE(IfxUsartKernel, IfxUsartKernelClass, IFX_USART_KERNEL)

#define USART_ID_BASE 0x4400

enum UsartEvent {
    USART_EVENT_TX,
    USART_EVENT_TBUF,
    USART_EVENT_RX,
    USART_EVENT_ERR,
    USART_EVENT_ABSTART,
    USART_EVENT_ABDET,
    USART_EVENT_CTS,
    USART_EVENT_TMO,
    USART_EVENTS,
};

struct IfxUsartKernel {
    SysBusDevice parent_obj;
    /* The class of the object: a checked cast on every register access is too slow. */
    const IfxUsartKernelClass *klass;
    MemoryRegion mmio;
    DebugChannel dbg;
    uint32_t module_id;
    /* The Write Hardware Bits registers exist: CON.REN, the error flags and ABCON.ABEN change only through them. */
    bool has_whb;
    /* BG shows the reload value, not the running baud rate timer. */
    bool reads_baud_reload;

    QEMUTimer *tx_timer;
    QEMUTimer *tmo_timer;
    int64_t tmo_remaining_ns;
    QEMUTimer *break_timer;
    int64_t tx_data_end_ns;
    int64_t tx_frame_end_ns;
    int64_t rx_end_ns;
    int64_t tx_stopped_ns;
    uint64_t tx_millibaud;
    bool is_tx_running;
    bool is_tx_busy;
    bool is_tx_stalled;
    bool is_tx_looped;
    bool is_tx_on_line;
    bool is_rx_pending;
    bool cts_input_active;
    bool rxd_level;
    bool is_break_level;

    /* The character that the peer sends. */
    int64_t wire_frame_ns;
    int64_t wire_end_ns;
    uint8_t wire_byte;

    UARTBus uart;

    Fifo32 tx_fifo_buffered;
    Fifo32 rx_fifo_buffered;

    Fifo32 tx_fifo_single;
    Fifo32 rx_fifo_single;

    uint16_t tx_frame;
    uint16_t rx_frame;

    Fifo32 *rx_fifo;
    Fifo32 *tx_fifo;

    uint32_t pisel;
    uint32_t con;
    uint32_t bg;
    uint32_t fdv;
    uint32_t pmw;
    uint16_t txb;
    uint16_t rxb;
    uint32_t abcon;
    uint32_t abstat;
    uint32_t rxfcon;
    uint32_t txfcon;
    uint32_t whbcon;
    uint32_t fccon;
    uint32_t fcstat;
    uint32_t tmo;

    qemu_irq gpio_txd;
    qemu_irq gpio_rts;
};

/* The device around the module kernel: its clock, interrupt requests and DMA requests. */
struct IfxUsartKernelClass {
    SysBusDeviceClass parent_class;

    uint32_t (*get_clock_hz)(IfxUsartKernel *p);
    void (*raise_event)(IfxUsartKernel *p, enum UsartEvent event);
    void (*update_dma)(IfxUsartKernel *p);
    uint32_t (*read)(IfxUsartKernel *p, uint32_t offset);
    void (*write)(IfxUsartKernel *p, uint32_t offset, uint32_t value);
};

extern const VMStateDescription vmstate_ifx_usart_kernel;

uint32_t ifx_usart_kernel_read(IfxUsartKernel *p, uint32_t offset);
void ifx_usart_kernel_write(IfxUsartKernel *p, uint32_t offset, uint32_t value);
void ifx_usart_kernel_reset(IfxUsartKernel *p);
/* Follows a change of the settings or of the clock. */
void ifx_usart_kernel_update(IfxUsartKernel *p);
bool ifx_usart_kernel_has_receive_level(IfxUsartKernel *p);
int ifx_usart_kernel_get_rxd_level(IfxUsartKernel *p, int64_t now_ns);
int ifx_usart_kernel_get_txd_level(IfxUsartKernel *p, int64_t now_ns);
