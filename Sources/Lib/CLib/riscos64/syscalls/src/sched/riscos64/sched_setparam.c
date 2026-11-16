/* musl's src/sched/sched_setparam.c for RiscOS-64: a task's priority,
 * in the policy it has (../../riscos/sys_sched.c), where musl's is
 * ENOSYS. */

#include <sched.h>
#include <errno.h>
#include "syscall.h"
#include "../../riscos/sys_sched.h"

int sched_setparam(pid_t pid, const struct sched_param *param)
{
	riscos_sched_t s;
	long e;

	if (param == NULL) return __syscall_ret(-EINVAL);
	if ((e = __riscos_sched(pid, -1, NULL, &s)) < 0) return __syscall_ret(e);
	if ((e = __riscos_sched(pid, s.policy, param, &s)) < 0) return __syscall_ret(e);
	return 0;
}
