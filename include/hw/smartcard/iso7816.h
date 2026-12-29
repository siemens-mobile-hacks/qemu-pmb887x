/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_SMARTCARD_ISO7816_H
#define HW_SMARTCARD_ISO7816_H

#include "qemu/debug-channel.h"
#include "qemu/fifo8.h"
#include "hw/char/uart-bus.h"
#include "hw/core/clock.h"
#include "hw/core/qdev.h"
#include "hw/core/sysbus.h"
#include "hw/power/power-pin.h"

#define ISO7816_HEADER_SIZE 5
#define ISO7816_MAX_DATA_SIZE 256
#define ISO7816_MAX_COMMAND_SIZE (ISO7816_HEADER_SIZE + ISO7816_MAX_DATA_SIZE)
#define ISO7816_MAX_ATR_SIZE 33
#define ISO7816_T0_NULL_BYTE 0x60

enum {
    ISO7816_OFFSET_CLA,
    ISO7816_OFFSET_INS,
    ISO7816_OFFSET_P1,
    ISO7816_OFFSET_P2,
    ISO7816_OFFSET_P3,
};

typedef struct ISO7816Response {
    uint8_t data[ISO7816_MAX_DATA_SIZE];
    size_t size;
    uint8_t sw1;
    uint8_t sw2;
} ISO7816Response;

static inline void iso7816_response_set_status(ISO7816Response *response,
                                               uint16_t status)
{
    response->sw1 = (uint8_t)(status >> 8);
    response->sw2 = (uint8_t)status;
}

#define TYPE_ISO7816_BUS "iso7816-bus"

/*
 * The slot is a device on the single-wire UART bus of the controller that its
 * IO line reaches. The card takes its bit rate from CLK.
 */
#define TYPE_ISO7816_SLOT "iso7816-slot"
OBJECT_DECLARE_SIMPLE_TYPE(ISO7816Slot, ISO7816_SLOT)

struct ISO7816Slot {
    SysBusDevice parent_obj;

    DebugChannel dbg;
    BusState *bus;
    Clock *clock;
    UARTPort host_port;
    qemu_irq io;
    PowerInput vcc;
    bool is_rst_high;
};

typedef enum ISO7816CardState {
    ISO7816_CARD_STATE_HEADER,
    ISO7816_CARD_STATE_PPS,
    ISO7816_CARD_STATE_COMMAND_DATA,
    ISO7816_CARD_STATE_RESPONSE,
} ISO7816CardState;

#define TYPE_ISO7816_CARD "iso7816-card"
OBJECT_DECLARE_TYPE(ISO7816Card, ISO7816CardClass, ISO7816_CARD)

struct ISO7816Card {
    DeviceState parent_obj;

    Clock *clock;
    QEMUTimer *tx_timer;
    Fifo8 output;

    bool reset;
    ISO7816CardState state;
    uint8_t command[ISO7816_MAX_COMMAND_SIZE];
    uint16_t command_size;
    uint16_t expected_command_size;
    uint32_t exchange_id;
    uint8_t atr_fidi;
    uint8_t fidi;
    uint8_t pps_fidi;
    bool pps_allowed;
    int64_t processing_ns;
    int64_t atr_delay_ns;
};

struct ISO7816CardClass {
    DeviceClass parent_class;

    const uint8_t *(*get_atr)(ISO7816Card *card, size_t *size);
    void (*cold_reset)(ISO7816Card *card);
    bool (*command_has_data)(ISO7816Card *card, const uint8_t *header);
    void (*exchange)(ISO7816Card *card, const uint8_t *command, size_t size,
                     uint32_t exchange_id);
    int64_t (*processing_ns)(ISO7816Card *card, const uint8_t *header);
};

void iso7816_card_complete(ISO7816Card *card, uint32_t exchange_id,
                           const ISO7816Response *response);

#endif
