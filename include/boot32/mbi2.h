#ifndef BOOT32_MBI2_H
#define BOOT32_MBI2_H

#include <common/bootinfo.h>
#include <stdint.h>
#include <stddef.h>


enum MBI_TAG_TYPE {
    MBI_TAG_NULL = 0,
    MBI_TAG_BOOTLOADER_NAME = 2,
    MBI_TAG_MODULE = 3,
    MBI_TAG_MEMORY_MAP = 6,
    MBI_TAG_ACPI_OLD_RSDP = 14,
    MBI_TAG_ACPI_NEW_RSDP = 15
};

struct __attribute__((packed)) mbi_header {
    uint32_t size;
    uint32_t reserved;
};

struct __attribute__((packed)) mbi_tag {
    uint32_t type;
    uint32_t size;
};

struct __attribute__((packed)) mbi_tag_module {
    struct mbi_tag taghead;
    uint32_t mod_start;
    uint32_t mod_end;
    /* string must fit in 100 characters or it will be truncated */
    char id[64];
};

struct __attribute__((packed)) mbi_tag_memory_map {
    struct mbi_tag taghead;
    uint32_t entry_size;
    uint32_t entry_version;
};

struct __attribute__((packed)) mbi_tag_acpi_old_rsdp {
    struct mbi_tag taghead;
    /* ACPI RSDP information as specified in spec */
    struct acpi_rsdp rsdp;
};

struct __attribute__((packed)) mbi_tag_acpi_new_rsdp {
    struct mbi_tag taghead;
    /* ACPI v2 XSDP information as specified in spec */
    struct acpi_xsdp xsdp;
};

struct __attribute__((packed)) mbi_memory_map_entry {
    uint64_t addr;
    uint64_t length;
    uint32_t type;
    uint32_t reserved;
};


struct bootinfo parse_multiboot2_info(void* multiboot2_info, struct memory_map_entry* mapentries);

#endif
