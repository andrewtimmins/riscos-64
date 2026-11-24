/* A thread's CPU set in its attributes (glibc's pthread_attr_setaffinity_np,
 * ldso/riscos64/glibc_pthread.c), applied by pthread_create
 * (src/thread/riscos64) before the thread runs.  Kept in words of
 * pthread_attr_t that musl does not use: the mask (CPUs below 64, as
 * OS_Thread's are) in __s[5], and in __i[12] a mark that says it was set.
 * The mark is a value, not merely non-zero, so attributes that were never
 * given a CPU set never have one applied, even where a program copied
 * them from something other than pthread_attr_init's zeroed block. */
#ifndef PTHREAD_CPUS_H
#define PTHREAD_CPUS_H

#include <stddef.h>

#define _a_cpumask     __u.__s[5]
#define _a_cpumask_set __u.__i[12]
#define PTHREAD_CPUS_MARK 0x53555043   /* "CPUS" */

/* musl's own attribute words (pthread_impl.h: __s[0..2] and
 * __i[3*__SU+0..3]) end at byte 40; ours start there. */
_Static_assert(offsetof(pthread_attr_t, __u.__s[5]) == 40, "the CPU mask's word");
_Static_assert(offsetof(pthread_attr_t, __u.__i[12]) == 48, "the CPU mark's word");
_Static_assert(sizeof(pthread_attr_t) >= 56, "room for both");

static inline int __pthread_attr_has_cpus(const pthread_attr_t *a)
{
	return a->_a_cpumask_set == PTHREAD_CPUS_MARK;
}

static inline void __pthread_attr_set_cpus(pthread_attr_t *a, unsigned long mask)
{
	a->_a_cpumask = mask;
	a->_a_cpumask_set = PTHREAD_CPUS_MARK;
}

static inline void __pthread_attr_clear_cpus(pthread_attr_t *a)
{
	a->_a_cpumask = 0;
	a->_a_cpumask_set = 0;
}

#endif
