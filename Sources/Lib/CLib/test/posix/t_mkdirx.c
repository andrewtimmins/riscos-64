/* mkdirx: mkdir of a name that exists is EEXIST, also where the caller
 * may not write the directory holding it (/dev, in the root), so that
 * "mkdir -p /dev/shm/x" works; a new one in the test directory is made. */
#include "common.h"
#include <errno.h>
#include <sys/stat.h>

int main(int argc, char **argv)
{
	char name[700];

	test_start(argc, argv);
	CHECK(mkdir("/dev", 0755) == -1 && errno == EEXIST);
	CHECK(mkdir("/dev/shm", 0755) == -1 && errno == EEXIST);
	printf("/dev, /dev/shm: EEXIST\n");
	snprintf(name, sizeof name, "%s/mkdirx.tmp", test_dir);
	rmdir(name);
	CHECK(mkdir(name, 0755) == 0);
	CHECK(mkdir(name, 0755) == -1 && errno == EEXIST);
	CHECK(rmdir(name) == 0);
	printf("a new directory: made, then EEXIST\n");
	return test_end("t_mkdirx");
}
