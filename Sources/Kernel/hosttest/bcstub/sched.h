/* Host stand-in for h.sched: blocking and waking a thread (bchost.c, on
 * the thread's own condition variable). */
#ifndef sched_h
#define sched_h
#include "bchost.h"
#include "thread.h"
void sched_wake(struct thread *t);
void sched_block(void);
void sched_sleep_prepare(uint64_t wake_at);
bool sched_wake_sleeper(struct thread *t);
#endif
