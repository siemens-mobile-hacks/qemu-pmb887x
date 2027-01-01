/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "elf.h"
#include "hw/core/loader.h"
#include "loader.h"
#include "qapi/error.h"
#include "qemu/bswap.h"
#include "system/address-spaces.h"

static bool is_range_valid(uint64_t offset, uint64_t size, uint64_t limit) {
    return offset <= limit && size <= limit - offset;
}

static bool load_segment(
    const Elf32_Phdr *phdr,
    const uint8_t *file,
    size_t file_size,
    MemoryRegion *ram,
    Error **errp
) {
    uint32_t offset = le32_to_cpu(phdr->p_offset);
    uint32_t size = le32_to_cpu(phdr->p_filesz);
    uint32_t addr = le32_to_cpu(phdr->p_paddr);

    if (!is_range_valid(offset, size, file_size) || !is_range_valid(addr, size, memory_region_size(ram))) {
        error_setg(errp, "ELF segment at 0x%06x does not fit", addr);
        return false;
    }

    memcpy((uint8_t *) memory_region_get_ram_ptr(ram) + addr, file + offset, size);
    if (!(le32_to_cpu(phdr->p_flags) & PF_X))
        address_space_write(&address_space_memory, addr, MEMTXATTRS_UNSPECIFIED, file + offset, size);
    return true;
}

static bool load_elf_image(const uint8_t *file, size_t file_size, MemoryRegion *ram, Error **errp) {
    const Elf32_Ehdr *ehdr = (const Elf32_Ehdr *) file;

    if (file_size < sizeof(*ehdr) || ehdr->e_ident[EI_CLASS] != ELFCLASS32 ||
        ehdr->e_ident[EI_DATA] != ELFDATA2LSB || le16_to_cpu(ehdr->e_machine) != EM_C166) {
        error_setg(errp, "not a C166 ELF image");
        return false;
    }

    uint32_t phoff = le32_to_cpu(ehdr->e_phoff);
    uint32_t phnum = le16_to_cpu(ehdr->e_phnum);
    if (!is_range_valid(phoff, phnum * sizeof(Elf32_Phdr), file_size)) {
        error_setg(errp, "truncated ELF program headers");
        return false;
    }

    for (uint32_t i = 0; i < phnum; i++) {
        const Elf32_Phdr *phdr = (const Elf32_Phdr *) (file + phoff) + i;
        if (le32_to_cpu(phdr->p_type) == PT_LOAD && !load_segment(phdr, file, file_size, ram, errp))
            return false;
    }
    return true;
}

static bool load_hex_image(const char *filename, MemoryRegion *ram, Error **errp) {
    /* The ROM list keeps the address space for the next reset. */
    AddressSpace *as = g_new0(AddressSpace, 1);
    hwaddr entry;

    address_space_init(as, ram, "c166-test.ram");
    if (load_targphys_hex_as(filename, &entry, as) < 0) {
        error_setg(errp, "could not load '%s' as ELF or Intel HEX", filename);
        return false;
    }
    return true;
}

bool c166_test_load_image(const char *filename, MemoryRegion *ram, Error **errp) {
    g_autofree char *file = NULL;
    g_autoptr(GError) error = NULL;
    gsize file_size;

    if (!g_file_get_contents(filename, &file, &file_size, &error)) {
        error_setg(errp, "%s", error->message);
        return false;
    }
    if (file_size >= SELFMAG && !memcmp(file, ELFMAG, SELFMAG))
        return load_elf_image((const uint8_t *) file, file_size, ram, errp);
    return load_hex_image(filename, ram, errp);
}
