#pragma once

#include "util/types.h"

typedef struct {
    u64 rax, rbx, rcx, rdx, rsi, rdi, rbp;
    u64 r8, r9, r10, r11, r12, r13, r14, r15;
    u64 interrupt, error;
    u64 rip, cs, rflags, rsp, ss;
} __attribute__((packed)) registers;

typedef void (*isr_handler)(registers* regs);

void x86_64_isr_initialize(void);
void x86_64_isr_register_handler(int interrupt);