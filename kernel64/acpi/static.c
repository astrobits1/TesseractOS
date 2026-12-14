#include <kernel64/acpi/static.h>
#include <kernel64/memory/paging.h>
#include <kernel64/state.h>
#include <common/acpi.h>
#include <common/drivers/vga/vga.h>

#include <libfs/string.h>

#include <stdbool.h>
#include <stdint.h>

/* Parsing static ACPI tables to locate sub-tables
 * RSDP/XSDP -> RSDT/XSDT -> MADT, FADT, etc */

struct acpi_static_pvt {
    uint8_t revision;
    char oemid[6];

    /* ACPI v1 (RSDP) or ACPI v2 (XSDP) */
    enum ACPI_ROOT_DESC_TYPE acpi_type;
    /* Root Descriptor Table physical address */
    uintptr_t p_desc_t;
};

struct acpi_static_pvt acpi_static_state;

int acpi_static_init(void* root_descriptor, enum ACPI_ROOT_DESC_TYPE type) {
    if (type == ACPI_ROOT_DESC_RSDP) {
        /* RSDP - ACPI v1 */
        struct acpi_rsdp* rsdp = (struct acpi_rsdp*)root_descriptor;

        acpi_static_state.revision = rsdp->revision;
        memcpy(acpi_static_state.oemid, rsdp->oemid, 6);

        acpi_static_state.p_desc_t = rsdp->rsdt_address;
    } else {
        /* XSDP - ACPI v2 */
        struct acpi_xsdp* xsdp = (struct acpi_xsdp*)root_descriptor;

        acpi_static_state.revision = xsdp->revision;
        memcpy(acpi_static_state.oemid, xsdp->oemid, 6);

        acpi_static_state.p_desc_t = xsdp->rsdt_address;
    }

    acpi_static_state.acpi_type = type;

    /* Map descriptor table to virtual memory and begin parsing 
     * TODO
     * Note: Data table physical address have no guarantee of any page alignment
     * so we take */

    /* Log */
    char oemid_p[7];
    memcpy(oemid_p, acpi_static_state.oemid, 6);
    oemid_p[6] = '\0';

    vga_print("[");vga_print_color("ACPI Static",VGA_COLOR_LIGHT_GREEN);vga_print("] ");
    vga_print("Revision: "); vga_print_uint_color(acpi_static_state.revision, 10, -1, VGA_COLOR_LIGHT_CYAN);
    vga_print(", OEMID: "); vga_print_color(oemid_p, VGA_COLOR_LIGHT_CYAN); vga_print("\n");

    if (acpi_static_state.acpi_type == ACPI_ROOT_DESC_RSDP) {
        vga_print("RSDT Physical: ");
    } else {
        vga_print("XSDT Physical: ");
    }

    vga_print_uint_color(acpi_static_state.p_desc_t, 16, -1, VGA_COLOR_LIGHT_CYAN);
    vga_print("\n");
    return 0;
}
