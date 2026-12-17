#include "hal.h"

#include "stdio.h"
#include "arch/x86_64/gdt.h"
#include "arch/x86_64/idt.h"
#include "arch/x86_64/isr.h"


void hal_initialize() {
    x86_64_gdt_initialize(); log_info("(HAL)    GDT Initialized\n");
    x86_64_idt_initialize(); log_info("(HAL)    IDT Initialized\n");
    x86_64_isr_initialize(); log_info("(HAL)    ISR Initialized\n");
}