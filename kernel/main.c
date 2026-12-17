#include <limine.h>
#include <stddef.h>

#include "hal/hal.h"
#include "mm/pmm.h"
#include "mm/vmm.h"
#include "stdio.h"
#include "util/types.h"

// ================ LIMINE STUFF ================
__attribute__((used, section(".limine_requests_start")))
static volatile u64 limine_requests_start_marker[] = LIMINE_REQUESTS_START_MARKER;

__attribute__((used, section(".limine_requests")))
static volatile u64 limine_base_revision[] = LIMINE_BASE_REVISION(3);

__attribute__((used, section(".limine_requests")))
static volatile struct limine_framebuffer_request framebuffer_request = {
    .id = LIMINE_FRAMEBUFFER_REQUEST_ID, .revision = 0
};

__attribute__((used, section(".limine_requests")))
static volatile struct limine_memmap_request memmap_request = {
    .id = LIMINE_MEMMAP_REQUEST_ID, .revision = 0
};

__attribute__((used, section(".limine_requests")))
static volatile struct limine_hhdm_request hhdm_request = {
    .id = LIMINE_HHDM_REQUEST_ID, .revision = 0
};

__attribute__((used, section(".limine_requests_end")))
static volatile u64 limine_requests_end_marker[] = LIMINE_REQUESTS_END_MARKER;

static void halt_forever(void) { for (;;) { __asm__ volatile ("cli; hlt"); } }
// ==============================================

void kmain(void) {
    if (limine_base_revision[2] != 0) { halt_forever(); }
    if (framebuffer_request.response == NULL || framebuffer_request.response->framebuffer_count < 1 || memmap_request.response == NULL) { halt_forever(); }

    struct limine_framebuffer *fb = framebuffer_request.response->framebuffers[0];
    stdio_init(fb->address, (u32)fb->width, (u32)fb->height, (u32)fb->pitch, 0x00FFFFFF, 0x00000000);
    log_info("Framebuffer ready (%ux%u)\n", (u32)fb->width, (u32)fb->height);

    log_info("=======================\n"); hal_initialize(); log_info("=== HAL INITIALIZED ===\n");

    u64 hhdm = (hhdm_request.response != NULL) ? hhdm_request.response->offset : 0;

    pmm_init_limine(memmap_request.response, hhdm_request.response);
    log_info("Physical Memory Manager initialized (%u/%u)\n", (u32)pmm_free_frames(), (u32)pmm_total_frames());

    vmm_init(hhdm);
    log_info("Virtual Memory Manager initialized (pml4=0x%x)\n", (u32)vmm_get_kernel_pml4());

    u64 free_before = pmm_free_frames();
    u64 frame = pmm_alloc_frame();
    u64 virt = 0xFFFF900000000000ULL;
    u64 pml4 = vmm_get_kernel_pml4();

    if (frame == 0) {
        log_err("Phase 4: pmm_alloc_frame failed\n");
        return;
    }

    if (!vmm_map_page(pml4, virt, frame, VMM_PRESENT | VMM_WRITABLE)) {
        log_err("Phase 4: vmm_map_page failed\n");
        pmm_free_frame(frame);
        return;
    }

    volatile u32 *p = (volatile u32 *)(uintptr_t)virt;
    *p = 0xCAFEBABEU;

    u64 resolved = vmm_virt_to_phys(pml4, virt);
    u32 readback = *p;

    vmm_unmap_page(pml4, virt);
    pmm_free_frame(frame);

    log_info("Phase 4 OK: phys=0x%x resolved=0x%x val=0x%x free=%u/%u\n",
             (u32)frame, (u32)resolved, readback,
             (u32)pmm_free_frames(), (u32)free_before);

    halt_forever();
}