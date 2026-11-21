/* musl's src/internal/lock.h for getenvtest.c: one thread, no lock. */
#define LOCK(x) ((void)(x))
#define UNLOCK(x) ((void)(x))
