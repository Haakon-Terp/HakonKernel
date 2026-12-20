#include <limine.h>
#include <stddef.h>

#include "hal/hal.h"
#include "hal/pit.h"
#include "mm/heap.h"
#include "mm/pmm.h"
#include "mm/vmm.h"
#include "stdio.h"
#include "task/sched.h"
#include "task/task.h"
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
    if (framebuffer_request.response == NULL ||
        framebuffer_request.response->framebuffer_count < 1 ||
        memmap_request.response == NULL) {
        halt_forever();
    }

    struct limine_framebuffer *fb = framebuffer_request.response->framebuffers[0];
    stdio_init(fb->address, (u32)fb->width, (u32)fb->height, (u32)fb->pitch, 0x00FFFFFF, 0x00000000);
    log_info("Framebuffer ready (%ux%u)\n", (u32)fb->width, (u32)fb->height);

    log_info("=======================\n");
    hal_initialize();
    log_info("=== HAL INITIALIZED ===\n");

    if (hhdm_request.response == NULL) {
        log_err("HHDM response missing\n");
        halt_forever();
    }

    u64 hhdm = hhdm_request.response->offset;

    pmm_init_limine(memmap_request.response, hhdm_request.response);
    log_info("Physical Memory Manager initialized (%u/%u)\n",
             (u32)pmm_free_frames(), (u32)pmm_total_frames());

    vmm_init(hhdm);
    log_info("Virtual Memory Manager initialized (pml4=0x%x)\n",
             (u32)vmm_get_kernel_pml4());

    heap_init(vmm_get_kernel_pml4(), 0xFFFFA00000000000ULL, 65536ULL, 16ULL * 1024ULL * 1024ULL);
    log_info("Heap initialized (free=%u)\n", (u32)heap_free_bytes());

    task_init();
    log_info("Task scheduler initialized\n");

    pit_init(100U);
    log_info("PIT timer initialized (100 Hz)\n");
    __asm__ volatile("sti");

    for (;;) {
        if (pit_consume_resched()) {
            sched_tick();
        }
        __asm__ volatile("hlt");
    }
}