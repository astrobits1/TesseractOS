#ifndef COMMON_ACPI_H
#define COMMON_ACPI_H

/* Contains common ACPI definitions that are useful everywhere as described by spec */

#include <stdint.h>

enum ACPI_ROOT_DESC_TYPE {
    ACPI_ROOT_DESC_RSDP,      /* ACPI v1 */
    ACPI_ROOT_DESC_XSDP       /* ACPI v2, 64 bit extended */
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

/* Common SDT header for RSDT/XSDT and other data tables */
struct acpi_sdt_header {
  char signature[4];
  uint32_t length;
  uint8_t revision;
  uint8_t checksum;
  char oemid[6];
  char oemtable_id[8];
  uint32_t oem_revision;
  uint32_t creator_id;
  uint32_t creator_revision;
} __attribute__ ((packed));

#endif
