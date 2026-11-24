/* cpustest: riscos64/syscalls/src/internal/pthread_cpus.h, the CPU set kept
 * in pthread_attr_t (CLib's own layout, include/alltypes.h.in), on the host.
 * Attributes that were never given a CPU set must never read as having
 * one, whatever else is in their words: pthread_create applies a set only
 * then (src/thread/riscos64/pthread_create.c). */
#include <stdio.h>
#include <string.h>

typedef struct { union { int __i[16]; volatile int __vi[16]; unsigned long __s[8]; } __u; } pthread_attr_t;
#include "../../riscos64/syscalls/src/internal/pthread_cpus.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("cpustest: FAIL %s (line %d)\n", #c, __LINE__); fails++; } } while (0)

int main(void)
{
	pthread_attr_t a;
	int i;

	/* pthread_attr_init's block (zeroed, then musl's own words set). */
	memset(&a, 0, sizeof a);
	a.__u.__s[0] = 131072; a.__u.__s[1] = 8192;
	CHECK(!__pthread_attr_has_cpus(&a));

	/* musl's own words, all set, never read as a CPU set. */
	memset(&a, 0, sizeof a);
	for (i = 0; i < 10; i++) a.__u.__i[i] = -1;
	CHECK(!__pthread_attr_has_cpus(&a));

	/* Words never initialised: every byte pattern but the mark is "none". */
	memset(&a, 0xA5, sizeof a);
	CHECK(!__pthread_attr_has_cpus(&a));
	memset(&a, 0xFF, sizeof a);
	CHECK(!__pthread_attr_has_cpus(&a));
	memset(&a, 0, sizeof a);
	a.__u.__i[12] = 1;   /* the first version's flag */
	CHECK(!__pthread_attr_has_cpus(&a));

	/* Set, read back, cleared. */
	memset(&a, 0, sizeof a);
	__pthread_attr_set_cpus(&a, 0x4);
	CHECK(__pthread_attr_has_cpus(&a));
	CHECK(a._a_cpumask == 0x4);
	for (i = 0; i < 10; i++) CHECK(a.__u.__i[i] == 0);   /* musl's words untouched */
	__pthread_attr_clear_cpus(&a);
	CHECK(!__pthread_attr_has_cpus(&a));

	if (!fails) printf("cpustest: all passed\n");
	return fails != 0;
}
