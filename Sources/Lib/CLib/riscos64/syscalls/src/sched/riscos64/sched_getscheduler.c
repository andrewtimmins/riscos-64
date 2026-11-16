/* musl's src/sched/sched_getscheduler.c for RiscOS-64: a task's policy
 * (../../riscos/sys_sched.c), where musl's is ENOSYS. */

#include <sched.h>
#include <errno.h>
#include "syscall.h"
#include "../../riscos/sys_sched.h"

int sched_getscheduler(pid_t pid)
{
	riscos_sched_t s;
	long e;

	if ((e = __riscos_sched(pid, -1, NULL, &s)) < 0) return __syscall_ret(e);
	return s.policy;
}
