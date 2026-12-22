/* vforktest: clone(CLONE_VM | CLONE_VFORK) and vfork share the caller's
 * memory until the child execs or exits, and the caller waits until then
 * (Ladybird's LibCore/Process.cpp reads the errno its child stored).
 * One line per check, "ok" or "FAIL"; exit status the number of failures.
 * Build as the suite's programs (Tools/mk/sdk.mk, riscos64.specs). */
#define _GNU_SOURCE
#include <errno.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

static int fails;
#define CHECK(c, what) do { if (c) printf("ok   %s\n", what); \
	else { printf("FAIL %s (errno %d)\n", what, errno); fails++; } } while (0)

static volatile int shared_word;          /* in the data segment */
static volatile int child_done;

static int child_store(void *arg)
{
	int *heap = arg;
	shared_word = 0x5157;
	*heap = 0x4EA9;
	/* The caller must still be waiting: it has not seen child_done. */
	child_done = 1;
	_exit(42);
}

static int child_exec_fail(void *arg)
{
	int *err = arg;
	char *argv[] = { "nothing", NULL };
	execv("/nonexistent/program", argv);
	*err = errno;                        /* as Ladybird's child does */
	_exit(127);
}

static int child_exec_ok(void *arg)
{
	char *argv[] = { arg, "--child", NULL };
	execv((char *)arg, argv);
	_exit(127);
}

int main(int argc, char **argv)
{
	size_t sz = 64 * 1024;
	char *stack = mmap(NULL, sz, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	int *heap = malloc(sizeof *heap);
	int status = -1, err = 0;
	pid_t pid;

	if (argc > 1 && strcmp(argv[1], "--child") == 0)
		return 0;
	*heap = 0;
	shared_word = 0;
	child_done = 0;

	pid = clone(child_store, stack + sz, CLONE_VM | CLONE_VFORK | SIGCHLD, heap);
	CHECK(pid > 0, "clone(CLONE_VM|CLONE_VFORK) made a child");
	CHECK(child_done == 1, "caller resumed only after the child exited");
	CHECK(shared_word == 0x5157, "child's store to static data seen by caller");
	CHECK(*heap == 0x4EA9, "child's store to the heap seen by caller");
	CHECK(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 42,
	      "child's exit status 42");

	pid = clone(child_exec_fail, stack + sz, CLONE_VM | CLONE_VFORK | SIGCHLD, &err);
	CHECK(pid > 0 && err == ENOENT, "failed exec's errno seen by caller (ENOENT)");
	CHECK(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 127,
	      "failed exec child exit 127");

	/* After a successful exec the caller goes on; the child is a new
	 * program and the caller's memory is its own again. */
	shared_word = 7;
	pid = clone(child_exec_ok, stack + sz, CLONE_VM | CLONE_VFORK | SIGCHLD, argv[0]);
	CHECK(pid > 0 && shared_word == 7, "caller resumed after the child's exec");
	CHECK(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0,
	      "exec'd child ran and exited 0");

	/* vfork itself. */
	shared_word = 0;
	if ((pid = vfork()) == 0) {
		shared_word = 99;
		_exit(3);
	}
	CHECK(pid > 0 && shared_word == 99, "vfork child's store seen by parent");
	CHECK(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 3,
	      "vfork child exit 3");

	/* posix_spawn (musl: CLONE_VM | CLONE_VFORK) still reports a bad path. */
	{
		extern int posix_spawn(pid_t *, const char *, const void *, const void *,
		                       char *const[], char *const[]);
		char *av[] = { "x", NULL };
		int r = posix_spawn(&pid, "/nonexistent/program", NULL, NULL, av, NULL);
		CHECK(r == ENOENT, "posix_spawn of a missing program gives ENOENT");
		char *av2[] = { argv[0], "--child", NULL };
		r = posix_spawn(&pid, argv[0], NULL, NULL, av2, NULL);
		CHECK(r == 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) &&
		      WEXITSTATUS(status) == 0, "posix_spawn of itself runs and exits 0");
	}

	printf("vforktest: %d failed\n", fails);
	return fails;
}
