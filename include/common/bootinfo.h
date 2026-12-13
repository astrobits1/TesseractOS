#ifndef COMMON_BOOTINFO_H
#define COMMON_BOOTINFO_H

#include <stdint.h>

/* Kernel specific bootinfo structures */

enum MEMORY_MAP_ENTRY_TYPE {
    MEMORY_MAP_ENTRY_USABLE,
    MEMORY_MAP_ENTRY_USABLE_ACPI,
    MEMORY_MAP_ENTRY_PRESERVE,
    MEMORY_MAP_ENTRY_UNUSABLE
};

struct blob {
    uint64_t start;
    uint64_t end;
    uint32_t size;
} __attribute__((packed));

struct memory_map_entry {
    uint64_t addr;
    uint64_t length;
    enum MEMORY_MAP_ENTRY_TYPE type;
} __attribute__((packed));

enum ACPI_TYPE {
    ACPI_RSDP,              /* ACPI RSDP */
    ACPI_XSDP               /* ACPI v2 Extended RSDP */
};

/* RSDP structure as described in ACPI RSDP */
struct acpi_rsdp {
 char signature[8];
 uint8_t checksum;
 char oemid[6];
 uint8_t revision;
 uint32_t rsdt_address;
} __attribute__ ((packed));

/* XSDP structure as described in ACPI 2.0 RSDP */
struct acpi_xsdp {
 char signature[8];
 uint8_t checksum;
 char oemid[6];
 uint8_t revision;
 uint32_t rsdt_address;      // deprecated since version 2.0

 uint32_t length;
 uint64_t xsdt_address;
 uint8_t extended_checksum;
 uint8_t reserved[3];
} __attribute__ ((packed));

struct bootinfo {
    /* Kernel ELF module pointers */
    struct blob kernel_elf;
    /* Kernel physical pointers */
    struct blob kernel_physical;
    /* Memory map information */
    uint32_t map_entry_count;
    /* struct memory_map_entry* */
    uint64_t map_entries;
    /* ACPI Table Pointer Info */
    enum ACPI_TYPE acpi_type;
    union {
        struct acpi_rsdp rsdp;
        struct acpi_xsdp xsdp;
    } acpi;
} __attribute__((packed));


void bootinfo_print_memory_map(struct bootinfo* info);
void bootinfo_print_memory_map_type(enum MEMORY_MAP_ENTRY_TYPE type);

#endif
