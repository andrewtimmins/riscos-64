/* Time: clocks, sleeping, timers and CPU time, on OS_Clock, whose clocks
 * are numbered as Linux's (Doc.Interface.Programs, "Time"). */

#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <string.h>
#include <time.h>
#include <sys/resource.h>
#include <sys/time.h>
#include <sys/times.h>
#include "syscall.h"
#include "riscos.h"

enum { C_READ = 0, C_RESOLUTION = 1, C_SET = 2, C_SLEEP = 3, C_TIMERCREATE = 4,
       C_TIMERSET = 5, C_TIMERREAD = 6, C_TIMERDELETE = 7, C_INTERVAL = 8, C_PAGE = 9 };

#define NS 1000000000L

static long clock_call(long reason, long r1, long r2, long r3, long r4, long r5, long out[10])
{
	long r[10], e;
	__riscos_regs(r);
	r[0] = reason; r[1] = r1; r[2] = r2; r[3] = r3; r[4] = r4; r[5] = r5;
	if ((e = __riscos_call(OS_Clock, r)) < 0) return e;
	if (out) for (int i = 0; i < 10; i++) out[i] = r[i];
	return 0;
}

/* Linux's clock ids as OS_Clock's: the same for 0, 1, 2, 3 and 7, and
 * for another task's or thread's CPU clock (negative: ~id << 3 | bits,
 * which -1 never is); the raw and coarse ones are the clocks they are
 * coarse or raw forms of.  -1 for one OS_Clock does not have. */
static long clock_of(long id)
{
	if (id < 0 && (int)id == id && (id & 3) != 3) return id;
	switch (id) {
	case CLOCK_REALTIME: case CLOCK_MONOTONIC: case CLOCK_PROCESS_CPUTIME_ID:
	case CLOCK_THREAD_CPUTIME_ID: case CLOCK_BOOTTIME:
		return id;
	case CLOCK_MONOTONIC_RAW: case CLOCK_MONOTONIC_COARSE: return CLOCK_MONOTONIC;
	case CLOCK_REALTIME_COARSE: return CLOCK_REALTIME;
	default: return -1;                   /* ALARM, TAI */
	}
}

static void timespec_of(long ns, struct timespec *ts)
{
	ts->tv_sec = ns / NS;
	ts->tv_nsec = ns % NS;
}

static long ns_of(const struct timespec *ts)
{
	if (ts->tv_sec < 0 || ts->tv_nsec < 0 || ts->tv_nsec >= NS) return -1;
	if (ts->tv_sec > LONG_MAX / NS - 1) return LONG_MAX;
	return ts->tv_sec * NS + ts->tv_nsec;
}

/* The clock page (OS_Clock 9; Kernel h.clock): clocks 0, 1 and 7 read
 * here, from the counter the kernel reads (CNTPCT_EL0, which it lets EL0
 * read) and the date's offset it keeps there, without a SWI, as Linux's
 * vDSO reads them.  The arithmetic is the kernel's (clock_ticks_to_ns: a
 * multiply, no division), so a reading here and one through OS_Clock 0
 * agree to the nanosecond.  A
 * kernel without the page says BadReason, and every reading is then a
 * SWI, as before. */
struct clock_page {
	unsigned version, counter;
	unsigned long frequency;
	long realtime_offset;
	unsigned long ns_q, ns_r;       /* 10^9 / frequency = ns_q + ns_r / 2^64 */
};

static const volatile struct clock_page *clock_page;
static int clock_page_state;            /* 0 not yet asked, 1 there, -1 not */

static int clock_page_ready(void)
{
	int state = __atomic_load_n(&clock_page_state, __ATOMIC_ACQUIRE);
	long out[10];
	unsigned long f;

	if (state != 0) return state > 0;
	state = -1;
	if (clock_call(C_PAGE, 0, 0, 0, 0, 0, out) == 0 && out[0] != 0) {
		const volatile struct clock_page *p = (const volatile struct clock_page *)out[0];
		__asm__ volatile("mrs %0, cntfrq_el0" : "=r"(f));
		/* CNTFRQ_EL0 is 0 where the firmware never set it; the kernel then uses
		 * 19.2 MHz in software and its page says so (Kernel h.clock): trust the
		 * page when the register is not a frequency, as before when it is. */
		int usable = f >= 1000000ul && f <= 1000000000ul;
		if (p->version == 1 && p->counter == 0 && p->frequency != 0 &&
		    (usable ? p->frequency == f : 1) && p->ns_q != 0) {
			clock_page = p;
			state = 1;
		}
	}
	__atomic_store_n(&clock_page_state, state, __ATOMIC_RELEASE);
	return state > 0;
}

/* Clock clock's reading into *ns, from the page; 0 if it must be a SWI. */
static int fast_now(long clock, long *ns)
{
	unsigned long t;
	long v;

	if (clock != CLOCK_REALTIME && clock != CLOCK_MONOTONIC && clock != CLOCK_BOOTTIME) return 0;
	if (!clock_page_ready()) return 0;
	__asm__ volatile("isb\n\tmrs %0, cntpct_el0" : "=r"(t) : : "memory");
	v = (long)(t * clock_page->ns_q +
	           (unsigned long)(((unsigned __int128)t * clock_page->ns_r) >> 64));
	if (clock == CLOCK_REALTIME)
		v += __atomic_load_n(&clock_page->realtime_offset, __ATOMIC_ACQUIRE);
	*ns = v;
	return 1;
}

static long now(long clock)
{
	long out[10], ns;
	if (fast_now(clock, &ns)) return ns;
	if (clock_call(C_READ, clock, 0, 0, 0, 0, out) < 0) return 0;
	return out[0];
}

static long sleep_(long id, long flags, const struct timespec *request, struct timespec *left)
{
	long clock = clock_of(id), ns, until, e;

	if (clock < 0 || clock == CLOCK_PROCESS_CPUTIME_ID || clock == CLOCK_THREAD_CPUTIME_ID)
		return -EINVAL;
	if ((ns = ns_of(request)) < 0) return -EINVAL;
	until = (flags & TIMER_ABSTIME) ? ns : now(clock) + ns;
	e = clock_call(C_SLEEP, clock, (flags & TIMER_ABSTIME) ? 1 : 0, ns, 0, 0, NULL);
	/* On an error R0 is the error; what was left is worked out again. */
	if (e == -EINTR && left && !(flags & TIMER_ABSTIME)) {
		long rest = until - now(clock);
		timespec_of(rest > 0 ? rest : 0, left);
	}
	return e;
}

/* A struct sigevent as OS_Clock 4's how, signal, value and thread. */
static long timer_create_(long id, const struct sigevent *event, int *timer)
{
	long clock = clock_of(id), how, signal, value, tid = 0, out[10], e;

	if (clock < 0) return -EINVAL;
	if (event == NULL) {
		how = 0; signal = SIGALRM; value = 0;
	} else {
		signal = event->sigev_signo;
		value = (long)event->sigev_value.sival_ptr;
		switch (event->sigev_notify) {
		case SIGEV_SIGNAL: how = 0; break;
		case SIGEV_NONE: how = 1; break;
		case SIGEV_THREAD_ID: how = 2; tid = event->sigev_notify_thread_id; break;
		default: return -EINVAL;           /* SIGEV_THREAD is musl's, made of SIGEV_THREAD_ID */
		}
	}
	if ((e = clock_call(C_TIMERCREATE, clock, how, signal, value, tid, out)) < 0) return e;
	*timer = (int)out[0];
	return 0;
}

static long timer_set(long timer, long flags, const struct itimerspec *new, struct itimerspec *old)
{
	long first = ns_of(&new->it_value), interval = ns_of(&new->it_interval), out[10], e;

	if (first < 0 || interval < 0) return -EINVAL;
	if ((e = clock_call(C_TIMERSET, timer, (flags & TIMER_ABSTIME) ? 1 : 0, first, interval, 0,
	                    out)) < 0)
		return e;
	if (old) {
		timespec_of(out[0], &old->it_value);
		timespec_of(out[1], &old->it_interval);
	}
	return 0;
}

static long interval_timer(long which, const struct itimerval *new, struct itimerval *old)
{
	long first = -1, interval = 0, out[10], e;

	if (which < ITIMER_REAL || which > ITIMER_PROF) return -EINVAL;
	if (new) {
		first = new->it_value.tv_sec * NS + new->it_value.tv_usec * 1000;
		interval = new->it_interval.tv_sec * NS + new->it_interval.tv_usec * 1000;
	}
	if ((e = clock_call(C_INTERVAL, which, first, interval, 0, 0, out)) < 0) return e;
	if (old) {
		old->it_value.tv_sec = out[0] / NS;
		old->it_value.tv_usec = out[0] % NS / 1000;
		old->it_interval.tv_sec = out[1] / NS;
		old->it_interval.tv_usec = out[1] % NS / 1000;
	}
	return 0;
}

static void timeval_of(long ns, struct timeval *tv)
{
	tv->tv_sec = ns / NS;
	tv->tv_usec = ns % NS / 1000;
}

hidden long __riscos_sys_time(long n, long a, long b, long c, long d, long e, long f)
{
	long clock, out[10], err;

	(void)e; (void)f;
	switch (n) {
	case SYS_clock_gettime:
		if ((clock = clock_of(a)) == -1) return -EINVAL;
		if (fast_now(clock, &out[0])) {
			timespec_of(out[0], (struct timespec *)b);
			return 0;
		}
		if ((err = clock_call(C_READ, clock, 0, 0, 0, 0, out)) < 0) return err;
		timespec_of(out[0], (struct timespec *)b);
		return 0;
	case SYS_gettimeofday:              /* musl never asks; Linux-built code does */
		if (a) timeval_of(now(CLOCK_REALTIME), (struct timeval *)a);
		if (b) memset((void *)b, 0, 2 * sizeof(int));
		return 0;
	case SYS_clock_getres:
		if ((clock = clock_of(a)) == -1) return -EINVAL;
		if ((err = clock_call(C_RESOLUTION, clock, 0, 0, 0, 0, out)) < 0) return err;
		if (b) timespec_of(out[0], (struct timespec *)b);
		return 0;
	case SYS_clock_settime:
		if (a != CLOCK_REALTIME) return -EINVAL;
		if ((clock = ns_of((const struct timespec *)b)) < 0) return -EINVAL;
		return clock_call(C_SET, CLOCK_REALTIME, clock, 0, 0, 0, NULL);
	case SYS_settimeofday: {
		const struct timeval *tv = (const struct timeval *)a;
		if (tv == NULL) return 0;
		return clock_call(C_SET, CLOCK_REALTIME, tv->tv_sec * NS + tv->tv_usec * 1000, 0, 0, 0,
		                  NULL);
	}
	case SYS_clock_nanosleep:
		return sleep_(a, b, (const struct timespec *)c, (struct timespec *)d);
	case SYS_nanosleep:
		return sleep_(CLOCK_MONOTONIC, 0, (const struct timespec *)a, (struct timespec *)b);
	case SYS_timer_create:
		return timer_create_(a, (const struct sigevent *)b, (int *)c);
	case SYS_timer_settime:
		return timer_set(a, b, (const struct itimerspec *)c, (struct itimerspec *)d);
	case SYS_timer_gettime:
		if ((err = clock_call(C_TIMERREAD, a, 0, 0, 0, 0, out)) < 0) return err;
		timespec_of(out[0], &((struct itimerspec *)b)->it_value);
		timespec_of(out[1], &((struct itimerspec *)b)->it_interval);
		return 0;
	case SYS_timer_getoverrun:
		if ((err = clock_call(C_TIMERREAD, a, 0, 0, 0, 0, out)) < 0) return err;
		return out[2];
	case SYS_timer_delete:
		return clock_call(C_TIMERDELETE, a, 0, 0, 0, 0, NULL);
	case SYS_setitimer:
		return interval_timer(a, (const struct itimerval *)b, (struct itimerval *)c);
	case SYS_getitimer:
		return interval_timer(a, NULL, (struct itimerval *)b);
	case SYS_times: {
		/* The task's CPU time as user time, in the 100 ticks a second
		 * of sysconf(_SC_CLK_TCK); system time is not kept apart. */
		struct tms *t = (struct tms *)a;
		if (t) {
			memset(t, 0, sizeof *t);
			t->tms_utime = now(CLOCK_PROCESS_CPUTIME_ID) / (NS / 100);
			t->tms_cutime = __riscos_children_cpu_ns() / (NS / 100);
		}
		return now(CLOCK_MONOTONIC) / (NS / 100);
	}
	case SYS_getrusage: {
		struct rusage *ru = (struct rusage *)b;
		memset(ru, 0, sizeof *ru);
		if (a == RUSAGE_SELF) timeval_of(now(CLOCK_PROCESS_CPUTIME_ID), &ru->ru_utime);
		else if (a == RUSAGE_THREAD) timeval_of(now(CLOCK_THREAD_CPUTIME_ID), &ru->ru_utime);
		else if (a == RUSAGE_CHILDREN) timeval_of(__riscos_children_cpu_ns(), &ru->ru_utime);
		else return -EINVAL;
		return 0;
	}
	default:
		/* adjtimex, clock_adjtime. */
		return -ENOSYS;
	}
}
