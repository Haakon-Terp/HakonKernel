#pragma once

#ifndef KERNEL_HAL_PIT_H
#define KERNEL_HAL_PIT_H

#include "util/types.h"

void pit_init(u32 freq_hz);
u64 pit_ticks(void);
u32 pit_hz(void);
bool pit_consume_resched(void);

#endif