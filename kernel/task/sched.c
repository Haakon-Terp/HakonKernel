#include "task/sched.h"

extern void x86_64_context_switch(u64 *old_rsp, u64 new_rsp);

static task_t *g_queue_head = NULL;
static task_t *g_current = NULL;
static bool g_sched_enabled = false;

static task_t *pick_next_task(task_t *curr) {
    if (g_queue_head == NULL) return curr;

    task_t *start = (curr != NULL) ? curr->next : g_queue_head;
    if (start == NULL) start = g_queue_head;

    task_t *it = start;
    do {
        if (it->state == TASK_READY || it->state == TASK_RUNNING) {
            return it;
        }
        it = it->next;
        if (it == NULL) it = g_queue_head;
    } while (it != start);

    if (curr != NULL && curr->state == TASK_RUNNING) {
        return curr;
    }

    return g_queue_head;
}

void sched_init(task_t *initial_task) {
    g_queue_head = NULL;
    g_current = initial_task;
    g_sched_enabled = false;

    if (initial_task != NULL) {
        initial_task->state = TASK_RUNNING;
        sched_add(initial_task);
        g_sched_enabled = true;
    }
}

void sched_add(task_t *t) {
    if (t == NULL) return;

    if (t->state != TASK_RUNNING && t->state != TASK_BLOCKED && t->state != TASK_DEAD) {
        t->state = TASK_READY;
    }

    if (g_queue_head == NULL) {
        g_queue_head = t;
        t->next = t;
        return;
    }

    /* Avoid duplicate insertion */
    task_t *it = g_queue_head;
    do {
        if (it == t) return;
        it = it->next;
    } while (it != g_queue_head);

    task_t *tail = g_queue_head;
    while (tail->next != g_queue_head) {
        tail = tail->next;
    }

    tail->next = t;
    t->next = g_queue_head;
}

void sched_remove(task_t *t) {
    if (t == NULL || g_queue_head == NULL) return;

    if (g_queue_head == t && t->next == t) {
        t->next = NULL;
        g_queue_head = NULL;
        return;
    }

    task_t *prev = g_queue_head;
    while (prev->next != g_queue_head && prev->next != t) {
        prev = prev->next;
    }

    if (prev->next != t) return;

    prev->next = t->next;
    if (g_queue_head == t) {
        g_queue_head = t->next;
    }
    t->next = NULL;
}

void sched_schedule(void) {
    if (!g_sched_enabled || g_current == NULL) return;

    task_t *prev = g_current;
    task_t *next = pick_next_task(prev);

    if (next == NULL || next == prev) return;

    if (prev->state == TASK_RUNNING) {
        prev->state = TASK_READY;
    }
    next->state = TASK_RUNNING;
    g_current = next;

    x86_64_context_switch(&prev->rsp, next->rsp);
}

static inline bool irqs_enabled_save_and_disable(void) {
    u64 rflags = 0ULL;
    __asm__ volatile("pushfq; pop %0; cli" : "=r"(rflags) : : "memory");
    return (rflags & (1ULL << 9)) != 0ULL;
}

static inline void irqs_restore(bool was_enabled) {
    if (was_enabled) {
        __asm__ volatile("sti" : : : "memory");
    }
}

void sched_tick(void) {
    if (!g_sched_enabled) return;

    bool was_enabled = irqs_enabled_save_and_disable();
    sched_schedule();
    irqs_restore(was_enabled);
}

task_t *sched_current(void) {
    return g_current;
}

