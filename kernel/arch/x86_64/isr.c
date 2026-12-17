#include "isr.h"

#include "stdio.h"
#include "util/types.h"
#include "idt.h"
#include "gdt.h"
#include "ports.h"

isr_handler g_isr_handlers[256];

static const char* const g_exceptions[] = {
    "Divide by zero error",
    "Debug",
    "Non-maskable Interrupt",
    "Breakpoint",
    "Overflow",
    "Bound Range Exceeded",
    "Invalid Opcode",
    "Device Not Available",
    "Double Fault",
    "Coprocessor Segment Overrun",
    "Invalid TSS",
    "Segment Not Present",
    "Stack-Segment Fault",
    "General Protection Fault",
    "Page Fault",
    "",
    "x87 Floating-Point Exception",
    "Alignment Check",
    "Machine Check",
    "SIMD Floating-Point Exception",
    "Virtualization Exception",
    "Control Protection Exception ",
    "",
    "",
    "",
    "",
    "",
    "",
    "Hypervisor Injection Exception",
    "VMM Communication Exception",
    "Security Exception",
    ""
};

void x86_64_isr_initialize_gates(void);

void x86_64_isr_initialize(void) {
    x86_64_isr_initialize_gates();
    for (int i = 0; i < 256; i++) {
        x86_64_idt_enable_gate(i);
    }
}

void x86_64_isr_handler(registers* regs) {
    if (g_isr_handlers[regs->interrupt] != NULL) g_isr_handlers[regs->interrupt](regs);
    else if (regs->interrupt >= 32) printf("Unhandled interrupt %d!\n", regs->interrupt);
    else {
        log_err("unhandled exception %d %s\n", (u32)regs->interrupt, g_exceptions[regs->interrupt]);
        printf("           rax=%X     rbx=%x     rcx=%x     rdx=%x\n",
               (u32)regs->rax, (u32)regs->rbx, (u32)regs->rcx, (u32)regs->rdx);
        printf("           rsi=%x     rdi=%x     rbp=%x     rsp=%x\n",
               (u32)regs->rsi, (u32)regs->rdi, (u32)regs->rbp, (u32)regs->rsp);
        printf("           r8=%x      r9=%x      r10=%x     r11=%x\n",
               (u32)regs->r8, (u32)regs->r9, (u32)regs->r10, (u32)regs->r11);
        printf("           r12=%x     r13=%x     r14=%x     r15=%x\n",
               (u32)regs->r12, (u32)regs->r13, (u32)regs->r14, (u32)regs->r15);
        printf("           rip=%x     cs=%x      rflags=%x  ss=%x\n",
               (u32)regs->rip, (u32)regs->cs, (u32)regs->rflags, (u32)regs->ss);
        printf("           int:%x     err=%x\n", regs->interrupt, regs->error);
        printf("KERNEL PANIC!\n");
        x86_64_panic();
    }
}