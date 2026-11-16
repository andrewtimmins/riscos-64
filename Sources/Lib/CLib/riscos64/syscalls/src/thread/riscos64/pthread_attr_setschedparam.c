/* musl's src/thread/pthread_attr_setschedparam.c for RiscOS-64, with one
 * change, marked: a priority outside the attributes' policy's range
 * (sched_get_priority_min to _max) is EINVAL, as POSIX allows and as
 * glibc does, rather than an error only at pthread_create. */

#include "pthread_impl.h"
#include "syscall.h"

int pthread_attr_setschedparam(pthread_attr_t *restrict a, const struct sched_param *restrict param)
{
	/* RiscOS-64: within the policy's range. */
	long min = __syscall(SYS_sched_get_priority_min, a->_a_policy);
	long max = __syscall(SYS_sched_get_priority_max, a->_a_policy);
	if (min >= 0 && (param->sched_priority < min || param->sched_priority > max))
		return EINVAL;
	a->_a_prio = param->sched_priority;
	return 0;
}
