#include <limine.h>
#include <stddef.h>

#include "hal/hal.h"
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

    __asm__("int $0x2"); // TEST

    halt_forever();
}