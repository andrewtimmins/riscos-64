/* statvfs: statfs, fstatfs, statvfs and fstatvfs on OS_Path 25 (the
 * disc's free space and size, as OS_FSControl 55 gives them), of the
 * disc the test directory is on, a file and a directory open on it, a
 * pipe and the root (on no disc), and the errors. */
#include "common.h"
#include <errno.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/statvfs.h>

int main(int argc, char **argv)
{
	char name[700];
	struct statvfs sv, fv, dv, after;
	struct statfs sf;
	int fd, dfd, p[2];
	static char chunk[65536];

	test_start(argc, argv);
	/* The test directory's disc: a size, room in it, 4 KB blocks. */
	CHECK(statvfs(test_dir, &sv) == 0);
	CHECK(sv.f_frsize == 4096 && sv.f_bsize == 4096);
	CHECK(sv.f_blocks > 0);
	CHECK(sv.f_bfree <= sv.f_blocks);
	CHECK(sv.f_bavail == sv.f_bfree);
	CHECK(sv.f_namemax == 255);
	CHECK(statfs(test_dir, &sf) == 0);
	CHECK((unsigned long)sf.f_blocks == (unsigned long)sv.f_blocks);
	CHECK(sf.f_type != 0);
	printf("statvfs of the test directory: a size, %s\n",
	       sv.f_bfree <= sv.f_blocks ? "free within it" : "free beyond it");

	/* A file open on it: the same disc. */
	snprintf(name, sizeof name, "%s/statvfs.tmp", test_dir);
	fd = open(name, O_RDWR | O_CREAT | O_TRUNC, 0644);
	CHECK(fd >= 0);
	if (fd >= 0) {
		CHECK(fstatvfs(fd, &fv) == 0);
		CHECK(fv.f_blocks == sv.f_blocks);
		CHECK(fv.f_fsid == sv.f_fsid);
		/* Half a megabyte written takes room, which comes back. */
		for (int i = 0; i < 8; i++)
			CHECK(write(fd, chunk, sizeof chunk) == (ssize_t)sizeof chunk);
		CHECK(fsync(fd) == 0);
		CHECK(fstatvfs(fd, &after) == 0);
		CHECK(after.f_bfree <= fv.f_bfree);
		close(fd);
		CHECK(unlink(name) == 0);
	}
	printf("fstatvfs of a file: the same disc\n");

	/* A directory open on it. */
	dfd = open(test_dir, O_RDONLY | O_DIRECTORY);
	CHECK(dfd >= 0);
	if (dfd >= 0) {
		CHECK(fstatvfs(dfd, &dv) == 0);
		CHECK(dv.f_blocks == sv.f_blocks && dv.f_fsid == sv.f_fsid);
		close(dfd);
	}
	printf("fstatvfs of a directory: the same disc\n");

	/* On no disc: the root and a pipe, filing systems of no size. */
	CHECK(statvfs("/", &dv) == 0 && dv.f_blocks == 0);
	CHECK(pipe(p) == 0);
	CHECK(fstatfs(p[0], &sf) == 0 && sf.f_blocks == 0);
	close(p[0]);
	close(p[1]);
	printf("the root and a pipe: no blocks\n");

	/* Errors. */
	snprintf(name, sizeof name, "%s/no-such-dir/x", test_dir);
	errno = 0;
	CHECK(statvfs(name, &dv) == -1 && errno == ENOENT);
	errno = 0;
	CHECK(fstatvfs(-1, &dv) == -1 && errno == EBADF);
	errno = 0;
	CHECK(fstatvfs(57, &dv) == -1 && errno == EBADF);
	printf("errors: ENOENT, EBADF, EBADF\n");
	return test_end("t_statvfs");
}
