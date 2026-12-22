/* seektest: lseek's SEEK_DATA and SEEK_HOLE, as Linux gives them on a file
 * system that keeps no holes (generic_file_llseek_size): all of a file is
 * data and its one hole is at the end, so SEEK_DATA gives the offset and
 * SEEK_HOLE the size while the offset is below the size, and ENXIO from
 * the size on.  On a memfd (LibIPC asks for SEEK_HOLE on each message
 * over 64 KB and dropped the connection on EINVAL: !Web's media server
 * until 22/12/2026) and an ordinary file; a pipe is ESPIPE as before, an
 * unknown whence EINVAL.  One line per check, "ok" or "FAIL", to standard
 * output or the file named; exit status the number of failures.  Build as
 * the suite's programs (Tools/mk/sdk.mk, riscos64.specs). */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#ifndef SEEK_DATA
#define SEEK_DATA 3
#define SEEK_HOLE 4
#endif

static int fails;
#define CHECK(c, ...) do { char what_[200]; snprintf(what_, sizeof what_, __VA_ARGS__); \
	if (c) printf("ok   %s\n", what_); \
	else { printf("FAIL %s (errno %d)\n", what_, errno); fails++; } } while (0)

static void file(const char *kind, int fd)
{
	static char buf[100000];
	off_t r;

	memset(buf, 'd', sizeof buf);
	CHECK(fd >= 0 && write(fd, buf, sizeof buf) == (ssize_t)sizeof buf, "%s: 100000 bytes written", kind);
	r = lseek(fd, 0, SEEK_DATA);
	CHECK(r == 0, "%s: SEEK_DATA 0 gives 0 (%lld)", kind, (long long)r);
	r = lseek(fd, 50000, SEEK_DATA);
	CHECK(r == 50000, "%s: SEEK_DATA 50000 gives 50000 (%lld)", kind, (long long)r);
	CHECK(lseek(fd, 0, SEEK_CUR) == 50000, "%s: and the position is there", kind);
	r = lseek(fd, 0, SEEK_HOLE);
	CHECK(r == 100000, "%s: SEEK_HOLE 0 gives the size (%lld)", kind, (long long)r);
	r = lseek(fd, 70000, SEEK_HOLE);
	CHECK(r == 100000, "%s: SEEK_HOLE 70000 gives the size (%lld)", kind, (long long)r);
	errno = 0;
	r = lseek(fd, 100000, SEEK_DATA);
	CHECK(r == -1 && errno == ENXIO, "%s: SEEK_DATA at the size: ENXIO (%lld)", kind, (long long)r);
	errno = 0;
	r = lseek(fd, 100000, SEEK_HOLE);
	CHECK(r == -1 && errno == ENXIO, "%s: SEEK_HOLE at the size: ENXIO (%lld)", kind, (long long)r);
	errno = 0;
	r = lseek(fd, 200000, SEEK_HOLE);
	CHECK(r == -1 && errno == ENXIO, "%s: SEEK_HOLE past the size: ENXIO (%lld)", kind, (long long)r);
	CHECK(lseek(fd, 0, SEEK_CUR) == 100000, "%s: a refused seek leaves the position", kind);
	errno = 0;
	r = lseek(fd, 0, 5);
	CHECK(r == -1 && errno == EINVAL, "%s: whence 5: EINVAL", kind);
	CHECK(ftruncate(fd, 0) == 0, "%s: emptied", kind);
	errno = 0;
	r = lseek(fd, 0, SEEK_HOLE);
	CHECK(r == -1 && errno == ENXIO, "%s: empty: SEEK_HOLE 0 is ENXIO (%lld)", kind, (long long)r);
	close(fd);
}

int main(int argc, char **argv)
{
	int p[2];
	off_t r;
	char name[] = "/tmp/seektestXXXXXX";
	int fd;

	if (argc > 1 && freopen(argv[1], "w", stdout) == NULL)
		return 1;
	setvbuf(stdout, NULL, _IOLBF, 0);
	file("memfd", memfd_create("seektest", MFD_CLOEXEC));
	fd = mkstemp(name);
	if (fd >= 0)
		unlink(name);
	file("file", fd);
	CHECK(pipe(p) == 0, "pipe");
	errno = 0;
	r = lseek(p[0], 0, SEEK_HOLE);
	CHECK(r == -1 && errno == ESPIPE, "pipe: SEEK_HOLE is ESPIPE (%lld)", (long long)r);
	printf("%d failures\n", fails);
	return fails;
}
