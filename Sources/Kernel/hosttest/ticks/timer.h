/* Stand-in for Arch.AArch64 h.timer: the generic counter (ticktest.c). */
#ifndef timer_h
#define timer_h
#include <stdint.h>
uint64_t timer_count(void);
uint64_t timer_frequency(void);
#endif
