/* POSIX's process scheduling: sched_getparam, sched_setparam,
 * sched_getscheduler, sched_setscheduler and sched_rr_get_interval
 * (src/sched/riscos64), on OS_Thread 13, TaskScheduling.  musl leaves
 * the first four ENOSYS, since Linux's system calls of those names are
 * a thread's and POSIX's are a process's; OS_Thread 13 takes a task's
 * id and acts on its first thread, as Linux does for the thread whose id
 * is the process's (Doc.Interface.Programs, "Threads").  pthread_
 * setschedparam and the rest keep the per-thread system calls
 * (sys_thread.c). */

#include <errno.h>
#include "syscall.h"
#include "riscos.h"
#include "sys_sched.h"

/* As sys_thread.c's: OS_Thread's real-time priorities are 1 to 32. */
#define RT_MAX 32

enum { T_TASKSCHED = 13 };

static long task_scheduling(long pid, long policy, long priority, long out[10])
{
	long r[10], e;
	__riscos_regs(r);
	r[0] = T_TASKSCHED; r[1] = pid; r[2] = policy; r[3] = priority;
	if ((e = __riscos_call(OS_Thread, r)) < 0) return e;
	for (int i = 0; i < 10; i++) out[i] = r[i];
	return 0;
}

hidden long __riscos_sched(pid_t pid, int policy, const struct sched_param *param,
                           riscos_sched_t *out)
{
	long r[10], e, priority = -1;

	if (pid < 0) return -EINVAL;
	if ((e = task_scheduling(pid, -1, -1, r)) < 0) return e;
	out->former = (int)r[2];
	if (policy != -1) {
		policy &= ~SCHED_RESET_ON_FORK;
		if (policy != SCHED_OTHER && policy != SCHED_FIFO && policy != SCHED_RR)
			return -EINVAL;
		priority = param != NULL ? param->sched_priority : (int)r[3];
		if (policy == SCHED_OTHER) {
			if (priority != 0) return -EINVAL;
			priority = -1;                    /* its time-shared level as it is */
		} else if (priority < 1 || priority > RT_MAX) {
			return -EINVAL;
		}
		if ((e = task_scheduling(pid, policy, priority, r)) < 0) return e;
	}
	out->policy = (int)r[2];
	out->priority = out->policy == SCHED_OTHER ? 0 : (int)r[3];
	out->turn = r[4];
	return 0;
}

/* Niceness: getpriority and setpriority, on OS_Thread 14, Nice, which
 * keeps a task's nice value and runs its time-shared threads at the
 * level it gives (Kernel c.osthread).  Linux's system call gives 20 minus
 * the value (1 to 40), so that it is never negative; musl's getpriority
 * takes it back. */
enum { T_NICE = 14 };

static long nice_of(long which, long who, long set, long value)
{
	long r[10], e;

	if (which < 0 || which > 2) return -EINVAL;
	__riscos_regs(r);
	r[0] = T_NICE; r[1] = which; r[2] = who; r[3] = value; r[4] = set;
	if ((e = __riscos_call(OS_Thread, r)) < 0) return e;
	return r[0];
}

hidden long __riscos_sys_sched(long n, long a, long b, long c, long d, long e, long f)
{
	riscos_sched_t s;
	long err;

	(void)d; (void)e; (void)f;
	switch (n) {
	case SYS_getpriority:
		if ((err = nice_of(a, b, 0, 0)) < 0) return err;
		return 20 - err;
	case SYS_setpriority:
		if (c < -20) c = -20;
		if (c > 19) c = 19;
		return (err = nice_of(a, b, 1, c)) < 0 ? err : 0;
	case SYS_sched_rr_get_interval: {
		struct timespec *ts = (struct timespec *)b;
		if ((err = __riscos_sched((pid_t)a, -1, NULL, &s)) < 0) return err;
		ts->tv_sec = s.turn / 1000000000L;
		ts->tv_nsec = s.turn % 1000000000L;
		return 0;
	}
	default:
		return -ENOSYS;
	}
}
