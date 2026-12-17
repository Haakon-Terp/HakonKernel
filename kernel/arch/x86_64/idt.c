#include "idt.h"
#include "util/types.h"
#include "util/binary.h"

typedef struct {
    u16 offset_low;        // handler address bits 0..15
    u16 segment_selector;  // code segment selector (e.g. 0x08)
    u8  ist;               // IST bits 0..2, rest 0
    u8  flags;             // gate type, DPL, present bit
    u16 offset_mid;        // handler address bits 16..31
    u32 offset_high;       // handler address bits 32..63
    u32 zero;              // reserved, must be 0
} __attribute__((packed)) idt_entry;

typedef struct {
    u16 limit;
    idt_entry* ptr;
} __attribute__((packed)) idt_descriptor;



idt_entry g_idt[256];
idt_descriptor g_idt_descriptor = { sizeof(g_idt) - 1, g_idt };

void x86_64_idt_load(idt_descriptor* descriptor);

void x86_64_idt_set_gate(int interrupt, void* base, u16 seg_descriptor, u8 flags) {
    u64 addr = (u64)(uintptr_t)base;
    g_idt[interrupt].offset_low       = (u16)(addr & 0xFFFFULL);
    g_idt[interrupt].segment_selector = seg_descriptor;
    g_idt[interrupt].ist              = 0;
    g_idt[interrupt].flags            = flags;
    g_idt[interrupt].offset_mid       = (u16)((addr >> 16) & 0xFFFFULL);
    g_idt[interrupt].offset_high      = (u32)((addr >> 32) & 0xFFFFFFFFULL);
    g_idt[interrupt].zero             = 0;
}

void x86_64_idt_enable_gate(int interrupt) { FLAG_SET(g_idt[interrupt].flags, IDT_FLAG_PRESENT); }
void x86_64_idt_disable_gate(int interrupt) { FLAG_UNSET(g_idt[interrupt].flags, IDT_FLAG_PRESENT); }
void x86_64_idt_initialize() { x86_64_idt_load(&g_idt_descriptor); }