/* glibc's front door: the thread calls glibc has and musl does not
 * (Doc.Plans.LinuxBinaries 2.2).  The clock forms (glibc 2.30) wait
 * against a stated clock; ours wait against the cond's own clock or
 * CLOCK_REALTIME, so the deadline is moved onto that clock first.  In
 * libc.so only (ldso/riscos64). */

#define _GNU_SOURCE
#include <errno.h>
#include <semaphore.h>
#include <time.h>
#include "pthread_impl.h"

/* The deadline abs on clock from, as a deadline on clock to. */
static int move_deadline(clockid_t from, const struct timespec *abs, clockid_t to,
                         struct timespec *out)
{
	struct timespec a, b;
	long long ns;
	if (from != CLOCK_REALTIME && from != CLOCK_MONOTONIC) return EINVAL;
	if (abs->tv_nsec < 0 || abs->tv_nsec >= 1000000000L) return EINVAL;
	if (from == to) {
		*out = *abs;
		return 0;
	}
	clock_gettime(from, &a);
	clock_gettime(to, &b);
	ns = (long long)(abs->tv_sec - a.tv_sec) * 1000000000LL + (abs->tv_nsec - a.tv_nsec)
	   + b.tv_nsec;
	out->tv_sec = b.tv_sec + ns / 1000000000LL;
	out->tv_nsec = ns % 1000000000LL;
	if (out->tv_nsec < 0) {
		out->tv_nsec += 1000000000L;
		out->tv_sec--;
	}
	return 0;
}

int pthread_cond_clockwait(pthread_cond_t *restrict c, pthread_mutex_t *restrict m,
                           clockid_t clk, const struct timespec *restrict abs)
{
	struct timespec t;
	int e = move_deadline(clk, abs, c->_c_clock, &t);
	return e ? e : pthread_cond_timedwait(c, m, &t);
}

int pthread_mutex_clocklock(pthread_mutex_t *restrict m, clockid_t clk,
                            const struct timespec *restrict abs)
{
	struct timespec t;
	int e = move_deadline(clk, abs, CLOCK_REALTIME, &t);
	return e ? e : pthread_mutex_timedlock(m, &t);
}

int pthread_rwlock_clockrdlock(pthread_rwlock_t *restrict rw, clockid_t clk,
                               const struct timespec *restrict abs)
{
	struct timespec t;
	int e = move_deadline(clk, abs, CLOCK_REALTIME, &t);
	return e ? e : pthread_rwlock_timedrdlock(rw, &t);
}

int pthread_rwlock_clockwrlock(pthread_rwlock_t *restrict rw, clockid_t clk,
                               const struct timespec *restrict abs)
{
	struct timespec t;
	int e = move_deadline(clk, abs, CLOCK_REALTIME, &t);
	return e ? e : pthread_rwlock_timedwrlock(rw, &t);
}

int pthread_clockjoin_np(pthread_t th, void **ret, clockid_t clk, const struct timespec *abs)
{
	struct timespec t;
	int e;
	if (!abs) return pthread_join(th, ret);
	e = move_deadline(clk, abs, CLOCK_REALTIME, &t);
	return e ? e : pthread_timedjoin_np(th, ret, &t);
}

int sem_clockwait(sem_t *restrict s, clockid_t clk, const struct timespec *restrict abs)
{
	struct timespec t;
	int e = move_deadline(clk, abs, CLOCK_REALTIME, &t);
	if (e) return errno = e, -1;
	return sem_timedwait(s, &t);
}

/* The old single-address stack calls: the address is the stack's top, as
 * ours keeps it. */
int pthread_attr_setstackaddr(pthread_attr_t *a, void *addr)
{
	a->_a_stackaddr = (size_t)addr;
	return 0;
}

int pthread_attr_getstackaddr(const pthread_attr_t *restrict a, void **restrict addr)
{
	*addr = (void *)a->_a_stackaddr;
	return 0;
}

/* The _np spellings of POSIX's. */
int pthread_mutexattr_setkind_np(pthread_mutexattr_t *a, int kind)
{
	return pthread_mutexattr_settype(a, kind);
}

int pthread_mutexattr_getkind_np(const pthread_mutexattr_t *restrict a, int *restrict kind)
{
	return pthread_mutexattr_gettype(a, kind);
}

int pthread_mutexattr_setrobust_np(pthread_mutexattr_t *a, int r)
{
	return pthread_mutexattr_setrobust(a, r);
}

int pthread_mutexattr_getrobust_np(const pthread_mutexattr_t *restrict a, int *restrict r)
{
	return pthread_mutexattr_getrobust(a, r);
}

int pthread_mutex_consistent_np(pthread_mutex_t *m)
{
	return pthread_mutex_consistent(m);
}

/* Reader or writer preference: ours has one policy, so any is accepted
 * and the default is what is answered. */
int pthread_rwlockattr_setkind_np(pthread_rwlockattr_t *a, int pref)
{
	(void)a;
	return pref < 0 || pref > 2 ? EINVAL : 0;
}

int pthread_rwlockattr_getkind_np(const pthread_rwlockattr_t *restrict a, int *restrict pref)
{
	(void)a;
	*pref = 0;
	return 0;
}

void pthread_kill_other_threads_np(void) { }

/* glibc's CPU sets in thread attributes (glibc 2.32 and 2.34): the CPUs a
 * thread made with the attributes may run on, set before it runs (our
 * pthread_create, src/thread/riscos64).  CLib's CPUs are those of one
 * unsigned long (OS_Thread's CPU numbers are below 64), kept in words of
 * pthread_attr_t that musl does not use; a set naming a CPU past that is
 * refused, as glibc refuses one past the kernel's.  OS_Thread ties a
 * thread to one CPU or to all of them, so pthread_create fails (EINVAL)
 * for any other set, as sched_setaffinity does. */
#define _a_cpumask __u.__s[5]
#define _a_cpumask_set __u.__i[12]

int pthread_attr_setaffinity_np(pthread_attr_t *a, size_t size, const cpu_set_t *set)
{
	const unsigned char *b = (const unsigned char *)set;
	unsigned long m = 0;
	size_t i;
	if (!set || !size) {
		a->_a_cpumask_set = 0;
		a->_a_cpumask = 0;
		return 0;
	}
	for (i = 0; i < size; i++) {
		if (i >= sizeof m) {
			if (b[i]) return EINVAL;
		} else {
			m |= (unsigned long)b[i] << (8 * i);
		}
	}
	a->_a_cpumask = m;
	a->_a_cpumask_set = 1;
	return 0;
}

int pthread_attr_getaffinity_np(const pthread_attr_t *a, size_t size, cpu_set_t *set)
{
	unsigned char *b = (unsigned char *)set;
	unsigned long m;
	size_t i;
	if (a->_a_cpumask_set) {
		m = a->_a_cpumask;
	} else {
		/* None given: every CPU, as glibc reports. */
		m = 0;
		if (__syscall(SYS_sched_getaffinity, 0, sizeof m, &m) < 0) m = ~0ul;
	}
	for (i = 0; i < size; i++) b[i] = i < sizeof m ? (unsigned char)(m >> (8 * i)) : 0;
	if (size < sizeof m && (m >> (8 * size))) return EINVAL;
	return 0;
}
