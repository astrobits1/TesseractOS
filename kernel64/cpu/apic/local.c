#include <kernel64/cpu/apic.h>
#include <kernel64/cpu/msr.h>
#include <kernel64/cpu/io.h>
#include <kernel64/memory/paging.h>
#include <common/drivers/vga/vga.h>

#define IA32_APIC_BASE 0x1B
#define x2APIC_REG_BASE_MSR 0x800

/* Legacy PIC ports and numbers:
 * Source: https://wiki.osdev.org/8259_PIC#Disabling */

#define PIC1		0x20		/* IO base address for master PIC */
#define PIC2		0xA0		/* IO base address for slave PIC */
#define PIC1_COMMAND	PIC1
#define PIC1_DATA	(PIC1+1)
#define PIC2_COMMAND	PIC2
#define PIC2_DATA	(PIC2+1)
    
#define ICW1_ICW4	0x01		/* Indicates that ICW4 will be present */
#define ICW1_SINGLE	0x02		/* Single (cascade) mode */
#define ICW1_INTERVAL4	0x04		/* Call address interval 4 (8) */
#define ICW1_LEVEL	0x08		/* Level triggered (edge) mode */
#define ICW1_INIT	0x10		/* Initialization - required! */

#define ICW4_8086	0x01		/* 8086/88 (MCS-80/85) mode */
#define ICW4_AUTO	0x02		/* Auto (normal) EOI */
#define ICW4_BUF_SLAVE	0x08		/* Buffered mode/slave */
#define ICW4_BUF_MASTER	0x0C		/* Buffered mode/master */
#define ICW4_SFNM	0x10		/* Special fully nested (not) */

#define CASCADE_IRQ 2

#define PIC_MASTER_IRQ_OFFSET 0x20      /* Sets 0x27 to spurious */
#define PIC_SLAVE_IRQ_OFFSET 0x28       /* Sets 0x2F to spurious */

extern struct apic_pvt apic_state;

static inline uint64_t apic_read_local_reg(enum LAPICx2_REG reg) {
    return msr_read(x2APIC_REG_BASE_MSR+reg);
}

static inline void apic_write_local_reg(enum LAPICx2_REG reg, uint64_t value) {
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

int apic_initialize_local() {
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
    apic_write_local_reg(LAPICx2_SVR, (1<<8)|(APIC_SPURIOUS_IRQ));

    /* x2apic should be configured fully 
     * 8259 pic must now be disabled */
    pic_remap_and_disable(PIC_MASTER_IRQ_OFFSET, PIC_SLAVE_IRQ_OFFSET);
    /* Master and slave PIC have been remapped such that their offsets are out of
     * exception lines and have been set to numbers documented in apic.h */

    /* Get APIC ID of the current processor (BSP) and mark associated entry in local_list */
    bool found_bsp = false;
    uint32_t bsp_apic_id = apic_read_local_reg(LAPICx2_LAPIC_ID);
    apic_state.bsp_apic_id = bsp_apic_id;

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

    /* Initialize Task-Prioritty-Register to allow interrupts > Priority class 1 (>= 0x20)
     * to prevent exceptions being executed if IO APIC sends bad vectors (shouldnt happen) */
    apic_write_local_reg(LAPICx2_TPR, 0x10);

    /* Further initialization of the local APIC timer, LVT should be done now
     * TODO */

    return 0;
}






