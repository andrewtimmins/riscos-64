/* Stand-in for the kernel's h.cpu: what c.tick uses (ticktest.c). */
#ifndef cpu_h
#define cpu_h
#include <stdbool.h>
#include <stdint.h>
#define CPU_MAX 8
typedef struct thread thread_t;
typedef struct {
  unsigned  number;
  thread_t *current, *idle;
  uint64_t  ticks;
} cpu_t;
cpu_t *cpu_self(void);
#endif
