/* musl's src/sched/sched_rr_get_interval.c for RiscOS-64: a task's
 * round-robin turn (../../riscos/sys_sched.c): a tick, 0 for FIFO. */

#include <sched.h>
#include <errno.h>
#include "syscall.h"
#include "../../riscos/sys_sched.h"

int sched_rr_get_interval(pid_t pid, struct timespec *ts)
{
	riscos_sched_t s;
	long e;

	if (ts == NULL) return __syscall_ret(-EFAULT);
	if ((e = __riscos_sched(pid, -1, NULL, &s)) < 0) return __syscall_ret(e);
	ts->tv_sec = s.turn / 1000000000;
	ts->tv_nsec = s.turn % 1000000000;
	return 0;
}
