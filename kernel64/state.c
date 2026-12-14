#include <kernel64/state.h>
#include <common/drivers/vga/vga.h>

__attribute__((noreturn))
void lock() {
l:
    asm volatile("cli; hlt");
    goto l;
}

__attribute__((noreturn))
void kernel_panic() {
    vga_setcolor(VGA_COLOR_WHITE, VGA_COLOR_RED);
    vga_print("Kernel Panic!\nHalting\n");

    lock();
}
