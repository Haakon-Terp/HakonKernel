[bits 64]

; void x86_64_idt_load(idt_descriptor* descriptor);
global x86_64_idt_load
x86_64_idt_load:
    lidt [rdi]
    ret