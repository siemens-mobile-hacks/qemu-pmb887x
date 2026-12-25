/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include "qemu/coroutine.h"
#include "qemu/fifo8.h"
#include "qemu/timer.h"
#include "hw/core/clock.h"
#include "hw/core/irq.h"
#include "hw/smartcard/iso7816.h"

#define SIM_HOST_ATR_MAX ISO7816_MAX_ATR_SIZE

typedef struct SimHost SimHost;
typedef struct SimHostApdu SimHostApdu;

/* A command of GSM 11.11 section 9.2: data goes to the card, or expected bytes come back, never both. */
struct SimHostApdu {
    uint8_t header[ISO7816_HEADER_SIZE];
    const uint8_t *data;
    uint8_t response[ISO7816_MAX_DATA_SIZE];
    size_t response_size;
    uint16_t sw;
};

/* The interface device side of ISO/IEC 7816-3 for protocol T=0, driven from one coroutine at a time. */
struct SimHost {
    ISO7816HostBus *bus;
    qemu_irq io;
    qemu_irq rst;
    Clock *clk;
    uint32_t clk_hz;

    QEMUTimer timer;
    Coroutine *waiter;
    bool is_waiting_rx;
    Fifo8 rx_fifo;
    uint16_t fi;
    uint32_t clocks_per_etu;
    int64_t tx_ready_ns;
    uint32_t generation;
};

void sim_host_init(SimHost *h, DeviceState *dev, uint32_t clk_hz);
void sim_host_finalize(SimHost *h);
void sim_host_reset(SimHost *h);
bool coroutine_fn sim_host_power_on(SimHost *h, uint8_t *atr, size_t *atr_size);
void sim_host_power_off(SimHost *h);
bool coroutine_fn sim_host_negotiate(SimHost *h, uint8_t fidi);
bool coroutine_fn sim_host_transceive(SimHost *h, SimHostApdu *apdu);
