#pragma once

#ifndef KERNEL_MM_VMM_H
#define KERNEL_MM_VMM_H

#include "util/types.h"

#define VMM_PAGE_SIZE 4096ULL

#define VMM_PRESENT   (1ULL << 0)
#define VMM_WRITABLE  (1ULL << 1)
#define VMM_USER      (1ULL << 2)
#define VMM_NO_EXEC   (1ULL << 63)

void vmm_init(u64 hhdm_offset);
u64 vmm_get_kernel_pml4(void);
void vmm_switch_pml4(u64 pml4_phys);

void *vmm_phys_to_virt(u64 phys);

bool vmm_map_page(u64 pml4_phys, u64 virt, u64 phys, u64 flags);
void vmm_unmap_page(u64 pml4_phys, u64 virt);
u64 vmm_virt_to_phys(u64 pml4_phys, u64 virt);

bool vmm_map_range(u64 pml4_phys, u64 virt_start, u64 phys_start, u64 size, u64 flags);
void vmm_unmap_range(u64 pml4_phys, u64 virt_start, u64 size);

#endif