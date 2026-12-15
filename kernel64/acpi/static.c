#include <kernel64/acpi/static.h>
#include <kernel64/memory/paging.h>
#include <kernel64/state.h>
#include <common/acpi.h>
#include <common/drivers/vga/vga.h>

#include <libfs/string.h>

#include <stddef.h>

#define FIELD_SIZEOF(type, field) (sizeof(((type *)0)->field))

/* Parsing static ACPI tables to locate sub-tables
 * RSDP/XSDP -> RSDT/XSDT -> MADT, FADT, etc */

struct acpi_static_pvt {
    uint8_t revision;
    char oemid[6];

    /* ACPI v1 (RSDP) or ACPI v2 (XSDP) */
    enum ACPI_ROOT_DESC_TYPE acpi_type;
    /* Root Descriptor Table physical address */
    uintptr_t p_desc_t;
    /* Root Descriptor Table virtual address */
    void* v_desc_t;
    /* Root Descriptor Table SDT header */
    struct acpi_sdt_header* v_desc_header;

    /* State trackers */
    uint64_t next_free_vpage;       /* Next free virtual address of page where any 
                                       on demand requested table gets mapped to */
};

struct acpi_static_pvt acpi_static_state;

int acpi_static_vmap_rsdt() {
     /* Map RSDT/XSDT to virtual memory
      *
      * Note: Data table physical address have no guarantee of any page alignment 
      * so we try to first find the length of the table and map accordingly */
    uintptr_t p_desc = acpi_static_state.p_desc_t;

    uint8_t length_off = offsetof(struct acpi_sdt_header, length);

    /* Get virtual address of RSDT by adding within page offset to virtual page base */
    void* v_desc = (void*)(acpi_static_state.next_free_vpage+(p_desc & (PAGE_4K-1)));

    /* Map page containing the start of RSDT, it may overflow to next page */
    if (paging_map(acpi_static_state.next_free_vpage, PAGE_4K_ALIGN_DOWN(p_desc), PAGE_4K, 1))
        return 1;
    acpi_static_state.next_free_vpage += PAGE_4K;

    struct acpi_sdt_header* header = (struct acpi_sdt_header*)v_desc;
    if (PAGE_4K_ALIGN_DOWN(p_desc) < \
            PAGE_4K_ALIGN_DOWN(p_desc + length_off + FIELD_SIZEOF(struct acpi_sdt_header, length))) {
        /* If page boundary has been crossed in between start of structure and end of the 
         * header length field, check for length after mapping next page */
        if (paging_map(acpi_static_state.next_free_vpage, PAGE_4K_ALIGN_DOWN(p_desc+PAGE_4K), PAGE_4K, 1))
            return 1;
        acpi_static_state.next_free_vpage += PAGE_4K;
    }

    uint32_t length = header->length;
    uint32_t space_allocated = (acpi_static_state.next_free_vpage-(uint64_t)v_desc);  /* 1 or 2 4K pages */
    
    if (length > space_allocated) {
        /* Align length up to page boundary */
        uint32_t pages_to_allocate = (PAGE_4K_ALIGN(length)-space_allocated)/PAGE_4K;

        if (paging_map(acpi_static_state.next_free_vpage, PAGE_4K_ALIGN_DOWN(p_desc)+space_allocated, PAGE_4K, pages_to_allocate))
            return 1;
        acpi_static_state.next_free_vpage += pages_to_allocate*PAGE_4K;
    }

    /* RSDT/XSDT is mapped at v_desc and fully accessible */
    acpi_static_state.v_desc_t = v_desc;
    acpi_static_state.v_desc_header = header;

    return 0;
}

int acpi_static_init(void* root_descriptor, enum ACPI_ROOT_DESC_TYPE type) {
    acpi_static_state.v_desc_t = NULL;
    /* Start virtual mappings from base specified by ACPI base address in vmap */
    acpi_static_state.next_free_vpage = STATE_V_SYS_DATA_ACPI;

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

        acpi_static_state.p_desc_t = xsdp->xsdt_address;
    }

    acpi_static_state.acpi_type = type; 

    /* Log */
    char oemid_p[7];
    memcpy(oemid_p, acpi_static_state.oemid, 6);
    oemid_p[6] = '\0';

    vga_print("[");vga_print_color("ACPI Static",VGA_COLOR_LIGHT_GREEN);vga_print("] ");
    vga_print("Revision: "); vga_print_uint_color(acpi_static_state.revision, 10, -1, VGA_COLOR_LIGHT_CYAN);
    vga_print(", OEMID: "); vga_print_color(oemid_p, VGA_COLOR_LIGHT_CYAN); vga_print("\n");

    /* Map descriptor table to virtual memory */
    if (acpi_static_vmap_rsdt()) {
        vga_print_color("Could not map RSDT/XSDT to virtual memory\n", VGA_COLOR_LIGHT_RED);
        return 1;
    }

    
    if (acpi_static_state.acpi_type == ACPI_ROOT_DESC_RSDP) {
        vga_print("RSDT Physical: ");
    } else {
        vga_print("XSDT Physical: ");
    }
    vga_print_uint_color(acpi_static_state.p_desc_t, 16, -1, VGA_COLOR_LIGHT_CYAN);

    vga_print(", Virtual: ");
    vga_print_uint_color((uint64_t)acpi_static_state.v_desc_t, 16, -1, VGA_COLOR_LIGHT_CYAN);
    vga_print(", Size: ");
    vga_print_uint_color(acpi_static_state.v_desc_header->length, 10, -1, VGA_COLOR_LIGHT_CYAN);
    vga_print("\n");
    return 0;
}
