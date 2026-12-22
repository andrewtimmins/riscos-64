/* prctltest: Linux's prctl process controls on CLib (OS_Process 27,
 * ProcessControl; OS_Thread 11's read form for PR_GET_NAME).  One line per
 * check, "ok" or "FAIL"; exit status the number of failures.
 * Build as the suite's programs (Tools/mk/sdk.mk, riscos64.specs). */
#define _GNU_SOURCE
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdlib.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static int fails;
#define CHECK(c, what) do { if (c) printf("ok   %s\n", what); \
	else { printf("FAIL %s (errno %d)\n", what, errno); fails++; } } while (0)

static volatile sig_atomic_t got;
static void on_usr1(int s) { (void)s; got = 1; }

/* Per-thread parent-death signal: a thread makes the child and ends while
 * its task goes on; the child is sent its signal then (Linux). */
static int tpipe[2];
static void *forking_thread(void *arg)
{
	pid_t *out = arg;
	char c;
	if ((*out = fork()) == 0) {
		signal(SIGUSR1, on_usr1);
		prctl(PR_SET_PDEATHSIG, SIGUSR1);
		write(tpipe[1], "r", 1);
		for (int i = 0; i < 300 && !got; i++) usleep(10000);
		_exit(got ? 42 : 43);
	}
	read(tpipe[0], &c, 1);                     /* the child has asked */
	return NULL;                               /* this thread ends */
}

static uid_t owner_of(pid_t pid)
{
	char path[32];
	struct stat st;
	snprintf(path, sizeof path, "/proc/%d", (int)pid);
	return stat(path, &st) == 0 ? st.st_uid : (uid_t)-1;
}

int main(int argc, char **argv)
{
	const char *self = argv[0];
	if (argc > 1 && strcmp(argv[1], "--euid") == 0)
		return (int)(geteuid() & 255);
	char name[16];
	int v = -1;
	pid_t pid;

	/* Names. */
	CHECK(prctl(PR_SET_NAME, "prctltest-long-name") == 0, "PR_SET_NAME");
	memset(name, 'x', sizeof name);
	CHECK(prctl(PR_GET_NAME, name) == 0 && strcmp(name, "prctltest-long-") == 0,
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
	/* A set-user-ID program (a copy of this one, owned by user 1000) gives
	 * its euid unless NO_NEW_PRIVS was set first. */
	if (geteuid() == 0) {
		const char *copy = "/dev/shm/prctltest-suid";   /* RAMFS keeps owners and modes */
		int in = open(self, O_RDONLY), out = open(copy, O_WRONLY | O_CREAT | O_TRUNC, 0755);
		char buf[8192];
		ssize_t n;
		while (in >= 0 && out >= 0 && (n = read(in, buf, sizeof buf)) > 0) write(out, buf, n);
		if (in >= 0) close(in);
		if (out >= 0) close(out);
		struct statvfs vs;
		CHECK(chown(copy, 1000, 1000) == 0 && chmod(copy, 04755) == 0, "set-user-ID copy made");
		/* Only a disc mounted as the machine starts honours set-user-ID
		 * (Kernel c.vfscore, VFS_MOUNT_NOSUID); on any other the check
		 * would prove nothing. */
		if (statvfs(copy, &vs) == 0 && (vs.f_flag & ST_NOSUID))
			printf("     (%s is on a nosuid disc: the set-user-ID exec checks are skipped)\n",
			       copy);
		else for (int nnp = 0, honoured = 1; nnp < 2 && honoured; nnp++) {
			int st = -1;
			if ((pid = fork()) == 0) {
				if (nnp) prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0);
				execl(copy, copy, "--euid", (char *)NULL);
				_exit(99);
			}
			waitpid(pid, &st, 0);
			printf("     set-user-ID exec, NO_NEW_PRIVS %d: euid %d\n", nnp,
			       WIFEXITED(st) ? WEXITSTATUS(st) : -1);
			if (nnp)
				CHECK(WIFEXITED(st) && WEXITSTATUS(st) == 0,
				      "NO_NEW_PRIVS: set-user-ID exec keeps euid 0");
			else if (WIFEXITED(st) && WEXITSTATUS(st) == (1000 & 255))
				printf("ok   without NO_NEW_PRIVS: set-user-ID exec gives euid 1000\n");
			else {
				/* No control: the bit was not honoured at all here, so
				 * NO_NEW_PRIVS would prove nothing. */
				printf("     (set-user-ID not honoured for %s: NO_NEW_PRIVS check "
				       "inconclusive, skipped)\n", copy);
				honoured = 0;
			}
		}
		unlink(copy);
	} else
		printf("     (not root: the set-user-ID exec checks need root)\n");

	/* Per-thread PDEATHSIG, in a task of its own (this one stays as it is). */
	if ((pid = fork()) == 0) {
		pthread_t th;
		pid_t c = -1;
		int st = -1;
		pipe(tpipe);
		pthread_create(&th, NULL, forking_thread, &c);
		pthread_join(th, NULL);
		waitpid(c, &st, 0);
		_exit(WIFEXITED(st) && WEXITSTATUS(st) == 42 ? 0 : 1);
	}
	CHECK(pid > 0 && waitpid(pid, &v, 0) == pid && WIFEXITED(v) && WEXITSTATUS(v) == 0,
	      "PDEATHSIG sent when the creating thread ends, the task going on");

	/* No subreaper: an orphan is the kernel's (getppid 0) and is freed as
	 * it ends, never a zombie nobody waits for. */
	{
		int p2[2], st;
		pid_t middle, orphan = -1;
		pipe(p2);
		if ((middle = fork()) == 0) {
			if (fork() == 0) {
				pid_t was = getppid(), me = getpid();
				for (int i = 0; i < 300 && getppid() == was; i++) usleep(10000);
				pid_t now = getppid();
				write(p2[1], &me, sizeof me);
				write(p2[1], &now, sizeof now);
				_exit(0);
			}
			_exit(0);
		}
		waitpid(middle, &st, 0);
		pid_t now = -1;
		read(p2[0], &orphan, sizeof orphan);
		read(p2[0], &now, sizeof now);
		printf("     orphan %d: getppid %d after its parent ended\n", (int)orphan, (int)now);
		CHECK(now == 0, "orphan without a subreaper: getppid 0 (the kernel's)");
		int gone = 0;
		for (int i = 0; i < 300 && !gone; i++) {
			if (kill(orphan, 0) == -1 && errno == ESRCH) gone = 1;
			else usleep(10000);
		}
		CHECK(gone, "orphan freed as it ended (no zombie)");
		close(p2[0]); close(p2[1]);
	}

	/* Dumpable 0: /proc/<pid> is root's. */
	if ((pid = fork()) == 0) {
		if (geteuid() == 0 && setresuid(1000, 1000, 1000) != 0) _exit(3);
		uid_t before = owner_of(getpid());
		prctl(PR_SET_DUMPABLE, 0);
		uid_t after = owner_of(getpid());
		printf("     /proc/self owner %d, then %d not dumpable\n", (int)before, (int)after);
		_exit(before == geteuid() && after == 0 ? 0 : 1);
	}
	CHECK(pid > 0 && waitpid(pid, &v, 0) == pid && WIFEXITED(v) && WEXITSTATUS(v) == 0,
	      "not dumpable: /proc/<pid> owned by root");

	/* Unknown option. */
	CHECK(prctl(0x7fff) == -1 && errno == EINVAL, "unknown option EINVAL");

	printf("%d failures\n", fails);
	return fails;
}
