ENTRY(_entry)

SECTIONS {
    /* Bootstrapper must load kernel to -2GB virtual address */
    . = 0xFFFFFFFF80000000;
    _KERNEL_BEGIN = .;

    /* code */
    .text ALIGN(4K) : {
        *(.text)
        *(.text*)   /* For function wise split sections -ffunction-sections*/        
    }

    /* Read only data */
    .rodata ALIGN(4K) : {
        *(.rodata)
        *(.rodata*)
    }

    /* Read/Write initialised data */
    .data ALIGN(4K) : {
        *(.data)
        *(.data*)   /* For data wise split sections -fdata-sections */
    }

    /* Uninitialised memory 
     * COMMON = C global uninitialised data
     * .bss   = Stack allocated by boot.s */
    .bss ALIGN(4K) : {
        *(COMMON)
        *(.bss)
        *(.bss*)
    }

    _KERNEL_END = .;
}
