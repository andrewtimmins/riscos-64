/* osthread.h for the tests on this computer: one thread, so the locks do
 * nothing and no timer thread is started. */
#ifndef HOST_OSTHREAD_H
#define HOST_OSTHREAD_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "kernel.h"
typedef struct osthread { int id; } osthread_t;
typedef struct {
	int policy, priority, cpu;
	size_t stack_size;
	bool detached;
	const char *name;
	void *stack;
} osthread_attr_t;
#define OSTHREAD_ATTR_DEFAULT { 0, 0, -1, 0, false, 0, 0 }
typedef struct { volatile uint32_t word; } osmutex_t;
#define OSMUTEX_INIT { 0 }
typedef struct { volatile uint32_t sequence; } oscond_t;
#define OSCOND_INIT { 0 }
#include <string.h>
/* No thread is made: the editor's timer thread never runs.  A worker
 * that is one job from start to end (find in folder's) runs here and
 * now instead, so that the tests see what it does. */
static inline _kernel_oserror *osthread_create(osthread_t *t, const osthread_attr_t *a, void (*f)(void *), void *d) {
	(void)t;
	if (a != 0 && a->name != 0 && strcmp(a->name, "StudioFind") == 0)
		f(d);
	return 0;
}
static inline _kernel_oserror *osthread_join(osthread_t *t) { (void)t; return 0; }
static inline void osmutex_lock(osmutex_t *m) { (void)m; }
static inline void osmutex_unlock(osmutex_t *m) { (void)m; }
static inline bool oscond_wait(oscond_t *c, osmutex_t *m, int64_t ns) { (void)c; (void)m; (void)ns; return true; }
static inline void oscond_signal(oscond_t *c) { (void)c; }
#endif
