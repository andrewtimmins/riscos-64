/* libc-test's functional tests, run one by one in a child each
 * (libctest.sh).  argv[1]: the output file (POSIX name), made standard
 * output and error, or "-" to leave them as they are; argv[2]: a directory to run in, for the files the
 * tests make. */
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "list.h"

extern volatile int t_status;     /* libc-test's, in its print.c */

static const struct { const char *name; int (*run)(int, char **); } tests[] = { LT_TESTS };

int main(int argc, char **argv)
{
	int passed = 0, failed = 0;

	if (argc > 1 && strcmp(argv[1], "-") != 0) {
		int fd = open(argv[1], O_WRONLY | O_CREAT | O_TRUNC, 0644);
		if (fd < 0) return 2;
		dup2(fd, 1);
		dup2(fd, 2);
		close(fd);
	}
	if (argc > 2 && chdir(argv[2]) != 0) printf("chdir %s failed\n", argv[2]);
	setvbuf(stdout, NULL, _IONBF, 0);
	for (unsigned i = 0; i < sizeof tests / sizeof tests[0]; i++) {
		int status = 0;
		pid_t child;
		printf("%s: ", tests[i].name);
		child = fork();
		if (child == 0) {
			char *args[] = { (char *)tests[i].name, NULL };
			t_status = 0;
			alarm(20);
			_exit(tests[i].run(1, args) | t_status);
		}
		if (child < 0 || waitpid(child, &status, 0) != child) {
			printf("could not run it\n");
			failed++;
			continue;
		}
		if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
			printf("pass\n");
			passed++;
		} else {
			if (WIFEXITED(status)) printf("FAIL (exit %d)\n", WEXITSTATUS(status));
			else printf("FAIL (signal %d)\n", WIFSIGNALED(status) ? WTERMSIG(status) : -1);
			failed++;
		}
	}
	printf("lt_run: %d passed, %d failed\n", passed, failed);
	return failed != 0;
}
