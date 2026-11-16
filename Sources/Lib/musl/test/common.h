/* What the test programs share.  Each takes the POSIX name of the file
 * its output goes to (argv[1]), opened and made its standard output and
 * error, so that the program's output can be fetched and compared with
 * test/<name>.expected; and a directory for its own files beside it. */

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char test_dir[512];

static void test_start(int argc, char **argv)
{
	if (argc > 1) {
		int fd = open(argv[1], O_WRONLY | O_CREAT | O_TRUNC, 0644);
		char *slash;
		if (fd < 0) _exit(2);
		if (dup2(fd, 1) != 1 || dup2(fd, 2) != 2) _exit(3);
		close(fd);
		snprintf(test_dir, sizeof test_dir, "%s", argv[1]);
		slash = strrchr(test_dir, '/');
		if (slash) *slash = 0;
	} else {
		strcpy(test_dir, ".");
	}
	if (getenv("TEST_TRACE")) setvbuf(stdout, NULL, _IONBF, 0);
}

static int failures;

#define CHECK(cond) do { if (!(cond)) { failures++; \
	printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static int test_end(const char *name)
{
	printf("%s: %s\n", name, failures ? "FAILED" : "passed");
	fflush(stdout);
	return failures != 0;
}
