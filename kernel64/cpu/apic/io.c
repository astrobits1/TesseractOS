#include <kernel64/cpu/apic.h>
#include <kernel64/cpu/io.h>
#include <kernel64/memory/paging.h>
#include <common/drivers/vga/vga.h>

#define IO_APIC_REDIR_REG_OFFSET 0x10

extern struct apic_pvt apic_state;

/* Read and write from IO APIC registers, IO APIC specified by index in io list */
static uint32_t apic_read_io_reg(uint8_t io_index, uint8_t reg) {
    uint32_t volatile* base = apic_state.io_list[io_index].v_ptr;
    base[0] = reg;
    return base[4];
}

static void apic_write_io_reg(uint8_t io_index, uint8_t reg, uint32_t value) {
    uint32_t volatile* base = apic_state.io_list[io_index].v_ptr;
    base[0] = reg;
    base[4] = value;
}

static int apic_find_io_for_gsi(uint32_t gsi) {
    /* IO APIC corresponding to this GSI number */
    for (uint8_t i=0; i<apic_state.io_count; i++) {
        uint32_t gsi_base = apic_state.io_list[i].gsi_base;
        if (gsi >= gsi_base && gsi < gsi_base+apic_state.io_list[i].redir_entries) {
            /* GSI belongs to this IO APIC */
            return i;
        }
    }

    /* Not found
     *
     * Note: GSI numbers are not guaranteed to be continuous across IO APICs,
     * only rely on base and max redirection entries starting from base per IO APIC */
    return -1;
}

/* Enable/Disable interrupt signal transmission to local APICs for GSI */
int apic_set_mask_gsi_redir(uint32_t gsi, bool mask) {
    int i = apic_find_io_for_gsi(gsi);
    if (i < 0)
        return 1;

    uint8_t offset = gsi-apic_state.io_list[i].gsi_base;

    /* As per specification in IO APIC manual */
    uint8_t r1 = IO_APIC_REDIR_REG_OFFSET+offset*2;

    uint32_t v1 = apic_read_io_reg(i, r1);
    v1 &= ~(1<<16);
    v1 |= mask<<16;
    apic_write_io_reg(i, r1, v1);
    return 0;
}

/* Read redirection entry for specified GSI (could be in any IO APIC) */
int apic_read_gsi_redir(uint32_t gsi, struct apic_io_redir_entry* entry) {
    int i = apic_find_io_for_gsi(gsi);
    if (i < 0)
        return 1;

    uint8_t offset = gsi-apic_state.io_list[i].gsi_base;

    /* As per specification in IO APIC manual */
    uint8_t r1 = IO_APIC_REDIR_REG_OFFSET+offset*2; uint8_t r2 = r1+1;

    uint32_t v1 = apic_read_io_reg(i, r1);
    uint32_t v2 = apic_read_io_reg(i, r2);

    /* We read the two read-only bits */
    struct apic_io_redir_entry _entry;
    _entry.vector = v1&0xFF;
    _entry.del_mode = v1>>8&0b111;
    _entry.dest_mode = v1>>11&1;
    _entry.del_status = v1>>12&1;
    _entry.polarity = v1>>13&1;
    _entry.remote_irr = v1>>14&1;
    _entry.trigger_mode = v1>>15&1;
    _entry.mask = v1>>16&1;
    _entry.dest_field = v2>>24&0xFF;

    *entry = _entry;
    return 0;
}

/* Write a redirection entry for specified GSI (could be in any IO APIC) */
int apic_write_gsi_redir(uint32_t gsi, struct apic_io_redir_entry* entry) {
    int i = apic_find_io_for_gsi(gsi);
    if (i < 0)
        return 1;

    uint8_t offset = gsi-apic_state.io_list[i].gsi_base;

    /* As per specification in IO APIC manual */
    uint8_t r1 = IO_APIC_REDIR_REG_OFFSET+offset*2; uint8_t r2 = r1+1;
    uint32_t v1 = entry->vector | (entry->del_mode<<8&0b111) | (entry->dest_mode<<11&1) \
                  | (entry->polarity<<13&1) | (entry->trigger_mode<<15&1) \
                  | (entry->mask<<16);
    uint32_t v2 = ((uint32_t)entry->dest_field&0xFF)<<24;

    /* Write values to registers 
     * Writing upper register first is safe as destination field is changed before 
     * changing the more important flags in the lower register */
    apic_write_io_reg(i, r2, v2);
    apic_write_io_reg(i, r1, v1);

    return 0;
}

/* Read and print all redirection entry values for GSIs across all IO APICs */
int apic_print_redir() {
    for (uint8_t i=0; i<apic_state.io_count; i++) {
        struct io_apic* io = &apic_state.io_list[i];
        vga_print_color("----------------------------------\n", VGA_COLOR_LIGHT_GREY);
        vga_print("IO APIC: "); vga_print_uint(io->id, 10, -1); vga_print("\n");
        vga_print("IN    GSI  VECT   DEL_M   DEST_M   DEST_F    POL   TRIG_M   MASKED\n");
        for (uint32_t j=io->gsi_base; j<io->gsi_base+io->redir_entries-5; j++) {
            struct apic_io_redir_entry entry;
            if (apic_read_gsi_redir(j, &entry))
                return 1;

            vga_print_uint(j-io->gsi_base, 10, 2); vga_print("    ");
            vga_print_uint(j, 10, 2); vga_print("    ");
            vga_print("0x"); vga_print_uint(entry.vector, 16, 2); vga_print("    ");
            vga_print_uint(entry.del_mode, 10, -1); vga_print("      ");
            vga_print(entry.dest_mode == APIC_IO_REDIR_DESTINATION_PHYSICAL ? "PHY" \
                    : "LOG"); vga_print("      ");
            vga_print("0x"); vga_print_uint(entry.dest_field, 16, 2); vga_print("      ");
            vga_print(entry.polarity == APIC_IO_REDIR_POLARITY_HIGH ? "HI": "LO"); vga_print("    ");
            vga_print(entry.trigger_mode == APIC_IO_REDIR_TRIGGER_EDGE ? "EDGE" : "LEVL");
            vga_print("    ");
            
            if (entry.mask)
                vga_print_color("Masked\n", VGA_COLOR_LIGHT_RED);
            else
                vga_print_color("Enabled\n", VGA_COLOR_LIGHT_GREEN);
        }

        vga_print_color("----------------------------------\n", VGA_COLOR_LIGHT_GREY);
    }

    return 0;
}

/* Initialize the IO APIC(s) 
 * Note: BSP APIC ID should be initialized by local APIC initializer before 
 * this is called */
int apic_initialize_io() {
    /* IO APIC physical addresses need to be virtual mapped to be accessible */
    for (uint8_t i=0; i<apic_state.io_count; i++) {
        uintptr_t p_addr = apic_state.io_list[i].p_address;

        /* Virtual map physical address and update io_list entry */
        void* v_addr = (void*)(apic_state.next_free_vmap_page+(p_addr&(PAGE_4K-1)));

        if (paging_map(apic_state.next_free_vmap_page, PAGE_4K_ALIGN_DOWN(p_addr), PAGE_4K, 1))
            goto error1;
        apic_state.next_free_vmap_page += PAGE_4K;

        if (PAGE_4K_ALIGN_DOWN(p_addr+0x10) > PAGE_4K_ALIGN_DOWN(p_addr)) {
            /* Data register of IO APIC is located in another page, so map a second page */
            if (paging_map(apic_state.next_free_vmap_page, PAGE_4K_ALIGN_DOWN(p_addr)+PAGE_4K, \
                        PAGE_4K, 1))
                goto error1;
            apic_state.next_free_vmap_page += PAGE_4K;
        }

        apic_state.io_list[i].v_ptr = v_addr;

        /* Find max redirection entries
         * Note: Register contains maximum index, so we add 1*/
        uint8_t max_redir_entries = (apic_read_io_reg(i, 1)>>16&0xFF) + 1;
        apic_state.io_list[i].redir_entries = max_redir_entries;

        /* Initialize all redirection entries */
        struct apic_io_redir_entry default_e;
        default_e.vector = 0x20;                                /* First free IRQ */
        default_e.del_mode = APIC_IO_REDIR_DELIVERY_NORMAL;
        default_e.dest_mode = APIC_IO_REDIR_DESTINATION_PHYSICAL;
        default_e.trigger_mode = APIC_IO_REDIR_TRIGGER_EDGE;
        default_e.polarity = APIC_IO_REDIR_POLARITY_HIGH;
        default_e.mask = true;                                  /* Disable interrupt */
        default_e.dest_field = apic_state.bsp_apic_id;          /* Physical delivery mode */

        uint32_t gsi_base = apic_state.io_list[i].gsi_base;
        for (uint32_t j=gsi_base; j<gsi_base+max_redir_entries; j++) {
            apic_write_gsi_redir(j, &default_e);
        }

        /* TODO NMI overrides should be initialized as well from information in MADT */
    }

    apic_print_redir();

    return 0;

error1:
    vga_print_color("Could not virtual map IO APIC address\n", VGA_COLOR_LIGHT_RED);
    return 1;
}
