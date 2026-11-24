/* Host stand-in for h.spinlock: the tests are single-threaded. */
#ifndef spinlock_h
#define spinlock_h
#include <stdint.h>
typedef struct { volatile uint32_t locked; } spinlock_t;
#define SPINLOCK_INIT { 0 }
static inline uint64_t spinlock_acquire(spinlock_t *l) { l->locked++; return 0; }
static inline void spinlock_release(spinlock_t *l, uint64_t d) { (void)d; l->locked--; }
#endif
