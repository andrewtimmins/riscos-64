/* sealtest: memfd seals (fcntl F_ADD_SEALS, F_GET_SEALS) kept by the
 * kernel on the file and enforced: write, grow, shrink and shared
 * writable mappings refused per seal, EPERM on sealing a sealed file,
 * EBUSY for F_SEAL_WRITE while mapped writable, seen in a forked child
 * too.  One line per check, "ok" or "FAIL"; exit status the number of
 * failures.  Build as the suite's programs (Tools/mk/sdk.mk). */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

static int fails;
#define CHECK(c, what) do { if (c) printf("ok   %s\n", what); \
	else { printf("FAIL %s (errno %d)\n", what, errno); fails++; } } while (0)

int main(void)
{
	char buf[4096];
	int fd, nf, status = -1, tmp;
	void *m;
	pid_t pid;

	memset(buf, 'a', sizeof buf);
	nf = memfd_create("unsealable", 0);
	CHECK(nf >= 0, "memfd_create without MFD_ALLOW_SEALING");
	CHECK(fcntl(nf, F_GET_SEALS) == F_SEAL_SEAL, "starts with F_SEAL_SEAL");
	errno = 0;
	CHECK(fcntl(nf, F_ADD_SEALS, F_SEAL_WRITE) == -1 && errno == EPERM,
	      "adding to it gives EPERM");
	close(nf);

	fd = memfd_create("sealtest", MFD_ALLOW_SEALING);
	CHECK(fd >= 0, "memfd_create(MFD_ALLOW_SEALING)");
	CHECK(fcntl(fd, F_GET_SEALS) == 0, "no seals at first");
	CHECK(write(fd, buf, sizeof buf) == (ssize_t)sizeof buf, "write before sealing");

	/* Not a memfd: EINVAL. */
	tmp = open("/tmp/sealtest-plain", O_RDWR | O_CREAT | O_TRUNC, 0600);
	errno = 0;
	CHECK(tmp >= 0 && fcntl(tmp, F_GET_SEALS) == -1 && errno == EINVAL,
	      "F_GET_SEALS on an ordinary file gives EINVAL");
	if (tmp >= 0) { close(tmp); unlink("/tmp/sealtest-plain"); }
	errno = 0;
	CHECK(fcntl(fd, F_ADD_SEALS, 0x100) == -1 && errno == EINVAL, "unknown seal bit EINVAL");

	/* Shrink. */
	CHECK(fcntl(fd, F_ADD_SEALS, F_SEAL_SHRINK) == 0, "F_SEAL_SHRINK added");
	errno = 0;
	CHECK(ftruncate(fd, 100) == -1 && errno == EPERM, "shrink refused EPERM");
	CHECK(ftruncate(fd, 8192) == 0, "grow still allowed");

	/* Grow. */
	CHECK(fcntl(fd, F_ADD_SEALS, F_SEAL_GROW) == 0, "F_SEAL_GROW added");
	errno = 0;
	CHECK(ftruncate(fd, 16384) == -1 && errno == EPERM, "grow by ftruncate refused EPERM");
	errno = 0;
	CHECK(pwrite(fd, buf, 16, 8192) == -1 && errno == EPERM, "grow by write refused EPERM");
	CHECK(pwrite(fd, buf, 16, 0) == 16, "write inside still allowed");

	/* Write, with a writable shared mapping in the way. */
	m = mmap(NULL, 8192, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	CHECK(m != MAP_FAILED, "shared writable mapping");
	errno = 0;
	CHECK(fcntl(fd, F_ADD_SEALS, F_SEAL_WRITE) == -1 && errno == EBUSY,
	      "F_SEAL_WRITE while mapped writable EBUSY");
	if (m != MAP_FAILED) munmap(m, 8192);
	CHECK(fcntl(fd, F_ADD_SEALS, F_SEAL_WRITE) == 0, "F_SEAL_WRITE once unmapped");
	CHECK(fcntl(fd, F_GET_SEALS) == (F_SEAL_SHRINK | F_SEAL_GROW | F_SEAL_WRITE),
	      "F_GET_SEALS shows shrink|grow|write");
	errno = 0;
	CHECK(pwrite(fd, buf, 16, 0) == -1 && errno == EPERM, "write refused EPERM");
	errno = 0;
	m = mmap(NULL, 8192, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	CHECK(m == MAP_FAILED && errno == EPERM, "new shared writable mapping refused EPERM");
	m = mmap(NULL, 8192, PROT_READ, MAP_SHARED, fd, 0);
	CHECK(m != MAP_FAILED && ((char *)m)[0] == 'a', "read-only shared mapping allowed");
	errno = 0;
	CHECK(m != MAP_FAILED && mprotect(m, 8192, PROT_READ | PROT_WRITE) == -1 && errno == EACCES,
	      "mprotect to writable refused EACCES");
	if (m != MAP_FAILED) munmap(m, 8192);
	m = mmap(NULL, 8192, PROT_READ | PROT_WRITE, MAP_PRIVATE, fd, 0);
	CHECK(m != MAP_FAILED, "private writable mapping allowed (copy on write)");
	if (m != MAP_FAILED) munmap(m, 8192);

	/* The seals are the file's: a forked child sees them. */
	if ((pid = fork()) == 0)
		_exit(fcntl(fd, F_GET_SEALS) == (F_SEAL_SHRINK | F_SEAL_GROW | F_SEAL_WRITE) &&
		      write(fd, buf, 1) == -1 && errno == EPERM ? 0 : 1);
	CHECK(pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) &&
	      WEXITSTATUS(status) == 0, "child sees the seals and is refused");
	{
		int d = dup(fd);
		CHECK(d >= 0 && fcntl(d, F_GET_SEALS) ==
		      (F_SEAL_SHRINK | F_SEAL_GROW | F_SEAL_WRITE), "a dup sees the seals");
		if (d >= 0) close(d);
	}

	/* Seal the seals. */
	CHECK(fcntl(fd, F_ADD_SEALS, F_SEAL_SEAL) == 0, "F_SEAL_SEAL added");
	errno = 0;
	CHECK(fcntl(fd, F_ADD_SEALS, F_SEAL_FUTURE_WRITE) == -1 && errno == EPERM,
	      "sealing a sealed file EPERM");
	close(fd);

	/* Future write: existing writable mappings stay, new ones refused. */
	fd = memfd_create("future", MFD_ALLOW_SEALING);
	CHECK(fd >= 0 && ftruncate(fd, 4096) == 0, "second memfd");
	m = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	CHECK(m != MAP_FAILED, "mapped writable");
	CHECK(fcntl(fd, F_ADD_SEALS, F_SEAL_FUTURE_WRITE) == 0, "F_SEAL_FUTURE_WRITE added");
	if (m != MAP_FAILED) {
		((char *)m)[0] = 'z';
		CHECK(pread(fd, buf, 1, 0) == 1 && buf[0] == 'z', "existing mapping still writes");
		munmap(m, 4096);
	}
	errno = 0;
	CHECK(write(fd, buf, 1) == -1 && errno == EPERM, "future write: write refused EPERM");
	errno = 0;
	m = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	CHECK(m == MAP_FAILED && errno == EPERM, "future write: new writable map refused EPERM");
	close(fd);

	printf("sealtest: %d failed\n", fails);
	return fails;
}
