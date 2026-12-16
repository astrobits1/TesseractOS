#ifndef KERNEL64_APIC_H
#define KERNEL64_APIC_H
#include <stdint.h>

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

int apic_initialize(void* madt);

#endif
