#include "mm/vmm.h"
#include "mm/pmm.h"
#include "util/binary.h"

#define ADDR_MASK 0x000FFFFFFFFFF000ULL
#define PTE_PS    (1ULL << 7)

static u64 g_hhdm = 0;
static u64 g_kernel_pml4 = 0;

static inline u64 align_down_page(u64 addr) {
    return addr & ~(VMM_PAGE_SIZE - 1ULL);
}

static inline u64 align_up_page(u64 addr) {
    return (addr + VMM_PAGE_SIZE - 1ULL) & ~(VMM_PAGE_SIZE - 1ULL);
}

static inline u64 *phys_to_table(u64 phys) {
    return (u64 *)(uintptr_t)(phys + g_hhdm);
}

static inline void flush_page(u64 virt) {
    __asm__ volatile("invlpg (%0)" : : "r"(virt) : "memory");
}

static u64 read_cr3_phys(void) {
    u64 cr3 = 0;
    __asm__ volatile("mov %%cr3, %0" : "=r"(cr3));
    return cr3 & ADDR_MASK;
}

static void zero_frame(u64 phys) {
    u64 *tbl = phys_to_table(phys);
    for (usize i = 0; i < 512; i++) {
        tbl[i] = 0;
    }
}

static u64 *step_table(u64 *table, usize idx, u64 parent_flags, bool create) {
    u64 entry = table[idx];
    if (entry & VMM_PRESENT) {
        return phys_to_table(entry & ADDR_MASK);
    }
    if (!create) return NULL;

    u64 frame = pmm_alloc_frame();
    if (frame == 0) return NULL;
    zero_frame(frame);

    u64 flags = VMM_PRESENT | VMM_WRITABLE;
    if (parent_flags & VMM_USER) FLAG_SET(flags, VMM_USER);

    table[idx] = (frame & ADDR_MASK) | flags;
    return phys_to_table(frame);
}

void vmm_init(u64 hhdm_offset) {
    g_hhdm = hhdm_offset;
    g_kernel_pml4 = read_cr3_phys();
}

u64 vmm_get_kernel_pml4(void) {
    return g_kernel_pml4;
}

void vmm_switch_pml4(u64 pml4_phys) {
    if (pml4_phys == 0) return;
    u64 val = pml4_phys & ADDR_MASK;
    __asm__ volatile("mov %0, %%cr3" : : "r"(val) : "memory");
}

void *vmm_phys_to_virt(u64 phys) {
    return (void *)(uintptr_t)(phys + g_hhdm);
}

bool vmm_map_page(u64 pml4_phys, u64 virt, u64 phys, u64 flags) {
    if (pml4_phys == 0) return false;

    usize pml4_i = (virt >> 39) & 0x1FFULL;
    usize pdpt_i = (virt >> 30) & 0x1FFULL;
    usize pd_i   = (virt >> 21) & 0x1FFULL;
    usize pt_i   = (virt >> 12) & 0x1FFULL;

    u64 *pml4 = phys_to_table(pml4_phys);
    u64 *pdpt = step_table(pml4, pml4_i, flags, true);
    if (!pdpt) return false;

    u64 *pd = step_table(pdpt, pdpt_i, flags, true);
    if (!pd) return false;
    if (pd[pd_i] & PTE_PS) return false;

    u64 *pt = step_table(pd, pd_i, flags, true);
    if (!pt) return false;

    pt[pt_i] = (phys & ADDR_MASK) | (flags & ~ADDR_MASK) | VMM_PRESENT;
    flush_page(virt);
    return true;
}

void vmm_unmap_page(u64 pml4_phys, u64 virt) {
    if (pml4_phys == 0) return;

    usize pml4_i = (virt >> 39) & 0x1FFULL;
    usize pdpt_i = (virt >> 30) & 0x1FFULL;
    usize pd_i   = (virt >> 21) & 0x1FFULL;
    usize pt_i   = (virt >> 12) & 0x1FFULL;

    u64 *pml4 = phys_to_table(pml4_phys);
    u64 *pdpt = step_table(pml4, pml4_i, 0, false);
    if (!pdpt) return;

    u64 *pd = step_table(pdpt, pdpt_i, 0, false);
    if (!pd || (pd[pd_i] & PTE_PS)) return;

    u64 *pt = step_table(pd, pd_i, 0, false);
    if (!pt) return;

    pt[pt_i] = 0;
    flush_page(virt);
}

u64 vmm_virt_to_phys(u64 pml4_phys, u64 virt) {
    if (pml4_phys == 0) return 0;

    usize pml4_i = (virt >> 39) & 0x1FFULL;
    usize pdpt_i = (virt >> 30) & 0x1FFULL;
    usize pd_i   = (virt >> 21) & 0x1FFULL;
    usize pt_i   = (virt >> 12) & 0x1FFULL;

    u64 *pml4 = phys_to_table(pml4_phys);
    if (!(pml4[pml4_i] & VMM_PRESENT)) return 0;

    u64 *pdpt = phys_to_table(pml4[pml4_i] & ADDR_MASK);
    if (!(pdpt[pdpt_i] & VMM_PRESENT)) return 0;

    u64 *pd = phys_to_table(pdpt[pdpt_i] & ADDR_MASK);
    if (!(pd[pd_i] & VMM_PRESENT)) return 0;
    if (pd[pd_i] & PTE_PS) {
        return (pd[pd_i] & 0x000FFFFFC00000ULL) + (virt & 0x1FFFFFULL);
    }

    u64 *pt = phys_to_table(pd[pd_i] & ADDR_MASK);
    if (!(pt[pt_i] & VMM_PRESENT)) return 0;

    return (pt[pt_i] & ADDR_MASK) + (virt & 0xFFFULL);
}

bool vmm_map_range(u64 pml4_phys, u64 virt_start, u64 phys_start, u64 size, u64 flags) {
    if (pml4_phys == 0 || size == 0) return false;

    u64 v_aligned = align_down_page(virt_start);
    u64 p_aligned = align_down_page(phys_start);
    u64 end_addr = align_up_page(virt_start + size);

    for (u64 offset = 0; offset < (end_addr - v_aligned); offset += VMM_PAGE_SIZE) {
        if (!vmm_map_page(pml4_phys, v_aligned + offset, p_aligned + offset, flags)) {
            vmm_unmap_range(pml4_phys, v_aligned, offset + VMM_PAGE_SIZE);
            return false;
        }
    }

    return true;
}

void vmm_unmap_range(u64 pml4_phys, u64 virt_start, u64 size) {
    if (pml4_phys == 0 || size == 0) return;

    u64 v_aligned = align_down_page(virt_start);
    u64 end_addr = align_up_page(virt_start + size);

    for (u64 addr = v_aligned; addr < end_addr; addr += VMM_PAGE_SIZE) {
        vmm_unmap_page(pml4_phys, addr);
    }
}