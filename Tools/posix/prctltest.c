/* prctltest: Linux's prctl process controls on CLib (OS_Process 27,
 * ProcessControl; OS_Thread 11's read form for PR_GET_NAME).  One line per
 * check, "ok" or "FAIL"; exit status the number of failures.
 * Build as the suite's programs (Tools/mk/sdk.mk, riscos64.specs). */
#define _GNU_SOURCE
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

static int fails;
#define CHECK(c, what) do { if (c) printf("ok   %s\n", what); \
	else { printf("FAIL %s (errno %d)\n", what, errno); fails++; } } while (0)

static volatile sig_atomic_t got;
static void on_usr1(int s) { (void)s; got = 1; }

int main(void)
{
	char name[16];
	int v = -1;
	pid_t pid;

	/* Names. */
	CHECK(prctl(PR_SET_NAME, "prctltest-long-name") == 0, "PR_SET_NAME");
	memset(name, 'x', sizeof name);
	CHECK(prctl(PR_GET_NAME, name) == 0 && strcmp(name, "prctltest-long") == 0,
	      "PR_GET_NAME cut to 15");

	/* Parent-death signal: set, read, bad signal refused. */
	CHECK(prctl(PR_SET_PDEATHSIG, SIGUSR1) == 0, "PR_SET_PDEATHSIG");
	CHECK(prctl(PR_GET_PDEATHSIG, &v) == 0 && v == SIGUSR1, "PR_GET_PDEATHSIG");
	CHECK(prctl(PR_SET_PDEATHSIG, 65) == -1 && errno == EINVAL, "PR_SET_PDEATHSIG 65 EINVAL");
	/* Cleared in a fork's child. */
	if ((pid = fork()) == 0) {
		v = -1;
		_exit(prctl(PR_GET_PDEATHSIG, &v) == 0 && v == 0 ? 0 : 1);
	}
	CHECK(pid > 0 && waitpid(pid, &v, 0) == pid && WIFEXITED(v) && WEXITSTATUS(v) == 0,
	      "PDEATHSIG cleared in fork child");
	prctl(PR_SET_PDEATHSIG, 0);

	/* Sent as the parent ends: grandchild asks for SIGUSR1, its parent
	 * (the middle task) exits; the grandchild reports by exit status to
	 * us, its subreaper. */
	CHECK(prctl(PR_SET_CHILD_SUBREAPER, 1) == 0, "PR_SET_CHILD_SUBREAPER");
	v = -1;
	CHECK(prctl(PR_GET_CHILD_SUBREAPER, &v) == 0 && v == 1, "PR_GET_CHILD_SUBREAPER");
	if ((pid = fork()) == 0) {
		int p[2];
		pipe(p);
		if (fork() == 0) {
			signal(SIGUSR1, on_usr1);
			prctl(PR_SET_PDEATHSIG, SIGUSR1);
			close(p[1]);
			char c; read(p[0], &c, 1);         /* the middle has gone */
			for (int i = 0; i < 200 && !got; i++) usleep(10000);
			_exit(got ? 42 : 43);
		}
		close(p[0]);
		usleep(50000);                         /* let the grandchild set it */
		_exit(0);                              /* closes p[1] */
	}
	waitpid(pid, &v, 0);
	/* The grandchild is ours now (subreaper). */
	pid_t g = waitpid(-1, &v, 0);
	CHECK(g > 0 && WIFEXITED(v) && WEXITSTATUS(v) == 42,
	      "PDEATHSIG delivered and orphan reparented to subreaper");
	CHECK(prctl(PR_SET_CHILD_SUBREAPER, 0) == 0, "PR_SET_CHILD_SUBREAPER 0");

	/* Dumpable. */
	CHECK(prctl(PR_GET_DUMPABLE) == 1, "PR_GET_DUMPABLE default 1");
	CHECK(prctl(PR_SET_DUMPABLE, 0) == 0 && prctl(PR_GET_DUMPABLE) == 0, "PR_SET_DUMPABLE 0");
	CHECK(prctl(PR_SET_DUMPABLE, 2) == -1 && errno == EINVAL, "PR_SET_DUMPABLE 2 EINVAL");
	prctl(PR_SET_DUMPABLE, 1);

	/* No new privileges: sticky and inherited. */
	CHECK(prctl(PR_GET_NO_NEW_PRIVS, 0, 0, 0, 0) == 0, "PR_GET_NO_NEW_PRIVS default 0");
	CHECK(prctl(PR_SET_NO_NEW_PRIVS, 0, 0, 0, 0) == -1 && errno == EINVAL,
	      "PR_SET_NO_NEW_PRIVS 0 EINVAL");
	CHECK(prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) == 0 &&
	      prctl(PR_GET_NO_NEW_PRIVS, 0, 0, 0, 0) == 1, "PR_SET_NO_NEW_PRIVS 1");
	if ((pid = fork()) == 0)
		_exit(prctl(PR_GET_NO_NEW_PRIVS, 0, 0, 0, 0) == 1 ? 0 : 1);
	CHECK(pid > 0 && waitpid(pid, &v, 0) == pid && WIFEXITED(v) && WEXITSTATUS(v) == 0,
	      "NO_NEW_PRIVS inherited by fork child");
	/* TODO: exec a set-user-ID program and check its euid is unchanged. */

	/* Unknown option. */
	CHECK(prctl(0x7fff) == -1 && errno == EINVAL, "unknown option EINVAL");

	printf("%d failures\n", fails);
	return fails;
}
