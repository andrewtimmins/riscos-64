/* quietexittest: tasks and threads ending at once, and a quiet CPU after it
 * (22/12/2026: when !Web's launcher ended, seven engine tasks ended together
 * and CPU 0 took a data abort inside the watchdog's report of a quiet CPU 1:
 * the report walked the frame records CPU 1's last interrupt had found, on
 * the kernel stack of a thread that had ended since, which stack_free had
 * unmapped; Kernel c.watchdog report_quiet, h.stacks stack_record_readable).
 *
 *   quietexittest exit [ROUNDS [CHILDREN [THREADS]]]
 *       each round forks CHILDREN (8) tasks of THREADS (4) threads each, all
 *       waiting on one pipe; the pipe is closed and every task ends at once
 *       (exit with its other threads still in their reads), and the round
 *       waits for them all.  ROUNDS (200).  "round N" every 20, then
 *       "exit: N rounds, M tasks ended" and status 0, or the failure.
 *
 *   quietexittest quiet [ROUNDS]
 *       the abort itself, made to happen: on CPU 1, thread A stays inside a
 *       SWI (TestSMP_Busy, 50 ms), so that CPU 1's interrupts find it on its
 *       kernel stack, and ends; 16 other threads have just ended, so that the
 *       kernel's kept stacks (KEPT_MAX, c.stacks) are full and A's is
 *       unmapped; thread B, waiting on CPU 1 for A to end, then masks CPU 1's
 *       interrupts for 5.5 s (TestSMP_Quiet), and the watchdog reports CPU 1
 *       quiet with A's frame records as the last it knows.  An unfixed kernel
 *       takes a data abort on CPU 0 and restarts; a fixed one says the report
 *       and carries on.  ROUNDS (5), each in a task of its own.  "quiet: N
 *       rounds" and status 0.
 *       Needs the TestSMP module (in the Virt image's ROM) and 2 CPUs or more.
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define TESTSMP_BASE 0xCFF40ul
#define TESTSMP_BUSY (TESTSMP_BASE + 0x09)
#define TESTSMP_QUIET (TESTSMP_BASE + 0x0D)
#define X_BIT 0x20000ul

/* A SWI with R0, X form; returns 0 or the error block's address. */
static unsigned long swi0(unsigned long number, unsigned long r0)
{
	register unsigned long x0 __asm__("x0") = r0;
	register unsigned long x10 __asm__("x10") = number | X_BIT;
	unsigned long nzcv;

	__asm__ volatile("svc #0\n\tmrs %1, nzcv"
	                 : "+r"(x0), "=r"(nzcv)
	                 : "r"(x10)
	                 : "x1", "x2", "x3", "x4", "x5", "x6", "x7", "x8", "x9", "memory", "cc");
	return (nzcv & (1ul << 28)) ? x0 : 0;     /* V set: an error */
}

static void pause_ms(long ms)
{
	struct timespec t = { ms / 1000, (ms % 1000) * 1000000L };

	while (nanosleep(&t, &t) != 0 && errno == EINTR)
		;
}

static int pin(int cpu)
{
	cpu_set_t set;

	CPU_ZERO(&set);
	CPU_SET(cpu, &set);
	if (sched_setaffinity(0, sizeof set, &set) != 0)
		return -1;
	sched_yield();                           /* onto that CPU now */
	return 0;
}

/* --- exit ----------------------------------------------------------------- */

static int pipe_read_end;

static void *reader(void *arg)
{
	char c;

	(void)arg;
	(void)read(pipe_read_end, &c, 1);          /* never returns: the task ends first */
	return NULL;
}

static void child(int threads)
{
	pthread_t t;
	char      c;

	for (int i = 1; i < threads; i++)
		if (pthread_create(&t, NULL, reader, NULL) != 0)
			_exit(3);
	(void)read(pipe_read_end, &c, 1);          /* end of file: the parent closed it */
	exit(0);                                   /* every thread ends with the task */
}

static int run_exit(int rounds, int children, int threads)
{
	long ended = 0;

	for (int r = 1; r <= rounds; r++) {
		int   p[2];
		pid_t pids[64];

		if (children > 64)
			children = 64;
		if (pipe(p) != 0) {
			printf("exit: round %d: pipe: %s\n", r, strerror(errno));
			return 1;
		}
		pipe_read_end = p[0];
		for (int i = 0; i < children; i++) {
			pids[i] = fork();
			if (pids[i] < 0) {
				printf("exit: round %d: fork %d: %s\n", r, i, strerror(errno));
				return 1;
			}
			if (pids[i] == 0) {
				close(p[1]);
				child(threads);
			}
		}
		close(p[0]);
		pause_ms(30);                          /* until each has its threads in their reads */
		close(p[1]);                           /* and now all of them end */
		for (int i = 0; i < children; i++) {
			int status;

			if (waitpid(pids[i], &status, 0) != pids[i]) {
				printf("exit: round %d: waitpid %d: %s\n", r, (int)pids[i], strerror(errno));
				return 1;
			}
			if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
				printf("exit: round %d: task %d ended with status &%X\n", r, (int)pids[i], status);
				return 1;
			}
			ended++;
		}
		if (r % 20 == 0) {
			printf("round %d\n", r);
			fflush(stdout);
		}
	}
	printf("exit: %d rounds, %ld tasks ended\n", rounds, ended);
	return 0;
}

/* --- quiet ---------------------------------------------------------------- */

#define FILLERS 16

static pthread_barrier_t fillers_go;
static volatile int      a_go;
static volatile unsigned long a_error, b_error;

static void *filler(void *arg)
{
	(void)arg;
	pthread_barrier_wait(&fillers_go);
	return NULL;
}

static void *thread_a(void *arg)
{
	(void)arg;
	if (pin(1) != 0)
		return (void *)1;
	while (!a_go)
		sched_yield();
	a_error = swi0(TESTSMP_BUSY, 50000);       /* 50 ms inside, interrupts on */
	return NULL;                               /* and ends, its last interrupts on its stack */
}

static void *thread_b(void *arg)
{
	pthread_t a = *(pthread_t *)arg;

	if (pin(1) != 0)
		return (void *)1;
	(void)pthread_join(a, NULL);               /* until A has ended on this CPU */
	b_error = swi0(TESTSMP_QUIET, 5500);       /* CPU 1 quiet for 5.5 s */
	return NULL;
}

static int run_quiet(int rounds)
{
	if (sysconf(_SC_NPROCESSORS_ONLN) < 3) {
		printf("quiet: needs 3 CPUs\n");
		return 1;
	}
	if (pin(2) != 0) {
		printf("quiet: cannot tie the main thread to CPU 2\n");
		return 1;
	}
	for (int r = 1; r <= rounds; r++) {
		pthread_t f[FILLERS], a, b;
		struct timespec t0, t1;

		a_go = 0;
		a_error = b_error = 0;
		pthread_barrier_init(&fillers_go, NULL, FILLERS + 1);
		for (int i = 0; i < FILLERS; i++)
			if (pthread_create(&f[i], NULL, filler, NULL) != 0) {
				printf("quiet: round %d: filler %d not made\n", r, i);
				return 1;
			}
		if (pthread_create(&a, NULL, thread_a, NULL) != 0 ||
		    pthread_create(&b, NULL, thread_b, &a) != 0) {
			printf("quiet: round %d: A or B not made\n", r);
			return 1;
		}
		pause_ms(100);                         /* A spinning on CPU 1, B waiting there */
		pthread_barrier_wait(&fillers_go);     /* the fillers end */
		for (int i = 0; i < FILLERS; i++)
			pthread_join(f[i], NULL);
		pthread_barrier_destroy(&fillers_go);
		pause_ms(50);                          /* reaped: the kept stacks full */
		clock_gettime(CLOCK_MONOTONIC, &t0);
		a_go = 1;
		pthread_join(b, NULL);                 /* B joined A */
		clock_gettime(CLOCK_MONOTONIC, &t1);
		if (a_error != 0 || b_error != 0) {
			printf("quiet: round %d: TestSMP error (A &%lX, B &%lX): a TestSMP without Quiet?\n",
			       r, a_error, b_error);
			return 1;
		}
		printf("quiet: round %d, CPU 1 quiet for %ld ms\n", r,
		       (long)((t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000));
		fflush(stdout);
		pause_ms(2000);                        /* CPU 1 ticking again before the next */
	}
	printf("quiet: %d rounds\n", rounds);
	return 0;
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	if (argc >= 2 && strcmp(argv[1], "exit") == 0)
		return run_exit(argc > 2 ? atoi(argv[2]) : 200, argc > 3 ? atoi(argv[3]) : 8,
		                argc > 4 ? atoi(argv[4]) : 4);
	if (argc >= 2 && strcmp(argv[1], "quiet") == 0) {
		/* Each round in a task of its own: a task's first round is the one
		 * whose A is the last its CPU's interrupts found (in later ones, B
		 * takes an interrupt as it leaves its wait for A). */
		int rounds = argc > 2 ? atoi(argv[2]) : 5;

		for (int r = 1; r <= rounds; r++) {
			pid_t pid = fork();
			int   status;

			if (pid == 0)
				_exit(run_quiet(1));
			if (pid < 0 || waitpid(pid, &status, 0) != pid || !WIFEXITED(status) ||
			    WEXITSTATUS(status) != 0) {
				printf("quiet: round %d failed\n", r);
				return 1;
			}
		}
		printf("quiet: %d rounds, each in a task of its own\n", rounds);
		return 0;
	}
	printf("Syntax: quietexittest exit [rounds [children [threads]]] | quiet [rounds]\n");
	return 2;
}
