#include "task/sched.h"
#include "util/irq.h"

extern void x86_64_context_switch(u64 *old_rsp, u64 new_rsp);

static task_t *g_queue_head = NULL;
static task_t *g_current = NULL;
static task_t *g_idle = NULL;
static bool g_sched_enabled = false;

static volatile u32 g_preempt_count = 0U;
static volatile bool g_preempt_pending = false;

/* The idle task is never in the queue, it only runs when nothing else can */
static task_t *pick_next_task(task_t *curr) {
    if (g_queue_head != NULL) {
        task_t *start = (curr != NULL && curr->next != NULL) ? curr->next : g_queue_head;

        task_t *it = start;
        do {
            if (it->state == TASK_READY || it->state == TASK_RUNNING) {
                return it;
            }
            it = it->next;
            if (it == NULL) it = g_queue_head;
        } while (it != start);
    }

    if (g_idle != NULL) return g_idle;
    return curr;
}

void sched_init(task_t *initial_task) {
    g_queue_head = NULL;
    g_current = initial_task;
    g_idle = NULL;
    g_sched_enabled = false;
    g_preempt_count = 0U;
    g_preempt_pending = false;

    if (initial_task != NULL) {
        initial_task->state = TASK_RUNNING;
        sched_add(initial_task);
        g_sched_enabled = true;
    }
}

void sched_set_idle(task_t *idle_task) {
    bool was_enabled = irq_save();
    g_idle = idle_task;
    irq_restore(was_enabled);
}

void sched_add(task_t *t) {
    if (t == NULL || t == g_idle) return;

    bool was_enabled = irq_save();

    if (t->state != TASK_RUNNING && t->state != TASK_BLOCKED && t->state != TASK_DEAD) {
        t->state = TASK_READY;
    }

    if (g_queue_head == NULL) {
        g_queue_head = t;
        t->next = t;
        irq_restore(was_enabled);
        return;
    }

    /* Avoid duplicate insertion */
    task_t *it = g_queue_head;
    do {
        if (it == t) {
            irq_restore(was_enabled);
            return;
        }
        it = it->next;
    } while (it != g_queue_head);

    task_t *tail = g_queue_head;
    while (tail->next != g_queue_head) {
        tail = tail->next;
    }

    tail->next = t;
    t->next = g_queue_head;
    irq_restore(was_enabled);
}

void sched_remove(task_t *t) {
    if (t == NULL) return;

    bool was_enabled = irq_save();

    if (g_queue_head == NULL) {
        irq_restore(was_enabled);
        return;
    }

    if (g_queue_head == t && t->next == t) {
        t->next = NULL;
        g_queue_head = NULL;
        irq_restore(was_enabled);
        return;
    }

    task_t *prev = g_queue_head;
    while (prev->next != g_queue_head && prev->next != t) {
        prev = prev->next;
    }

    if (prev->next != t) {
        irq_restore(was_enabled);
        return;
    }

    prev->next = t->next;
    if (g_queue_head == t) {
        g_queue_head = t->next;
    }
    t->next = NULL;
    irq_restore(was_enabled);
}

/* Safe from thread context (IF=1) and from an IRQ handler (IF=0), IF is put back as found */
void sched_schedule(void) {
    if (!g_sched_enabled || g_current == NULL) return;

    bool was_enabled = irq_save();

    task_t *prev = g_current;
    task_t *next = pick_next_task(prev);

    if (next != NULL && next != prev) {
        if (prev->state == TASK_RUNNING) {
            prev->state = TASK_READY;
        }
        next->state = TASK_RUNNING;
        g_current = next;

        x86_64_context_switch(&prev->rsp, next->rsp);
    }

    irq_restore(was_enabled);
}

void sched_tick(void) {
    sched_preempt();
}

/* Called by the timer IRQ once the quantum is used up (IRQs are off here) */
void sched_preempt(void) {
    if (!g_sched_enabled) return;

    if (g_preempt_count > 0U) {
        g_preempt_pending = true;
        return;
    }

    sched_schedule();
}

/* Nestable. Never block or yield while preemption is disabled */
void sched_preempt_disable(void) {
    bool was_enabled = irq_save();
    g_preempt_count++;
    irq_restore(was_enabled);
}

void sched_preempt_enable(void) {
    bool was_enabled = irq_save();
    bool do_switch = false;

    if (g_preempt_count > 0U) {
        g_preempt_count--;
        if (g_preempt_count == 0U && g_preempt_pending) {
            g_preempt_pending = false;
            do_switch = true;
        }
    }

    irq_restore(was_enabled);
    if (do_switch) sched_schedule();
}

task_t *sched_current(void) {
    return g_current;
}
