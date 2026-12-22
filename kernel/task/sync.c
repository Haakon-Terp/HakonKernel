#include "task/sync.h"
#include "stdio.h"
#include "util/irq.h"

// ================ WAIT QUEUE ================
static void waitq_init(wait_queue_t *q) {
    q->head = NULL;
    q->tail = NULL;
}

static void waitq_push(wait_queue_t *q, wait_node_t *n) {
    n->next = NULL;

    if (q->tail == NULL) {
        q->head = n;
        q->tail = n;
        return;
    }

    q->tail->next = n;
    q->tail = n;
}

static wait_node_t *waitq_pop(wait_queue_t *q) {
    wait_node_t *n = q->head;
    if (n == NULL) return NULL;

    q->head = n->next;
    if (q->head == NULL) q->tail = NULL;
    return n;
}

/* Caller must have IRQs disabled. Returns once somebody woke us up */
static void waitq_wait(wait_queue_t *q) {
    wait_node_t node = { task_current(), NULL, false };
    waitq_push(q, &node);

    while (!node.woken) {
        task_block();
    }
}

static void waitq_wake_one(wait_queue_t *q) {
    wait_node_t *n = waitq_pop(q);
    if (n == NULL) return;

    task_t *t = n->task;
    n->woken = true;
    task_unblock(t);
}

static void waitq_wake_all(wait_queue_t *q) {
    while (q->head != NULL) {
        waitq_wake_one(q);
    }
}
// ============================================

// ================ SPINLOCK ================
void spinlock_init(spinlock_t *lock) {
    if (lock == NULL) return;

    lock->locked = 0U;
    lock->irq_was_enabled = false;
}

void spinlock_lock(spinlock_t *lock) {
    if (lock == NULL) return;

    bool was_enabled = irq_save();
    while (__sync_lock_test_and_set(&lock->locked, 1U) != 0U) {
        __asm__ volatile("pause");
    }
    lock->irq_was_enabled = was_enabled;
}

bool spinlock_trylock(spinlock_t *lock) {
    if (lock == NULL) return false;

    bool was_enabled = irq_save();
    if (__sync_lock_test_and_set(&lock->locked, 1U) != 0U) {
        irq_restore(was_enabled);
        return false;
    }

    lock->irq_was_enabled = was_enabled;
    return true;
}

void spinlock_unlock(spinlock_t *lock) {
    if (lock == NULL) return;

    bool was_enabled = lock->irq_was_enabled;
    __sync_lock_release(&lock->locked);
    irq_restore(was_enabled);
}
// ==========================================

// ================ MUTEX ================
void mutex_init(mutex_t *m) {
    if (m == NULL) return;

    m->locked = false;
    m->owner = NULL;
    waitq_init(&m->waiters);
}

void mutex_lock(mutex_t *m) {
    if (m == NULL) return;

    bool was_enabled = irq_save();

    if (m->locked && m->owner == task_current()) {
        log_err("mutex_lock: recursive lock (task %u)\n", (u32)task_current()->id);
        irq_restore(was_enabled);
        return;
    }

    while (m->locked) {
        waitq_wait(&m->waiters);
    }

    m->locked = true;
    m->owner = task_current();
    irq_restore(was_enabled);
}

bool mutex_trylock(mutex_t *m) {
    if (m == NULL) return false;

    bool was_enabled = irq_save();
    bool got_it = !m->locked;

    if (got_it) {
        m->locked = true;
        m->owner = task_current();
    }

    irq_restore(was_enabled);
    return got_it;
}

void mutex_unlock(mutex_t *m) {
    if (m == NULL) return;

    bool was_enabled = irq_save();

    if (!m->locked || m->owner != task_current()) {
        log_err("mutex_unlock: caller does not own the mutex\n");
        irq_restore(was_enabled);
        return;
    }

    m->locked = false;
    m->owner = NULL;
    waitq_wake_one(&m->waiters);
    irq_restore(was_enabled);
}
// =======================================

// ================ SEMAPHORE ================
void semaphore_init(semaphore_t *s, i32 initial) {
    if (s == NULL) return;

    s->count = initial;
    waitq_init(&s->waiters);
}

void semaphore_wait(semaphore_t *s) {
    if (s == NULL) return;

    bool was_enabled = irq_save();
    while (s->count <= 0) {
        waitq_wait(&s->waiters);
    }

    s->count--;
    irq_restore(was_enabled);
}

bool semaphore_trywait(semaphore_t *s) {
    if (s == NULL) return false;

    bool was_enabled = irq_save();
    bool got_it = s->count > 0;

    if (got_it) s->count--;

    irq_restore(was_enabled);
    return got_it;
}

void semaphore_post(semaphore_t *s) {
    if (s == NULL) return;

    bool was_enabled = irq_save();
    s->count++;
    waitq_wake_one(&s->waiters);
    irq_restore(was_enabled);
}
// ===========================================

// ================ CONDITION VARIABLE ================
void condvar_init(condvar_t *cv) {
    if (cv == NULL) return;

    waitq_init(&cv->waiters);
}

/* Releases m and sleeps as one step, so a signal can never slip in between. m is held again on return */
void condvar_wait(condvar_t *cv, mutex_t *m) {
    if (cv == NULL || m == NULL) return;

    bool was_enabled = irq_save();

    if (!m->locked || m->owner != task_current()) {
        log_err("condvar_wait: caller does not own the mutex\n");
        irq_restore(was_enabled);
        return;
    }

    m->locked = false;
    m->owner = NULL;
    waitq_wake_one(&m->waiters);

    waitq_wait(&cv->waiters);
    irq_restore(was_enabled);

    mutex_lock(m);
}

void condvar_signal(condvar_t *cv) {
    if (cv == NULL) return;

    bool was_enabled = irq_save();
    waitq_wake_one(&cv->waiters);
    irq_restore(was_enabled);
}

void condvar_broadcast(condvar_t *cv) {
    if (cv == NULL) return;

    bool was_enabled = irq_save();
    waitq_wake_all(&cv->waiters);
    irq_restore(was_enabled);
}
// ====================================================
