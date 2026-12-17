#pragma once

#ifndef KERNEL_UTIL_BINARY_H
#define KERNEL_UTIL_BINARY_H

#define FLAG_SET(number, flag)   ((number) |= (flag))
#define FLAG_UNSET(number, flag) ((number) &= ~(flag))

#endif 