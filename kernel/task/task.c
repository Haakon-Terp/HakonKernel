#include "task/task.h"
#include "task/sched.h"
#include "mm/heap.h"

extern void x86_64_context_switch(u64 *old_rsp, u64 new_rsp);

static u64 g_next_task_id = 1ULL;
static task_t *g_idle_task = NULL;

static void task_entry_trampoline(void) {
    u64 entry_raw = 0;
    u64 arg_raw = 0;

    __asm__ volatile("mov %%r12, %0" : "=r"(entry_raw));
    __asm__ volatile("mov %%r13, %0" : "=r"(arg_raw));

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
    sp -= 8ULL; *(u64 *)(uintptr_t)sp = 0ULL;                        /* rbx */
    sp -= 8ULL; *(u64 *)(uintptr_t)sp = 0ULL;                        /* rbp */
    sp -= 8ULL; *(u64 *)(uintptr_t)sp = (u64)(uintptr_t)entry;       /* r12 */
    sp -= 8ULL; *(u64 *)(uintptr_t)sp = (u64)(uintptr_t)arg;         /* r13 */
    sp -= 8ULL; *(u64 *)(uintptr_t)sp = 0ULL;                        /* r14 */
    sp -= 8ULL; *(u64 *)(uintptr_t)sp = 0ULL;                        /* r15 */

    return sp;
}

void task_init(void) {
    task_t *boot_task = (task_t *)kcalloc(1, sizeof(task_t));
    if (boot_task == NULL) return;

    boot_task->id = g_next_task_id++;
    boot_task->state = TASK_RUNNING;
    boot_task->stack_base = 0ULL;
    boot_task->stack_size = 0;
    boot_task->entry = NULL;
    boot_task->arg = NULL;
    boot_task->next = NULL;

    __asm__ volatile("mov %%rsp, %0" : "=r"(boot_task->rsp));

    g_idle_task = boot_task;
    sched_init(boot_task);
}

task_t *task_create(task_entry_fn entry, void *arg) {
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

    t->id = g_next_task_id++;
    t->state = TASK_READY;
    t->stack_base = base;
    t->stack_size = (usize)TASK_STACK_SIZE;
    t->entry = entry;
    t->arg = arg;
    t->next = NULL;
    t->rsp = task_setup_stack(top, entry, arg);

    sched_add(t);
    return t;
}

void task_yield(void) {
    sched_schedule();
}

void task_exit(void) {
    task_t *curr = sched_current();
    if (curr != NULL && curr != g_idle_task) {
        curr->state = TASK_DEAD;
        sched_remove(curr);
        if (curr->stack_base != 0ULL) {
            kfree((void *)(uintptr_t)curr->stack_base);
            curr->stack_base = 0ULL;
        }
    }
    sched_schedule();
    for (;;) {
        __asm__ volatile("cli; hlt");
    }
}

task_t *task_current(void) {
    return sched_current();
}