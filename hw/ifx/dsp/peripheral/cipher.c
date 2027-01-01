/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitops.h"
#include "hw/ifx/dsp/peripheral/internal.h"
#include "hw/ifx/dsp/peripheral/regs.h"
#include "hw/gsm/kasumi.h"

#define CIPHER_REGISTER_COUNT   (TEAK_CIPH_KDATA4 + 1)
#define CIPHER_V1_CONTROL_MASK  0xFFFF
/* The second version knows neither EDGE nor A5/3. */
#define CIPHER_V2_CONTROL_MASK  (TEAK_CIPHERv2_CSTAT_CACT | TEAK_CIPHERv2_CSTAT_A52)
#define CIPHER_STREAM_OFFSET    0x0020
#define CIPHER_GSM_BITS     114
#define CIPHER_EDGE_BITS        348
#define CIPHER_A512_GSM_CYCLES  4784
#define CIPHER_A512_EDGE_CYCLES 12480
#define CIPHER_A53_GSM_CYCLES   1872
#define CIPHER_A53_EDGE_CYCLES  3744

#define A5_R1_LENGTH        19
#define A5_R2_LENGTH        22
#define A5_R3_LENGTH        23
#define A5_R4_LENGTH        17
#define A5_R1_MASK      ((1U << A5_R1_LENGTH) - 1)
#define A5_R2_MASK      ((1U << A5_R2_LENGTH) - 1)
#define A5_R3_MASK      ((1U << A5_R3_LENGTH) - 1)
#define A5_R4_MASK      ((1U << A5_R4_LENGTH) - 1)
#define A5_R1_TAPS      0x072000
#define A5_R2_TAPS      0x300000
#define A5_R3_TAPS      0x700080
#define A5_R4_TAPS      0x010800
#define A51_R1_CLOCK        0x000100
#define A51_R2_CLOCK        0x000400
#define A51_R3_CLOCK        0x000400
#define A52_R4_CLOCK0       0x000400
#define A52_R4_CLOCK1       0x000008
#define A52_R4_CLOCK2       0x000080

typedef struct IfxDspCipher IfxDspCipher;
typedef struct IfxDspCipherClass IfxDspCipherClass;

struct IfxDspCipher {
    DspPeripheral peripheral;
    uint16_t control_mask;
    uint16_t registers[CIPHER_REGISTER_COUNT];
    qemu_irq irq;
    size_t cycles_remaining;
    bool active;
};

struct IfxDspCipherClass {
    DspPeripheralClass parent_class;
    uint16_t control_mask;
};

#define TYPE_IFX_DSP_CIPHER     "ifx-dsp-cipher"
#define TYPE_IFX_DSP_CIPHER_V2  "ifx-dsp-cipher-v2"
OBJECT_DECLARE_TYPE(IfxDspCipher, IfxDspCipherClass, IFX_DSP_CIPHER)

static uint32_t cipher_parity(uint32_t value) {
    value ^= value >> 16;
    value ^= value >> 8;
    value ^= value >> 4;
    return 0x6996U >> (value & 0x0F) & 1;
}

static bool cipher_majority(bool first, bool second, bool third) {
    return first + second + third >= 2;
}

static uint32_t cipher_clock_register(uint32_t value, uint32_t mask, uint32_t taps) {
    uint32_t shifted = value << 1 & mask;
    return shifted | cipher_parity(value & taps);
}

static void cipher_a51_clock(uint32_t registers[3], bool force) {
    bool clocks[3] = {
        (registers[0] & A51_R1_CLOCK) != 0,
        (registers[1] & A51_R2_CLOCK) != 0,
        (registers[2] & A51_R3_CLOCK) != 0,
    };
    bool majority = cipher_majority(clocks[0], clocks[1], clocks[2]);

    if (force || clocks[0] == majority)
        registers[0] = cipher_clock_register(registers[0], A5_R1_MASK, A5_R1_TAPS);
    if (force || clocks[1] == majority)
        registers[1] = cipher_clock_register(registers[1], A5_R2_MASK, A5_R2_TAPS);
    if (force || clocks[2] == majority)
        registers[2] = cipher_clock_register(registers[2], A5_R3_MASK, A5_R3_TAPS);
}

static uint8_t cipher_a51_output(const uint32_t registers[3]) {
    return registers[0] >> (A5_R1_LENGTH - 1) ^ registers[1] >> (A5_R2_LENGTH - 1) ^
        registers[2] >> (A5_R3_LENGTH - 1);
}

static void cipher_a52_clock(uint32_t registers[4], bool force) {
    bool clocks[3] = {
        (registers[3] & A52_R4_CLOCK0) != 0,
        (registers[3] & A52_R4_CLOCK1) != 0,
        (registers[3] & A52_R4_CLOCK2) != 0,
    };
    bool majority = cipher_majority(clocks[0], clocks[1], clocks[2]);

    if (force || clocks[0] == majority)
        registers[0] = cipher_clock_register(registers[0], A5_R1_MASK, A5_R1_TAPS);
    if (force || clocks[1] == majority)
        registers[1] = cipher_clock_register(registers[1], A5_R2_MASK, A5_R2_TAPS);
    if (force || clocks[2] == majority)
        registers[2] = cipher_clock_register(registers[2], A5_R3_MASK, A5_R3_TAPS);
    registers[3] = cipher_clock_register(registers[3], A5_R4_MASK, A5_R4_TAPS);
}

static uint8_t cipher_a52_output(const uint32_t registers[4]) {
    bool r1 = cipher_majority((registers[0] & 0x08000) != 0, (~registers[0] & 0x04000) != 0,
        (registers[0] & 0x01000) != 0);
    bool r2 = cipher_majority((~registers[1] & 0x10000) != 0, (registers[1] & 0x02000) != 0,
        (registers[1] & 0x00200) != 0);
    bool r3 = cipher_majority((registers[2] & 0x40000) != 0, (registers[2] & 0x10000) != 0,
        (~registers[2] & 0x02000) != 0);
    return (registers[0] >> (A5_R1_LENGTH - 1)) ^ (registers[1] >> (A5_R2_LENGTH - 1)) ^
        (registers[2] >> (A5_R3_LENGTH - 1)) ^ r1 ^ r2 ^ r3;
}

static void cipher_get_a512_key(const IfxDspCipher *p, uint8_t key[8]) {
    for (size_t i = 0; i < 4; i++) {
        uint16_t word = p->registers[TEAK_CIPH_KEY0 + 3 - i];
        key[i * 2] = word >> 8;
        key[i * 2 + 1] = word;
    }
}

static uint32_t cipher_get_frame_count(const IfxDspCipher *p) {
    uint32_t t1 = p->registers[TEAK_CIPH_SFNUM] & 0x07FF;
    uint32_t t2 = p->registers[TEAK_CIPH_TMOD26] & 0x001F;
    uint32_t t3 = p->registers[TEAK_CIPH_TMOD51] & 0x003F;
    return t1 << 11 | t3 << 5 | t2;
}

static void cipher_write_bit(IfxDspCipher *p, size_t stream, size_t bit, uint8_t value) {
    size_t word_bits = p->peripheral.config->ram_bits;
    uint16_t *word = &p->peripheral.ram[stream * CIPHER_STREAM_OFFSET + bit / word_bits];
    uint16_t mask = (uint16_t) BIT(bit % word_bits);

    if (value != 0) {
        *word |= mask;
    } else {
        *word &= ~mask;
    }
}

static void cipher_a51_generate(IfxDspCipher *p, size_t stream_bits) {
    uint8_t key[8];
    uint32_t registers[3] = { 0, 0, 0 };
    uint32_t frame_count = cipher_get_frame_count(p);

    cipher_get_a512_key(p, key);
    for (size_t i = 0; i < 64; i++) {
        uint8_t bit = key[7 - i / 8] >> (i % 8) & 1;
        cipher_a51_clock(registers, true);
        registers[0] ^= bit;
        registers[1] ^= bit;
        registers[2] ^= bit;
    }

    for (size_t i = 0; i < 22; i++) {
        uint8_t bit = frame_count >> i & 1;
        cipher_a51_clock(registers, true);
        registers[0] ^= bit;
        registers[1] ^= bit;
        registers[2] ^= bit;
    }

    for (size_t i = 0; i < 100; i++)
        cipher_a51_clock(registers, false);

    for (size_t stream = 0; stream < 2; stream++) {
        for (size_t bit = 0; bit < stream_bits; bit++) {
            cipher_a51_clock(registers, false);
            cipher_write_bit(p, stream, bit, cipher_a51_output(registers));
        }
    }
}

static void cipher_a52_generate(IfxDspCipher *p) {
    uint8_t key[8];
    uint32_t registers[4] = { 0, 0, 0, 0 };
    uint32_t frame_count = cipher_get_frame_count(p);

    cipher_get_a512_key(p, key);
    for (size_t i = 0; i < 64; i++) {
        uint8_t bit = key[7 - i / 8] >> (i % 8) & 1;
        cipher_a52_clock(registers, true);
        for (size_t j = 0; j < 4; j++)
            registers[j] ^= bit;
    }

    for (size_t i = 0; i < 22; i++) {
        uint8_t bit = frame_count >> i & 1;
        cipher_a52_clock(registers, true);
        for (size_t j = 0; j < 4; j++)
            registers[j] ^= bit;
    }

    registers[0] |= BIT(15);
    registers[1] |= BIT(16);
    registers[2] |= BIT(18);
    registers[3] |= BIT(10);

    for (size_t i = 0; i < 99; i++)
        cipher_a52_clock(registers, false);

    for (size_t stream = 0; stream < 2; stream++) {
        for (size_t bit = 0; bit < CIPHER_GSM_BITS; bit++) {
            cipher_a52_clock(registers, false);
            cipher_write_bit(p, stream, bit, cipher_a52_output(registers));
        }
    }
}

static void cipher_a53_generate(IfxDspCipher *p) {
    static const uint8_t key_registers[] = {
        TEAK_CIPH_KEY6, TEAK_CIPH_KEY7, TEAK_CIPH_KEY4, TEAK_CIPH_KEY5,
        TEAK_CIPH_KEY2, TEAK_CIPH_KEY3, TEAK_CIPH_KEY0, TEAK_CIPH_KEY1,
    };
    uint8_t key[16];
    uint8_t output[DIV_ROUND_UP(CIPHER_GSM_BITS * 2, 8)];
    uint16_t kdata2 = p->registers[TEAK_CIPH_KDATA2];
    uint16_t kdata3 = p->registers[TEAK_CIPH_KDATA3];
    uint16_t kdata4 = p->registers[TEAK_CIPH_KDATA4];
    uint8_t ca = p->registers[TEAK_CIPH_KDATA1] >> 8;
    uint8_t cb = kdata2 >> 11;
    uint8_t cd = kdata2 >> 10 & 1;
    uint32_t frame_count = ((uint32_t) kdata3 & 0xFF00) << 8 | kdata4;

    for (size_t group = 0; group < 4; group++) {
        size_t key_offset = group * 4;
        uint16_t even = p->registers[key_registers[group * 2]];
        uint16_t odd = p->registers[key_registers[group * 2 + 1]];
        key[key_offset] = even;
        key[key_offset + 1] = even >> 8;
        key[key_offset + 2] = odd >> 8;
        key[key_offset + 3] = odd;
    }

    uint64_t input = ((uint64_t) frame_count << 32) | ((uint32_t) cb << 27) | ((uint32_t) cd << 26) |
        ((uint32_t) ca << 16);
    KGCore kgcore;

    kgcore_start(&kgcore, input, key);
    for (size_t i = 0; i < ARRAY_SIZE(output); i++)
        output[i] = kgcore_next_byte(&kgcore);

    for (size_t stream = 0; stream < 2; stream++) {
        for (size_t bit = 0; bit < CIPHER_GSM_BITS; bit++) {
            size_t output_bit = stream * CIPHER_GSM_BITS + CIPHER_GSM_BITS - 1 - bit;
            uint8_t value = output[output_bit / 8] >> (7 - output_bit % 8) & 1;
            cipher_write_bit(p, stream, bit, value);
        }
    }
}

static size_t cipher_operation_cycles(uint16_t control) {
    bool edge = (control & TEAK_CIPH_CSTAT_EDGE) != 0;

    if ((control & TEAK_CIPH_CSTAT_A53) != 0)
        return edge ? CIPHER_A53_EDGE_CYCLES : CIPHER_A53_GSM_CYCLES;
    return edge ? CIPHER_A512_EDGE_CYCLES : CIPHER_A512_GSM_CYCLES;
}

static void cipher_run(IfxDspCipher *p) {
    uint16_t control = p->registers[TEAK_CIPH_CSTAT];

    if ((control & TEAK_CIPH_CSTAT_A53) != 0) {
        cipher_a53_generate(p);
    } else if ((control & TEAK_CIPH_CSTAT_A52) != 0) {
        cipher_a52_generate(p);
    } else {
        size_t stream_bits = (control & TEAK_CIPH_CSTAT_EDGE) != 0 ? CIPHER_EDGE_BITS : CIPHER_GSM_BITS;
        cipher_a51_generate(p, stream_bits);
    }

    p->registers[TEAK_CIPH_CSTAT] &= ~(TEAK_CIPH_CSTAT_CACT | TEAK_CIPH_CSTAT_INIT);
    p->cycles_remaining = 0;
    p->active = false;

    qemu_irq_pulse(p->irq);
}

static void cipher_arm(IfxDspCipher *p) {
    dsp_peripheral_arm_event(&p->peripheral, p->active ? p->cycles_remaining : SIZE_MAX);
}

static void cipher_update(DspPeripheral *peripheral) {
    IfxDspCipher *p = container_of(peripheral, IfxDspCipher, peripheral);
    size_t cycles = dsp_peripheral_take_cycles(peripheral);

    if (!p->active)
        return;
    if (cycles < p->cycles_remaining) {
        p->cycles_remaining -= cycles;
    } else {
        cipher_run(p);
    }
    cipher_arm(p);
}

static uint64_t cipher_read(void *opaque, hwaddr address, unsigned _size) {
    IfxDspCipher *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);

    cipher_update(&p->peripheral);
    uint16_t value = offset < CIPHER_REGISTER_COUNT ? p->registers[offset] : 0;
    dsp_peripheral_debug_io(&p->peripheral, offset, value, false);
    return value;
}

static void cipher_write(void *opaque, hwaddr address, uint64_t value, unsigned _size) {
    IfxDspCipher *p = opaque;
    uint16_t offset = address / sizeof(uint16_t);

    cipher_update(&p->peripheral);
    switch (offset) {
        case TEAK_CIPH_CSTAT: {
            uint16_t control = value & p->control_mask;
            uint16_t a53_start_mask = TEAK_CIPH_CSTAT_A53 | TEAK_CIPH_CSTAT_INIT;
            bool a53_start = (control & a53_start_mask) == a53_start_mask;
            bool a512_start = (control & TEAK_CIPH_CSTAT_A53) == 0 && (control & TEAK_CIPH_CSTAT_CACT) != 0;

            p->registers[offset] = control;
            p->active = a53_start || a512_start;
            if (p->active)
                p->cycles_remaining = cipher_operation_cycles(control);
            cipher_arm(p);
            break;
        }

        default:
            if (offset < CIPHER_REGISTER_COUNT)
                p->registers[offset] = value;
            break;
    }

    dsp_peripheral_debug_io(&p->peripheral, offset, value, true);
}

static const MemoryRegionOps cipher_mmio_ops = {
    .read = cipher_read,
    .write = cipher_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = {
        .min_access_size = 2,
        .max_access_size = 2,
    },
};

static void cipher_reset(DeviceState *dev) {
    IfxDspCipher *p = IFX_DSP_CIPHER(dev);

    memset(p->registers, 0, sizeof(p->registers));
    p->cycles_remaining = 0;
    p->active = false;
}

static void cipher_init(Object *obj) {
    IfxDspCipher *p = IFX_DSP_CIPHER(obj);

    p->control_mask = IFX_DSP_CIPHER_GET_CLASS(obj)->control_mask;
    qdev_init_gpio_out_named(DEVICE(obj), &p->irq, "IRQ", 1);
}

static void cipher_class_init(ObjectClass *klass, const void *_data) {
    DspPeripheralClass *class = IFX_DSP_PERIPHERAL_CLASS(klass);

    class->mmio_ops = &cipher_mmio_ops;
    class->update = cipher_update;
    IFX_DSP_CIPHER_CLASS(klass)->control_mask = CIPHER_V1_CONTROL_MASK;
    device_class_set_legacy_reset(DEVICE_CLASS(klass), cipher_reset);
}

static void cipher_v2_class_init(ObjectClass *klass, const void *_data) {
    IFX_DSP_CIPHER_CLASS(klass)->control_mask = CIPHER_V2_CONTROL_MASK;
}

static const TypeInfo cipher_info = {
    .name = TYPE_IFX_DSP_CIPHER,
    .parent = TYPE_IFX_DSP_PERIPHERAL,
    .instance_size = sizeof(IfxDspCipher),
    .instance_init = cipher_init,
    .class_size = sizeof(IfxDspCipherClass),
    .class_init = cipher_class_init,
};

static const TypeInfo cipher_v2_info = {
    .name = TYPE_IFX_DSP_CIPHER_V2,
    .parent = TYPE_IFX_DSP_CIPHER,
    .class_init = cipher_v2_class_init,
};

static void cipher_register_types(void) {
    type_register_static(&cipher_info);
    type_register_static(&cipher_v2_info);
}
type_init(cipher_register_types)
