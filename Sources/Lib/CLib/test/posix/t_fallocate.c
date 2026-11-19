/* fallocate: posix_fallocate and fallocate(mode 0) on a file and a memfd
 * grow them and never shrink them; another mode is EOPNOTSUPP, a pipe
 * ESPIPE, a bad descriptor EBADF. */
#define _GNU_SOURCE
#include "common.h"
#include <errno.h>
#include <sys/mman.h>
#include <sys/stat.h>

int main(int argc, char **argv)
{
	char name[700];
	struct stat st;
	int fd, mfd, p[2];

	test_start(argc, argv);
	snprintf(name, sizeof name, "%s/fallocate.tmp", test_dir);
	fd = open(name, O_RDWR | O_CREAT | O_TRUNC, 0644);
	CHECK(fd >= 0);
	CHECK(posix_fallocate(fd, 0, 8192) == 0);
	CHECK(fstat(fd, &st) == 0 && st.st_size == 8192);
	CHECK(posix_fallocate(fd, 0, 100) == 0);
	CHECK(fstat(fd, &st) == 0 && st.st_size == 8192);
	CHECK(posix_fallocate(fd, 8000, 1000) == 0);
	CHECK(fstat(fd, &st) == 0 && st.st_size == 9000);
	printf("a file: grown to 8192, kept, grown to 9000\n");
	CHECK(fallocate(fd, FALLOC_FL_KEEP_SIZE, 0, 20000) == -1 && errno == EOPNOTSUPP);
	printf("another mode: EOPNOTSUPP\n");
	close(fd);
	unlink(name);

	mfd = memfd_create("t_fallocate", MFD_CLOEXEC);
	CHECK(mfd >= 0);
	CHECK(posix_fallocate(mfd, 0, 65536) == 0);
	CHECK(fstat(mfd, &st) == 0 && st.st_size == 65536);
	printf("a memfd: grown to 65536\n");
	close(mfd);

	CHECK(pipe(p) == 0);
	CHECK(posix_fallocate(p[1], 0, 10) == ESPIPE);
	close(p[0]); close(p[1]);
	CHECK(posix_fallocate(-1, 0, 10) == EBADF);
	printf("errors: ESPIPE, EBADF\n");
	return test_end("t_fallocate");
}
