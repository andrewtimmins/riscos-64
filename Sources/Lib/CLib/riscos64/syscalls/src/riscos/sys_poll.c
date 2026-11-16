/* Waiting on many descriptors: epoll on OS_Descriptor's event queues
 * (10 to 12), and poll and select made of a queue for the call.  A
 * socket is a descriptor of the Internet module's, numbered past the
 * kernel's (riscos.h, RISCOS_FD_LIMIT), which the kernel's queues hold
 * beside the kernel's own since the module registered its sockets as a
 * source of descriptors (OS_Descriptor 20; Kernel h.descriptor), so one
 * wait covers any mix of files, pipes, the console, timers, signals,
 * event counters and sockets, and sleeps until one of them changes:
 * the module wakes the queues as data, connections and closes arrive
 * (OS_Descriptor 21), and the kernel does so for its own.  Nothing here
 * polls. */

#define _GNU_SOURCE
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <string.h>
#include <time.h>
#include <sys/epoll.h>
#include <sys/select.h>
#include "syscall.h"
#include "riscos.h"

enum { D_CLOSE = 3, D_POLLCREATE = 10, D_POLLCONTROL = 11, D_POLLWAIT = 12 };

/* OS_Descriptor 12 gives at most 16 events a call. */
#define WAIT_MAX 16

/* A queue may hold 64 descriptors (OS_Descriptor &4CC), as a task may
 * have 64 of the kernel's; with sockets a set can be larger.  Linux's
 * poll refuses a set beyond the task's limit with EINVAL. */
#define QUEUE_MAX 64

static long descriptor(long reason, long r1, long r2, long r3, long r4, long r5, long *out)
{
	long r[10], e;
	__riscos_regs(r);
	r[0] = reason; r[1] = r1; r[2] = r2; r[3] = r3; r[4] = r4; r[5] = r5;
	if ((e = __riscos_call(OS_Descriptor, r)) < 0) return e;
	if (out) *out = r[0];
	return 0;
}

static long ns_of(const struct timespec *ts)
{
	if (ts == NULL) return -1;
	if (ts->tv_sec < 0 || ts->tv_nsec < 0 || ts->tv_nsec >= 1000000000) return -2;
	return ts->tv_sec * 1000000000 + ts->tv_nsec;
}

/* poll: a queue made for the call, with every descriptor of the set in
 * it, sockets included; one wait; the events back into the set.  The
 * kernel's EPOLLIN, EPOLLOUT, EPOLLERR, EPOLLHUP and EPOLLNVAL are
 * POLLIN, POLLOUT, POLLERR, POLLHUP and POLLNVAL, the same bits.  A
 * descriptor that is not open is POLLNVAL and counted, as Linux counts
 * it; a negative one is passed over, as Linux passes it over. */
static long poll_(struct pollfd *set, unsigned long count, long ns, const sigset_t *mask)
{
	struct epoll_event events[WAIT_MAX];
	long queue, got, ready = 0, e, added = 0;
	sigset_t was;

	if (ns == -2) return -EINVAL;
	if ((e = descriptor(D_POLLCREATE, 0, 0, 0, 0, 0, &queue)) < 0) return e;
	for (unsigned long i = 0; i < count; i++) {
		set[i].revents = 0;
		if (set[i].fd < 0) continue;
		if (added == QUEUE_MAX) {
			(void)descriptor(D_CLOSE, queue, 0, 0, 0, 0, NULL);
			return -EINVAL;
		}
		if (descriptor(D_POLLCONTROL, queue, 0, set[i].fd,
		               set[i].events & (POLLIN | POLLOUT), (long)i, NULL) < 0) {
			set[i].revents = POLLNVAL;
			ready++;
		} else
			added++;
	}
	if (ready == 0) {
		/* ppoll's mask is set for the wait, not atomically with it. */
		if (mask) __riscos_sys_signal(SYS_rt_sigprocmask, SIG_SETMASK, (long)mask, (long)&was, 8, 0, 0);
		e = descriptor(D_POLLWAIT, queue, (long)events, WAIT_MAX, ns, 0, &got);
		if (mask) __riscos_sys_signal(SYS_rt_sigprocmask, SIG_SETMASK, (long)&was, 0, 8, 0, 0);
		if (e < 0) {
			(void)descriptor(D_CLOSE, queue, 0, 0, 0, 0, NULL);
			return e;
		}
		for (long i = 0; i < got; i++) {
			unsigned long at = (unsigned long)events[i].data.u64;
			if (at < count) {
				if (set[at].revents == 0) ready++;
				set[at].revents |= (short)(events[i].events &
				                           (set[at].events | POLLERR | POLLHUP | POLLNVAL));
			}
		}
	}
	(void)descriptor(D_CLOSE, queue, 0, 0, 0, 0, NULL);
	return ready;
}

static long select_(long n, fd_set *rd, fd_set *wr, fd_set *ex, const struct timespec *ts,
                    const sigset_t *mask)
{
	struct pollfd set[QUEUE_MAX];
	unsigned long count = 0;
	long ready, ns = ns_of(ts);

	if (n < 0 || n > FD_SETSIZE) return -EINVAL;
	for (long fd = 0; fd < n; fd++) {
		short want = 0;
		if (rd && FD_ISSET(fd, rd)) want |= POLLIN;
		if (wr && FD_ISSET(fd, wr)) want |= POLLOUT;
		if (ex && FD_ISSET(fd, ex)) want |= POLLPRI;
		if (!want) continue;
		if (count == sizeof set / sizeof set[0]) return -EINVAL;
		set[count++] = (struct pollfd){ .fd = (int)fd, .events = want };
	}
	if ((ready = poll_(set, count, ns, mask)) < 0) return ready;
	if (rd) FD_ZERO(rd);
	if (wr) FD_ZERO(wr);
	if (ex) FD_ZERO(ex);
	ready = 0;
	for (unsigned long i = 0; i < count; i++) {
		if (set[i].revents & POLLNVAL) return -EBADF;
		if (rd && (set[i].revents & (POLLIN | POLLHUP | POLLERR))) { FD_SET(set[i].fd, rd); ready++; }
		if (wr && (set[i].revents & (POLLOUT | POLLERR))) { FD_SET(set[i].fd, wr); ready++; }
	}
	return ready;
}

hidden long __riscos_sys_poll(long n, long a, long b, long c, long d, long e, long f)
{
	long r[10], err;

	switch (n) {
	case SYS_ppoll:
		if (d && e != 8) return -EINVAL;
		return poll_((struct pollfd *)a, (unsigned long)b, ns_of((const struct timespec *)c),
		             (const sigset_t *)d);
	case SYS_pselect6: {
		/* The sixth argument is { const sigset_t *, size_t }. */
		const long *data = (const long *)f;
		return select_(a, (fd_set *)b, (fd_set *)c, (fd_set *)d, (const struct timespec *)e,
		               data ? (const sigset_t *)data[0] : NULL);
	}
	case SYS_epoll_create1:
		if (a & ~EPOLL_CLOEXEC) return -EINVAL;
		__riscos_regs(r);
		r[0] = D_POLLCREATE; r[1] = a & EPOLL_CLOEXEC;
		if ((err = __riscos_call(OS_Descriptor, r)) < 0) return err;
		return r[0];
	case SYS_epoll_ctl: {
		/* Linux's ADD 1, DEL 2, MOD 3 are OS_Descriptor's 0, 2, 1.  A
		 * socket goes in like anything else. */
		const struct epoll_event *event = (const struct epoll_event *)d;
		long how = b == EPOLL_CTL_ADD ? 0 : b == EPOLL_CTL_MOD ? 1 : b == EPOLL_CTL_DEL ? 2 : -1;
		if (how < 0) return -EINVAL;
		return descriptor(D_POLLCONTROL, a, how, c, event ? event->events : 0,
		                  event ? (long)event->data.u64 : 0, NULL);
	}
	case SYS_epoll_pwait: {
		long got, ns = d < 0 ? -1 : d * 1000000L;
		sigset_t was;
		if (c <= 0) return -EINVAL;
		if (e) __riscos_sys_signal(SYS_rt_sigprocmask, SIG_SETMASK, e, (long)&was, 8, 0, 0);
		/* OS_Descriptor 12's 16-byte records are Linux's epoll_event on
		 * AArch64: the events, then the value at +8. */
		err = descriptor(D_POLLWAIT, a, b, c > WAIT_MAX ? WAIT_MAX : c, ns, 0, &got);
		if (e) __riscos_sys_signal(SYS_rt_sigprocmask, SIG_SETMASK, (long)&was, 0, 8, 0, 0);
		return err < 0 ? err : got;
	}
	default:
		/* epoll_pwait2. */
		return -ENOSYS;
	}
}
