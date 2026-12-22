#pragma once

#ifndef KERNEL_TASK_SYNC_H
#define KERNEL_TASK_SYNC_H

#include "task/task.h"
#include "util/types.h"

typedef struct wait_node {
    task_t *task;
    struct wait_node *next;
    volatile bool woken;
} wait_node_t;

typedef struct {
    wait_node_t *head;
    wait_node_t *tail;
} wait_queue_t;

typedef struct {
    volatile u32 locked;
    bool irq_was_enabled;
} spinlock_t;

typedef struct {
    bool locked;
    task_t *owner;
    wait_queue_t waiters;
} mutex_t;

typedef struct {
    i32 count;
    wait_queue_t waiters;
} semaphore_t;

typedef struct {
    wait_queue_t waiters;
} condvar_t;

void spinlock_init(spinlock_t *lock);
void spinlock_lock(spinlock_t *lock);
bool spinlock_trylock(spinlock_t *lock);
void spinlock_unlock(spinlock_t *lock);

void mutex_init(mutex_t *m);
void mutex_lock(mutex_t *m);
bool mutex_trylock(mutex_t *m);
void mutex_unlock(mutex_t *m);

void semaphore_init(semaphore_t *s, i32 initial);
void semaphore_wait(semaphore_t *s);
bool semaphore_trywait(semaphore_t *s);
void semaphore_post(semaphore_t *s);

void condvar_init(condvar_t *cv);
void condvar_wait(condvar_t *cv, mutex_t *m);
void condvar_signal(condvar_t *cv);
void condvar_broadcast(condvar_t *cv);

#endif
