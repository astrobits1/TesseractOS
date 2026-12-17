#include <kernel64/cpu/apic.h>
#include <kernel64/cpu/msr.h>
#include <kernel64/cpu/cpuid.h>
#include <kernel64/cpu/io.h>
#include <kernel64/memory/paging.h>
#include <common/drivers/vga/vga.h>
#include <common/acpi.h>

/* Initialize the IO APIC(s) */
int apic_initialize_io(struct apic_pvt* state) {
    /* IO APIC physical addresses need to be virtual mapped to be accessible */
    for (uint8_t i=0; i<state->io_count; i++) {
        uintptr_t p_addr = state->io_list[i].p_address;

        /* Virtual map physical address and update io_list entry */
        void* v_addr = (void*)(state->next_free_vmap_page+(p_addr&(PAGE_4K-1)));

        if (paging_map(state->next_free_vmap_page, PAGE_4K_ALIGN_DOWN(p_addr), PAGE_4K, 1))
            goto error1;
        state->next_free_vmap_page += PAGE_4K;

        if (PAGE_4K_ALIGN_DOWN(p_addr+0x10) > PAGE_4K_ALIGN_DOWN(p_addr)) {
            /* Data register of IO APIC is located in another page, so map a second page */
            if (paging_map(state->next_free_vmap_page, PAGE_4K_ALIGN_DOWN(p_addr)+PAGE_4K, \
                        PAGE_4K, 1))
                goto error1;
            state->next_free_vmap_page += PAGE_4K;
        }

        state->io_list[i].v_ptr = v_addr;
    }

    return 0;

error1:
    vga_print_color("Could not virtual map IO APIC address\n", VGA_COLOR_LIGHT_RED);
    return 1;
}
