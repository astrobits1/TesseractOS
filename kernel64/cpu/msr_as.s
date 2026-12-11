.section .text
.code64

/* uint64_t msr_read(uint32_t msr_index) */
.global msr_read
.type msr_read, @function
msr_read:
    push %rcx
    push %rdx

    /* MSR index in rcx */
    mov %rdi, %rcx
    rdmsr

    shl $32, %rdx
    or %rdx, %rax

    /* Return value: 64 bit in RAX */
    pop %rdx
    pop %rcx
    ret

/* void msr_write(uint32_t msr_index, uint64_t value) */
.global msr_write
.type msr_write, @function
msr_write:
    push %rax
    push %rcx
    push %rdx

    /* MSR index in rcx */
    mov %rdi, %rcx

    /* Value loaded in rax and rdx */
    mov %rsi, %rax
    shr $32, %rsi
    mov %rsi, %rdx

    wrmsr

    pop %rdx
    pop %rcx
    pop %rax
    ret
