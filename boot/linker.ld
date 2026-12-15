OUTPUT_FORMAT(elf64-x86-64)
ENTRY(kmain)

PHDRS
{
    text     PT_LOAD FLAGS(5); /* R + X */
    rodata   PT_LOAD FLAGS(4); /* R */
    data     PT_LOAD FLAGS(6); /* R + W */
    requests PT_LOAD FLAGS(4); /* R */
}

SECTIONS
{
    . = 0xffffffff80000000;

    .text : {
        *(.text .text.*)
    } :text

    . = ALIGN(CONSTANT(MAXPAGESIZE));

    .rodata : {
        *(.rodata .rodata.*)
    } :rodata

    . = ALIGN(CONSTANT(MAXPAGESIZE));

    .data : {
        *(.data .data.*)
    } :data

    .bss (NOLOAD) : {
        *(.bss .bss.*)
        *(COMMON)
    } :data

    /* Limine request markers must bracket all .limine_requests entries */
    . = ALIGN(CONSTANT(MAXPAGESIZE));

    .limine_requests : {
        KEEP(*(.limine_requests_start))
        KEEP(*(.limine_requests))
        KEEP(*(.limine_requests_end))
    } :requests

    /DISCARD/ : {
        *(.eh_frame*)
        *(.note .note.*)
    }
}