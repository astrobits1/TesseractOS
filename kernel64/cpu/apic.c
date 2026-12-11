/* x2apic controller configuration and handling */

#include <kernel64/cpu/msr.h>
#include <kernel64/cpu/cpuid.h>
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

/* Local APIC Base Address 
 *
 * This base address can be found either through the MSR (APIC_BASE_MSR) which is available 
 * for CPU family > 5, or in general, through the Multiple APIC Descriptor Table (MADT) in ACPI. 
 * The latter is more useful for multi core and when we are dealing with the existence of multiple
 * LAPICS. For now, we go with a single core and assume existence of the MSR and get
 * base address through it */

int apic_initialize() {
    /* We only support x2APIC, so if it cannot be hosted
     * we throw an error */
    if (!x2apic_exists()) {
        vga_print_color("x2APIC functionality does not exist\n", VGA_COLOR_BROWN);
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
    vga_print("Disabling legacy PIC\n");
    return 0;
}


