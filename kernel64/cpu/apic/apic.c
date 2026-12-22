/* x2APIC/xAPIC controller configuration and handling 
 * Local and IO APICs*/
#include <kernel64/state.h>
#include <kernel64/cpu/apic.h>
#include <kernel64/cpu/cpuid.h>
#include <kernel64/cpu/io.h>
#include <kernel64/logging.h>
#include <common/acpi.h>

struct apic_pvt apic_state;

/* Check if apic exists in the CPU and local apic is not disabled */
static bool apic_exists() {
    uint32_t ebx, ecx, edx;
    cpuid(1, &ebx, &ecx, &edx);

    return edx & CPUID_FEAT_EDX_APIC;
}

/* Check if x2apic is present */
static bool x2apic_exists() {
    uint32_t ebx, ecx, edx;
    cpuid(1, &ebx, &ecx, &edx);

    return (ecx & CPUID_FEAT_ECX_X2APIC) != 0;
}

static void apic_parse_madt(void* madt) {
    /* Parse MADT and populate private state with information */

    struct acpi_sdt_header* header = (struct acpi_sdt_header*)madt;
    uint32_t entries_length = header->length-(sizeof(struct acpi_sdt_header)+8);

    uint8_t* entry = (uint8_t*)madt+sizeof(struct acpi_sdt_header)+8;  /* +8 based on spec */
    uint32_t current_entry_offset = 0;
    
    while (current_entry_offset < entries_length) {
        enum APIC_MADT_ENTRY_TYPE entry_type = entry[0];
        uint8_t entry_length = entry[1];

        switch (entry_type) {
            case APIC_MADT_ENTRY_IOAPIC: {
                if (apic_state.io_count >= APIC_MAX_IO_COUNT)
                    break;

                /* Decode and write IO APIC entry */
                uint8_t io_apic_id = entry[2];
                uint32_t io_apic_addr = *(uint32_t*)&entry[4];
                uint32_t gsi_base = *(uint32_t*)&entry[8];

                /* Virtual address mapping and max redirection entry is done later */
                struct io_apic io = {io_apic_id, io_apic_addr, NULL, gsi_base, 0};
                apic_state.io_list[apic_state.io_count] = io;
                apic_state.io_count++;
                break;
            }
            case APIC_MADT_ENTRY_IOAPIC_ISO: {
                /* Interrupt source override for IO APIC, for legacy ISA IRQ lines */
                uint8_t IRQ = entry[3];
                uint32_t GSI = *(uint32_t*)&entry[4];
                uint16_t flags = *(uint16_t*)&entry[8];

                struct ISA_IRQ_GSI_map_entry e;
                apic_get_ISA_IRQ_GSI(IRQ, &e);

                e.GSI = GSI;
                
                switch (flags&0b11) {
                    case 0: break; /* No override */
                    case 2: break; /* Reserved */
                    case 1: {e.polarity = APIC_IO_REDIR_POLARITY_HIGH; break;}
                    case 3: {e.polarity = APIC_IO_REDIR_POLARITY_LOW; break;}
                }

                switch (flags>>2&0b11) {
                    case 0: break;  /* No override */
                    case 2: break;  /* Reserved */
                    case 1: {e.trigger = APIC_IO_REDIR_TRIGGER_EDGE; break;}
                    case 3: {e.trigger = APIC_IO_REDIR_TRIGGER_LEVEL; break;}
                }

                /* Override */
                apic_override_ISA_IRQ_GSI_map(IRQ, &e);
                break;
            }
            case APIC_MADT_ENTRY_LAPIC: {
                if (apic_state.local_count >= APIC_MAX_LOCAL_COUNT)
                    break;

                /* Decode and write local APIC entry */
                uint8_t acpi_puid = entry[2];
                uint8_t apic_id = entry[3];
                uint32_t flags = *(uint32_t*)&entry[4];
               
                /* BSP flag is initialized later */
                struct local_apic loc = {acpi_puid, apic_id, flags&1, flags>>1&1, false};
                apic_state.local_list[apic_state.local_count] = loc;
                apic_state.local_count++;
                break;
            }
            case APIC_MADT_ENTRY_X2LAPIC: {
                /* If any of the values cannot be held in legacy entry, they are
                 * reported here */
                if (apic_state.local_count >= APIC_MAX_LOCAL_COUNT)
                    break;

                /* Decode and write local APIC entry */
                uint32_t apic_id = *(uint32_t*)&entry[4];
                uint32_t acpi_puid = *(uint32_t*)&entry[12];
                uint32_t flags = *(uint32_t*)&entry[8];
               
                /* BSP flag is initialized later */
                struct local_apic loc = {acpi_puid, apic_id, flags&1, flags>>1&1, false};
                apic_state.local_list[apic_state.local_count] = loc;
                apic_state.local_count++;
                break;
            }
            default: break;
        }

        current_entry_offset += entry_length;
        entry += entry_length;
    }
}

int apic_initialize(void* madt) {
    /* Pre-initialize private state */
    apic_state.p_lapic_base = 0;
    apic_state.io_count = 0;
    apic_state.local_count = 0;
    apic_state.next_free_vmap_page = STATE_V_ESS_INTERFACE_APIC;
    apic_state.bsp_apic_id = 0;

    klog_indent_enter("APIC", "Initializing APIC");

    if (!apic_exists()) {
        klog_indent();
        kerror("APIC functionality does not exist\n");
        return 1;
    }

    /* We only support x2APIC for now, so if it cannot be hosted
     * we throw an error 
     *
     * TODO xAPIC fallback should be added as its very cheap to implement
     * and operationally similar */
    if (!x2apic_exists()) {
        klog_indent();
        kerror("x2APIC functionality does not exist\n");
        return 2;
    }

    /* Initialize ISA IRQ GSI mappings, as MADT entries override them later */
    apic_initialize_ISA_IRQ_GSI_map();

    /* Parse MADT and populate state */
    apic_parse_madt(madt);

    /* Initialize local APIC */
    if (apic_initialize_local()) {
        klog_indent();
        kerror("Error during Local APIC initialization\n");
        return 3;
    }

    /* Initialize IO APIC */
    if (apic_initialize_io()) {
        klog_indent();
        kerror("Error during IO APIC initialization\n");
        return 4;
    }

    klog_indent();
    kprintf("Using x2APIC\n");

    klog_indent();
    kprintf("Core(s) discovered: %d, IO APIC(s) discovered: %d\n", apic_state.local_count, apic_state.io_count);

    klog_indent();
    kprintf("Initialized Local APICs and IO APICs\n");

    klog_indent_leave();
    return 0;
}
