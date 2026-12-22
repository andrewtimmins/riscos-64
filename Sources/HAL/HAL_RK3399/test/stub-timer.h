/* timer.h for wdtest: its model's generic counter. */
#ifndef timer_h
#define timer_h
#include <stdint.h>
uint64_t timer_frequency(void);
uint64_t timer_count(void);
#endif
