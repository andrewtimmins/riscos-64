/* Stand-in for h.hal: the interrupt controller (irqtest.c). */
#ifndef hal_h
#define hal_h
int  hal_irq_max(void);
int  hal_irq_source(void);
void hal_irq_enable(int device);
void hal_irq_disable(int device);
void hal_irq_clear(int device);
#endif
