/* POSIX's process scheduling on OS_Thread 13 (sys_sched.c), for
 * src/sched/riscos64's sched_* calls. */

#ifndef SYS_SCHED_H
#define SYS_SCHED_H

#include <features.h>
#include <sched.h>
#include <sys/types.h>
#include <time.h>

/* Task pid's scheduling (0: the calling thread's), set first if policy
 * is not -1 (with param's priority, or its present one if param is
 * NULL): its policy, priority and round-robin turn as it then is, and
 * the policy it had.  -errno if it cannot be. */
typedef struct {
	int policy, priority, former;
	long turn;
} riscos_sched_t;

hidden long __riscos_sched(pid_t pid, int policy, const struct sched_param *param,
                           riscos_sched_t *out);

#endif
