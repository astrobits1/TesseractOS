/* Legacy ISA IRQ lines 0-15 map to GSI one to one most of the time, but there
 * can be exceptional overrides specified in MADT entries
 *
 * We create and store a mapping with the overrides applied for the OS/Drivers to later
 * request when necessary to get GSIs for a given IRQ line */
#include <kernel64/cpu/apic.h>
#include <stdint.h>

#define ISA_IRQ_LINE_COUNT 16

struct ISA_IRQ_GSI_map_entry ISA_IRQ_GSI_map[ISA_IRQ_LINE_COUNT];

/* Initialize with an identity map and default bus polarity and trigger mode */
void apic_initialize_ISA_IRQ_GSI_map() {
    for (int i=0; i<ISA_IRQ_LINE_COUNT; i++) {
        struct ISA_IRQ_GSI_map_entry e = {i, APIC_IO_REDIR_POLARITY_HIGH, \
            APIC_IO_REDIR_TRIGGER_EDGE};
        ISA_IRQ_GSI_map[i] = e;
    }
}

/* Apply an override */
int apic_override_ISA_IRQ_GSI_map(uint8_t ISA_IRQ_N, struct ISA_IRQ_GSI_map_entry* entry) {
    if (ISA_IRQ_N >= ISA_IRQ_LINE_COUNT)
        return 1;

    ISA_IRQ_GSI_map[ISA_IRQ_N] = *entry;
    return 0;
}

/* Get override entry for IRQ line */
int apic_get_ISA_IRQ_GSI(uint8_t ISA_IRQ_N, struct ISA_IRQ_GSI_map_entry* entry) {
    if (ISA_IRQ_N >= ISA_IRQ_LINE_COUNT)
        return 1;

    *entry = ISA_IRQ_GSI_map[ISA_IRQ_N];
    return 0;
}
