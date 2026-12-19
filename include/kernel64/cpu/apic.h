#ifndef KERNEL64_APIC_H
#define KERNEL64_APIC_H
#include <stdint.h>
#include <stdbool.h>

/* Max detection counts for IO APICs and Local APICs (cores) */
#define APIC_MAX_IO_COUNT 8
#define APIC_MAX_LOCAL_COUNT 8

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

/* -------------------- Local APIC --------------------- */

/* x2APIC offsets */
enum LAPICx2_REG {
    LAPICx2_LAPIC_ID = 0x2,       /* R/O Local APIC ID */
    LAPICx2_TPR = 0x8,            /* Task priority register */
    LAPICx2_PPR = 0xA,            /* Process priority register */
    LAPICx2_EOI = 0xB,            /* End of Interrupt register */
    LAPICx2_LDR = 0xD,            /* Logical destination register */
    LAPICx2_SVR = 0xF             /* Spurious Interrupt Vector register */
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

/* ----------------- IO APIC ------------------ */

enum APIC_IO_REDIR_DELIVERY {
    APIC_IO_REDIR_DELIVERY_NORMAL = 0,
    APIC_IO_REDIR_DELIVERY_LOW_PRIO,
    APIC_IO_REDIR_DELIVERY_SYS_MANAGEMENT,
    APIC_IO_REDIR_DELIVERY_NMI = 4,
    APIC_IO_REDIR_DELIVERY_INIT,
    APIC_IO_REDIR_DELIVERY_EXT = 7
};

enum APIC_IO_REDIR_DESTINATION {
    APIC_IO_REDIR_DESTINATION_PHYSICAL,
    APIC_IO_REDIR_DESTINATION_LOGICAL
};

enum APIC_IO_REDIR_POLARITY {
    APIC_IO_REDIR_POLARITY_HIGH,
    APIC_IO_REDIR_POLARITY_LOW
};

/* Edge or Level sensitive */
enum APIC_IO_REDIR_TRIGGER {
    APIC_IO_REDIR_TRIGGER_EDGE,
    APIC_IO_REDIR_TRIGGER_LEVEL
};

struct apic_io_redir_entry {
    uint8_t vector;
    enum APIC_IO_REDIR_DELIVERY del_mode;
    enum APIC_IO_REDIR_DESTINATION dest_mode;
    enum APIC_IO_REDIR_POLARITY polarity;
    enum APIC_IO_REDIR_TRIGGER trigger_mode;
    bool mask;

    uint8_t dest_field;             /* Specifies target local APICs based on dest_mode */

    /* Read only bits */
    uint8_t del_status;
    uint8_t remote_irr;
};

/* A system would normally not have more than one IO APIC, but we consider
* a generalized case just because */
struct io_apic {
   uint8_t id;                     /* Unique identifier */
   uintptr_t p_address;            /* Physical address of IO APIC */
   void* v_ptr;                    /* Virtual address pointer where p_address has been mapped */
   uint32_t gsi_base;              /* Global system interrupt base where it's inputs start */
   uint32_t redir_entries;         /* No. of redirection entries supported starting from GSI base */
};

/* ------------------- ISA IRQ GSI Overrides ----------------- */

struct ISA_IRQ_GSI_map_entry {
    uint32_t GSI;
    enum APIC_IO_REDIR_POLARITY polarity;
    enum APIC_IO_REDIR_TRIGGER trigger;
};

/* ----------------------- Common ---------------------- */

struct apic_pvt {
    /* Local APIC physical base - common for all Local APICs
     * This is not used in case of x2APIC, but in case xAPIC fallback happens
     * this field is memory mapped and operated on */
    uintptr_t p_lapic_base;

    /* List of Local APICs */ 
    uint8_t local_count;
    struct local_apic local_list[APIC_MAX_LOCAL_COUNT];
    uint32_t bsp_apic_id;

    /* List of IO APICs */
    uint8_t io_count;
    struct io_apic io_list[APIC_MAX_IO_COUNT];

    /* When virtual mapping addresses for io or local apic starting
     * from base specified in state.h, we linearly map pagewise and keep track
     * of where the next map goes */
    uint64_t next_free_vmap_page;
};


/* Read/Write and set interrupt mask for GSI redirection entries in IO APICS */
int apic_read_gsi_redir(uint32_t gsi, struct apic_io_redir_entry* entry); 
int apic_write_gsi_redir(uint32_t gsi, struct apic_io_redir_entry* entry);
int apic_set_mask_gsi_redir(uint32_t gsi, bool mask);

/* We keep a legacy ISA IRQ to GSI map for OS/drivers to probe */
void apic_initialize_ISA_IRQ_GSI_map();
int apic_override_ISA_IRQ_GSI_map(uint8_t ISA_IRQ_N, struct ISA_IRQ_GSI_map_entry* entry);
int apic_get_ISA_IRQ_GSI(uint8_t ISA_IRQ_N, struct ISA_IRQ_GSI_map_entry* entry);

/* Initialization */
int apic_initialize_local();
int apic_initialize_io();
int apic_initialize(void* madt);

/* Debugging/Logging */
int apic_print_redir();

#endif
