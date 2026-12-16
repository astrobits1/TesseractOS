/* x2apic controller configuration and handling */
#include "kernel64/state.h"
#include <kernel64/cpu/apic.h>
#include <kernel64/cpu/msr.h>
#include <kernel64/cpu/cpuid.h>
#include <kernel64/cpu/io.h>
#include <kernel64/memory/paging.h>
#include <common/drivers/vga/vga.h>
#include <common/acpi.h>

#define IA32_APIC_BASE 0x1B
#define x2APIC_REG_BASE_MSR 0x800

/* A system would normally not have more than one IO APIC, but we consider
 * a generalized case just because */
struct io_apic {
    uint8_t id;                     /* Unique identifier */
    uintptr_t p_address;            /* Physical address of IO APIC */
    void* v_ptr;                    /* Virtual address pointer where p_address has been mapped */
    uint32_t gsi_base;              /* Global system interrupt base where it's inputs start */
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
        uint8_t entry_length = entry[1];
        enum APIC_MADT_ENTRY_TYPE entry_type = entry[0];

        switch (entry_type) {
            case APIC_MADT_ENTRY_IOAPIC: {
                if (apic_state.io_count >= APIC_MAX_IO_COUNT)
                    break;

                /* Decode and write IO APIC entry */
                uint8_t io_apic_id = entry[2];
                uint32_t io_apic_addr = *(uint32_t*)&entry[4];
                uint32_t gsi_base = *(uint32_t*)&entry[8];

                /* Virtual address mapping is done later */
                struct io_apic io = {io_apic_id, io_apic_addr, NULL, gsi_base};
                apic_state.io_list[apic_state.io_count] = io;
                apic_state.io_count++;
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

/* --------------------- Local APIC --------------------- */

static inline uint64_t apic_read_local_reg(enum LAPIC_REG reg) {
    return msr_read(x2APIC_REG_BASE_MSR+reg);
}

static inline void apic_write_local_reg(enum LAPIC_REG reg, uint64_t value) {
    msr_write(x2APIC_REG_BASE_MSR+reg, value);
}

static void pic_remap_and_disable(uint8_t m_irq_offset, uint8_t s_irq_offset) {
    /* Disable the legacy PIC,
     * also remap it to prevent spurious interrupts intersecting with exceptions 
     * Reference source: https://wiki.osdev.org/8259_PIC#Disabling */

	out_u8(PIC1_COMMAND, ICW1_INIT | ICW1_ICW4);  // starts the initialization sequence (in cascade mode)
	io_wait();
	out_u8(PIC2_COMMAND, ICW1_INIT | ICW1_ICW4);
	io_wait();
	out_u8(PIC1_DATA, m_irq_offset);                 // ICW2: Master PIC vector offset
	io_wait();
	out_u8(PIC2_DATA, s_irq_offset);                 // ICW2: Slave PIC vector offset
	io_wait();
	out_u8(PIC1_DATA, 1 << CASCADE_IRQ);        // ICW3: tell Master PIC that there is a slave PIC at IRQ2
	io_wait();
	out_u8(PIC2_DATA, CASCADE_IRQ);             // ICW3: tell Slave PIC its cascade identity
	io_wait();
	
	out_u8(PIC1_DATA, ICW4_8086);               // ICW4: have the PICs use 8086 mode (and not 8080 mode)
	io_wait();
	out_u8(PIC2_DATA, ICW4_8086);
	io_wait();

	/* Mask both PICs to disable all interrupts */
	out_u8(PIC1_DATA, 0xFF);
	out_u8(PIC2_DATA, 0xFF);
}

/* Local APIC Base Address 
 *
 * This base address can be found either through the MSR (IA32_APIC_BASE) which is available 
 * for CPU family > 5, or in general, through the Multiple APIC Descriptor Table (MADT) in ACPI. 
 * The latter is more useful for multi core and when we are dealing with the existence of multiple
 * LAPICS. For now, we go with a single core and assume existence of the MSR and get
 * base address through it */

static int apic_initialize_local() {
    /* Currently, we only initialize the BSP */

    /* In long mode, we always use the extended physical memory configuration
     * so we can expect lower 4 bits of the edx return value to have an extension 
     *
     * Lower 12 bits of the base address internally store configuration flags, we
     * we mask those out */
    uintptr_t p_apic_base = msr_read(IA32_APIC_BASE);
    uint16_t apic_conf = p_apic_base & 0xFFF;

    p_apic_base &= 0x000FFFFFF000;

    if (!((apic_conf>>11)&1)) {
        /* If global enable is disabled for local apic, enable it */
        apic_conf |= 1<<11;
    }

    if (!((apic_conf>>10)&1)) {
        /* x2apic not enabled, enable it */
        apic_conf |= 1<<10;
    }

    msr_write(IA32_APIC_BASE, p_apic_base|apic_conf);
    /* x2apic should be up and running */

    /* Initialize spurious interrupt vector and set its enable bit */
    apic_write_local_reg(LAPIC_SVR, (1<<8)|(APIC_SPURIOUS_IRQ));

    /* x2apic should be configured fully 
     * 8259 pic must now be disabled */
    pic_remap_and_disable(PIC_MASTER_IRQ_OFFSET, PIC_SLAVE_IRQ_OFFSET);
    /* Master and slave PIC have been remapped such that their offsets are out of
     * exception lines and have been set to numbers documented in apic.h */

    /* Get APIC ID of the current processor (BSP) and mark associated entry in local_list */
    bool found_bsp = false;
    uint32_t bsp_apic_id = apic_read_local_reg(LAPIC_LAPIC_ID);
    for (uint8_t i=0; i<apic_state.local_count; i++) {
        if (apic_state.local_list[i].apic_id == bsp_apic_id) {
            apic_state.local_list[i].bsp = true;
            found_bsp = true;
        }
    }

    if (!found_bsp) {
        vga_print_color("Could not find BSP in MADT indexed local APIC list\n", VGA_COLOR_LIGHT_RED);
        return 1;
    }

    /* Further initialization of the local APIC timer, LVT should be done now
     * TODO */

    return 0;
}

/* ------------------------ IO APIC --------------------------- */
/* Initialize the IO APIC(s) */
static int apic_initialize_io() {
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
    }

    return 0;

error1:
    vga_print_color("Could not virtual map IO APIC address\n", VGA_COLOR_LIGHT_RED);
    return 1;
}

int apic_initialize(void* madt) {
    /* Pre-initialize private state */
    apic_state.p_lapic_base = 0;
    apic_state.io_count = 0;
    apic_state.local_count = 0;
    apic_state.next_free_vmap_page = STATE_V_ESS_INTERFACE_APIC;

    /* We only support x2APIC for now, so if it cannot be hosted
     * we throw an error 
     *
     * TODO xAPIC fallback should be added as its very cheap to implement
     * and operationally similar */
    if (!x2apic_exists()) {
        vga_print_color("x2APIC functionality does not exist\n", VGA_COLOR_LIGHT_RED);
        return 1;
    }

    vga_print("[");vga_print_color("APIC",VGA_COLOR_LIGHT_GREEN);vga_print("] "); vga_print("\n");

    /* Parse MADT and populate state */
    apic_parse_madt(madt);

    /* Initialize local APIC */
    if (apic_initialize_local()) {
        vga_print_color("Error during Local APIC initialization\n", VGA_COLOR_LIGHT_RED);
        return 2;
    }

    /* Initialize IO APIC */
    if (apic_initialize_io()) {
        vga_print_color("Error during IO APIC initialization\n", VGA_COLOR_LIGHT_RED);
        return 3;
    }
    return 0;
}


