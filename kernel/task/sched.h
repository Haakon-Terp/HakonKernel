#pragma once

#ifndef KERNEL_TASK_SCHED_H
#define KERNEL_TASK_SCHED_H

#include "task/task.h"
#include "util/types.h"

void sched_init(task_t *initial_task);
void sched_set_idle(task_t *idle_task);
void sched_add(task_t *t);
void sched_remove(task_t *t);
void sched_schedule(void);
void sched_tick(void);
void sched_preempt(void);
void sched_preempt_disable(void);
void sched_preempt_enable(void);
task_t *sched_current(void);

#endif
