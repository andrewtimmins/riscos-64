/* POSIX's message queues: Linux's mq_open, mq_unlink, mq_timedsend,
 * mq_timedreceive, mq_notify and mq_getsetattr on the kernel's
 * OS_MessageQueue (Kernel SWIs, "MessageQueue").  A queue's descriptor is
 * one of the kernel's, so mq_close is close.  A time is passed as
 * nanoseconds on the date-and-time clock, -1 for none, or -2 for a
 * timespec that is not a time, which the kernel refuses only if the call
 * has to wait, as Linux does.  SIGEV_THREAD is musl's own, made of a
 * thread and a netlink socket, and does not come here. */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <mqueue.h>
#include <signal.h>
#include <time.h>
#include "syscall.h"
#include "riscos.h"

enum { MQ_OPEN = 0, MQ_UNLINK = 1, MQ_SEND = 2, MQ_RECEIVE = 3, MQ_NOTIFY = 4, MQ_ATTRIBUTES = 5 };

static long mq(long reason, long r1, long r2, long r3, long r4, long r5, long out[10])
{
	long r[10], e;
	__riscos_regs(r);
	r[0] = reason; r[1] = r1; r[2] = r2; r[3] = r3; r[4] = r4; r[5] = r5;
	if ((e = __riscos_call(OS_MessageQueue, r)) < 0) return e;
	if (out) for (int i = 0; i < 10; i++) out[i] = r[i];
	return r[0];
}

static long when(const struct timespec *at)
{
	if (at == NULL) return -1;
	if (at->tv_nsec < 0 || at->tv_nsec >= 1000000000) return -2;
	if (at->tv_sec < 0) return 0;                 /* long gone */
	return at->tv_sec * 1000000000 + at->tv_nsec;
}

hidden long __riscos_sys_mqueue(long n, long a, long b, long c, long d, long e, long f)
{
	long out[10], err;
	(void)f;

	switch (n) {
	case SYS_mq_open:
		/* a name, b flags, c mode, d attributes */
		return mq(MQ_OPEN, a, b, c, (b & O_CREAT) ? d : 0, 0, NULL);
	case SYS_mq_unlink:
		err = mq(MQ_UNLINK, a, 0, 0, 0, 0, NULL);
		return err < 0 ? err : 0;
	case SYS_mq_timedsend:
		err = mq(MQ_SEND, a, b, c, d, when((const struct timespec *)e), NULL);
		return err < 0 ? err : 0;
	case SYS_mq_timedreceive:
		if ((err = mq(MQ_RECEIVE, a, b, c, when((const struct timespec *)e), 0, out)) < 0)
			return err;
		if (d) *(unsigned *)d = (unsigned)out[1];
		return out[0];
	case SYS_mq_notify: {
		/* Linux's struct sigevent: the value at +0, the signal at +8,
		 * how at +12. */
		const struct sigevent *sev = (const struct sigevent *)b;
		if (sev == NULL)
			err = mq(MQ_NOTIFY, a, -1, 0, 0, 0, NULL);
		else if (sev->sigev_notify == SIGEV_NONE)
			err = mq(MQ_NOTIFY, a, 1, 0, 0, 0, NULL);
		else if (sev->sigev_notify == SIGEV_SIGNAL)
			err = mq(MQ_NOTIFY, a, 0, sev->sigev_signo, (long)sev->sigev_value.sival_ptr, 0, NULL);
		else
			return -EINVAL;
		return err < 0 ? err : 0;
	}
	case SYS_mq_getsetattr: {
		const struct mq_attr *new = (const struct mq_attr *)b;
		struct mq_attr *old = (struct mq_attr *)c;
		if ((err = mq(MQ_ATTRIBUTES, a, new ? (new->mq_flags & O_NONBLOCK) : -1, 0, 0, 0, out)) < 0)
			return err;
		if (old) {
			*old = (struct mq_attr){ .mq_flags = out[0], .mq_maxmsg = out[1],
			                         .mq_msgsize = out[2], .mq_curmsgs = out[3] };
		}
		return 0;
	}
	default:
		return -ENOSYS;
	}
}
