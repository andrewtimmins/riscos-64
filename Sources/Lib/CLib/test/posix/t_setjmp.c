/* setjmp and longjmp, from nested calls, with the value passed and 0 made
 * 1; sigsetjmp and siglongjmp putting the signal mask back. */
#include "common.h"
#include <setjmp.h>
#include <signal.h>

static jmp_buf env;
static sigjmp_buf senv;
static int depth;

static void deeper(int n)
{
	depth = n;
	if (n == 5) longjmp(env, 42);
	if (n < 100) deeper(n + 1);
}

static void zero(void) { longjmp(env, 0); }

int main(int argc, char **argv)
{
	volatile int count = 0;
	int r;
	sigset_t set, now;

	test_start(argc, argv);
	r = setjmp(env);
	count++;
	if (r == 0) deeper(0);
	printf("longjmp gave %d after depth %d, count %d\n", r, depth, count);
	r = setjmp(env);
	if (r == 0) zero();
	printf("longjmp of 0 gave %d\n", r);

	sigemptyset(&set);
	sigprocmask(SIG_SETMASK, &set, NULL);
	r = sigsetjmp(senv, 1);
	if (r == 0) {
		sigaddset(&set, SIGUSR1);
		sigprocmask(SIG_BLOCK, &set, NULL);
		siglongjmp(senv, 7);
	}
	sigprocmask(SIG_SETMASK, NULL, &now);
	printf("siglongjmp gave %d, SIGUSR1 blocked %d\n", r, sigismember(&now, SIGUSR1));
	CHECK(r == 7 && !sigismember(&now, SIGUSR1));
	return test_end("t_setjmp");
}
