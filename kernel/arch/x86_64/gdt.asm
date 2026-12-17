[bits 64]

; void __attribute__((cdecl)) x86_64_gdt_load(gdt_descriptor* descriptor, u16 code_seg, u16 data_seg);
global x86_64_gdt_load
x86_64_gdt_load:
    lgdt [rdi]

    ; Push 64-bit code segment selector and return address for 64-bit far return
    movzx rax, si
    push rax
    lea rax, [rel .reload_cs]
    push rax
    retfq

.reload_cs:
    ; Reload data segment registers with data_seg
    mov ax, dx
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    ret