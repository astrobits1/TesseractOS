.section .text
.code64

/* Check if CPUID exists based on testing bit 21 (ID bit) in RFLAGS */
/* bool cpuid_exists() */
.global cpuid_exists
.type cpuid_exists, @function
cpuid_exists:
    pushfq

    /* Push RFLAGS */
    pushfq
    /* Try to flip bit 21 */
    xorq $0x00200000, (%rsp)
    /* Reload RFLAGS with possibly flipped bit */
    popfq

    /* Load modified RFLAGS to rax */
    pushfq
    pop %rax
    xorq (%rsp), %rax
    andq $0x00200000, %rax
    /* If RFLAGS could be modified, rax = non zero, else its zero
       rax is also our return value, so keep it as is */
    test %rax, %rax
    setnz %al
    movzx %al, %rax

    /* Final outcome: rax = 0 -> no CPUID present, rax = 1 -> CPUID present */
    popfq
    ret

/* uint32_t cpuid(uint32_t eax, uint32_t* ebx, uint32_t* ecx, uint32_t* edx) 
    - eax is returned in return value*/
.global cpuid
.type cpuid, @function
cpuid:
    push %rbx
    push %rcx
    push %rdx
    push %rsi

    /* Store 2 of the pointer arguments we got */
    push %rdx
    push %rcx

    mov %rdi, %rax
    cpuid
    
    /* Move CPUID return values to addresses specified by pointer args */
    /* store ebx in arg 2 */
    movl %ebx, (%rsi)
    movl %ecx, %esi

    /* store edx in arg 4 */
    pop %rcx
    movl %edx, (%rcx)

    /* store ecx in arg 3 */
    pop %rdx
    movl %esi, (%rdx)

    pop %rsi
    pop %rdx
    pop %rcx
    pop %rbx
    ret
