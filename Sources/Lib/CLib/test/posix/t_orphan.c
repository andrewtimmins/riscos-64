/* A file removed while it is open (POSIX's unlink): its name goes at once,
 * what is open on it can still be written and read, and its space goes
 * when it is closed.  Kernel c.vfscore, "Orphans": the object is kept in
 * the scrap area's RemovedInUse (the boot disc) or the disc's own, never
 * seen by name here.  A second argument holds the file open that many
 * seconds with the line "held" written, for a look at the disc meanwhile
 * (*Cat <Boot$Dir>.Resources.!Scrap.ScrapDirs.RemovedInUse), or to stop the
 * machine while it is held and see the next boot clean up. */
#include "common.h"
#include <errno.h>
#include <sys/stat.h>

int main(int argc, char **argv)
{
	char name[600], back[32];
	struct stat st;
	int fd, hold = argc > 2 ? atoi(argv[2]) : 0;

	test_start(argc, argv);
	snprintf(name, sizeof name, "%s/orphan.tmp", test_dir);
	fd = open(name, O_RDWR | O_CREAT | O_TRUNC, 0600);
	CHECK(fd >= 0);
	if (fd < 0) return test_end("t_orphan");
	CHECK(write(fd, "hello", 5) == 5);
	CHECK(unlink(name) == 0);
	CHECK(stat(name, &st) == -1 && errno == ENOENT);
	CHECK(fstat(fd, &st) == 0 && st.st_size == 5);
	CHECK(write(fd, " again", 6) == 6);
	if (hold > 0) {
		printf("held\n");
		fflush(stdout);
		sleep((unsigned)hold);
	}
	memset(back, 0, sizeof back);
	CHECK(pread(fd, back, sizeof back - 1, 0) == 11);
	CHECK(strcmp(back, "hello again") == 0);
	CHECK(ftruncate(fd, 5) == 0);
	CHECK(fstat(fd, &st) == 0 && st.st_size == 5);
	CHECK(close(fd) == 0);
	CHECK(open(name, O_RDONLY) == -1 && errno == ENOENT);
	printf("removed while open: written, read back and closed\n");
	return test_end("t_orphan");
}
