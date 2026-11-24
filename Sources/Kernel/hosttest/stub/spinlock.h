/* The host's stand-in for h.spinlock: one thread, so nothing to wait for. */
#ifndef spinlock_h
#define spinlock_h
#include <stdint.h>
typedef struct { volatile uint32_t locked; } spinlock_t;
#define SPINLOCK_INIT { 0 }
static inline uint64_t spinlock_acquire(spinlock_t *l) { l->locked = 1; return 0; }
static inline void spinlock_release(spinlock_t *l, uint64_t s) { (void)s; l->locked = 0; }
#endif
