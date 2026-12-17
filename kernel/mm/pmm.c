#include <limine.h>
#include "mm/pmm.h"
#include "util/binary.h"

static u8 *g_bitmap = NULL;
static u64 g_max_frames = 0;
static u64 g_total_frames = 0;
static u64 g_free_frames = 0;
static u64 g_hhdm = 0;
static u64 g_last_frame = 1;

static inline u64 align_up(u64 val, u64 align) {
    return (val + align - 1ULL) & ~(align - 1ULL);
}

static inline u64 align_down(u64 val, u64 align) {
    return val & ~(align - 1ULL);
}

static inline void bit_set(u64 frame) {
    FLAG_SET(g_bitmap[frame / 8], (u8)(1U << (frame % 8)));
}

static inline void bit_clear(u64 frame) {
    FLAG_UNSET(g_bitmap[frame / 8], (u8)(1U << (frame % 8)));
}

static inline bool bit_test(u64 frame) {
    return (g_bitmap[frame / 8] & (u8)(1U << (frame % 8))) != 0;
}

static inline void *phys_to_virt(u64 phys) {
    return (void *)(uintptr_t)(phys + g_hhdm);
}

void pmm_mark_used_range(u64 base, u64 length) {
    if (length == 0 || g_bitmap == NULL) return;

    u64 start = align_down(base, PMM_PAGE_SIZE) / PMM_PAGE_SIZE;
    u64 end = align_up(base + length, PMM_PAGE_SIZE) / PMM_PAGE_SIZE;
    if (end > g_max_frames) end = g_max_frames;

    for (u64 f = start; f < end; f++) {
        if (!bit_test(f)) {
            bit_set(f);
            if (g_free_frames > 0) g_free_frames--;
        }
    }
}

void pmm_mark_free_range(u64 base, u64 length) {
    if (length == 0 || g_bitmap == NULL) return;

    u64 start = align_up(base, PMM_PAGE_SIZE) / PMM_PAGE_SIZE;
    u64 end = align_down(base + length, PMM_PAGE_SIZE) / PMM_PAGE_SIZE;
    if (end > g_max_frames) end = g_max_frames;

    for (u64 f = start; f < end; f++) {
        if (bit_test(f)) {
            bit_clear(f);
            g_free_frames++;
        }
    }
}

void pmm_init(const pmm_mmap_entry_t *entries, usize entry_count, u64 hhdm_offset) {
    g_hhdm = hhdm_offset;
    g_max_frames = 0;
    g_total_frames = 0;
    g_free_frames = 0;
    g_last_frame = 1;
    g_bitmap = NULL;

    u64 top_addr = 0;
    for (usize i = 0; i < entry_count; i++) {
        u64 end = entries[i].base + entries[i].length;
        if (end > top_addr) top_addr = end;
    }

    g_max_frames = align_up(top_addr, PMM_PAGE_SIZE) / PMM_PAGE_SIZE;
    u64 bitmap_bytes = align_up(g_max_frames, 8ULL) / 8ULL;

    u64 bitmap_phys = 0;
    bool found = false;
    for (usize i = 0; i < entry_count; i++) {
        if (entries[i].type != PMM_MEM_USABLE) continue;
        u64 start = align_up(entries[i].base, PMM_PAGE_SIZE);
        u64 end = align_down(entries[i].base + entries[i].length, PMM_PAGE_SIZE);
        if (end > start && (end - start) >= bitmap_bytes) {
            bitmap_phys = start;
            found = true;
            break;
        }
    }

    if (!found || g_max_frames == 0) return;

    g_bitmap = (u8 *)phys_to_virt(bitmap_phys);
    for (u64 i = 0; i < bitmap_bytes; i++) {
        g_bitmap[i] = 0xFF;
    }

    for (usize i = 0; i < entry_count; i++) {
        if (entries[i].type == PMM_MEM_USABLE) {
            u64 start = align_up(entries[i].base, PMM_PAGE_SIZE);
            u64 end = align_down(entries[i].base + entries[i].length, PMM_PAGE_SIZE);
            if (end > start) {
                g_total_frames += (end - start) / PMM_PAGE_SIZE;
                pmm_mark_free_range(start, end - start);
            }
        }
    }

    pmm_mark_used_range(0, PMM_PAGE_SIZE);
    pmm_mark_used_range(bitmap_phys, bitmap_bytes);
}

void pmm_init_limine(const struct limine_memmap_response *mmap, const struct limine_hhdm_response *hhdm_resp) {
    if (mmap == NULL) return;

    static pmm_mmap_entry_t entries[256];
    usize count = mmap->entry_count > 256 ? 256 : (usize)mmap->entry_count;
    u64 hhdm_offset = (hhdm_resp != NULL) ? hhdm_resp->offset : 0;

    for (usize i = 0; i < count; i++) {
        const struct limine_memmap_entry *e = mmap->entries[i];
        entries[i].base = e->base;
        entries[i].length = e->length;

        switch (e->type) {
            case LIMINE_MEMMAP_USABLE:
                entries[i].type = PMM_MEM_USABLE;
                break;
            case LIMINE_MEMMAP_ACPI_RECLAIMABLE:
                entries[i].type = PMM_MEM_ACPI_RECLAIMABLE;
                break;
            case LIMINE_MEMMAP_ACPI_NVS:
                entries[i].type = PMM_MEM_ACPI_NVS;
                break;
            case LIMINE_MEMMAP_BAD_MEMORY:
                entries[i].type = PMM_MEM_BAD_MEMORY;
                break;
            case LIMINE_MEMMAP_BOOTLOADER_RECLAIMABLE:
                entries[i].type = PMM_MEM_BOOTLOADER_RECLAIMABLE;
                break;
            #ifdef LIMINE_MEMMAP_EXECUTABLE_AND_MODULES
            case LIMINE_MEMMAP_EXECUTABLE_AND_MODULES:
            #else
            case LIMINE_MEMMAP_KERNEL_AND_MODULES:
            #endif
                entries[i].type = PMM_MEM_KERNEL_AND_MODULES;
                break;
            case LIMINE_MEMMAP_FRAMEBUFFER:
                entries[i].type = PMM_MEM_FRAMEBUFFER;
                break;
            default:
                entries[i].type = PMM_MEM_RESERVED;
                break;
        }
    }

    pmm_init(entries, count, hhdm_offset);
}

u64 pmm_alloc_pages(usize count) {
    if (count == 0 || g_bitmap == NULL || g_free_frames < count) return 0;

    for (u64 pass = 0; pass < 2; pass++) {
        u64 start = (pass == 0) ? g_last_frame : 1;
        u64 run = 0;

        for (u64 f = start; f < g_max_frames; f++) {
            if (!bit_test(f)) {
                run++;
                if (run == count) {
                    u64 first = f - count + 1;
                    for (u64 k = first; k <= f; k++) {
                        bit_set(k);
                        if (g_free_frames > 0) g_free_frames--;
                    }
                    g_last_frame = (f + 1 < g_max_frames) ? (f + 1) : 1;
                    return first * PMM_PAGE_SIZE;
                }
            } else {
                run = 0;
            }
        }
    }

    return 0;
}

void pmm_free_pages(u64 phys_addr, usize count) {
    if (count == 0 || g_bitmap == NULL || (phys_addr % PMM_PAGE_SIZE) != 0) return;

    u64 start = phys_addr / PMM_PAGE_SIZE;
    if (start == 0 || start + count > g_max_frames) return;

    for (usize i = 0; i < count; i++) {
        u64 f = start + i;
        if (bit_test(f)) {
            bit_clear(f);
            g_free_frames++;
        }
    }

    if (start < g_last_frame) g_last_frame = start;
}

u64 pmm_alloc_frame(void) {
    return pmm_alloc_pages(1);
}

void pmm_free_frame(u64 phys_addr) {
    pmm_free_pages(phys_addr, 1);
}

u64 pmm_total_frames(void) {
    return g_total_frames;
}

u64 pmm_free_frames(void) {
    return g_free_frames;
}