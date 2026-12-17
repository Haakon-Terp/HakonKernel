#pragma once

#ifndef KERNEL_MM_PMM_H
#define KERNEL_MM_PMM_H

#include "util/types.h"

struct limine_memmap_response;
struct limine_hhdm_response;

#define PMM_PAGE_SIZE 4096ULL

typedef enum {
    PMM_MEM_USABLE = 1,
    PMM_MEM_RESERVED,
    PMM_MEM_ACPI_RECLAIMABLE,
    PMM_MEM_ACPI_NVS,
    PMM_MEM_BAD_MEMORY,
    PMM_MEM_BOOTLOADER_RECLAIMABLE,
    PMM_MEM_KERNEL_AND_MODULES,
    PMM_MEM_FRAMEBUFFER
} pmm_mem_type_t;

typedef struct {
    u64 base;
    u64 length;
    pmm_mem_type_t type;
} pmm_mmap_entry_t;

void pmm_init(const pmm_mmap_entry_t *entries, usize entry_count, u64 hhdm_offset);
void pmm_init_limine(const struct limine_memmap_response *mmap, const struct limine_hhdm_response *hhdm_resp);

void pmm_mark_used_range(u64 base, u64 length);
void pmm_mark_free_range(u64 base, u64 length);

u64 pmm_alloc_frame(void);
void pmm_free_frame(u64 phys_addr);

u64 pmm_alloc_pages(usize count);
void pmm_free_pages(u64 phys_addr, usize count);

u64 pmm_total_frames(void);
u64 pmm_free_frames(void);

#endif