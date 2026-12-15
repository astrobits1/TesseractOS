#include <kernel64/acpi/static.h>
#include <kernel64/memory/pmm.h>
#include <kernel64/memory/paging.h>
#include <kernel64/state.h>
#include <common/acpi.h>
#include <common/drivers/vga/vga.h>

#include <libk/hashtb.h>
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
    struct hashtb tables;           /* Table virtual pointers paired with signatures as keys
                                       after discovery */
};

struct acpi_static_pvt acpi_static_state;

/* TODO/FIXME
 * Temporary hashmap allocate and free wrapper functions
 * At the time of writing this, generalized kernel heap has not
 * been set up which should be done along with the MM initialization preceding
 * ACPI initialization. 
 *
 * So for our hashmap allocation needs, we allocate a single 4K page which is the smallest
 * we can allocate, through the PMM. An extension is not at all expected and so we 
 * disregard the size.
 *
 * In the future, the hashmap allocator and free should be supplied by the generalized heap 
 * kernel allocator and not the PMM */
static inline void* hashmap_buffer_allocate_pow2(uint64_t size) {
    return pmm_allocate_page();
}

static inline void hashmap_buffer_free(void* ptr) {
    return pmm_free_page(ptr);
}

/* Convert signature: 4 letter string, to a 32 bit unique key by assembling ascii */
uint32_t serialize_signature(const char* signature) {
    return (uint32_t)signature[0]|(signature[1]<<8)|(signature[2]<<16)|(signature[3]<<24);
}

/* ----------------------------------------------------- */

void* acpi_static_vmap_table(uintptr_t p_table) {
     /* Map ACPI data table to virtual memory
      *
      * Note: Data table physical address have no guarantee of any page alignment 
      * so we try to first find the length of the table and map accordingly */

    uint8_t length_off = offsetof(struct acpi_sdt_header, length);

    /* Get virtual address of table by adding within page offset to virtual page base */
    void* v_table = (void*)(acpi_static_state.next_free_vpage+(p_table & (PAGE_4K-1)));

    /* Map page containing the start of table, it may overflow to next page */
    if (paging_map(acpi_static_state.next_free_vpage, PAGE_4K_ALIGN_DOWN(p_table), PAGE_4K, 1))
        return NULL;
    acpi_static_state.next_free_vpage += PAGE_4K;

    struct acpi_sdt_header* header = (struct acpi_sdt_header*)v_table;
    if (PAGE_4K_ALIGN_DOWN(p_table) < \
            PAGE_4K_ALIGN_DOWN(p_table + length_off + FIELD_SIZEOF(struct acpi_sdt_header, length))) {
        /* If page boundary has been crossed in between start of structure and end of the 
         * header length field, check for length after mapping next page */
        if (paging_map(acpi_static_state.next_free_vpage, PAGE_4K_ALIGN_DOWN(p_table+PAGE_4K), PAGE_4K, 1))
            return NULL;
        acpi_static_state.next_free_vpage += PAGE_4K;
    }

    uint32_t length = header->length;
    uint32_t space_allocated = (acpi_static_state.next_free_vpage-(uint64_t)v_table);  /* 1 or 2 4K pages */
    
    if (length > space_allocated) {
        /* Align length up to page boundary */
        uint32_t pages_to_allocate = (PAGE_4K_ALIGN(length)-space_allocated)/PAGE_4K;

        if (paging_map(acpi_static_state.next_free_vpage, PAGE_4K_ALIGN_DOWN(p_table)+space_allocated, PAGE_4K, pages_to_allocate))
            return NULL;
        acpi_static_state.next_free_vpage += pages_to_allocate*PAGE_4K;
    }

    /* This should never happen in any practical scenario, but if it does it is an important
     * error indicator for debugging */
    if ((acpi_static_state.next_free_vpage-PAGE_4K) > STATE_V_SYS_DATA_ACPI_END) {
        vga_print_color("ACPI virtual map segment overrun\n", VGA_COLOR_LIGHT_RED);
        return NULL;
    }

    return v_table;
}

int acpi_static_map_tables() {
    /* All data tables are searched and virtual mapped sequentially.
     * They are then inserted into a hashtable and their virtual pointers can be
     * recovered by indexing this hash table with their signature.
     * All these virtual addresses are persistent and will not be destroyed */
    uint8_t ptr_size = acpi_static_state.acpi_type == ACPI_ROOT_DESC_RSDP ? 4 : 8;
    int entry_count = (acpi_static_state.v_desc_header->length-sizeof(struct acpi_sdt_header))/ptr_size;

    if (acpi_static_state.acpi_type == ACPI_ROOT_DESC_RSDP) {
        /* RSDP, 32 bit */
        uint32_t* entry_start = (uint32_t*)((uint8_t*)acpi_static_state.v_desc_t+sizeof(struct acpi_sdt_header));
        vga_print("Found ");
        for (int i=0; i<entry_count; i++) {
            uint32_t p_table = entry_start[i];
            void* v_table = acpi_static_vmap_table(p_table);

            if (v_table == NULL)
                return 1;

            struct acpi_sdt_header* header = (struct acpi_sdt_header*)v_table;
            if (hashtb_insert(&acpi_static_state.tables, serialize_signature(header->signature), \
                        (uint64_t)v_table))
                return 2;

            char si[5];
            si[4] = '\0';
            memcpy(si, header->signature, 4);
            if (i>0)
                vga_print(",");
            vga_print(si);
        }
        vga_print("\n");
    } else {
        /* XSDP, 64 bit */
        uint64_t* entry_start = (uint64_t*)((uint8_t*)acpi_static_state.v_desc_t+sizeof(struct acpi_sdt_header));
        vga_print("Found ");
        for (int i=0; i<entry_count; i++) {
            uint64_t p_table = entry_start[i];
            void* v_table = acpi_static_vmap_table(p_table);

            if (v_table == NULL)
                return 1;

            struct acpi_sdt_header* header = (struct acpi_sdt_header*)v_table;
            if (hashtb_insert(&acpi_static_state.tables, serialize_signature(header->signature), \
                        (uint64_t)v_table))
                return 2;

            char si[5];
            si[4] = '\0';
            memcpy(si, header->signature, 4);
            if (i>0)
                vga_print(",");
            vga_print(si);
        }
        vga_print("\n");
    }

    return 0;
}

void* acpi_static_get_table(const char* signature) {
    uint64_t v_table;

    /* If signature not found then return NULL */
    if (hashtb_read(&acpi_static_state.tables, serialize_signature(signature), &v_table))
        return NULL;

    return (void*)v_table;
}

int acpi_static_init(void* root_descriptor, enum ACPI_ROOT_DESC_TYPE type) {
    /* ------------------------ FIXME ---------------------- */
    /* Initialize hashtable to store table signature and virtual pointer pairs */
    struct hashtb_ops hashops;
    hashops.buffer_allocate_pow2 = hashmap_buffer_allocate_pow2;
    hashops.buffer_free = hashmap_buffer_free;
    hashops.hashing_algorithm = hash_multiplicative;

    hashtb_initialize(&acpi_static_state.tables, PAGE_4K, hashops);
    /* Hashtable doesn't ever get freed and is persistent once initialized */
    /* ------------------------ FIXME ---------------------- */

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
    vga_print("OEMID: "); vga_print_color(oemid_p, VGA_COLOR_LIGHT_CYAN);
    vga_print(", Revision: "); vga_print_uint_color(acpi_static_state.revision, 10, -1, VGA_COLOR_LIGHT_CYAN);
    vga_print("\n");
    /* Map RSDT/XSDT table to virtual memory */
    void* v_desc = acpi_static_vmap_table(acpi_static_state.p_desc_t);
    if (v_desc == NULL) {
        vga_print_color("Could not map RSDT/XSDT to virtual memory\n", VGA_COLOR_LIGHT_RED);
        return 1;
    }
    acpi_static_state.v_desc_t = v_desc;
    acpi_static_state.v_desc_header = (struct acpi_sdt_header*)v_desc;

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

    if (acpi_static_map_tables()) {
        vga_print_color("Could not map static ACPI data tables to virtual memory\n", VGA_COLOR_LIGHT_RED);
        return 2;
    }

    vga_print("[");vga_print_color("ACPI Static",VGA_COLOR_LIGHT_GREEN);vga_print("] ");
    vga_print("Scanned and mapped ACPI static data tables\n");
    return 0;
}
