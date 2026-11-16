/* musl's src/sched/sched_getparam.c for RiscOS-64: a task's priority
 * (../../riscos/sys_sched.c), where musl's is ENOSYS. */

#include <sched.h>
#include <errno.h>
#include "syscall.h"
#include "../../riscos/sys_sched.h"

int sched_getparam(pid_t pid, struct sched_param *param)
{
	riscos_sched_t s;
	long e;

	if (param == NULL) return __syscall_ret(-EINVAL);
	if ((e = __riscos_sched(pid, -1, NULL, &s)) < 0) return __syscall_ret(e);
	param->sched_priority = s.priority;
	return 0;
}
