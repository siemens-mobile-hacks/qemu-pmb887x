/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu-main.h"
#include "accel/tcg/cpu-ldst-common.h"
#include "accel/tcg/cpu-mmu-index.h"
#include "hw/core/cpu.h"
#include "hw/core/boards.h"
#include "qapi/error.h"
#include "qemu/units.h"
#include "system/system.h"
#include "system/address-spaces.h"
#include "system/memory.h"
#include "system/memory_cached.h"

int (*qemu_main)(void);

#define TYPE_TEST_IOMMU "test-write-iommu"
#define IOMMU_BASE (4 * MiB)
#define ALIAS_BASE (512 * KiB)
#define ROM_BASE MiB
#define BIOS_BASE (2 * MiB)

static IOMMUMemoryRegion iommu;
static MemoryRegion iommu_window;
static MemoryRegion alias;
static MemoryRegion rom;
static MemoryRegion bios;
static MemoryRegion rom_window;
static MemoryRegion mmio;
static MemoryRegion mmio_window;
static AddressSpace mmio_as;
static uint8_t command;
static int map_commits;
static uint8_t *data;

static IOMMUTLBEntry translate_ram(IOMMUMemoryRegion *_iommu, hwaddr addr, IOMMUAccessFlags _flags, int _index) {
    return (IOMMUTLBEntry) {
        .target_as = &address_space_memory,
        .iova = addr & ~(hwaddr) (MiB - 1),
        .translated_addr = 0,
        .addr_mask = MiB - 1,
        .perm = IOMMU_RW,
    };
}

static void iommu_class_init(ObjectClass *klass, const void *_data) {
    IOMMUMemoryRegionClass *imrc = IOMMU_MEMORY_REGION_CLASS(klass);
    imrc->translate = translate_ram;
}

static const TypeInfo iommu_info = {
    .name = TYPE_TEST_IOMMU,
    .parent = TYPE_IOMMU_MEMORY_REGION,
    .class_init = iommu_class_init,
};

static void cpu_write(CPUState *cpu, hwaddr addr, uint8_t value) {
    MemOpIdx oi = make_memop_idx(MO_UB, cpu_mmu_index(cpu, false));
    cpu_stb_mmu(cpu_env(cpu), addr, value, oi, 0);
}

static void write_from_cpu(CPUState *cpu, run_on_cpu_data value) {
    cpu_write(cpu, IOMMU_BASE, value.host_int);
}

static void write_rom_from_cpu(CPUState *cpu, run_on_cpu_data value) {
    cpu_write(cpu, ROM_BASE, value.host_int);
}

static void write_ram_from_cpu(CPUState *cpu, run_on_cpu_data value) {
    cpu_write(cpu, ALIAS_BASE, value.host_int);
}

static void test_iommu_cpu(void) {
    data[0] = 0x31;
    memory_region_set_discard_writes(&iommu_window, true);
    run_on_cpu(first_cpu, write_from_cpu, RUN_ON_CPU_HOST_INT(0x42));
    g_assert_cmphex(data[0], ==, 0x31);
    memory_region_set_discard_writes(&iommu_window, false);
    run_on_cpu(first_cpu, write_from_cpu, RUN_ON_CPU_HOST_INT(0x53));
    g_assert_cmphex(data[0], ==, 0x53);
    memory_region_set_discard_writes(&iommu_window, true);
    run_on_cpu(first_cpu, write_from_cpu, RUN_ON_CPU_HOST_INT(0x64));
    g_assert_cmphex(data[0], ==, 0x53);
}

static void test_iommu_dma(void) {
    uint8_t value = 0x71;
    memory_region_set_discard_writes(&iommu_window, true);
    data[0] = 0x63;
    MemTxResult result = address_space_write(&address_space_memory, IOMMU_BASE, MEMTXATTRS_UNSPECIFIED, &value, 1);
    g_assert_cmpint(result, ==, MEMTX_OK);
    g_assert_cmphex(data[0], ==, 0x63);

    RCU_READ_LOCK_GUARD();
    MemoryRegionCache cache;
    int64_t length = address_space_cache_init(&cache, &address_space_memory, IOMMU_BASE, 1, true);
    g_assert_cmpint(length, ==, 1);
    result = address_space_write_cached(&cache, 0, &value, 1);
    g_assert_cmpint(result, ==, MEMTX_OK);
    g_assert_cmphex(data[0], ==, 0x63);
    address_space_stb_cached(&cache, 0, value, MEMTXATTRS_UNSPECIFIED, &result);
    address_space_cache_destroy(&cache);
    g_assert_cmpint(result, ==, MEMTX_OK);
    g_assert_cmphex(data[0], ==, 0x63);
}

static void test_iommu_boundary(void) {
    memory_region_set_discard_writes(&iommu_window, false);
    data[ALIAS_BASE - 1] = 0;
    data[ALIAS_BASE] = 0x64;
    uint8_t bytes[] = { 0x71, 0x82 };
    RCU_READ_LOCK_GUARD();
    MemoryRegionCache cache;
    int64_t length = address_space_cache_init(&cache, &address_space_memory, IOMMU_BASE + ALIAS_BASE - 1, 2, true);
    g_assert_cmpint(length, ==, 2);
    MemTxResult result = address_space_write_cached(&cache, 0, bytes, 2);
    address_space_cache_destroy(&cache);
    g_assert_cmpint(result, ==, MEMTX_OK);
    g_assert_cmphex(data[ALIAS_BASE - 1], ==, 0x71);
    g_assert_cmphex(data[ALIAS_BASE], ==, 0x64);
}

static void record_command(void *_opaque, hwaddr _addr, uint64_t value, unsigned _size) {
    command = value;
}

static const MemoryRegionOps command_ops = {
    .write = record_command,
    .endianness = DEVICE_NATIVE_ENDIAN,
};

static void test_readonly_rom_alias(void) {
    uint8_t query = 0x98;
    command = 0;
    MemTxResult result = address_space_write(&address_space_memory, BIOS_BASE, MEMTXATTRS_UNSPECIFIED, &query, 1);
    g_assert_cmpint(result, ==, MEMTX_OK);
    g_assert_cmphex(command, ==, query);
}

static void test_mmio_root_alias(void) {
    memory_region_init_io(&mmio, NULL, &command_ops, NULL, "mmio", MiB);
    memory_region_init_alias(&mmio_window, NULL, "mmio-window", &mmio, 0, MiB);
    memory_region_set_discard_writes(&mmio_window, true);
    address_space_init(&mmio_as, &mmio_window, "mmio-as");

    uint8_t value = 0xe8;
    command = 0;
    MemTxResult result = address_space_write(&mmio_as, 0, MEMTXATTRS_UNSPECIFIED, &value, 1);
    g_assert_cmpint(result, ==, MEMTX_OK);
    g_assert_cmphex(command, ==, 0);

    memory_region_set_discard_writes(&mmio_window, false);
    result = address_space_write(&mmio_as, 0, MEMTXATTRS_UNSPECIFIED, &value, 1);
    g_assert_cmpint(result, ==, MEMTX_OK);
    g_assert_cmphex(command, ==, value);
    address_space_destroy(&mmio_as);
}

static void test_rom_load(void) {
    uint8_t value = 0x5a;
    data[ALIAS_BASE] = 0;
    address_space_write_rom(&address_space_memory, ALIAS_BASE, MEMTXATTRS_UNSPECIFIED, &value, 1);
    g_assert_cmphex(data[ALIAS_BASE], ==, value);

    MemTxAttrs debug = { .debug = true };
    address_space_stb(&address_space_memory, ALIAS_BASE, 0x87, debug, NULL);
    g_assert_cmphex(data[ALIAS_BASE], ==, 0x87);
}

static void test_memory_write(void) {
    MemTxAttrs attrs = { .memory = true };
    uint8_t value = 0xab;
    data[ALIAS_BASE] = 0x34;
    MemTxResult result = address_space_write(&address_space_memory, ALIAS_BASE, attrs, &value, 1);
    g_assert_cmpint(result, ==, MEMTX_OK);
    g_assert_cmphex(data[ALIAS_BASE], ==, 0x34);
}

static void test_rom_device_write(void) {
    MemTxAttrs attrs = { .memory = true };
    uint8_t value = 0xab;
    command = 0;
    MemTxResult result = address_space_write(&address_space_memory, ROM_BASE, attrs, &value, 1);
    g_assert_cmpint(result, ==, MEMTX_ACCESS_ERROR);
    address_space_stb(&address_space_memory, ROM_BASE, value, MEMTXATTRS_UNSPECIFIED, &result);
    g_assert_cmpint(result, ==, MEMTX_OK);
    address_space_stb(&address_space_memory, ROM_BASE, value, attrs, &result);
    g_assert_cmpint(result, ==, MEMTX_ACCESS_ERROR);

    RCU_READ_LOCK_GUARD();
    MemoryRegionCache cache;
    int64_t length = address_space_cache_init(&cache, &address_space_memory, ROM_BASE, 1, true);
    g_assert_cmpint(length, ==, 1);
    result = MEMTX_OK;
    address_space_stb_cached(&cache, 0, value, attrs, &result);
    address_space_cache_destroy(&cache);
    g_assert_cmpint(result, ==, MEMTX_ACCESS_ERROR);
    g_assert_cmphex(command, ==, 0);
}

static void test_rom_window_boundary(void) {
    uint8_t bytes[] = { 0x90, 0x98 };
    command = 0;
    MemTxResult result = address_space_write(&address_space_memory, BIOS_BASE - 1,
        MEMTXATTRS_UNSPECIFIED, bytes, sizeof(bytes));
    g_assert_cmpint(result, ==, MEMTX_OK);
    g_assert_cmphex(command, ==, 0x98);
}

static void test_rom_window_toggle(void) {
    uint8_t value = 0x90;
    command = 0;
    memory_region_set_discard_writes(&rom_window, false);
    address_space_write(&address_space_memory, ROM_BASE, MEMTXATTRS_UNSPECIFIED, &value, 1);
    g_assert_cmphex(command, ==, value);

    memory_region_set_discard_writes(&rom_window, true);
    uint8_t reset = 0xff;
    MemTxResult result = address_space_write(&address_space_memory, ROM_BASE, MEMTXATTRS_UNSPECIFIED, &reset, 1);
    g_assert_cmpint(result, ==, MEMTX_OK);
    g_assert_cmphex(command, ==, value);
}

static void count_map_commit(MemoryListener *_listener) {
    map_commits++;
}

static void test_cpu_toggle(void) {
    MemoryListener listener = { .name = "map-commits", .commit = count_map_commit };
    memory_listener_register(&listener, &address_space_memory);
    map_commits = 0;
    command = 0;
    data[ALIAS_BASE] = 0;

    for (int value = 1; value <= 4; value++) {
        bool discard = value % 2 == 0;
        int expected = discard ? value - 1 : value;
        memory_region_set_discard_writes(&rom_window, discard);
        memory_region_set_discard_writes(&alias, discard);
        run_on_cpu(first_cpu, write_rom_from_cpu, RUN_ON_CPU_HOST_INT(value));
        run_on_cpu(first_cpu, write_ram_from_cpu, RUN_ON_CPU_HOST_INT(value));
        g_assert_cmpint(command, ==, expected);
        g_assert_cmpint(data[ALIAS_BASE], ==, expected);
    }

    g_assert_cmpint(map_commits, ==, 0);
    memory_listener_unregister(&listener);
}

/* no RAM mapping changes here, so no TLB flush either */
static void test_cpu_rom_toggle(void) {
    command = 0;
    for (int value = 1; value <= 4; value++) {
        bool discard = value % 2 == 0;
        memory_region_set_discard_writes(&rom_window, discard);
        run_on_cpu(first_cpu, write_rom_from_cpu, RUN_ON_CPU_HOST_INT(value));
        g_assert_cmpint(command, ==, discard ? value - 1 : value);
    }
}

static void test_write_boundary(void) {
    uint8_t bytes[] = { 0x11, 0x22 };
    data[ALIAS_BASE - 1] = 0;
    data[ALIAS_BASE] = 0x44;
    MemTxResult result = address_space_write(&address_space_memory, ALIAS_BASE - 1,
        MEMTXATTRS_UNSPECIFIED, bytes, sizeof(bytes));
    g_assert_cmpint(result, ==, MEMTX_OK);
    g_assert_cmphex(data[ALIAS_BASE - 1], ==, 0x11);
    g_assert_cmphex(data[ALIAS_BASE], ==, 0x44);
}

static void test_map_boundary(void) {
    hwaddr len = 2;
    void *ptr = address_space_map(&address_space_memory, ALIAS_BASE - 1, &len, true, MEMTXATTRS_UNSPECIFIED);
    g_assert_nonnull(ptr);
    address_space_unmap(&address_space_memory, ptr, len, true, 0);
    g_assert_cmpuint(len, ==, 1);

    len = 2;
    ptr = address_space_map(&address_space_memory, ALIAS_BASE - 1, &len, false, MEMTXATTRS_UNSPECIFIED);
    g_assert_nonnull(ptr);
    address_space_unmap(&address_space_memory, ptr, len, false, 0);
    g_assert_cmpuint(len, ==, 2);
}

static void test_mapped_write(void) {
    hwaddr len = 1;
    data[ALIAS_BASE] = 0x35;
    uint8_t *ptr = address_space_map(&address_space_memory, ALIAS_BASE, &len, true, MEMTXATTRS_UNSPECIFIED);
    g_assert_nonnull(ptr);
    *ptr = 0xab;
    address_space_unmap(&address_space_memory, ptr, len, true, 1);
    g_assert_cmphex(data[ALIAS_BASE], ==, 0x35);
}

static void test_scalar_write(void) {
    MemTxResult result = MEMTX_ACCESS_ERROR;
    data[ALIAS_BASE] = 0x56;
    address_space_stb(&address_space_memory, ALIAS_BASE, 0xab, MEMTXATTRS_UNSPECIFIED, &result);
    g_assert_cmpint(result, ==, MEMTX_OK);
    g_assert_cmphex(data[ALIAS_BASE], ==, 0x56);
}

static void test_cached_write(void) {
    MemoryRegionCache cache;
    uint8_t value = 0xab;
    data[ALIAS_BASE] = 0x12;
    RCU_READ_LOCK_GUARD();
    int64_t length = address_space_cache_init(&cache, &address_space_memory, ALIAS_BASE, 1, true);
    g_assert_cmpint(length, ==, 1);
    MemTxResult result = address_space_write_cached(&cache, 0, &value, 1);
    g_assert_cmpint(result, ==, MEMTX_OK);
    g_assert_cmphex(data[ALIAS_BASE], ==, 0x12);
    result = MEMTX_ACCESS_ERROR;
    address_space_stb_cached(&cache, 0, 0xcd, MEMTXATTRS_UNSPECIFIED, &result);
    address_space_cache_destroy(&cache);
    g_assert_cmpint(result, ==, MEMTX_OK);
    g_assert_cmphex(data[ALIAS_BASE], ==, 0x12);
}

int main(int argc, char **argv) {
    g_test_init(&argc, &argv, NULL);
    g_auto(GStrv) args = g_strsplit("test-memory-readonly -machine none -cpu arm926 -m 1M -display none -nodefaults -S", " ", -1);
    qemu_init(g_strv_length(args), args);
    type_register_static(&iommu_info);
    memory_region_init_iommu(&iommu, sizeof(iommu), TYPE_TEST_IOMMU, NULL, "iommu", MiB);
    memory_region_init_alias(&iommu_window, NULL, "iommu-window", MEMORY_REGION(&iommu), 0, MiB);
    memory_region_add_subregion(get_system_memory(), IOMMU_BASE, &iommu_window);
    data = memory_region_get_ram_ptr(current_machine->ram);
    memory_region_init_alias(&alias, NULL, "readonly", current_machine->ram, ALIAS_BASE, MiB - ALIAS_BASE);
    memory_region_set_discard_writes(&alias, true);
    memory_region_add_subregion_overlap(get_system_memory(), ALIAS_BASE, &alias, 1);
    memory_region_init_rom_device(&rom, NULL, &command_ops, NULL, "rom-device", MiB, &error_abort);
    memory_region_init_alias(&bios, NULL, "isa-bios", &rom, MiB - 128 * KiB, 128 * KiB);
    memory_region_set_readonly(&bios, true);
    memory_region_add_subregion(get_system_memory(), BIOS_BASE, &bios);
    memory_region_init_alias(&rom_window, NULL, "rom-window", &rom, 0, MiB);
    memory_region_set_discard_writes(&rom_window, true);
    memory_region_add_subregion(get_system_memory(), ROM_BASE, &rom_window);

    g_test_add_func("/memory/readonly/iommu-cpu", test_iommu_cpu);
    g_test_add_func("/memory/readonly/iommu-dma", test_iommu_dma);
    g_test_add_func("/memory/readonly/iommu-boundary", test_iommu_boundary);
    g_test_add_func("/memory/readonly/rom-alias", test_readonly_rom_alias);
    g_test_add_func("/memory/readonly/rom-load", test_rom_load);
    g_test_add_func("/memory/readonly/memory-write", test_memory_write);
    g_test_add_func("/memory/readonly/write-boundary", test_write_boundary);
    g_test_add_func("/memory/readonly/map-boundary", test_map_boundary);
    g_test_add_func("/memory/readonly/mapped-write", test_mapped_write);
    g_test_add_func("/memory/readonly/scalar-write", test_scalar_write);
    g_test_add_func("/memory/readonly/cached-write", test_cached_write);
    g_test_add_func("/memory/readonly/rom-device-write", test_rom_device_write);
    g_test_add_func("/memory/readonly/rom-window-boundary", test_rom_window_boundary);
    g_test_add_func("/memory/readonly/rom-window-toggle", test_rom_window_toggle);
    g_test_add_func("/memory/readonly/cpu-toggle", test_cpu_toggle);
    g_test_add_func("/memory/readonly/cpu-toggle-rom", test_cpu_rom_toggle);
    g_test_add_func("/memory/readonly/mmio-root-alias", test_mmio_root_alias);
    return g_test_run();
}
