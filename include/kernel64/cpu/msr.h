#ifndef KERNEL64_MSR_H
#define KERNEL64_MSR_H
#include <stdint.h>
#include <stdbool.h>
#include <kernel64/cpu/cpuid.h>

static inline bool msr_exists() {
    uint32_t ebx, ecx, edx;
    cpuid(1, &ebx, &ecx, &edx);

    return (edx & CPUID_FEAT_EDX_MSR) != 0;
}

uint64_t msr_read(uint32_t msr_index); 
void msr_write(uint32_t msr_index, uint64_t value);

#endif
