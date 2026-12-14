/* x2apic controller configuration and handling */
#include <kernel64/cpu/apic.h>
#include <kernel64/cpu/msr.h>
#include <kernel64/cpu/cpuid.h>
#include <kernel64/cpu/io.h>
#include <kernel64/memory/paging.h>
#include <common/drivers/vga/vga.h>

#define APIC_BASE_MSR 0x1B
#define x2APIC_REG_BASE_MSR 0x800

enum LAPIC_REG {
    LAPIC_LAPIC_ID = 0x2,       /* R/O Local APIC ID */
    LAPIC_EOI = 0xB,            /* End of Interrupt register */
    LAPIC_SVR = 0xF             /* Spurious Interrupt Vector register */
};

/* IRQ that takes the spurious interrupts, set to 0xFF for now.
 * This must be greater than 32 as to not clash with exceptions */
const uint8_t SPURIOUS_IRQ = 0xFF;

/* Check if apic exists in the CPU and local apic is not disabled */
bool apic_exists() {
    uint32_t ebx, ecx, edx;
    cpuid(1, &ebx, &ecx, &edx);

    return edx & CPUID_FEAT_EDX_APIC;
}

/* Check if x2apic is present */
bool x2apic_exists() {
    uint32_t ebx, ecx, edx;
    cpuid(1, &ebx, &ecx, &edx);

    return (ecx & CPUID_FEAT_ECX_X2APIC) != 0;
}

static inline uint64_t apic_read_reg(enum LAPIC_REG reg) {
    return msr_read(x2APIC_REG_BASE_MSR+reg);
}

static inline void apic_write_reg(enum LAPIC_REG reg, uint64_t value) {
    msr_write(x2APIC_REG_BASE_MSR+reg, value);
}

void pic_remap_and_disable(uint8_t m_irq_offset, uint8_t s_irq_offset) {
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
 * This base address can be found either through the MSR (APIC_BASE_MSR) which is available 
 * for CPU family > 5, or in general, through the Multiple APIC Descriptor Table (MADT) in ACPI. 
 * The latter is more useful for multi core and when we are dealing with the existence of multiple
 * LAPICS. For now, we go with a single core and assume existence of the MSR and get
 * base address through it */

int apic_initialize() {
    /* We only support x2APIC for now, so if it cannot be hosted
     * we throw an error 
     *
     * TODO xAPIC fallback should be added as its very cheap to implement
     * and operationally similar */
    if (!x2apic_exists()) {
        vga_print_color("x2APIC functionality does not exist\n", VGA_COLOR_LIGHT_RED);
        return 1;
    }

    vga_print("[");vga_print_color("APIC",VGA_COLOR_LIGHT_GREEN);vga_print("] ");
    vga_print("Configuring APIC\n");
    /* In long mode, we always use the extended physical memory configuration
     * so we can expect lower 4 bits of the edx return value to have an extension 
     *
     * Lower 12 bits of the base address internally store configuration flags, we
     * we mask those out */
    uintptr_t p_apic_base = msr_read(APIC_BASE_MSR);
    uint16_t apic_conf = p_apic_base & 0xFFF;

    p_apic_base &= 0x000FFFFFF000;

    if (!((apic_conf>>11)&1)) {
        /* If global enable is disabled for local apic, enable it */
        apic_conf |= 1<<11;
        vga_print("APIC global enable unset, enabling\n");
    }

    vga_print("APIC global enable set\n");

    if (!((apic_conf>>10)&1)) {
        /* x2apic not enabled, enable it */
        apic_conf |= 1<<10;
        vga_print("x2APIC not enabled, enabling\n");
    }

    vga_print("x2APIC enabled\n");
    msr_write(APIC_BASE_MSR, p_apic_base|apic_conf);
    /* x2apic should be up and running */

    /* Initialize spurious interrupt vector and set its enable bit */
    apic_write_reg(LAPIC_SVR, (1<<8)|(SPURIOUS_IRQ));
    vga_print("Configured Spurious Interrupt Vector and redirected to IRQ 0x");
    vga_print_uint(SPURIOUS_IRQ, 16, -1);
    vga_print("\n");

    /* x2apic should be configured fully 
     * 8259 pic must now be disabled */
    pic_remap_and_disable(PIC_MASTER_IRQ_OFFSET, PIC_SLAVE_IRQ_OFFSET);
    /* Master and slave PIC have been remapped such that their offsets are out of
     * exception lines and have been set to numbers documented in apic.h */
    vga_print("Disabled legacy PIC\n");
    vga_print("[");vga_print_color("APIC",VGA_COLOR_LIGHT_GREEN);vga_print("] ");
    vga_print("Configured APIC\n");
    return 0;
}


