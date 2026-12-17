#pragma once

#include "util/types.h"

u8 x86_64_inb(u16 port);
void x86_64_outb(u16 port, u8 val);
u16 x86_64_inw(u16 port);
void x86_64_outw(u16 port, u16 val);
void x86_64_io_wait(void);

__attribute__((noreturn)) void x86_64_panic(void);