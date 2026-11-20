/* osthread.h for the host test (test/host): CLib's threads on pthreads. */
#ifndef osthread_h
#define osthread_h
#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "kernel.h"
typedef struct osthread { pthread_t t; } osthread_t;
typedef struct { int policy, priority, cpu; size_t stack_size; bool detached; const char *name; void *stack; } osthread_attr_t;
#define OSTHREAD_ATTR_DEFAULT { 0, -1, -1, 0, false, NULL, NULL }
typedef struct { pthread_mutex_t m; } osmutex_t;
#define OSMUTEX_INIT { PTHREAD_MUTEX_INITIALIZER }
typedef struct { pthread_cond_t c; } oscond_t;
_kernel_oserror *osthread_create(osthread_t *thread, const osthread_attr_t *attr,
                                 void (*entry)(void *), void *arg);
_kernel_oserror *osthread_join(osthread_t *thread);
void osmutex_lock(osmutex_t *m);
void osmutex_unlock(osmutex_t *m);
bool oscond_wait(oscond_t *c, osmutex_t *m, int64_t ns);
void oscond_broadcast(oscond_t *c);
#endif
