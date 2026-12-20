[bits 64]

global x86_64_context_switch

section .text

; void x86_64_context_switch(u64 *old_rsp, u64 new_rsp)
x86_64_context_switch:
    push rbx
    push rbp
    push r12
    push r13
    push r14
    push r15

    mov [rdi], rsp
    mov rsp, rsi

    pop r15
    pop r14
    pop r13
    pop r12
    pop rbp
    pop rbx

    ret