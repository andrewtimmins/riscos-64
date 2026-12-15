/* Stand-in for h.cpu: what c.irq uses (irqtest.c). */
#ifndef cpu_h
#define cpu_h
#include <stdint.h>
typedef struct {
  unsigned          number;
  volatile int      need_resched;
  volatile uint64_t irq_pc, irq_lr, irq_fp, irq_count, irq_spsr;
  unsigned          irq_depth, simd_irq_depth;
} cpu_t;
cpu_t *cpu_self(void);
#endif
