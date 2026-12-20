#pragma once

#ifndef KERNEL_HAL_PIC_H
#define KERNEL_HAL_PIC_H

#include "util/types.h"

#define PIC1_VECTOR_OFFSET 0x20U
#define PIC2_VECTOR_OFFSET 0x28U

void pic_remap(u8 master_offset, u8 slave_offset);
void pic_set_mask(u8 irq);
void pic_clear_mask(u8 irq);
void pic_disable(void);
void pic_send_eoi(u8 irq);

#endif