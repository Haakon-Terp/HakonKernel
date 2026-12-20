#pragma once

#ifndef KERNEL_MM_HEAP_H
#define KERNEL_MM_HEAP_H

#include "util/types.h"

void heap_init(u64 pml4_phys, u64 virt_start, u64 initial_bytes, u64 max_bytes);

void *kmalloc(usize size);
void *kcalloc(usize count, usize size);
void *krealloc(void *ptr, usize new_size);
void kfree(void *ptr);

u64 heap_used_bytes(void);
u64 heap_free_bytes(void);

#endif