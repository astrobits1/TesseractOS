/* Stores all IRQ routines for faults, exceptions and interrupts */

#include <kernel64/state.h>
#include <kernel64/cpu/isr.h>
#include <common/isr_const.h>
#include <kernel64/logging.h>

/* Default exception handlers that just panic */

__attribute__((noreturn))
void exception_handler_panic_no_err(uint64_t n, struct interrupt_frame* frame) {
    if (n > 21) {n = 22;}

    klog_color_set_fg(LOG_C_WHITE);
    klog_color_set_bg(LOG_C_LRED);

    kprintf("[%d] %s\n", n, exception_string[n]);
    kprintf("RIP: %08x, CS: %04x, RFLAGS: %x\n", frame->rip, frame->cs, frame->rflags);
    
    kernel_panic();
}

__attribute__((noreturn))
void exception_handler_panic_err(uint64_t n, uint64_t err, struct interrupt_frame* frame) {
    klog_color_set_fg(LOG_C_WHITE);
    klog_color_set_bg(LOG_C_LRED);

    kprintf("ERROR: %x\n", err);
    exception_handler_panic_no_err(n, frame);
}

/* Handler for a general external IRQ */

void interrupt_handler(uint64_t n, struct interrupt_frame* frame) {
    kprintfc(LOG_C_YELLOW, "Interrupt handler triggered, interrupt requested: 0x%x\n", n);
}
