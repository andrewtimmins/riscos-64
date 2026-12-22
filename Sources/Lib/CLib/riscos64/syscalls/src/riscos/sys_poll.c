/* Waiting on many descriptors: epoll on OS_Descriptor's event queues
 * (10 to 12), and poll and select made of a queue for the call.  A
 * socket is a descriptor like any other (the Internet module's handle
 * attached, OS_Descriptor 25; riscos.h), so one wait covers any mix of
 * files, pipes, the console, timers, signals, event counters and
 * sockets, and sleeps until one of them changes: the module wakes the
 * queues as data, connections and closes arrive (OS_Descriptor 21), and
 * the kernel does so for its own.  Nothing here polls. */

#define _GNU_SOURCE
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <sys/epoll.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <sys/select.h>
#include "syscall.h"
#include "riscos.h"

enum { D_POLLCREATE = 10, D_POLLCONTROL = 11, D_POLLWAIT = 12, D_POLL = 28 };
enum { P_LIMITS = 17 };

/* Sets up to this many are copied on the stack; larger ones on the heap.
 * Linux's poll refuses a set beyond the task's soft RLIMIT_NOFILE with
 * EINVAL. */
#define ON_STACK 64

struct record { uint32_t events, fd; uint64_t data; };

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

/* The task's soft RLIMIT_NOFILE (OS_Process 17). */
static unsigned long open_most(void)
{
	long r[10];
	__riscos_regs(r);
	r[0] = P_LIMITS; r[1] = RLIMIT_NOFILE; r[2] = 0;
	if (__riscos_call(OS_Process, r) < 0) return ON_STACK;
	return (unsigned long)r[3];
}

/* poll: the whole set in one OS_Descriptor 28 (Poll), which waits
 * without a descriptor of its own, so it works with every descriptor
 * below the limit open, as Linux's does (a queue made for the call took
 * one and failed EMFILE then: TestProg descriptors, 17/11/2026).  The
 * kernel's EPOLLIN, EPOLLOUT, EPOLLERR, EPOLLHUP and EPOLLNVAL are POLLIN,
 * POLLOUT, POLLERR, POLLHUP and POLLNVAL, the same bits.  A descriptor
 * that is not open is POLLNVAL and counted, as Linux counts it; a
 * negative one is passed over, as Linux passes it over. */
static long poll_(struct pollfd *set, unsigned long count, long ns, const sigset_t *mask)
{
	struct record few[ON_STACK], *records = few;
	long e, ready = 0;
	sigset_t was;

	if (ns == -2) return -EINVAL;
	if (count > ON_STACK) {
		if (count > open_most()) return -EINVAL;
		if ((records = malloc(count * sizeof *records)) == NULL) return -ENOMEM;
	}
	for (unsigned long i = 0; i < count; i++)
		records[i] = (struct record){ (uint32_t)(set[i].events & (POLLIN | POLLOUT)),
		                              (uint32_t)set[i].fd, i };
	/* ppoll's mask is set for the wait, not atomically with it. */
	if (mask) __riscos_sys_signal(SYS_rt_sigprocmask, SIG_SETMASK, (long)mask, (long)&was, 8, 0, 0);
	e = descriptor(D_POLL, (long)records, (long)count, ns, 0, 0, &ready);
	if (mask) __riscos_sys_signal(SYS_rt_sigprocmask, SIG_SETMASK, (long)&was, 0, 8, 0, 0);
	if (e == 0) {
		ready = 0;
		for (unsigned long i = 0; i < count; i++) {
			set[i].revents = (short)(records[i].events &
			                         (set[i].events | POLLERR | POLLHUP | POLLNVAL));
			if (set[i].revents) ready++;
		}
		e = ready;
	}
	if (records != few) free(records);
	return e;
}

static long select_(long n, fd_set *rd, fd_set *wr, fd_set *ex, const struct timespec *ts,
                    const sigset_t *mask)
{
	struct pollfd few[ON_STACK], *set = few;
	unsigned long count = 0;
	long ready, ns = ns_of(ts);

	if (n < 0 || n > FD_SETSIZE) return -EINVAL;
	if (n > ON_STACK && (set = malloc((size_t)n * sizeof *set)) == NULL) return -ENOMEM;
	for (long fd = 0; fd < n; fd++) {
		short want = 0;
		if (rd && FD_ISSET(fd, rd)) want |= POLLIN;
		if (wr && FD_ISSET(fd, wr)) want |= POLLOUT;
		if (ex && FD_ISSET(fd, ex)) want |= POLLPRI;
		if (!want) continue;
		set[count++] = (struct pollfd){ .fd = (int)fd, .events = want };
	}
	if ((ready = poll_(set, count, ns, mask)) < 0) goto out;
	for (unsigned long i = 0; i < count; i++)
		if (set[i].revents & POLLNVAL) { ready = -EBADF; goto out; }
	if (rd) FD_ZERO(rd);
	if (wr) FD_ZERO(wr);
	if (ex) FD_ZERO(ex);
	ready = 0;
	for (unsigned long i = 0; i < count; i++) {
		if (rd && (set[i].revents & (POLLIN | POLLHUP | POLLERR))) { FD_SET(set[i].fd, rd); ready++; }
		if (wr && (set[i].revents & (POLLOUT | POLLERR))) { FD_SET(set[i].fd, wr); ready++; }
	}
out:
	if (set != few) free(set);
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
		/* EPOLLEXCLUSIVE is ADD's alone, as Linux says. */
		if (how == 1 && event && (event->events & EPOLLEXCLUSIVE)) return -EINVAL;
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
		err = descriptor(D_POLLWAIT, a, b, c, ns, 0, &got);
		if (e) __riscos_sys_signal(SYS_rt_sigprocmask, SIG_SETMASK, (long)&was, 0, 8, 0, 0);
		return err < 0 ? err : got;
	}
	case SYS_epoll_pwait2: {
		/* As epoll_pwait, the time a timespec (NULL: no limit), to the
		 * nanosecond. */
		const struct timespec *ts = (const struct timespec *)d;
		long got, ns = -1;
		sigset_t was;
		if (c <= 0) return -EINVAL;
		if (ts) {
			if (ts->tv_sec < 0 || ts->tv_nsec < 0 || ts->tv_nsec >= 1000000000L) return -EINVAL;
			ns = ts->tv_sec > 9000000000L ? -1 : ts->tv_sec * 1000000000L + ts->tv_nsec;
		}
		if (e) __riscos_sys_signal(SYS_rt_sigprocmask, SIG_SETMASK, e, (long)&was, 8, 0, 0);
		err = descriptor(D_POLLWAIT, a, b, c, ns, 0, &got);
		if (e) __riscos_sys_signal(SYS_rt_sigprocmask, SIG_SETMASK, (long)&was, 0, 8, 0, 0);
		return err < 0 ? err : got;
	}
	default:
		return -ENOSYS;
	}
}
