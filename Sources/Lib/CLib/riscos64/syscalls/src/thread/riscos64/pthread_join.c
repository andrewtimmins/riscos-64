/* musl's src/thread/pthread_join.c for RiscOS-64, with two changes,
 * marked: a thread that has gone (its block unmapped: sys_pthread.c) is
 * ESRCH, and a detached thread EINVAL, and the caller itself EDEADLK, as
 * POSIX allows, rather than a fault or musl's deliberate trap. */

#define _GNU_SOURCE
#include "pthread_impl.h"
#include "../../riscos/sys_pthread.h"
#include <sys/mman.h>

static void dummy1(pthread_t t)
{
}
weak_alias(dummy1, __tl_sync);

static int __pthread_timedjoin_np(pthread_t t, void **res, const struct timespec *at)
{
	int state, cs, r = 0;
	/* RiscOS-64: gone, the caller, or detached. */
	if (__riscos_unmapped(t, sizeof *t)) return ESRCH;
	if (t == __pthread_self()) return EDEADLK;
	if (t->detach_state == DT_DETACHED) return EINVAL;
	__pthread_testcancel();
	__pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, &cs);
	if (cs == PTHREAD_CANCEL_ENABLE) __pthread_setcancelstate(cs, 0);
	while ((state = t->detach_state) && r != ETIMEDOUT && r != EINVAL) {
		if (state >= DT_DETACHED) { r = EINVAL; break; }   /* RiscOS-64: detached meanwhile */
		r = __timedwait_cp(&t->detach_state, state, CLOCK_REALTIME, at, 1);
	}
	__pthread_setcancelstate(cs, 0);
	if (r == ETIMEDOUT || r == EINVAL) return r;
	__tl_sync(t);
	if (res) *res = t->result;
	if (t->map_base) __munmap(t->map_base, t->map_size);
	return 0;
}

int __pthread_join(pthread_t t, void **res)
{
	return __pthread_timedjoin_np(t, res, 0);
}

static int __pthread_tryjoin_np(pthread_t t, void **res)
{
	return t->detach_state==DT_JOINABLE ? EBUSY : __pthread_join(t, res);
}

weak_alias(__pthread_tryjoin_np, pthread_tryjoin_np);
weak_alias(__pthread_timedjoin_np, pthread_timedjoin_np);
weak_alias(__pthread_join, pthread_join);
