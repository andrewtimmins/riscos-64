/* Signals, on OS_Signal, whose actions, masks, siginfo_t, stack_t and
 * handler's frame are Linux's on AArch64, so nothing is translated
 * (Doc.Interface.Programs, "Signals"). */

#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <time.h>
#include "syscall.h"
#include "riscos.h"

enum { S_ACTION = 0, S_MASK = 1, S_PENDING = 2, S_SEND = 3, S_WAIT = 4, S_SUSPEND = 5,
       S_ALTSTACK = 6, S_RETURN = 7 };
enum { TO_TASK = 0, TO_THREAD = 1, TO_GROUP = 2, TO_ALL = 3, TO_ANY_THREAD = 4 };

static long sig(long reason, long r1, long r2, long r3, long r4, long r5, long *out)
{
	long r[10], e;
	__riscos_regs(r);
	r[0] = reason; r[1] = r1; r[2] = r2; r[3] = r3; r[4] = r4; r[5] = r5;
	if ((e = __riscos_call(OS_Signal, r)) < 0) return e;
	if (out) *out = r[0];
	return 0;
}

static long send(long whom, long id, long signal, long value, long queued)
{
	return sig(S_SEND, whom, id, signal, value, queued, NULL);
}

/* A thread of another task (OS_Signal 3, to whom 4), in task, or in any if
 * task is 0: tgkill and tkill across tasks, which Wine's server sends its
 * clients' threads (SIGUSR1 to stop one, SIGQUIT to end it).  A kernel
 * without it (Bad OS_Signal call) is "no such thread", as before. */
static long send_other_thread(long task, long tid, long signal)
{
	long r[10], e;
	if (tid <= 0 || task < 0) return -EINVAL;
	__riscos_regs(r);
	r[0] = S_SEND; r[1] = TO_ANY_THREAD; r[2] = tid; r[3] = signal;
	r[4] = 0; r[5] = 0; r[6] = task;
	e = __riscos_call(OS_Signal, r);
	if (e == -EINVAL && signal >= 0 && signal <= 64) return -ESRCH;
	return e < 0 ? e : 0;
}

/* kill's pid: a task, the caller's group (0), every task but the
 * caller's (-1), or the group -pid. */
static long kill_(long pid, long signal)
{
	if (pid > 0) return send(TO_TASK, pid, signal, 0, 0);
	if (pid == 0) return send(TO_GROUP, 0, signal, 0, 0);
	if (pid == -1) return send(TO_ALL, 0, signal, 0, 0);
	if (pid == LONG_MIN || -pid > INT_MAX) return -ESRCH;
	return send(TO_GROUP, -pid, signal, 0, 0);
}

hidden long __riscos_sys_signal(long n, long a, long b, long c, long d, long e, long f)
{
	long out, err;

	(void)e; (void)f;
	switch (n) {
	case SYS_rt_sigaction:
		if (d != 8) return -EINVAL;
		return sig(S_ACTION, a, b, c, 0, 0, NULL);
	case SYS_rt_sigprocmask:
		if (d != 8) return -EINVAL;
		if (b == 0) {
			/* Only the old one: blocking nothing reads it. */
			if ((err = sig(S_MASK, SIG_BLOCK, 0, 0, 0, 0, &out)) < 0) return err;
		} else {
			if (a != SIG_BLOCK && a != SIG_UNBLOCK && a != SIG_SETMASK) return -EINVAL;
			if ((err = sig(S_MASK, a, *(const long *)b, 0, 0, 0, &out)) < 0) return err;
		}
		if (c) *(long *)c = out;
		return 0;
	case SYS_rt_sigpending:
		if (b != 8) return -EINVAL;
		if ((err = sig(S_PENDING, 0, 0, 0, 0, 0, &out)) < 0) return err;
		*(long *)a = out;
		return 0;
	case SYS_rt_sigsuspend:
		if (b != 8) return -EINVAL;
		return sig(S_SUSPEND, *(const long *)a, 0, 0, 0, 0, NULL);
	case SYS_rt_sigtimedwait: {
		long ns = -1;
		const struct timespec *ts = (const struct timespec *)c;
		if (d != 8) return -EINVAL;
		if (ts) {
			if (ts->tv_sec < 0 || ts->tv_nsec < 0 || ts->tv_nsec >= 1000000000) return -EINVAL;
			ns = ts->tv_sec * 1000000000 + ts->tv_nsec;
		}
		if ((err = sig(S_WAIT, *(const long *)a, ns, b, 0, 0, &out)) < 0) return err;
		return out;
	}
	case SYS_sigaltstack:
		return sig(S_ALTSTACK, a, b, 0, 0, 0, NULL);
	case SYS_rt_sigreturn:
		return sig(S_RETURN, 0, 0, 0, 0, 0, NULL);
	case SYS_kill:
		return kill_(a, b);
	case SYS_tkill:
		/* The caller's own thread as before; else another task's. */
		if ((err = send(TO_THREAD, a, b, 0, 0)) != -ESRCH) return err;
		return send_other_thread(0, a, b);
	case SYS_tgkill: {
		long r[10];
		if (a <= 0 || b <= 0) return -EINVAL;
		__riscos_regs(r);
		r[0] = 5;                                 /* OS_Process 5: Identify */
		if ((err = __riscos_call(OS_Process, r)) < 0) return err;
		if (a != r[0])                            /* another task's thread */
			return send_other_thread(a, b, c);
		return send(TO_THREAD, b, c, 0, 0);
	}
	case SYS_rt_sigqueueinfo: {
		const siginfo_t *info = (const siginfo_t *)c;
		return send(TO_TASK, a, b, (long)info->si_value.sival_ptr, 1);
	}
	case SYS_rt_tgsigqueueinfo: {
		/* sigqueue to one thread: the caller's task's, or another's
		 * (OS_Signal 3, to whom 4, with the value queued). */
		const siginfo_t *info = (const siginfo_t *)d;
		long r[10];
		if (a <= 0 || b <= 0) return -EINVAL;
		__riscos_regs(r);
		r[0] = 5;                                 /* OS_Process 5: Identify */
		if ((err = __riscos_call(OS_Process, r)) < 0) return err;
		if (a == r[0]) return send(TO_THREAD, b, c, (long)info->si_value.sival_ptr, 1);
		__riscos_regs(r);
		r[0] = S_SEND; r[1] = TO_ANY_THREAD; r[2] = b; r[3] = c;
		r[4] = (long)info->si_value.sival_ptr; r[5] = 1; r[6] = a;
		err = __riscos_call(OS_Signal, r);
		if (err == -EINVAL && c >= 0 && c <= 64) return -ESRCH;
		return err < 0 ? err : 0;
	}
	case SYS_pidfd_send_signal: {
		/* kill (or sigqueue, with info) of the task a pidfd is on;
		 * flags 0 only. */
		long task = __riscos_pidfd_task(a);
		const siginfo_t *info = (const siginfo_t *)c;
		if (task < 0) return task == -EINVAL ? -EBADF : task;
		if (d != 0) return -EINVAL;
		if (info) return send(TO_TASK, task, b, (long)info->si_value.sival_ptr, 1);
		return send(TO_TASK, task, b, 0, 0);
	}
	default:
		return -ENOSYS;
	}
}
