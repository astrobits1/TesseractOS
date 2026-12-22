#include <common/bootinfo.h>
#include <kernel64/logging.h>

/* Implementation of bootinfo printing functions using kernel logging system */

void bootinfo_print_memory_map_type(enum MEMORY_MAP_ENTRY_TYPE type) {
    switch (type) {
        case MEMORY_MAP_ENTRY_USABLE:
            kprintfc(LOG_C_LGREEN, "Usable");
            break;
        case MEMORY_MAP_ENTRY_USABLE_ACPI:
            kprintfc(LOG_C_LGREEN, "Usable (ACPI)");
            break;
        case MEMORY_MAP_ENTRY_UNUSABLE:
            kprintfc(LOG_C_LRED, "Unusable");
            break;
        case MEMORY_MAP_ENTRY_PRESERVE:
            kprintfc(LOG_C_LRED, "Preserve");
            break;
        default:
            kprintfc(LOG_C_LGREY, "Unknown");
            break;
    }
}

void bootinfo_print_memory_map(struct bootinfo* info) {
    kprintfc(LOG_C_LCYAN, "Memory Map\n");
    for (uint32_t i=0; i<info->map_entry_count; i++) {
        struct memory_map_entry* map_entries = (void*)(uintptr_t)info->map_entries;
        struct memory_map_entry* entry = &map_entries[i];
        
        kprintfc(LOG_C_YELLOW, "%012lx", entry->addr);
        kprintf("-");
        kprintfc(LOG_C_YELLOW, "%012lx\n", entry->addr+entry->length);
        kprintf("Size: %012x", entry->length);
        kprintf(",       Type: "); 
        bootinfo_print_memory_map_type(entry->type); 
        kprintf("\n");
    }
    kprintf("\n");
}
