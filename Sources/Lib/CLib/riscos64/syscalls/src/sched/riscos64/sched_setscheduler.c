/* musl's src/sched/sched_setscheduler.c for RiscOS-64: a task's policy
 * and priority (../../riscos/sys_sched.c), where musl's is ENOSYS; it
 * gives the policy the task had, as POSIX says. */

#include <sched.h>
#include <errno.h>
#include "syscall.h"
#include "../../riscos/sys_sched.h"

int sched_setscheduler(pid_t pid, int sched, const struct sched_param *param)
{
	riscos_sched_t s;
	long e;

	if (param == NULL || sched == -1) return __syscall_ret(-EINVAL);
	if ((e = __riscos_sched(pid, sched, param, &s)) < 0) return __syscall_ret(e);
	return s.former;
}
