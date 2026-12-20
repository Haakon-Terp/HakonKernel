#include "hal/pic.h"
#include "arch/x86_64/ports.h"
#include "util/binary.h"

#define PIC1_CMD  0x20U
#define PIC1_DATA 0x21U
#define PIC2_CMD  0xA0U
#define PIC2_DATA 0xA1U

#define ICW1_ICW4      0x01U
#define ICW1_INIT      0x10U
#define ICW4_8086      0x01U
#define PIC_EOI        0x20U
#define PIC_MASK_ALL   0xFFU

void pic_remap(u8 master_offset, u8 slave_offset) {
    u8 saved_mask1 = x86_64_inb(PIC1_DATA);
    u8 saved_mask2 = x86_64_inb(PIC2_DATA);

    /* Start initialization sequence in cascade mode */
    x86_64_outb(PIC1_CMD, (u8)(ICW1_INIT | ICW1_ICW4));
    x86_64_io_wait();
    x86_64_outb(PIC2_CMD, (u8)(ICW1_INIT | ICW1_ICW4));
    x86_64_io_wait();

    /* ICW2: set vector offsets (0x20 and 0x28) */
    x86_64_outb(PIC1_DATA, master_offset);
    x86_64_io_wait();
    x86_64_outb(PIC2_DATA, slave_offset);
    x86_64_io_wait();

    /* ICW3: tell master there is a slave at IRQ2 (bit 2 = 0x04), and slave ID = 2 */
    x86_64_outb(PIC1_DATA, 0x04U);
    x86_64_io_wait();
    x86_64_outb(PIC2_DATA, 0x02U);
    x86_64_io_wait();

    /* ICW4: 8086 mode */
    x86_64_outb(PIC1_DATA, ICW4_8086);
    x86_64_io_wait();
    x86_64_outb(PIC2_DATA, ICW4_8086);
    x86_64_io_wait();

    /* Restore masks (or keep masked until handlers are registered) */
    (void)saved_mask1;
    (void)saved_mask2;
    x86_64_outb(PIC1_DATA, PIC_MASK_ALL);
    x86_64_outb(PIC2_DATA, PIC_MASK_ALL);
}

void pic_set_mask(u8 irq) {
    u16 port;
    u8 line;

    if (irq < 8U) {
        port = PIC1_DATA;
        line = irq;
    } else {
        port = PIC2_DATA;
        line = (u8)(irq - 8U);
    }

    u8 mask = x86_64_inb(port);
    FLAG_SET(mask, (u8)(1U << line));
    x86_64_outb(port, mask);
}

void pic_clear_mask(u8 irq) {
    u16 port;
    u8 line;

    if (irq < 8U) {
        port = PIC1_DATA;
        line = irq;
    } else {
        port = PIC2_DATA;
        line = (u8)(irq - 8U);
    }

    u8 mask = x86_64_inb(port);
    FLAG_UNSET(mask, (u8)(1U << line));
    x86_64_outb(port, mask);
}

void pic_disable(void) {
    x86_64_outb(PIC1_DATA, PIC_MASK_ALL);
    x86_64_outb(PIC2_DATA, PIC_MASK_ALL);
}

void pic_send_eoi(u8 irq) {
    if (irq >= 8U) {
        x86_64_outb(PIC2_CMD, PIC_EOI);
    }
    x86_64_outb(PIC1_CMD, PIC_EOI);
}