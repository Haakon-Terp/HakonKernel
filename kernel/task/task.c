#include "task/task.h"
#include "task/sched.h"
#include "hal/pit.h"
#include "mm/heap.h"
#include "util/irq.h"

extern void x86_64_context_switch(u64 *old_rsp, u64 new_rsp);

static u64 g_next_task_id = 1ULL;
static task_t *g_idle_task = NULL;
static task_t *g_sleepers = NULL;
static task_t *g_zombies = NULL;

static void task_entry_trampoline(void) {
    u64 entry_raw = 0;
    u64 arg_raw = 0;

    __asm__ volatile("mov %%r12, %0" : "=r"(entry_raw));
    __asm__ volatile("mov %%r13, %0" : "=r"(arg_raw));

    /* A fresh task is entered with IRQs off (we were switched to from an IRQ or a cli section) */
    __asm__ volatile("sti" : : : "memory");

    task_entry_fn entry = (task_entry_fn)(uintptr_t)entry_raw;
    void *arg = (void *)(uintptr_t)arg_raw;

    if (entry != NULL) {
        entry(arg);
    }

    task_exit();
}

static u64 task_setup_stack(u64 stack_top, task_entry_fn entry, void *arg) {
    u64 sp = stack_top & ~0xFULL;

    // Align so that after 6 pops + 1 ret, ABI stack alignment holds
    sp -= 8ULL;
    *(u64 *)(uintptr_t)sp = (u64)(uintptr_t)task_entry_trampoline;

    // Initial register frame popped by x86_64_context_switch: rbx, rbp, r12, r13, r14, r15
    sp -= 8ULL; *(u64 *)(uintptr_t)sp = 0ULL; /* rbx */
    sp -= 8ULL; *(u64 *)(uintptr_t)sp = 0ULL; /* rbp */
    sp -= 8ULL; *(u64 *)(uintptr_t)sp = (u64)(uintptr_t)entry; /* r12 */
    sp -= 8ULL; *(u64 *)(uintptr_t)sp = (u64)(uintptr_t)arg; /* r13 */
    sp -= 8ULL; *(u64 *)(uintptr_t)sp = 0ULL; /* r14 */
    sp -= 8ULL; *(u64 *)(uintptr_t)sp = 0ULL; /* r15 */

    return sp;
}

static task_t *task_alloc(task_entry_fn entry, void *arg) {
    if (entry == NULL) return NULL;

    task_t *t = (task_t *)kcalloc(1, sizeof(task_t));
    if (t == NULL) return NULL;

    u8 *stack = (u8 *)kmalloc((usize)TASK_STACK_SIZE);
    if (stack == NULL) {
        kfree(t);
        return NULL;
    }

    u64 base = (u64)(uintptr_t)stack;
    u64 top = base + TASK_STACK_SIZE;

    t->id = __sync_fetch_and_add(&g_next_task_id, 1ULL);
    t->state = TASK_READY;
    t->stack_base = base;
    t->stack_size = (usize)TASK_STACK_SIZE;
    t->entry = entry;
    t->arg = arg;
    t->rsp = task_setup_stack(top, entry, arg);

    return t;
}

static void task_idle_entry(void *arg) {
    (void)arg;

    for (;;) {
        task_reap();
        __asm__ volatile("sti; hlt");
    }
}

void task_init(void) {
    /* The boot context becomes a normal thread (the "main" thread) */
    task_t *boot_task = (task_t *)kcalloc(1, sizeof(task_t));
    if (boot_task == NULL) return;

    boot_task->id = __sync_fetch_and_add(&g_next_task_id, 1ULL);
    boot_task->state = TASK_RUNNING;
    boot_task->stack_base = 0ULL;
    boot_task->stack_size = 0;
    boot_task->entry = NULL;
    boot_task->arg = NULL;
    boot_task->next = NULL;

    __asm__ volatile("mov %%rsp, %0" : "=r"(boot_task->rsp));

    sched_init(boot_task);

    /* Dedicated idle thread, kept out of the run queue by the scheduler */
    g_idle_task = task_alloc(task_idle_entry, NULL);
    if (g_idle_task != NULL) {
        sched_set_idle(g_idle_task);
    }
}

task_t *task_create(task_entry_fn entry, void *arg) {
    task_t *t = task_alloc(entry, arg);
    if (t == NULL) return NULL;

    sched_add(t);
    return t;
}

void task_yield(void) {
    sched_schedule();
}

void task_exit(void) {
    task_t *curr = sched_current();

    /* IRQs stay off until we are switched away from, this thread never comes back */
    (void)irq_save();

    if (curr != NULL && curr != g_idle_task) {
        curr->state = TASK_DEAD;
        sched_remove(curr);

        /* The stack is still in use, the reaper frees it once we are off the CPU */
        curr->list_next = g_zombies;
        g_zombies = curr;

        if (curr->detached) curr->reapable = true;
        if (curr->joiner != NULL) task_unblock(curr->joiner);

        sched_schedule();
    }

    for (;;) {
        __asm__ volatile("cli; hlt");
    }
}

task_t *task_current(void) {
    return sched_current();
}

void task_block(void) {
    task_t *curr = sched_current();
    if (curr == NULL || curr == g_idle_task) return;

    bool was_enabled = irq_save();
    curr->state = TASK_BLOCKED;
    sched_schedule();
    irq_restore(was_enabled);
}

void task_unblock(task_t *t) {
    if (t == NULL) return;

    bool was_enabled = irq_save();
    if (t->state == TASK_BLOCKED) t->state = TASK_READY;
    irq_restore(was_enabled);
}

bool task_is_idle(task_t *t) {
    return t != NULL && t == g_idle_task;
}

// ================ SLEEP ================
void task_sleep_ms(u32 ms) {
    task_t *curr = sched_current();
    if (curr == NULL || curr == g_idle_task) return;

    u64 ticks = ((u64)ms * (u64)pit_hz() + 999ULL) / 1000ULL;
    if (ticks == 0ULL) {
        task_yield();
        return;
    }

    bool was_enabled = irq_save();

    curr->wake_tick = pit_ticks() + ticks;

    /* Sorted by wake time, equal times keep insertion order */
    task_t **link = &g_sleepers;
    while (*link != NULL && (*link)->wake_tick <= curr->wake_tick) {
        link = &(*link)->list_next;
    }
    curr->list_next = *link;
    *link = curr;

    curr->state = TASK_BLOCKED;
    sched_schedule();

    irq_restore(was_enabled);
}

/* Called from the timer IRQ (IRQs are off) */
void task_wake_sleepers(u64 now_ticks) {
    while (g_sleepers != NULL && g_sleepers->wake_tick <= now_ticks) {
        task_t *t = g_sleepers;
        g_sleepers = t->list_next;
        t->list_next = NULL;

        if (t->state == TASK_BLOCKED) t->state = TASK_READY;
    }
}
// =======================================

// ================ JOIN / REAP ================
/* Waits for t to exit. Only one joiner at a time, and t must not be used afterwards */
bool task_join(task_t *t) {
    task_t *curr = sched_current();
    if (t == NULL || t == curr || curr == g_idle_task) return false;

    bool was_enabled = irq_save();

    if (t->detached || t->reapable || (t->joiner != NULL && t->joiner != curr)) {
        irq_restore(was_enabled);
        return false;
    }

    while (t->state != TASK_DEAD) {
        t->joiner = curr;
        curr->state = TASK_BLOCKED;
        sched_schedule();
    }

    t->joiner = NULL;
    t->reapable = true;

    irq_restore(was_enabled);
    return true;
}

/* The thread cleans itself up when it exits, join is no longer possible */
void task_detach(task_t *t) {
    if (t == NULL) return;

    bool was_enabled = irq_save();

    if (t->joiner == NULL) {
        t->detached = true;
        if (t->state == TASK_DEAD) t->reapable = true;
    }

    irq_restore(was_enabled);
}

/* Frees stacks of dead threads, and the task_t of those that were joined or detached */
void task_reap(void) {
    for (;;) {
        bool was_enabled = irq_save();

        task_t *prev = NULL;
        task_t *z = g_zombies;
        while (z != NULL && z->stack_base == 0ULL && !z->reapable) {
            prev = z;
            z = z->list_next;
        }

        if (z == NULL) {
            irq_restore(was_enabled);
            return;
        }

        u64 stack = z->stack_base;
        z->stack_base = 0ULL;

        bool free_task = z->reapable;
        if (free_task) {
            if (prev == NULL) g_zombies = z->list_next;
            else prev->list_next = z->list_next;
        }

        irq_restore(was_enabled);

        if (stack != 0ULL) kfree((void *)(uintptr_t)stack);
        if (free_task) kfree(z);
    }
}
// =============================================
