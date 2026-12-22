#include <kernel64/state.h>
#include <kernel64/logging.h>

__attribute__((noreturn))
void lock() {
l:
    asm volatile("cli; hlt");
    goto l;
}

__attribute__((noreturn))
void kernel_panic() {
    klog_indent_reset();
    klog_color_set_fg(LOG_C_WHITE);
    klog_color_set_bg(LOG_C_LRED);
    kprintf("Kernel Panic!\nHalting\n");

    lock();
}
