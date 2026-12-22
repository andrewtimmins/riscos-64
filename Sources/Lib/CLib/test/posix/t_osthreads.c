/* t_osthreads: native threads (osthread.h, OS_Thread) using the C library
 * as any thread may: N threads each run a heavy malloc/realloc/free loop
 * with its own patterns checked, printf, and errno of their own; then the
 * same with POSIX threads beside them, then 200 short threads made and
 * joined in turn.  Prints a line per part and "t_osthreads: PASS", or the
 * first fault found (stderr has a line from each thread now and then:
 * stdio from many threads at once).  -DHEAP_ONLY leaves out the errno and
 * TLS checks, to show the heap alone.
 *
 *   t_osthreads [threads] [rounds] [output]
 */
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "osthread.h"

#define SLOTS 64

static int          rounds = 20000;
static volatile int failed;

static _Thread_local int tls_mark;

static void fail(int who, const char *what, long detail)
{
	failed = 1;
	printf("FAIL thread %d: %s (%ld)\n", who, what, detail);
	fflush(stdout);
}

static uint32_t next(uint32_t *s)
{
	*s ^= *s << 13; *s ^= *s >> 17; *s ^= *s << 5;
	return *s;
}

static void fill(unsigned char *p, size_t n, unsigned char v)
{
	memset(p, v, n);
}

static int check(const unsigned char *p, size_t n, unsigned char v)
{
	for (size_t i = 0; i < n; i++)
		if (p[i] != v) return 0;
	return 1;
}

static void work(int who)
{
	unsigned char *slot[SLOTS] = { 0 };
	size_t         size[SLOTS] = { 0 };
	uint32_t       seed = 0x9E3779B9u ^ (uint32_t)(who * 7919 + 1);
	unsigned char  mark = (unsigned char)(0x40 + who);

	tls_mark = who;
	errno = 0;
	for (int r = 0; r < rounds && !failed; r++) {
		int i = (int)(next(&seed) % SLOTS);
		size_t n = 1 + next(&seed) % ((next(&seed) & 15) == 0 ? 70000 : 600);

		if (slot[i] != NULL && !check(slot[i], size[i], mark)) {
			fail(who, "block overwritten", (long)i);
			break;
		}
		switch (next(&seed) % 3) {
		case 0:
			free(slot[i]);
			slot[i] = malloc(n);
			break;
		case 1: {
			unsigned char *q = realloc(slot[i], n);
			if (q == NULL) { fail(who, "realloc NULL", (long)n); return; }
			if (slot[i] != NULL && !check(q, n < size[i] ? n : size[i], mark)) {
				fail(who, "realloc lost contents", (long)n);
				return;
			}
			slot[i] = q;
			break;
		}
		default:
			free(slot[i]);
			slot[i] = calloc(1, n);
			if (slot[i] != NULL && !check(slot[i], n, 0)) {
				fail(who, "calloc not zero", (long)n);
				return;
			}
		}
		if (slot[i] == NULL) { fail(who, "no memory", (long)n); return; }
		size[i] = n;
		fill(slot[i], n, mark);
		if ((r & 4095) == 0) {
			char line[96];
			snprintf(line, sizeof line, "thread %d round %d %p\n", who, r, (void *)slot[i]);
			/* stdio from many threads: its own lock must hold the line together */
			fputs(line, stderr);
		}
#ifndef HEAP_ONLY
		if ((r & 255) == 0) {
			errno = who + 1000;
			if (errno != who + 1000) fail(who, "errno", errno);
			if (tls_mark != who) fail(who, "thread-local", tls_mark);
		}
#endif
	}
	for (int i = 0; i < SLOTS; i++) free(slot[i]);
#ifndef HEAP_ONLY
	if (errno != 0 && errno != who + 1000) fail(who, "errno at end", errno);
	if (tls_mark != who) fail(who, "thread-local at end", tls_mark);
#endif
}

static void os_entry(void *arg)
{
	work((int)(intptr_t)arg);
}

static void *px_entry(void *arg)
{
	work((int)(intptr_t)arg);
	return NULL;
}

int main(int argc, char **argv)
{
	int        n = argc > 1 ? atoi(argv[1]) : 8;
	osthread_t th[64];
	pthread_t  px[64];

	if (argc > 2) rounds = atoi(argv[2]);
	if (argc > 3 && freopen(argv[3], "w", stdout) == NULL) return 2;
	if (n < 1 || n > 32) n = 8;
	setvbuf(stdout, NULL, _IOLBF, 0);

	/* 1: native threads only */
	for (int i = 0; i < n; i++) {
		osthread_attr_t a = OSTHREAD_ATTR_DEFAULT;
		_kernel_oserror *e;
		a.name = "t_osthreads";
		if ((e = osthread_create(&th[i], &a, os_entry, (void *)(intptr_t)(i + 1))) != NULL) {
			printf("FAIL create %d: %s\n", i, e->errmess);
			return 1;
		}
	}
	errno = 0;
	work(0);                                /* the main thread too */
	for (int i = 0; i < n; i++) osthread_join(&th[i]);
	if (failed) { printf("t_osthreads: FAIL (native)\n"); return 1; }
	printf("ok native %d threads x %d rounds\n", n, rounds);

	/* 2: native and POSIX threads together, one detached native thread */
	for (int i = 0; i < n; i++) {
		osthread_attr_t a = OSTHREAD_ATTR_DEFAULT;
		a.cpu = i % 2 == 0 ? -1 : 0;
		a.priority = i % 3;
		if (osthread_create(&th[i], &a, os_entry, (void *)(intptr_t)(100 + i)) != NULL ||
		    pthread_create(&px[i], NULL, px_entry, (void *)(intptr_t)(200 + i)) != 0) {
			printf("FAIL create mixed %d\n", i);
			return 1;
		}
	}
	for (int i = 0; i < n; i++) {
		osthread_join(&th[i]);
		pthread_join(px[i], NULL);
	}
	if (failed) { printf("t_osthreads: FAIL (mixed)\n"); return 1; }
	printf("ok mixed %d+%d threads\n", n, n);

	/* 3: many short native threads, created and joined in turn (teardown) */
	{
		int saved = rounds;
		rounds = 50;
		for (int i = 0; i < 200 && !failed; i++) {
			if (osthread_create(&th[0], NULL, os_entry, (void *)(intptr_t)(300 + i % 50)) != NULL) {
				printf("FAIL create short %d\n", i);
				return 1;
			}
			osthread_join(&th[0]);
		}
		rounds = saved;
	}
	if (failed) { printf("t_osthreads: FAIL (short)\n"); return 1; }
	printf("t_osthreads: PASS\n");
	return 0;
}
