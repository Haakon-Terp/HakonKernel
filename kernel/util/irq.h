#pragma once

#ifndef KERNEL_UTIL_IRQ_H
#define KERNEL_UTIL_IRQ_H

#include "util/types.h"

/* Disables IRQs and returns whether they were enabled before */
static inline bool irq_save(void) {
    u64 rflags = 0ULL;
    __asm__ volatile("pushfq; pop %0; cli" : "=r"(rflags) : : "memory");
    return (rflags & (1ULL << 9)) != 0ULL;
}

/* Puts IF back exactly as irq_save() found it */
static inline void irq_restore(bool was_enabled) {
    if (was_enabled) {
        __asm__ volatile("sti" : : : "memory");
    } else {
        __asm__ volatile("cli" : : : "memory");
    }
}

#endif
