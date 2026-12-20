#include "hal.h"

#include "stdio.h"
#include "arch/x86_64/gdt.h"
#include "arch/x86_64/idt.h"
#include "arch/x86_64/isr.h"
#include "hal/pic.h"

void hal_initialize(void) {
    x86_64_gdt_initialize(); log_info("    GDT Initialized\n");
    x86_64_idt_initialize(); log_info("    IDT Initialized\n");
    x86_64_isr_initialize(); log_info("    ISR Initialized\n");
    pic_remap(PIC1_VECTOR_OFFSET, PIC2_VECTOR_OFFSET); log_info("    PIC Remapped\n");
}