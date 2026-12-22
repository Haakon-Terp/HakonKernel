#include "hal/pit.h"
#include "arch/x86_64/isr.h"
#include "arch/x86_64/ports.h"
#include "task/sched.h"
#include "util/binary.h"

extern isr_handler g_isr_handlers[256];

#define PIT_FREQ_BASE 1193182U
#define PIT_CH0_DATA  0x40U
#define PIT_CMD_PORT  0x43U
#define PIT_CMD_RATE  0x36U /* Channel 0, lobyte/hibyte, rate generator, binary */

#define PIC1_CMD      0x20U
#define PIC1_DATA     0x21U
#define PIC2_CMD      0xA0U
#define PIC2_DATA     0xA1U
#define PIC_EOI       0x20U

#define IRQ0_VECTOR   32U

static volatile u64 g_pit_ticks = 0ULL;
static volatile bool g_resched_pending = false;
static u32 g_tick_quantum = 1U;
static u32 g_quantum_counter = 0U;
static u32 g_pit_hz = 100U;

static void pic_send_eoi_irq0(void) {
    x86_64_outb(PIC1_CMD, PIC_EOI);
}

static void pit_irq0_handler(registers *regs) {
    (void)regs;

    /* Interrupts must stay off from here on, we may switch threads below */
    __asm__ volatile("cli" : : : "memory");

    g_pit_ticks++;
    g_quantum_counter++;

    /* EOI first: after a switch this handler may not run to its end for a long time */
    pic_send_eoi_irq0();

    task_wake_sleepers(g_pit_ticks);

    if (g_quantum_counter >= g_tick_quantum) {
        g_quantum_counter = 0U;
        g_resched_pending = true;
        sched_preempt();
    }
}

void pit_init(u32 freq_hz) {
    if (freq_hz == 0U) freq_hz = 100U;
    g_pit_hz = freq_hz;

    u32 divisor = PIT_FREQ_BASE / freq_hz;
    if (divisor == 0U) divisor = 1U;
    if (divisor > 0xFFFFU) divisor = 0xFFFFU;

    g_pit_ticks = 0ULL;
    g_resched_pending = false;
    g_quantum_counter = 0U;

    x86_64_outb(PIT_CMD_PORT, PIT_CMD_RATE);
    x86_64_outb(PIT_CH0_DATA, (u8)(divisor & 0xFFU));
    x86_64_outb(PIT_CH0_DATA, (u8)((divisor >> 8) & 0xFFU));

    /* Unmask IRQ 0 (bit 0) on master PIC */
    u8 mask = x86_64_inb(PIC1_DATA);
    FLAG_UNSET(mask, (u8)(1U << 0));
    x86_64_outb(PIC1_DATA, mask);

    g_isr_handlers[IRQ0_VECTOR] = pit_irq0_handler;
}

u32 pit_hz(void) {
    return g_pit_hz;
}

u64 pit_ticks(void) {
    return g_pit_ticks;
}

bool pit_consume_resched(void) {
    if (!g_resched_pending) return false;
    g_resched_pending = false;
    return true;
}