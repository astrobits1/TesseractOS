#ifndef KERNEL64_APIC_H
#define KERNEL64_APIC_H
#include <stdint.h>
#include <stdbool.h>

/* Max detection counts for IO APICs and Local APICs (cores) */
#define APIC_MAX_IO_COUNT 8
#define APIC_MAX_LOCAL_COUNT 16

/* IRQ that takes the spurious interrupts, set to 0xFF for now.
 * This must be greater than 32 as to not clash with exceptions */
#define APIC_SPURIOUS_IRQ 0xFF

/* As per specification */
enum APIC_MADT_ENTRY_TYPE {
    APIC_MADT_ENTRY_LAPIC = 0,
    APIC_MADT_ENTRY_IOAPIC,
    APIC_MADT_ENTRY_IOAPIC_ISO,
    APIC_MADT_ENTRY_IOAPIC_NMI,
    APIC_MADT_ENTRY_LAPIC_NMI,
    APIC_MADT_ENTRY_LAPIC_AO,
    APIC_MADT_ENTRY_X2LAPIC = 9,
    APIC_MADT_ENTRY_X2LAPIC_NMI
};

enum LAPIC_REG {
    LAPIC_LAPIC_ID = 0x2,       /* R/O Local APIC ID */
    LAPIC_EOI = 0xB,            /* End of Interrupt register */
    LAPIC_SVR = 0xF             /* Spurious Interrupt Vector register */
};

/* Each local APIC found corresponds to a physical processor core, that can be enabled
 * and utilized. Currently we utilize the singular BSP LAPIC and bookkeep the rest */
struct local_apic {
    /* Either through X2APIC local entry or legacy local entry in MADT */
    uint32_t apci_puid;
    uint32_t apic_id;
    /* Flags */
    bool enabled;
    bool online_capable;
    bool bsp;                   /* Set to true if it's the bootstrap processor */
};

/* A system would normally not have more than one IO APIC, but we consider
* a generalized case just because */
struct io_apic {
   uint8_t id;                     /* Unique identifier */
   uintptr_t p_address;            /* Physical address of IO APIC */
   void* v_ptr;                    /* Virtual address pointer where p_address has been mapped */
   uint32_t gsi_base;              /* Global system interrupt base where it's inputs start */
};

struct apic_pvt {
    /* Local APIC physical base - common for all Local APICs
     * This is not used in case of x2APIC, but in case xAPIC fallback happens
     * this field is memory mapped and operated on */
    uintptr_t p_lapic_base;

    /* List of Local APICs */ 
    uint8_t local_count;
    struct local_apic local_list[APIC_MAX_LOCAL_COUNT];

    /* List of IO APICs */
    uint8_t io_count;
    struct io_apic io_list[APIC_MAX_IO_COUNT];

    /* When virtual mapping addresses for io or local apic starting
     * from base specified in state.h, we linearly map pagewise and keep track
     * of where the next map goes */
    uint64_t next_free_vmap_page;
};

int apic_initialize_local(struct apic_pvt* state);
int apic_initialize_io(struct apic_pvt* state);
int apic_initialize(void* madt);

#endif
