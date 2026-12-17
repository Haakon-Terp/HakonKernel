[bits 64]

global x86_64_inb
global x86_64_outb
global x86_64_inw
global x86_64_outw
global x86_64_io_wait
global x86_64_panic

section .text

; u8 x86_64_inb(u16 port)
x86_64_inb:
    mov dx, di
    in al, dx
    movzx eax, al
    ret

; void x86_64_outb(u16 port, u8 val) 
x86_64_outb:
    mov dx, di
    mov al, sil
    out dx, al
    ret

; u16 x86_64_inw(u16 port)
x86_64_inw:
    mov dx, di
    in ax, dx
    movzx eax, ax
    ret

; void x86_64_outw(u16 port, u16 val)
x86_64_outw:
    mov dx, di
    mov ax, si
    out dx, ax
    ret

; void x86_64_io_wait(void)
x86_64_io_wait:
    xor al, al
    out 0x80, al
    ret

; void x86_64_panic(void)
x86_64_panic:
    cli
    hlt
    jmp x86_64_panic