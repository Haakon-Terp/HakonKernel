#pragma once

#include <stdarg.h>
#include "util/types.h"

typedef enum {
    LOG_LEVEL_INFO,
    LOG_LEVEL_WARN,
    LOG_LEVEL_ERR
} log_level_t;

void stdio_init(void *framebuffer, u32 width, u32 height, u32 pitch_bytes, u32 fg_color, u32 bg_color);
void stdio_clear(u32 color);
void putc(char c);
void puts(const char *s);
void vprintf(const char *fmt, va_list args);
void printf(const char *fmt, ...);

void log_msg(log_level_t level, const char *fmt, ...);

#define log_info(...) log_msg(LOG_LEVEL_INFO, __VA_ARGS__)
#define log_warn(...) log_msg(LOG_LEVEL_WARN, __VA_ARGS__)
#define log_err(...)  log_msg(LOG_LEVEL_ERR,  __VA_ARGS__)