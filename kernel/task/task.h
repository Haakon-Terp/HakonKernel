#pragma once

#ifndef KERNEL_TASK_TASK_H
#define KERNEL_TASK_TASK_H

#include "util/types.h"

#define TASK_STACK_SIZE 16384ULL

typedef enum {
    TASK_READY = 0,
    TASK_RUNNING,
    TASK_BLOCKED,
    TASK_DEAD
} task_state_t;

typedef void (*task_entry_fn)(void *arg);

typedef struct task {
    u64 id;
    task_state_t state;
    u64 rsp;
    u64 stack_base;
    usize stack_size;
    task_entry_fn entry;
    void *arg;
    struct task *next;
} task_t;

void task_init(void);
task_t *task_create(task_entry_fn entry, void *arg);
void task_yield(void);
void task_exit(void);
task_t *task_current(void);

#endif