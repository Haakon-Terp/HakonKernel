#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <limine.h>

__attribute__((used, section(".limine_requests_start")))
static volatile uint64_t limine_requests_start_marker[] =
    LIMINE_REQUESTS_START_MARKER;

__attribute__((used, section(".limine_requests")))
static volatile uint64_t limine_base_revision[] =
    LIMINE_BASE_REVISION(3);

__attribute__((used, section(".limine_requests")))
static volatile struct limine_framebuffer_request framebuffer_request = {
    .id = LIMINE_FRAMEBUFFER_REQUEST_ID,
    .revision = 0
};

__attribute__((used, section(".limine_requests")))
static volatile struct limine_memmap_request memmap_request = {
    .id = LIMINE_MEMMAP_REQUEST_ID,
    .revision = 0
};

__attribute__((used, section(".limine_requests_end")))
static volatile uint64_t limine_requests_end_marker[] =
    LIMINE_REQUESTS_END_MARKER;

static void halt_forever(void) {
    for (;;) {
        __asm__ volatile ("cli; hlt");
    }
}

static void paint_boot_stripe(struct limine_framebuffer *fb, uint32_t color) {
    volatile uint8_t *base = (volatile uint8_t *)fb->address;
    uint64_t stripe_height = fb->height < 24 ? fb->height : 24;

    for (uint64_t y = 0; y < stripe_height; y++) {
        volatile uint32_t *row = (volatile uint32_t *)(base + y * fb->pitch);
        for (uint64_t x = 0; x < fb->width; x++) {
            row[x] = color;
        }
    }
}

void kmain(void) {
    if (limine_base_revision[2] != 0) {
        halt_forever();
    }

    if (framebuffer_request.response == NULL ||
        framebuffer_request.response->framebuffer_count < 1 ||
        memmap_request.response == NULL) {
        halt_forever();
    }

    struct limine_framebuffer *fb = framebuffer_request.response->framebuffers[0];
    paint_boot_stripe(fb, 0x003B82F6);

    halt_forever();
}