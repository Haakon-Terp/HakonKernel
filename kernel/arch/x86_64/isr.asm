[bits 64]

extern x86_64_isr_handler

%macro ISR_NOERRORCODE 1
global x86_64_isr%1
x86_64_isr%1:
    push qword 0
    push qword %1
    jmp isr_common
%endmacro

%macro ISR_ERRORCODE 1
global x86_64_isr%1
x86_64_isr%1:
    push qword %1
    jmp isr_common
%endmacro

%include "isrs_gen.inc"

isr_common:
    push r15
    push r14
    push r13
    push r12
    push r11
    push r10
    push r9
    push r8
    push rbp
    push rdi
    push rsi
    push rdx
    push rcx
    push rbx
    push rax

    mov rdi, rsp        ; first arg (registers *regs) in System V x86_64 ABI
    mov rbp, rsp        ; save unaligned frame pointer across alignment adjustment
    and rsp, -16        ; ensure 16-byte stack alignment before call
    call x86_64_isr_handler
    mov rsp, rbp        ; restore exact stack frame pointer

    pop rax
    pop rbx
    pop rcx
    pop rdx
    pop rsi
    pop rdi
    pop rbp
    pop r8
    pop r9
    pop r10
    pop r11
    pop r12
    pop r13
    pop r14
    pop r15

    add rsp, 16         ; pop interrupt number and error code (two 8-byte qwords)
    iretq