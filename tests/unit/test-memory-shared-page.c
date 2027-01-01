/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu-main.h"
#include "accel/tcg/cpu-ldst-common.h"
#include "accel/tcg/cpu-mmu-index.h"
#include "hw/core/cpu.h"
#include "qemu/bswap.h"
#include "qemu/main-loop.h"
#include "qemu/rcu.h"
#include "qemu/units.h"
#include "system/address-spaces.h"
#include "system/memory.h"
#include "system/system.h"

int (*qemu_main)(void);

#define PAGE_BASE (8 * MiB)
#define DEVICE_SIZE 0x10
#define WINDOW_OFFSET 4

typedef struct TestDevice {
    const char *name;
    MemoryRegionOps ops;
    bool lockless;
    MemoryRegion mmio;
    uint8_t first_byte;
    unsigned reads;
    unsigned read_size;
    bool read_locked;
} TestDevice;

typedef struct CpuRead {
    hwaddr addr;
    unsigned size;
    uint32_t value;
} CpuRead;

typedef struct ReadCase {
    const char *name;
    hwaddr offset;
    unsigned size;
    uint32_t value;
    int device;
    unsigned reads;
    unsigned read_size;
} ReadCase;

static uint64_t device_read(void *opaque, hwaddr addr, unsigned size) {
    TestDevice *device = opaque;
    uint8_t bytes[4];

    for (unsigned i = 0; i < size; i++)
        bytes[i] = device->first_byte + addr + i;
    device->reads++;
    device->read_size = size;
    device->read_locked = bql_locked();
    return device->ops.endianness == DEVICE_BIG_ENDIAN ? ldn_be_p(bytes, size) : ldn_le_p(bytes, size);
}

enum {
    LITTLE,
    BIG,
    WORD_ONLY,
    HALF_IMPL,
    HALF_ONLY,
    LOCKLESS,
    WINDOWED,
    DEVICE_COUNT,
};

static TestDevice devices[DEVICE_COUNT] = {
    [LITTLE] = { .name = "little", .ops = { .endianness = DEVICE_LITTLE_ENDIAN } },
    [BIG] = { .name = "big", .ops = { .endianness = DEVICE_BIG_ENDIAN } },
    [WORD_ONLY] = {
        .name = "word-only",
        .ops = { .endianness = DEVICE_LITTLE_ENDIAN, .valid = { .min_access_size = 4, .max_access_size = 4 } },
    },
    [HALF_IMPL] = {
        .name = "half-impl",
        .ops = {
            .endianness = DEVICE_LITTLE_ENDIAN,
            .valid = { .min_access_size = 1, .max_access_size = 4 },
            .impl = { .min_access_size = 2, .max_access_size = 2 },
        },
    },
    [HALF_ONLY] = {
        .name = "half-only",
        .ops = { .endianness = DEVICE_LITTLE_ENDIAN, .valid = { .min_access_size = 1, .max_access_size = 2 } },
    },
    [LOCKLESS] = { .name = "lockless", .ops = { .endianness = DEVICE_LITTLE_ENDIAN }, .lockless = true },
    [WINDOWED] = { .name = "windowed", .ops = { .endianness = DEVICE_LITTLE_ENDIAN } },
};

static MemoryRegion window;

/* Device N answers byte OFFSET with N * 0x20 + OFFSET. */
static const ReadCase read_cases[] = {
    { "little/word", 0x04, 4, 0x07060504, LITTLE, 1, 4 },
    { "little/half", 0x06, 2, 0x0706, LITTLE, 1, 2 },
    { "little/byte", 0x07, 1, 0x07, LITTLE, 1, 1 },
    { "little/last-word", 0x0c, 4, 0x0f0e0d0c, LITTLE, 1, 4 },
    { "little/unaligned-word", 0x05, 4, 0x08070605, LITTLE, 4, 1 },
    { "little-to-big/word", 0x0e, 4, 0x21200f0e, BIG, 1, 2 },
    { "big/word", 0x14, 4, 0x27262524, BIG, 1, 4 },
    { "big/half", 0x16, 2, 0x2726, BIG, 1, 2 },
    { "word-only/word", 0x24, 4, 0x47464544, WORD_ONLY, 1, 4 },
    { "word-only/byte", 0x24, 1, 0, WORD_ONLY, 0, 0 },
    { "half-impl/word", 0x34, 4, 0x67666564, HALF_IMPL, 2, 2 },
    { "half-impl/byte", 0x34, 1, 0x64, HALF_IMPL, 1, 2 },
    { "half-only/word", 0x44, 4, 0x87868584, HALF_ONLY, 2, 2 },
    { "lockless/word", 0x54, 4, 0xa7a6a5a4, LOCKLESS, 1, 4 },
    { "windowed/word", 0x60, 4, 0xc7c6c5c4, WINDOWED, 1, 4 },
    { "windowed/half", 0x6a, 2, 0xcfce, WINDOWED, 1, 2 },
    { "gap/word", 0x80, 4, 0, LITTLE, 0, 0 },
};

static void read_from_cpu(CPUState *cpu, run_on_cpu_data data) {
    CpuRead *read = data.host_ptr;
    CPUArchState *env = cpu_env(cpu);
    int mmu_index = cpu_mmu_index(cpu, false);

    bql_unlock();
    WITH_RCU_READ_LOCK_GUARD() {
        switch (read->size) {
            case 1:
                read->value = cpu_ldb_mmu(env, read->addr, make_memop_idx(MO_UB, mmu_index), 0);
                break;
            case 2:
                read->value = cpu_ldw_mmu(env, read->addr, make_memop_idx(MO_LEUW, mmu_index), 0);
                break;
            case 4:
                read->value = cpu_ldl_mmu(env, read->addr, make_memop_idx(MO_LEUL, mmu_index), 0);
                break;
        }
    }
    bql_lock();
}

static uint32_t cpu_read(hwaddr offset, unsigned size) {
    CpuRead read = { .addr = PAGE_BASE + offset, .size = size };

    for (int i = 0; i < DEVICE_COUNT; i++) {
        devices[i].reads = 0;
        devices[i].read_size = 0;
    }
    run_on_cpu(first_cpu, read_from_cpu, RUN_ON_CPU_HOST_PTR(&read));
    return read.value;
}

static void test_read(const void *data) {
    const ReadCase *test = data;
    const TestDevice *device = &devices[test->device];

    g_assert_cmphex(cpu_read(test->offset, test->size), ==, test->value);
    g_assert_cmpuint(device->reads, ==, test->reads);
    g_assert_cmpuint(device->read_size, ==, test->read_size);
}

static void test_lock(void) {
    cpu_read(0x00, 4);
    g_assert_true(devices[LITTLE].read_locked);
    cpu_read(0x50, 4);
    g_assert_true(devices[LOCKLESS].read_locked);
}

static void test_remap(void) {
    MemoryRegion *mmio = &devices[BIG].mmio;

    g_assert_cmphex(cpu_read(0x10, 4), ==, 0x23222120);
    memory_region_set_enabled(mmio, false);
    g_assert_cmphex(cpu_read(0x10, 4), ==, 0);
    memory_region_set_address(mmio, PAGE_BASE + 0x90);
    memory_region_set_enabled(mmio, true);
    g_assert_cmphex(cpu_read(0x10, 4), ==, 0);
    g_assert_cmphex(cpu_read(0x90, 4), ==, 0x23222120);
    memory_region_set_address(mmio, PAGE_BASE + 0x10);
    g_assert_cmphex(cpu_read(0x10, 4), ==, 0x23222120);
}

static void map_devices(void) {
    for (int i = 0; i < DEVICE_COUNT; i++) {
        TestDevice *device = &devices[i];

        device->first_byte = i * 0x20;
        device->ops.read = device_read;
        memory_region_init_io(&device->mmio, NULL, &device->ops, device, device->name, DEVICE_SIZE);
        if (device->lockless)
            memory_region_enable_lockless_io(&device->mmio);
        if (i != WINDOWED)
            memory_region_add_subregion(get_system_memory(), PAGE_BASE + i * DEVICE_SIZE, &device->mmio);
    }
    memory_region_init_alias(&window, NULL, "window", &devices[WINDOWED].mmio,
        WINDOW_OFFSET, DEVICE_SIZE - WINDOW_OFFSET);
    memory_region_add_subregion(get_system_memory(), PAGE_BASE + WINDOWED * DEVICE_SIZE, &window);
}

int main(int argc, char **argv) {
    g_test_init(&argc, &argv, NULL);
    g_auto(GStrv) args = g_strsplit("test-memory-shared-page -machine none -cpu arm926 -display none -nodefaults -S", " ", -1);
    qemu_init(g_strv_length(args), args);
    first_cpu->ignore_memory_transaction_failures = true;
    map_devices();

    for (int i = 0; i < ARRAY_SIZE(read_cases); i++) {
        g_autofree char *path = g_strdup_printf("/memory/shared-page/%s", read_cases[i].name);
        g_test_add_data_func(path, &read_cases[i], test_read);
    }
    g_test_add_func("/memory/shared-page/lock", test_lock);
    g_test_add_func("/memory/shared-page/remap", test_remap);
    return g_test_run();
}
