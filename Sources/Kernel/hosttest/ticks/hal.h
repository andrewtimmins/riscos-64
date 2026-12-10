/* Stand-in for h.hal: the tick timer (ticktest.c). */
#ifndef hal_h
#define hal_h
int      hal_timer_device(int timer);
unsigned hal_timer_granularity(int timer);
void     hal_timer_set_period(int timer, unsigned period);
void     hal_timer_irq_clear(int timer);
unsigned hal_timer_countdown(int timer);
#endif
