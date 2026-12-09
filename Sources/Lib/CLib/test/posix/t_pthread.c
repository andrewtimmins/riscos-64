/* pthreads: a bounded queue with a mutex and two condition variables,
 * four producers and four consumers; join values; once; thread-local
 * storage; a detached thread; a recursive mutex; pthread_cancel, of a
 * thread in pause() and of threads in pthread_cond_wait and
 * pthread_cond_timedwait (libstdc++'s condition_variable 103382.cc). */
#define _GNU_SOURCE
#include "common.h"
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <time.h>
#include <unistd.h>

enum { PRODUCERS = 4, CONSUMERS = 4, EACH = 5000, SLOTS = 16 };

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t not_full = PTHREAD_COND_INITIALIZER, not_empty = PTHREAD_COND_INITIALIZER;
static long queue[SLOTS];
static int head, tail, count, producers_left = PRODUCERS;
static __thread long mine = -1;
static pthread_once_t once = PTHREAD_ONCE_INIT;
static int once_runs;

static void once_fn(void) { once_runs++; }

static void *producer(void *arg)
{
	long base = (long)arg * EACH;
	pthread_once(&once, once_fn);
	mine = (long)arg;
	for (long i = 1; i <= EACH; i++) {
		pthread_mutex_lock(&lock);
		while (count == SLOTS) pthread_cond_wait(&not_full, &lock);
		queue[tail] = base + i;
		tail = (tail + 1) % SLOTS;
		count++;
		pthread_cond_signal(&not_empty);
		pthread_mutex_unlock(&lock);
	}
	pthread_mutex_lock(&lock);
	producers_left--;
	pthread_cond_broadcast(&not_empty);
	pthread_mutex_unlock(&lock);
	return (void *)(mine * 100);
}

static void *consumer(void *arg)
{
	long sum = 0;
	(void)arg;
	for (;;) {
		pthread_mutex_lock(&lock);
		while (count == 0 && producers_left > 0) pthread_cond_wait(&not_empty, &lock);
		if (count == 0) { pthread_mutex_unlock(&lock); break; }
		sum += queue[head];
		head = (head + 1) % SLOTS;
		count--;
		pthread_cond_signal(&not_full);
		pthread_mutex_unlock(&lock);
	}
	return (void *)sum;
}

static volatile int detached_ran;
static void *detached(void *arg) { (void)arg; detached_ran = 1; return NULL; }

static void *sleeper(void *arg)
{
	(void)arg;
	for (;;) pause();           /* a cancellation point */
	return NULL;
}

/* A thread cancelled in a condition variable wait.  POSIX: the mutex is
 * held again before the cleanup handlers run.  Until 12/11/2026 the
 * cancellation, coming in the SWI's window (riscos64 swi_cp.s), gave the
 * futex wait EIO, and the wait began again, no longer cancellable. */
static pthread_mutex_t cv_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static volatile int cv_waiting, cv_cleanup_held;

static void cv_cleanup(void *arg)
{
	(void)arg;
	cv_cleanup_held = pthread_mutex_trylock(&cv_lock) == EBUSY;   /* ours: held */
	pthread_mutex_unlock(&cv_lock);
}

static void *cv_waiter(void *arg)
{
	long timed = (long)arg;
	pthread_mutex_lock(&cv_lock);
	cv_waiting = 1;
	pthread_cleanup_push(cv_cleanup, NULL);
	for (;;) {
		if (timed) {
			struct timespec ts;
			clock_gettime(CLOCK_REALTIME, &ts);
			ts.tv_sec += 60;
			pthread_cond_timedwait(&cv, &cv_lock, &ts);
		} else
			pthread_cond_wait(&cv, &cv_lock);
	}
	pthread_cleanup_pop(0);
	return NULL;
}

/* rounds of each kind, half let into the wait, half cancelled as they go
 * into it; 0 if each ended within 5 s, else which round hung. */
static int cancel_waits(long timed, int rounds)
{
	for (int i = 0; i < rounds; i++) {
		pthread_t t;
		struct timespec limit;
		void *r = NULL;
		int e;
		cv_waiting = 0;
		cv_cleanup_held = 0;
		if (pthread_create(&t, NULL, cv_waiter, (void *)timed) != 0) return 1000 + i;
		if (i % 2 == 0) {
			while (!cv_waiting) sched_yield();
			pthread_mutex_lock(&cv_lock);    /* it is in the wait: the mutex is free */
			pthread_mutex_unlock(&cv_lock);
			usleep(1000);
		}
		pthread_cancel(t);
		clock_gettime(CLOCK_REALTIME, &limit);
		limit.tv_sec += 5;
		if ((e = pthread_timedjoin_np(t, &r, &limit)) != 0) {
			printf("cancel in cond%s wait, round %d: not ended in 5 s (%d)\n",
			       timed ? " timed" : "", i, e);
			return 1 + i;
		}
		if (r != PTHREAD_CANCELED || (cv_waiting && !cv_cleanup_held)) {
			printf("cancel in cond%s wait, round %d: result %p, mutex held %d\n",
			       timed ? " timed" : "", i, r, cv_cleanup_held);
			return 1 + i;
		}
	}
	return 0;
}

static void *by_pid(void *arg)
{
	cpu_set_t set;
	struct sched_param param;
	long bad = 0;

	(void)arg;
	CPU_ZERO(&set);
	if (sched_getaffinity(getpid(), sizeof set, &set) != 0 || CPU_COUNT(&set) < 1) bad |= 1;
	if (sched_setaffinity(0, sizeof set, &set) != 0) bad |= 2;
	if (sched_getparam(getpid(), &param) != 0) bad |= 4;
	if (sched_getscheduler(getpid()) != SCHED_OTHER) bad |= 8;
	if (sched_getaffinity(0x7ffffff0, sizeof set, &set) != -1 || errno != ESRCH) bad |= 16;
	return (void *)bad;
}

int main(int argc, char **argv)
{
	pthread_t p[PRODUCERS], c[CONSUMERS], d, s;
	long total = 0, expect = 0;

	test_start(argc, argv);
	mine = 999;
	for (long i = 0; i < CONSUMERS; i++) {
		CHECK(pthread_create(&c[i], NULL, consumer, NULL) == 0);
	}
	for (long i = 0; i < PRODUCERS; i++) CHECK(pthread_create(&p[i], NULL, producer, (void *)i) == 0);
	for (long i = 0; i < PRODUCERS; i++) {
		void *r;
		CHECK(pthread_join(p[i], &r) == 0);
		CHECK((long)r == i * 100);
	}
	for (long i = 0; i < CONSUMERS; i++) {
		void *r;
		CHECK(pthread_join(c[i], &r) == 0);
		total += (long)r;
	}
	for (long i = 0; i < PRODUCERS * EACH; i++) expect += i + 1;
	printf("sum %ld expected %ld\n", total, expect);
	CHECK(total == expect);
	printf("once ran %d time, main's TLS %ld\n", once_runs, mine);
	CHECK(pthread_create(&d, NULL, detached, NULL) == 0);
	CHECK(pthread_detach(d) == 0);
	for (int i = 0; i < 200 && !detached_ran; i++) usleep(1000);
	CHECK(detached_ran);
	{
		pthread_mutexattr_t a;
		pthread_mutex_t r;
		pthread_mutexattr_init(&a);
		pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE);
		pthread_mutex_init(&r, &a);
		CHECK(pthread_mutex_lock(&r) == 0 && pthread_mutex_lock(&r) == 0);
		CHECK(pthread_mutex_trylock(&r) == 0);
		CHECK(pthread_mutex_unlock(&r) == 0 && pthread_mutex_unlock(&r) == 0 &&
		      pthread_mutex_unlock(&r) == 0);
		CHECK(pthread_mutex_unlock(&r) != 0);
	}
	{
		void *r;
		CHECK(pthread_create(&s, NULL, sleeper, NULL) == 0);
		usleep(20000);
		CHECK(pthread_cancel(s) == 0);
		CHECK(pthread_join(s, &r) == 0);
		CHECK(r == PTHREAD_CANCELED);
		printf("cancelled: %s\n", r == PTHREAD_CANCELED ? "yes" : "no");
	}
	{
		int a = cancel_waits(0, 40), b = cancel_waits(1, 40);
		printf("cancelled in a condition variable wait: %s, timed: %s\n",
		       a == 0 ? "yes" : "no", b == 0 ? "yes" : "no");
		CHECK(a == 0 && b == 0);
	}
	{
		/* The process id names the process's first thread, as on Linux:
		 * .NET's runtime reads the process's affinity so from each thread
		 * it starts, and sets it on itself (tvsext, 09/12/2026). */
		pthread_t t;
		void *r = NULL;
		CHECK(pthread_create(&t, NULL, by_pid, NULL) == 0);
		CHECK(pthread_join(t, &r) == 0);
		printf("affinity and policy by process id, from a second thread: %s\n",
		       r == NULL ? "yes" : "no");
		CHECK(r == NULL);
	}
	return test_end("t_pthread");
}
