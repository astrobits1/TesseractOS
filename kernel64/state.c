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
    kerror("Kernel Panic!\nHalting\n");

    lock();
}
