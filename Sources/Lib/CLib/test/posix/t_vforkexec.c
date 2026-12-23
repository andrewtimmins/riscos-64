/* Two threads of one task each vforking and exec'ing at once, with
 * different command lines and environments: each child must start with
 * its own.  A vfork child shares its parent's memory, and until
 * 23/12/2026 execve built the command line and the environment block in
 * static buffers (riscos64 sys_process.c, exec), so two children of one
 * task exec'ing together could start with the other's.  Ladybird's
 * processes spawn their helpers from more than one thread.  Every other
 * round is a posix_spawn, whose child runs on a stack of posix_spawn's
 * own, which must hold execve's buffers; thread B's environment is 40 KB.
 *
 *   t_vforkexec <output> [<rounds> [<this program's POSIX name>]]
 *   t_vforkexec --child <tag>      (as exec'd: checks, exits 0 if its own)
 *
 * The child checks that VFTAG in its environment is its tag and that its
 * RISC OS command line (OS_GetEnv) names it, and exits 0 if both are, 1
 * if the environment is another's, 2 if the command line is.  Its name
 * for itself is /proc/self/exe unless given. */
#define _GNU_SOURCE
#include "common.h"
#include <errno.h>
#include <pthread.h>
#include <spawn.h>
#include <sys/wait.h>

#include "kernel.h"
#include "swis.h"

#define PAD_A 2048                      /* a bigger block: a wider window */
#define PAD_B 40960                     /* and a big one */

static char self[1024];
static long rounds_each = 250;

struct counts {
	char letter;
	long ok, env_other, line_other, other;
};

static int child_check(const char *tag)
{
	const char *env = getenv("VFTAG");
	const char *line = NULL;

	const char *pad = getenv("PAD");

	if (env == NULL || strcmp(env, tag) != 0 || pad == NULL || pad[0] != tag[0] ||
	    strlen(pad) != (tag[0] == 'A' ? PAD_A : PAD_B))
		return 1;
	if (_swix(OS_GetEnv, _OUT(0), &line) != NULL || line == NULL || strstr(line, tag) == NULL)
		return 2;
	return 0;
}

/* The vfork itself in a function of its own: nothing of the caller's is
 * live across its two returns. */
static __attribute__((noinline)) pid_t spawn_one(char *const argv[], char *const envp[], int how)
{
	pid_t pid;

	if (how) {
		int e = posix_spawn(&pid, self, NULL, NULL, argv, envp);
		return e == 0 ? pid : -1;
	}
	pid = vfork();
	if (pid == 0) {
		execve(self, argv, envp);
		_exit(127);
	}
	return pid;
}

static void *spawner(void *arg)
{
	struct counts *c = arg;
	static char pad_a[PAD_A + 8], pad_b[PAD_B + 8];
	char       *padding = c->letter == 'A' ? pad_a : pad_b;
	size_t      size = c->letter == 'A' ? PAD_A : PAD_B;

	memcpy(padding, "PAD=", 4);
	memset(padding + 4, c->letter, size);
	padding[size + 4] = 0;
	for (long i = 0; i < rounds_each; i++) {
		char  tag[32], vftag[48];
		char *argv[] = { "t_vforkexec", "--child", tag, NULL };
		char *envp[] = { vftag, padding, NULL };
		int   status = 0;
		pid_t pid;

		snprintf(tag, sizeof tag, "%c%ld", c->letter, i);
		snprintf(vftag, sizeof vftag, "VFTAG=%s", tag);
		pid = spawn_one(argv, envp, (int)(i & 1));
		if (pid < 0 || waitpid(pid, &status, 0) != pid || !WIFEXITED(status))
			c->other++;
		else if (WEXITSTATUS(status) == 0)
			c->ok++;
		else if (WEXITSTATUS(status) == 1)
			c->env_other++;
		else if (WEXITSTATUS(status) == 2)
			c->line_other++;
		else
			c->other++;
	}
	return NULL;
}

int main(int argc, char **argv)
{
	struct counts c[2] = { { .letter = 'A' }, { .letter = 'B' } };
	pthread_t     t[2];
	ssize_t       n;

	if (argc > 2 && strcmp(argv[1], "--child") == 0)
		return child_check(argv[2]);
	test_start(argc, argv);
	if (argc > 2)
		rounds_each = atol(argv[2]) / 2;
	if (argc > 3)
		snprintf(self, sizeof self, "%s", argv[3]);
	else if ((n = readlink("/proc/self/exe", self, sizeof self - 1)) > 0)
		self[n] = 0;
	CHECK(self[0] == '/');
	for (int i = 0; i < 2; i++)
		CHECK(pthread_create(&t[i], NULL, spawner, &c[i]) == 0);
	for (int i = 0; i < 2; i++)
		CHECK(pthread_join(t[i], NULL) == 0);
	for (int i = 0; i < 2; i++) {
		CHECK(c[i].ok == rounds_each);
		if (c[i].ok != rounds_each)
			printf("thread %c: %ld of %ld children had their own; %ld another's environment, "
			       "%ld another's command line, %ld otherwise wrong\n", c[i].letter, c[i].ok,
			       rounds_each, c[i].env_other, c[i].line_other, c[i].other);
	}
	if (c[0].ok == rounds_each && c[1].ok == rounds_each)
		printf("vforkexec: two threads vforked and exec'd at once: every child had its own "
		       "command line and environment\n");
	return test_end("t_vforkexec");
}
