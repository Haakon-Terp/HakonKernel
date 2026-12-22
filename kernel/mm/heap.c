#include "mm/heap.h"
#include "mm/pmm.h"
#include "mm/vmm.h"
#include "task/sched.h"

#define HEAP_ALIGN 16ULL
#define HEAP_MAGIC 0x48414B4EULL

typedef struct heap_block {
    usize size;
    bool free;
    u32 magic;
    struct heap_block *next;
    struct heap_block *prev;
} heap_block_t;

static u64 g_pml4_phys = 0;
static u64 g_heap_base = 0;
static u64 g_heap_curr = 0;
static u64 g_heap_max = 0;
static heap_block_t *g_head = NULL;
static u64 g_used_bytes = 0;
static u64 g_free_bytes = 0;

static inline usize align_up_usize(usize val, usize align) {
    return (val + align - 1) & ~(align - 1);
}

static inline u64 align_up_u64(u64 val, u64 align) {
    return (val + align - 1ULL) & ~(align - 1ULL);
}

static inline u64 align_down_u64(u64 val, u64 align) {
    return val & ~(align - 1ULL);
}

static inline usize hdr_size(void) {
    return align_up_usize(sizeof(heap_block_t), (usize)HEAP_ALIGN);
}

static bool heap_grow(usize min_bytes) {
    if (g_pml4_phys == 0 || g_heap_curr >= g_heap_max) return false;

    u64 need = align_up_u64((u64)min_bytes + (u64)hdr_size(), VMM_PAGE_SIZE);
    u64 step = (need < 65536ULL) ? 65536ULL : need;
    u64 avail = align_down_u64(g_heap_max - g_heap_curr, VMM_PAGE_SIZE);
    if (avail < VMM_PAGE_SIZE) return false;
    if (step > avail) step = avail;

    u64 mapped = 0;
    while (mapped < step) {
        u64 frame = pmm_alloc_frame();
        if (frame == 0) {
            for (u64 undo = 0; undo < mapped; undo += VMM_PAGE_SIZE) {
                u64 v = g_heap_curr + undo;
                u64 p = vmm_virt_to_phys(g_pml4_phys, v);
                vmm_unmap_page(g_pml4_phys, v);
                if (p != 0) pmm_free_frame(p);
            }
            return false;
        }

        if (!vmm_map_page(g_pml4_phys, g_heap_curr + mapped, frame, VMM_PRESENT | VMM_WRITABLE)) {
            pmm_free_frame(frame);
            for (u64 undo = 0; undo < mapped; undo += VMM_PAGE_SIZE) {
                u64 v = g_heap_curr + undo;
                u64 p = vmm_virt_to_phys(g_pml4_phys, v);
                vmm_unmap_page(g_pml4_phys, v);
                if (p != 0) pmm_free_frame(p);
            }
            return false;
        }

        mapped += VMM_PAGE_SIZE;
    }

    heap_block_t *blk = (heap_block_t *)(uintptr_t)g_heap_curr;
    blk->size = (usize)mapped - hdr_size();
    blk->free = true;
    blk->magic = HEAP_MAGIC;
    blk->next = NULL;
    blk->prev = NULL;

    if (g_head == NULL) {
        g_head = blk;
    } else {
        heap_block_t *tail = g_head;
        while (tail->next != NULL) tail = tail->next;
        if ((u8 *)tail + hdr_size() + tail->size == (u8 *)blk && tail->free) {
            tail->size += hdr_size() + blk->size;
            g_free_bytes += hdr_size() + blk->size;
            g_heap_curr += mapped;
            return true;
        }
        tail->next = blk;
        blk->prev = tail;
    }

    g_free_bytes += (u64)blk->size;
    g_heap_curr += mapped;
    return true;
}

static void split_block(heap_block_t *blk, usize req_size) {
    usize min_split = hdr_size() + (usize)HEAP_ALIGN;
    if (blk->size <= req_size + min_split) return;

    u8 *rem_ptr = (u8 *)blk + hdr_size() + req_size;
    heap_block_t *rem = (heap_block_t *)(uintptr_t)rem_ptr;
    rem->size = blk->size - req_size - hdr_size();
    rem->free = true;
    rem->magic = HEAP_MAGIC;
    rem->prev = blk;
    rem->next = blk->next;

    if (blk->next != NULL) blk->next->prev = rem;
    blk->next = rem;
    blk->size = req_size;

    if (g_free_bytes >= (u64)(hdr_size() + rem->size)) {
        g_free_bytes -= (u64)hdr_size();
    }
}

static heap_block_t *coalesce_block(heap_block_t *blk) {
    if (blk->next != NULL && blk->next->free && blk->next->magic == HEAP_MAGIC) {
        heap_block_t *nxt = blk->next;
        if ((u8 *)blk + hdr_size() + blk->size == (u8 *)nxt) {
            blk->size += hdr_size() + nxt->size;
            blk->next = nxt->next;
            if (nxt->next != NULL) nxt->next->prev = blk;
            g_free_bytes += (u64)hdr_size();
        }
    }

    if (blk->prev != NULL && blk->prev->free && blk->prev->magic == HEAP_MAGIC) {
        heap_block_t *prv = blk->prev;
        if ((u8 *)prv + hdr_size() + prv->size == (u8 *)blk) {
            prv->size += hdr_size() + blk->size;
            prv->next = blk->next;
            if (blk->next != NULL) blk->next->prev = prv;
            g_free_bytes += (u64)hdr_size();
            blk = prv;
        }
    }

    return blk;
}

void heap_init(u64 pml4_phys, u64 virt_start, u64 initial_bytes, u64 max_bytes) {
    g_pml4_phys = pml4_phys;
    g_heap_base = align_up_u64(virt_start, VMM_PAGE_SIZE);
    g_heap_curr = g_heap_base;
    g_heap_max = g_heap_base + align_down_u64(max_bytes, VMM_PAGE_SIZE);
    g_head = NULL;
    g_used_bytes = 0;
    g_free_bytes = 0;

    if (g_heap_max <= g_heap_base) return;

    usize init_sz = (usize)align_up_u64(initial_bytes, VMM_PAGE_SIZE);
    if (init_sz == 0) init_sz = (usize)VMM_PAGE_SIZE;
    heap_grow(init_sz);
}

static void *kmalloc_unlocked(usize size) {
    if (size == 0 || g_pml4_phys == 0) return NULL;

    usize req = align_up_usize(size, (usize)HEAP_ALIGN);

    for (int attempt = 0; attempt < 2; attempt++) {
        heap_block_t *curr = g_head;
        while (curr != NULL) {
            if (curr->free && curr->size >= req) {
                curr->free = false;
                if (g_free_bytes >= (u64)curr->size) g_free_bytes -= (u64)curr->size;
                split_block(curr, req);
                g_used_bytes += (u64)curr->size;
                return (void *)((u8 *)curr + hdr_size());
            }
            curr = curr->next;
        }

        if (attempt == 0 && !heap_grow(req)) {
            break;
        }
    }

    return NULL;
}

void *kcalloc(usize count, usize size) {
    if (count == 0 || size == 0) return NULL;
    if (count > ((usize)-1) / size) return NULL;

    usize total = count * size;
    u8 *p = (u8 *)kmalloc(total);
    if (p == NULL) return NULL;

    for (usize i = 0; i < total; i++) {
        p[i] = 0;
    }
    return (void *)p;
}

static void *krealloc_unlocked(void *ptr, usize new_size) {
    if (ptr == NULL) return kmalloc(new_size);
    if (new_size == 0) {
        kfree(ptr);
        return NULL;
    }

    heap_block_t *blk = (heap_block_t *)((u8 *)ptr - hdr_size());
    if (blk->magic != HEAP_MAGIC || blk->free) return NULL;
    if (new_size <= blk->size) return ptr;

    u8 *dst = (u8 *)kmalloc(new_size);
    if (dst == NULL) return NULL;

    const u8 *src = (const u8 *)ptr;
    for (usize i = 0; i < blk->size; i++) {
        dst[i] = src[i];
    }

    kfree(ptr);
    return (void *)dst;
}

static void kfree_unlocked(void *ptr) {
    if (ptr == NULL) return;

    heap_block_t *blk = (heap_block_t *)((u8 *)ptr - hdr_size());
    if (blk->magic != HEAP_MAGIC || blk->free) return;

    blk->free = true;
    if (g_used_bytes >= (u64)blk->size) g_used_bytes -= (u64)blk->size;
    g_free_bytes += (u64)blk->size;

    coalesce_block(blk);
}

u64 heap_used_bytes(void) {
    return g_used_bytes;
}

u64 heap_free_bytes(void) {
    return g_free_bytes;
}

// ================ PREEMPTION SAFE WRAPPERS ================
/* The heap lists are not reentrant, so a timer switch must not land in the middle of an operation */
void *kmalloc(usize size) {
    sched_preempt_disable();
    void *p = kmalloc_unlocked(size);
    sched_preempt_enable();
    return p;
}

void *krealloc(void *ptr, usize new_size) {
    sched_preempt_disable();
    void *p = krealloc_unlocked(ptr, new_size);
    sched_preempt_enable();
    return p;
}

void kfree(void *ptr) {
    sched_preempt_disable();
    kfree_unlocked(ptr);
    sched_preempt_enable();
}
// ==========================================================
