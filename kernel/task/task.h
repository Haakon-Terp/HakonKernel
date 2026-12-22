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
    struct task *next;      /* run queue */
    struct task *list_next; /* sleep list / zombie list */
    u64 wake_tick;
    struct task *joiner;
    bool detached;
    bool reapable;
} task_t;

void task_init(void);
task_t *task_create(task_entry_fn entry, void *arg);
void task_yield(void);
void task_exit(void);
task_t *task_current(void);

void task_block(void);
void task_unblock(task_t *t);
bool task_is_idle(task_t *t);

void task_sleep_ms(u32 ms);
void task_wake_sleepers(u64 now_ticks);

bool task_join(task_t *t);
void task_detach(task_t *t);
void task_reap(void);

#endif
