#ifndef KERNEL64_STATE_H
#define KERNEL64_STATE_H

#include <stddef.h>
#include <stdint.h>
/* Lower limit for prefix based on x86_64 bit extension limitations
 * is 0xFFFF800000000000 */

/* For essential interfacing, APIC, framebuffer, etc */
#define STATE_V_ESS_INTERFACE_BASE          0xFFFFC00000000000
#define STATE_V_ESS_INTERFACE_APIC          0xFFFFCA0000000000
#define STATE_V_ESS_INTERFACE_APIC_END      0xFFFFCAFFFFFFFFFF
#define STATE_V_ESS_INTERFACE_END           0xFFFFCFFFFFFFFFFF
/* For system data mapping, ACPI tables, EFI Tables, etc */
#define STATE_V_SYS_DATA_BASE               0xFFFFD00000000000
#define STATE_V_SYS_DATA_ACPI               0xFFFFDA0000000000
#define STATE_V_SYS_DATA_ACPI_END           0xFFFFDAFFFFFFFFFF
#define STATE_V_SYS_DATA_END                0xFFFFDFFFFFFFFFFF
/* PMM owned space, for virtual map of RAM and metadata */
#define STATE_V_PMM_BASE                    0xFFFFE00000000000
#define STATE_V_PMM_END                     0xFFFFEFFFFFFFFFFF
/* Kernel's personal home is 0xFFFFF00000000000 - 0xFFFFFFFFFFFFFFFF */


/* Max physical address PMM can index or utilize, which directly
 * is a consequence of our virtual map base above, in order for a 1:1 
 * physical to virtual map */
#define STATE_PMM_MAX_P_ADDR        0x00000FFFFFFFFFFF

extern char _KERNEL_BEGIN[];
extern char _KERNEL_END[];

__attribute__((noreturn))
void lock();

__attribute__((noreturn))
void kernel_panic();

#endif
