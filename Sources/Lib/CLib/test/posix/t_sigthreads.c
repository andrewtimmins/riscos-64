/* sigthreads: a process-directed signal in a program with threads, as an
 * SDL program has them.  The main thread has handlers for SIGTERM and
 * SIGINT (SDL's, which put SIGTERM and SIGINT into SDL_QUIT, and set
 * themselves again with signal() as they run); the program's other
 * threads block both, as SDL_CreateThread's do.  POSIX.1-2024 (2.4.1)
 * and Linux give a signal sent to the process to a thread that does not
 * block it: here only main, so main runs the handler and the program
 * goes on.  Sent by kill() to itself, by kill() from another task, and
 * by *Kill -TERM and *Kill -INT from another task; then with main busy
 * (not in a wait) when it comes, and with main in pthread_join.  Last,
 * the actions are the process's: one set in a worker is the one main
 * runs. */
#define _GNU_SOURCE
#include "common.h"
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <sys/wait.h>
#include <time.h>

#include "kernel.h"
#include "swis.h"

static volatile sig_atomic_t got_term, got_int, wrong_thread, by_worker_action;
static pthread_t main_thread;
static volatile int stop_workers;

static void handler(int sig)
{
	int saved = errno;
	if (!pthread_equal(pthread_self(), main_thread)) wrong_thread++;
	(void)signal(sig, handler);             /* as SDL_HandleSIG does */
	if (sig == SIGTERM) got_term++;
	if (sig == SIGINT) got_int++;
	errno = saved;
}

static void worker_handler(int sig)
{
	if (!pthread_equal(pthread_self(), main_thread)) wrong_thread++;
	if (sig == SIGTERM) by_worker_action++;
}

/* Workers: one asleep, one on a condition, one running. */
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cond = PTHREAD_COND_INITIALIZER;

static void *sleeper(void *arg)
{
	(void)arg;
	while (!stop_workers) {
		struct timespec ts = { 0, 20000000 };
		nanosleep(&ts, NULL);
	}
	return NULL;
}

static void *waiter(void *arg)
{
	(void)arg;
	pthread_mutex_lock(&lock);
	while (!stop_workers) pthread_cond_wait(&cond, &lock);
	pthread_mutex_unlock(&lock);
	return NULL;
}

static void *spinner(void *arg)
{
	volatile unsigned long n = 0;
	(void)arg;
	while (!stop_workers) n++;
	(void)n;
	return NULL;
}

/* Wait, in nanosleep, up to 5 s for *flag to reach want. */
static int wait_for(volatile sig_atomic_t *flag, int want)
{
	for (int i = 0; i < 500 && *flag < want; i++) {
		struct timespec ts = { 0, 10000000 };
		nanosleep(&ts, NULL);
	}
	return *flag >= want;
}

/* Another task sends sig to this one: by kill(), or by *Kill -<name>. */
static void from_outside(int sig, int by_command)
{
	pid_t me = getpid(), c = fork(), r;
	int st;

	if (c == 0) {
		if (by_command) {
			char cmd[64];
			snprintf(cmd, sizeof cmd, "Kill -%s %d", sig == SIGTERM ? "TERM" : "INT", (int)me);
			_exit(_swix(OS_CLI, _IN(0), cmd) == NULL ? 0 : 1);
		}
		_exit(kill(me, sig) == 0 ? 0 : 1);
	}
	CHECK(c > 0);
	/* A handler without SA_RESTART may end the wait: EINTR, as POSIX has it. */
	while ((r = waitpid(c, &st, 0)) == -1 && errno == EINTR)
		;
	CHECK(r == c);
	CHECK(WIFEXITED(st) && WEXITSTATUS(st) == 0);
}

static void *sender(void *arg)
{
	struct timespec ts = { 0, 100000000 };
	nanosleep(&ts, NULL);
	from_outside((int)(long)arg, 1);
	return NULL;
}

static void *set_action(void *arg)
{
	struct sigaction sa;
	(void)arg;
	memset(&sa, 0, sizeof sa);
	sa.sa_handler = worker_handler;
	sigaction(SIGTERM, &sa, NULL);
	return NULL;
}

/* A thread of the test's own, with SIGTERM and SIGINT blocked as the
 * workers have them, so that main is the only one that may take them. */
static int start_blocked(pthread_t *t, void *(*fn)(void *), void *arg)
{
	sigset_t both, old;
	int e;
	sigemptyset(&both);
	sigaddset(&both, SIGTERM);
	sigaddset(&both, SIGINT);
	pthread_sigmask(SIG_BLOCK, &both, &old);
	e = pthread_create(t, NULL, fn, arg);
	pthread_sigmask(SIG_SETMASK, &old, NULL);
	return e;
}

int main(int argc, char **argv)
{
	struct sigaction sa;
	sigset_t both, old;
	pthread_t w[3], s;
	int t = 0, i;

	test_start(argc, argv);
	main_thread = pthread_self();

	/* Handlers as SDL_InstallParachute sets them: only where the action
	 * was the default. */
	CHECK(sigaction(SIGTERM, NULL, &sa) == 0 && sa.sa_handler == SIG_DFL);
	memset(&sa, 0, sizeof sa);
	sa.sa_handler = handler;
	CHECK(sigaction(SIGTERM, &sa, NULL) == 0);
	CHECK(sigaction(SIGINT, &sa, NULL) == 0);

	/* The workers block both, as SDL_CreateThread's do; main does not. */
	sigemptyset(&both);
	sigaddset(&both, SIGTERM);
	sigaddset(&both, SIGINT);
	CHECK(pthread_sigmask(SIG_BLOCK, &both, &old) == 0);
	CHECK(pthread_create(&w[0], NULL, sleeper, NULL) == 0);
	CHECK(pthread_create(&w[1], NULL, waiter, NULL) == 0);
	CHECK(pthread_create(&w[2], NULL, spinner, NULL) == 0);
	CHECK(pthread_sigmask(SIG_SETMASK, &old, NULL) == 0);

	CHECK(kill(getpid(), SIGTERM) == 0);
	CHECK(wait_for(&got_term, ++t));
	CHECK(kill(getpid(), SIGINT) == 0);
	CHECK(wait_for(&got_int, 1));
	printf("kill() to itself: SIGTERM and SIGINT handled by main\n");

	from_outside(SIGTERM, 0);
	CHECK(wait_for(&got_term, ++t));
	from_outside(SIGINT, 0);
	CHECK(wait_for(&got_int, 2));
	printf("kill() from another task: handled by main\n");

	from_outside(SIGTERM, 1);
	CHECK(wait_for(&got_term, ++t));
	from_outside(SIGINT, 1);
	CHECK(wait_for(&got_int, 3));
	printf("*Kill -TERM and *Kill -INT from another task: handled by main\n");

	/* Main running, not waiting, as the signal comes. */
	CHECK(start_blocked(&s, sender, (void *)(long)SIGTERM) == 0);
	{
		volatile unsigned long n = 0;
		for (i = 0; i < 500 && got_term < t + 1; i++)
			for (unsigned long j = 0; j < 1000000; j++) n++;
		(void)n;
	}
	CHECK(pthread_join(s, NULL) == 0);
	CHECK(wait_for(&got_term, ++t));
	printf("*Kill -TERM while main runs: handled by main\n");

	/* Main in pthread_join as it comes: handled, and the join goes on. */
	CHECK(start_blocked(&s, sender, (void *)(long)SIGINT) == 0);
	CHECK(pthread_join(s, NULL) == 0);
	CHECK(wait_for(&got_int, 4));
	printf("*Kill -INT while main joins: handled by main\n");

	/* The actions are the process's: a worker's sigaction is main's. */
	CHECK(start_blocked(&s, set_action, NULL) == 0);
	CHECK(pthread_join(s, NULL) == 0);
	from_outside(SIGTERM, 1);
	CHECK(wait_for(&by_worker_action, 1));
	CHECK(got_term == t);
	printf("an action set in a worker is the process's\n");

	CHECK(wrong_thread == 0);
	stop_workers = 1;
	pthread_mutex_lock(&lock);
	pthread_cond_broadcast(&cond);
	pthread_mutex_unlock(&lock);
	for (i = 0; i < 3; i++) CHECK(pthread_join(w[i], NULL) == 0);
	printf("the program carried on: it ends itself\n");
	return test_end("t_sigthreads");
}
