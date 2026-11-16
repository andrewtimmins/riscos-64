/* musl's src/thread/pthread_attr_setschedpolicy.c for RiscOS-64, with
 * one change, marked: a policy that is not one of POSIX's three is
 * EINVAL, as POSIX allows and the kernel would give at pthread_create. */

#include "pthread_impl.h"

int pthread_attr_setschedpolicy(pthread_attr_t *a, int policy)
{
	/* RiscOS-64: SCHED_OTHER, SCHED_FIFO and SCHED_RR (OS_Thread 9). */
	if (policy != SCHED_OTHER && policy != SCHED_FIFO && policy != SCHED_RR)
		return EINVAL;
	a->_a_policy = policy;
	return 0;
}
