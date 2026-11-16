/* jpeg_suite: libjpeg-turbo's own tests (upstream's CMakeLists.txt, as
 * riscos64/testlist.py lists them), run on the board in one program, since
 * there is no shell to run ctest's commands.  Each tool's main is renamed
 * (cjpeg_main and so on) and linked in; each test runs in a child, in
 * upstream's order, from the directory the output files go to, and a test
 * whose name ends "-cmp" is md5cmp of what the one before it made.
 *
 *   *WimpTask jpeg_suite <output> <directory> <testimages directory> [from [to]]
 *
 * through test.c.portrun (Sources.Lib.CLib): the output file gets a line for
 * each test, then "N passed, M failed", and "jpeg_suite: passed" only if
 * none failed.  from and to, test numbers counted from 1, run a part of
 * it, so that it fits a session on the board. */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

int cjpeg_main(int, char **);
int djpeg_main(int, char **);
int jpegtran_main(int, char **);
int tjunittest_main(int, char **);
int tjbench_main(int, char **);
int example_main(int, char **);
int md5cmp_main(int, char **);

static const struct {
	const char *name, *prog;
	const char *args[24];
} tests[] = {
#include "testlist.h"
};

static char images[512];

static int copy(const char *from, const char *to)
{
	char buffer[8192];
	ssize_t n;
	int in = open(from, O_RDONLY), out;
	if (in < 0) return 1;
	out = open(to, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if (out < 0) { close(in); return 1; }
	while ((n = read(in, buffer, sizeof buffer)) > 0)
		if (write(out, buffer, (size_t)n) != n) { n = -1; break; }
	close(in);
	close(out);
	return n < 0;
}

static int run(unsigned i)
{
	static char held[24][1100];
	char *argv[26];
	int argc = 0;

	argv[argc++] = (char *)tests[i].prog;
	for (unsigned k = 0; tests[i].args[k] != NULL; k++) {
		/* Copied, as a C program's arguments are its own to change
		 * (tjbench cuts its file name's extension off in place). */
		const char *a = tests[i].args[k];
		if (a[0] == '@')
			snprintf(held[k], sizeof held[k], "%s/%s", images, a + 1);
		else
			snprintf(held[k], sizeof held[k], "%s", a);
		argv[argc++] = held[k];
	}
	argv[argc] = NULL;
	if (strcmp(tests[i].prog, "copy") == 0) return copy(argv[1], argv[2]);
	if (strcmp(tests[i].prog, "cjpeg") == 0) return cjpeg_main(argc, argv);
	if (strcmp(tests[i].prog, "djpeg") == 0) return djpeg_main(argc, argv);
	if (strcmp(tests[i].prog, "jpegtran") == 0) return jpegtran_main(argc, argv);
	if (strcmp(tests[i].prog, "tjunittest") == 0) return tjunittest_main(argc, argv);
	if (strcmp(tests[i].prog, "tjbench") == 0) return tjbench_main(argc, argv);
	if (strcmp(tests[i].prog, "example") == 0) return example_main(argc, argv);
	if (strcmp(tests[i].prog, "md5cmp") == 0) return md5cmp_main(argc, argv);
	return 127;
}

int main(int argc, char **argv)
{
	unsigned from = 1, to = SUITE_TESTS, passed = 0, failed = 0;

	if (argc < 2) return 2;
	snprintf(images, sizeof images, "%s", argv[1]);
	if (argc > 2) from = (unsigned)atoi(argv[2]);
	if (argc > 3) to = (unsigned)atoi(argv[3]);
	if (to > SUITE_TESTS) to = SUITE_TESTS;
	setvbuf(stdout, NULL, _IONBF, 0);
	for (unsigned i = from - 1; i < to; i++) {
		int status = -1;
		pid_t child;
		printf("%u %s: ", i + 1, tests[i].name);
		child = fork();
		if (child == 0) {
			int fd = open("/dev/null", O_WRONLY);
			/* What the tools print goes nowhere, as ctest keeps it, except
			 * md5cmp's verdict and a failure's own message. */
			if (fd >= 0 && strcmp(tests[i].prog, "md5cmp") != 0) dup2(fd, 1);
			_exit(run(i));
		}
		if (child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) &&
		    WEXITSTATUS(status) == 0) {
			printf("pass\n");
			passed++;
		} else {
			printf("FAIL (%d)\n", status);
			failed++;
		}
	}
	printf("%u passed, %u failed\n", passed, failed);
	return failed != 0;
}
