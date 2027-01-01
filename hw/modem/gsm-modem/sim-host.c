/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/aio.h"
#include "hw/core/pin-group.h"
#include "hw/core/qdev-clock.h"

#include "hw/modem/sim-host.h"

/* ISO/IEC 7816-3 sections 7.1 and 8: the initial etu is 372 clocks, a character takes 12 etu. */
#define SIM_HOST_DEFAULT_FI 372
#define SIM_HOST_DEFAULT_DI 1
#define SIM_HOST_CHARACTER_ETU 12
/* ISO/IEC 7816-3 section 6.2.2: RST stays low for at least 400 clocks; the ATR starts within 40000 clocks. */
#define SIM_HOST_RESET_CLOCKS 400
#define SIM_HOST_ATR_START_CLOCKS 40000
/* ISO/IEC 7816-3 section 10.2: the waiting time is 960 * WI * Fi clocks with the default WI of 10. */
#define SIM_HOST_WAITING_TIME_FI_UNITS 9600
#define SIM_HOST_RX_FIFO_SIZE 512

#define SIM_HOST_ATR_T0_HISTORICAL_MASK 0x0F
#define SIM_HOST_ATR_TD_PROTOCOL_MASK 0x0F
#define SIM_HOST_ATR_TD_PRESENT 0x80
#define SIM_HOST_ATR_INTERFACE_PRESENT 0xF0
/* ISO/IEC 7816-3 section 10.3.3: SW1 is 6X (except 60) or 9X. */
#define SIM_HOST_SW1_GROUP_MASK 0xF0
#define SIM_HOST_SW1_GROUP_6X 0x60
#define SIM_HOST_SW1_GROUP_9X 0x90
#define SIM_HOST_PPS_START 0xFF
#define SIM_HOST_PPS0_PPS1 0x10
#define SIM_HOST_PPS_SIZE 4

/* ISO/IEC 7816-3 Table 7: the clock rate conversion integer Fi of the high nibble of TA1. */
static const uint16_t sim_host_fi_values[16] = {
    372, 372, 558, 744, 1116, 1488, 1860, 0, 0, 512, 768, 1024, 1536, 2048,
};
/* ISO/IEC 7816-3 Table 8: the baud rate adjustment integer Di of the low nibble of TA1. */
static const uint8_t sim_host_di_values[16] = { 0, 1, 2, 4, 8, 16, 32, 64, 12, 20 };

static int64_t sim_host_clocks_to_ns(SimHost *h, uint64_t clocks) {
    return muldiv64(clocks, NANOSECONDS_PER_SECOND, h->clk_hz);
}

static uint32_t sim_host_get_baud(SimHost *h) {
    return muldiv64(h->clk_hz, h->di, h->fi);
}

static int64_t sim_host_waiting_time_ns(SimHost *h) {
    return sim_host_clocks_to_ns(h, (uint64_t) SIM_HOST_WAITING_TIME_FI_UNITS * h->fi);
}

static void sim_host_wake(SimHost *h) {
    Coroutine *waiter = h->waiter;

    h->waiter = NULL;
    if (waiter)
        aio_co_wake(waiter);
}

static void sim_host_handle_timer(void *opaque) {
    sim_host_wake(opaque);
}

/* Returns false when the host was reset meanwhile. */
static bool coroutine_fn sim_host_wait_until(SimHost *h, int64_t deadline_ns) {
    uint32_t generation = h->generation;

    h->is_waiting_rx = false;
    h->waiter = qemu_coroutine_self();
    timer_mod(&h->timer, deadline_ns);
    qemu_coroutine_yield();
    return generation == h->generation;
}

static bool coroutine_fn sim_host_receive_byte(SimHost *h, int64_t timeout_ns, uint8_t *byte) {
    uint32_t generation = h->generation;

    if (fifo8_is_empty(&h->rx_fifo)) {
        h->is_waiting_rx = true;
        h->waiter = qemu_coroutine_self();
        timer_mod(&h->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + timeout_ns);
        qemu_coroutine_yield();
        if (generation != h->generation || fifo8_is_empty(&h->rx_fifo))
            return false;
    }
    *byte = fifo8_pop(&h->rx_fifo);
    return true;
}

/* ISO/IEC 7816-3 section 7.2: the leading edges of two characters the host sends are at least 12 etu apart. */
static bool coroutine_fn sim_host_send_byte(SimHost *h, uint8_t byte) {
    int64_t start_ns = MAX(qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL), h->tx_ready_ns);
    int64_t end_ns = start_ns + sim_host_clocks_to_ns(h, (uint64_t) SIM_HOST_CHARACTER_ETU * h->fi) / h->di;

    if (!sim_host_wait_until(h, end_ns))
        return false;
    h->tx_ready_ns = end_ns;
    uart_bus_send(&h->bus, byte, sim_host_get_baud(h), end_ns);
    return true;
}

static bool coroutine_fn sim_host_send(SimHost *h, const uint8_t *data, size_t size) {
    for (size_t i = 0; i < size; i++) {
        if (!sim_host_send_byte(h, data[i]))
            return false;
    }
    return true;
}

static bool coroutine_fn sim_host_receive(SimHost *h, uint8_t *data, size_t size) {
    for (size_t i = 0; i < size; i++) {
        if (!sim_host_receive_byte(h, sim_host_waiting_time_ns(h), &data[i]))
            return false;
    }
    return true;
}

static void sim_host_handle_receive(DeviceState *dev, uint8_t value, uint32_t baud, int64_t _frame_end_ns) {
    SimHost *h = container_of(UART_BUS(qdev_get_child_bus(dev, "CARD")), SimHost, bus);

    if (!uart_is_baud_compatible(sim_host_get_baud(h), baud) || fifo8_is_full(&h->rx_fifo))
        return;
    fifo8_push(&h->rx_fifo, value);
    if (h->waiter && h->is_waiting_rx) {
        timer_del(&h->timer);
        sim_host_wake(h);
    }
}

/*
 * ISO/IEC 7816-3 section 8.2: after TS and T0 each TDi announces the interface bytes of the next group; the historical
 * bytes follow, and TCK ends the ATR when a protocol other than T=0 is offered.
 */
static bool coroutine_fn sim_host_receive_atr(SimHost *h, uint8_t *atr, size_t *atr_size) {
    size_t size = 0;
    bool has_tck = false;

    int64_t start_timeout_ns = sim_host_clocks_to_ns(h, SIM_HOST_ATR_START_CLOCKS) + sim_host_waiting_time_ns(h);
    if (!sim_host_receive_byte(h, start_timeout_ns, &atr[size++]))
        return false;
    if (!sim_host_receive(h, &atr[size], 1))
        return false;

    uint8_t indicator = atr[size++];
    size_t historical = indicator & SIM_HOST_ATR_T0_HISTORICAL_MASK;
    while (true) {
        size_t interface_bytes = ctpop8(indicator & SIM_HOST_ATR_INTERFACE_PRESENT);
        bool has_td = indicator & SIM_HOST_ATR_TD_PRESENT;

        if (size + interface_bytes > SIM_HOST_ATR_MAX || !sim_host_receive(h, &atr[size], interface_bytes))
            return false;
        size += interface_bytes;
        if (!has_td)
            break;
        indicator = atr[size - 1];
        has_tck |= (indicator & SIM_HOST_ATR_TD_PROTOCOL_MASK) != 0;
    }

    size_t tail = historical + (has_tck ? 1 : 0);
    if (size + tail > SIM_HOST_ATR_MAX || !sim_host_receive(h, &atr[size], tail))
        return false;
    *atr_size = size + tail;
    return true;
}

bool coroutine_fn sim_host_power_on(SimHost *h, uint8_t *atr, size_t *atr_size) {
    sim_host_reset(h);
    clock_update_hz(h->clk, h->clk_hz);
    qemu_set_irq(h->rst, 0);
    int64_t reset_end_ns = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) + sim_host_clocks_to_ns(h, SIM_HOST_RESET_CLOCKS);
    if (!sim_host_wait_until(h, reset_end_ns))
        return false;
    qemu_set_irq(h->rst, 1);
    return sim_host_receive_atr(h, atr, atr_size);
}

void sim_host_power_off(SimHost *h) {
    sim_host_reset(h);
    qemu_set_irq(h->rst, 0);
    clock_update_hz(h->clk, 0);
}

/* ISO/IEC 7816-3 section 9: PPS proposes Fi and Di of TA1 for T=0; the card accepts by echoing the request. */
bool coroutine_fn sim_host_negotiate(SimHost *h, uint8_t fidi) {
    uint8_t request[SIM_HOST_PPS_SIZE] = { SIM_HOST_PPS_START, SIM_HOST_PPS0_PPS1, fidi };
    uint8_t reply[SIM_HOST_PPS_SIZE];
    uint16_t fi = sim_host_fi_values[fidi >> 4];
    uint8_t di = sim_host_di_values[fidi & 0x0F];

    if (!fi || !di)
        return false;
    request[3] = request[0] ^ request[1] ^ request[2];
    if (!sim_host_send(h, request, sizeof(request)) || !sim_host_receive(h, reply, sizeof(reply)))
        return false;
    if (memcmp(request, reply, sizeof(reply)))
        return false;
    h->fi = fi;
    h->di = di;
    return true;
}

/*
 * ISO/IEC 7816-3 section 10.3.3: after the header the card sends procedure bytes. NULL (0x60) asks to wait, INS lets
 * the rest of the data through, INS xor 0xFF one byte; SW1 (0x6X or 0x9X) and SW2 end the command.
 */
bool coroutine_fn sim_host_transceive(SimHost *h, SimHostApdu *apdu) {
    uint8_t ins = apdu->header[ISO7816_OFFSET_INS];
    size_t length = apdu->header[ISO7816_OFFSET_P3];
    bool is_outgoing = apdu->data != NULL;
    size_t total = (!is_outgoing && length == 0) ? ISO7816_MAX_DATA_SIZE : length;
    size_t done = 0;

    apdu->response_size = 0;
    if (!sim_host_send(h, apdu->header, ISO7816_HEADER_SIZE))
        return false;

    while (true) {
        uint8_t procedure;
        if (!sim_host_receive_byte(h, sim_host_waiting_time_ns(h), &procedure))
            return false;

        if (procedure == ISO7816_T0_NULL_BYTE)
            continue;
        uint8_t group = procedure & SIM_HOST_SW1_GROUP_MASK;
        if (group == SIM_HOST_SW1_GROUP_6X || group == SIM_HOST_SW1_GROUP_9X) {
            uint8_t sw2;
            if (!sim_host_receive(h, &sw2, 1))
                return false;
            apdu->sw = (procedure << 8) | sw2;
            apdu->response_size = is_outgoing ? 0 : done;
            return true;
        }

        size_t chunk;
        if (procedure == ins) {
            chunk = total - done;
        } else if (procedure == (ins ^ 0xFF)) {
            chunk = MIN(1, total - done);
        } else {
            return false;
        }

        bool is_transferred = is_outgoing ? sim_host_send(h, &apdu->data[done], chunk) :
            sim_host_receive(h, &apdu->response[done], chunk);
        if (!is_transferred)
            return false;
        done += chunk;
    }
}

void sim_host_reset(SimHost *h) {
    h->generation++;
    timer_del(&h->timer);
    fifo8_reset(&h->rx_fifo);
    h->fi = SIM_HOST_DEFAULT_FI;
    h->di = SIM_HOST_DEFAULT_DI;
    h->tx_ready_ns = 0;
    sim_host_wake(h);
}

static void sim_host_handle_io(void *_opaque, int _n, int _level) {
}

void sim_host_init(SimHost *h, DeviceState *dev, uint32_t clk_hz) {
    const char *lines[UART_SINGLE_WIRE_PINS] = { [UART_SINGLE_WIRE_PIN_CONTROLLER] = "CCIO" };

    h->clk_hz = clk_hz;
    qbus_init(&h->bus, sizeof(h->bus), TYPE_UART_BUS, dev, "CARD");
    h->bus.receive = sim_host_handle_receive;
    pin_group_add_bus(dev, "CARD", &uart_single_wire_pin_protocol, lines, BUS(&h->bus));
    qdev_init_gpio_in_named(dev, sim_host_handle_io, "CCIO", 1);
    qdev_init_gpio_out_named(dev, &h->io, "CCIO", 1);
    qdev_init_gpio_out_named(dev, &h->rst, "CCRST", 1);
    h->clk = qdev_init_clock_out(dev, "CCLK");
    timer_init_ns(&h->timer, QEMU_CLOCK_VIRTUAL, sim_host_handle_timer, h);
    fifo8_create(&h->rx_fifo, SIM_HOST_RX_FIFO_SIZE);
}

void sim_host_finalize(SimHost *h) {
    timer_deinit(&h->timer);
    fifo8_destroy(&h->rx_fifo);
}
