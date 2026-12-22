/* mapsharedtest: MAP_SHARED as Wayland's wl_shm (a memfd passed over a
 * socket and mapped by the receiver, grown by ftruncate and mremap),
 * Chromium's and Ladybird's shared buffers and GTK use it.  Anonymous
 * shared memory across fork, both ways, with atomics and a process-shared
 * semaphore; a file mapped shared in two processes; msync then read(),
 * write() then the mapping; a memfd passed by SCM_RIGHTS to a process that
 * did not have it; MAP_PRIVATE copy-on-write unaffected; munmap of part of
 * a shared mapping; mprotect; an offset; shm_open.  One line per check,
 * "ok" or "FAIL"; exit status the number of failures.  Build as the
 * suite's programs (Tools/mk/sdk.mk, riscos64.specs). */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <semaphore.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static int fails;
#define CHECK(c, what) do { if (c) printf("ok   %s\n", what); \
	else { printf("FAIL %s (errno %d)\n", what, errno); fails++; } } while (0)

#define PG 4096
#define FILE1 "/tmp/mapsharedtest.dat"

/* A child that runs fn and exits with its result; the parent's status. */
static int in_child(int (*fn)(void *), void *arg)
{
	int status = -1;
	pid_t pid;
	fflush(stdout);
	if ((pid = fork()) == 0) _exit(fn(arg));
	if (pid < 0 || waitpid(pid, &status, 0) != pid) return -1;
	return status;
}

static int touch_write(void *p) { *(volatile char *)p = 1; return 0; }
static int touch_read(void *p) { return *(volatile char *)p == 0x7f ? 0 : 0; }

static void sync_wait(int fd) { char c; (void)read(fd, &c, 1); }
static void sync_post(int fd) { (void)write(fd, "s", 1); }

static int send_fd(int s, int fd)
{
	char control[CMSG_SPACE(sizeof(int))] = { 0 };
	struct iovec iov = { "F", 1 };
	struct msghdr m = { .msg_iov = &iov, .msg_iovlen = 1, .msg_control = control,
	                    .msg_controllen = sizeof control };
	struct cmsghdr *c = CMSG_FIRSTHDR(&m);
	c->cmsg_level = SOL_SOCKET; c->cmsg_type = SCM_RIGHTS; c->cmsg_len = CMSG_LEN(sizeof(int));
	memcpy(CMSG_DATA(c), &fd, sizeof fd);
	return sendmsg(s, &m, 0) == 1 ? 0 : -1;
}

static int recv_fd(int s)
{
	union { char b[CMSG_SPACE(sizeof(int))]; struct cmsghdr a; } control;
	char byte;
	int fd = -1;
	struct iovec iov = { &byte, 1 };
	struct msghdr m = { .msg_iov = &iov, .msg_iovlen = 1, .msg_control = control.b,
	                    .msg_controllen = sizeof control };
	if (recvmsg(s, &m, MSG_CMSG_CLOEXEC) != 1) return -1;
	struct cmsghdr *c = CMSG_FIRSTHDR(&m);
	if (!c || c->cmsg_type != SCM_RIGHTS) return -1;
	memcpy(&fd, CMSG_DATA(c), sizeof fd);
	return fd;
}

int main(void)
{
	int status, ab[2], ba[2], r;
	pid_t pid;
	char buf[64];

	setvbuf(stdout, NULL, _IOLBF, 0);

	/* 1. Anonymous shared memory across fork, both ways. */
	{
		volatile char *m = mmap(NULL, 4 * PG, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
		CHECK(m != MAP_FAILED, "mmap MAP_SHARED | MAP_ANONYMOUS");
		CHECK(m != MAP_FAILED && m[0] == 0 && m[3 * PG + 5] == 0, "zero filled");
		m[0] = 'a';                                   /* before the fork */
		CHECK(pipe(ab) == 0 && pipe(ba) == 0, "pipes to keep step");
		fflush(stdout);
		if ((pid = fork()) == 0) {
			int r = 0;
			if (m[0] != 'a') r |= 1;
			sync_wait(ab[0]);
			if (m[PG] != 'P') r |= 2;                 /* the parent's store after the fork */
			m[2 * PG] = 'C';
			sync_post(ba[1]);
			_exit(r);
		}
		m[PG] = 'P';
		sync_post(ab[1]);
		sync_wait(ba[0]);
		CHECK(m[2 * PG] == 'C', "the child's store is seen by the parent");
		waitpid(pid, &status, 0);
		CHECK(WIFEXITED(status) && !(WEXITSTATUS(status) & 1), "the child sees what was stored before fork");
		CHECK(WIFEXITED(status) && !(WEXITSTATUS(status) & 2), "the child sees the parent's store after fork");

		/* Atomics from both. */
		uint64_t *counter = (uint64_t *)(m + 3 * PG);
		*counter = 0;
		fflush(stdout);
		if ((pid = fork()) == 0) {
			for (int i = 0; i < 100000; i++) __atomic_fetch_add(counter, 1, __ATOMIC_SEQ_CST);
			_exit(0);
		}
		for (int i = 0; i < 100000; i++) __atomic_fetch_add(counter, 1, __ATOMIC_SEQ_CST);
		waitpid(pid, &status, 0);
		CHECK(*counter == 200000, "atomic adds from parent and child: 200000");

		/* A process-shared semaphore (futex on shared memory). */
		sem_t *sem = (sem_t *)(m + 3 * PG + 64);
		CHECK(sem_init(sem, 1, 0) == 0, "sem_init(pshared)");
		fflush(stdout);
		if ((pid = fork()) == 0) { usleep(100000); sem_post(sem); _exit(0); }
		struct timespec ts;
		clock_gettime(CLOCK_REALTIME, &ts); ts.tv_sec += 3;
		CHECK(sem_timedwait(sem, &ts) == 0, "the child's sem_post wakes the parent's wait");
		waitpid(pid, &status, 0);

		/* The parent unmaps; the child still has it. */
		fflush(stdout);
		if ((pid = fork()) == 0) {
			sync_wait(ab[0]);
			int r = m[2 * PG] == 'C' ? 0 : 1;
			m[2 * PG] = 'D';
			_exit(r);
		}
		CHECK(munmap((void *)m, 4 * PG) == 0, "the parent unmaps while the child has it");
		sync_post(ab[1]);
		waitpid(pid, &status, 0);
		CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0, "the child's copy still works");
		close(ab[0]); close(ab[1]); close(ba[0]); close(ba[1]);
	}

	/* 2. MAP_PRIVATE anonymous across fork: copy on write. */
	{
		volatile char *m = mmap(NULL, PG, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		m[0] = 'x';
		fflush(stdout);
		if ((pid = fork()) == 0) { int r = m[0] == 'x' ? 0 : 1; m[0] = 'y'; _exit(r); }
		waitpid(pid, &status, 0);
		CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0 && m[0] == 'x',
		      "MAP_PRIVATE: the child sees the copy, its store is its own");
		munmap((void *)m, PG);
	}

	/* 3. A file mapped shared by two processes, each mapping it itself. */
	{
		int f = open(FILE1, O_RDWR | O_CREAT | O_TRUNC, 0600);
		char *m;
		CHECK(f >= 0 && ftruncate(f, 3 * PG) == 0, "a three-page file");
		m = mmap(NULL, 3 * PG, PROT_READ | PROT_WRITE, MAP_SHARED, f, 0);
		CHECK(m != MAP_FAILED, "mapped MAP_SHARED");
		CHECK(pipe(ab) == 0 && pipe(ba) == 0, "pipes to keep step");
		fflush(stdout);
		if ((pid = fork()) == 0) {
			int g = open(FILE1, O_RDWR), r = 0;
			volatile char *n = mmap(NULL, 3 * PG, PROT_READ | PROT_WRITE, MAP_SHARED, g, 0);
			if (n == MAP_FAILED) _exit(9);
			sync_wait(ab[0]);
			if (memcmp((char *)n + 10, "parent", 6) != 0) r |= 1;
			memcpy((char *)n + PG + 10, "child", 5);
			sync_post(ba[1]);
			_exit(r);
		}
		memcpy(m + 10, "parent", 6);
		sync_post(ab[1]);
		sync_wait(ba[0]);
		CHECK(memcmp(m + PG + 10, "child", 5) == 0, "the other process's store through its own mapping is seen");
		waitpid(pid, &status, 0);
		CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0, "it sees ours through its own mapping");

		/* msync then read(); write() then the mapping. */
		memcpy(m + 2 * PG, "synced", 6);
		CHECK(msync(m, 3 * PG, MS_SYNC) == 0, "msync(MS_SYNC)");
		CHECK(pread(f, buf, 6, 2 * PG) == 6 && memcmp(buf, "synced", 6) == 0, "read() after msync sees the store");
		{
			int g = open(FILE1, O_RDONLY);
			CHECK(g >= 0 && pread(g, buf, 5, PG + 10) == 5 && memcmp(buf, "child", 5) == 0,
			      "another open of the file reads the other process's store");
			close(g);
		}
		CHECK(pwrite(f, "written", 7, 2 * PG + 100) == 7 && memcmp(m + 2 * PG + 100, "written", 7) == 0,
		      "write() is seen through the mapping");

		/* MAP_PRIVATE of the same file. */
		char *pv = mmap(NULL, 3 * PG, PROT_READ | PROT_WRITE, MAP_PRIVATE, f, 0);
		CHECK(pv != MAP_FAILED && memcmp(pv + 10, "parent", 6) == 0, "MAP_PRIVATE of it reads the file");
		if (pv != MAP_FAILED) {
			memcpy(pv + 10, "privat", 6);
			CHECK(memcmp(m + 10, "parent", 6) == 0 && pread(f, buf, 6, 10) == 6 &&
			      memcmp(buf, "parent", 6) == 0, "a store to the private copy reaches neither the file nor the shared map");
			memcpy(m + 20, "after", 5);
			CHECK(memcmp(pv + 10, "privat", 6) == 0, "the private copy keeps its own store");
			munmap(pv, 3 * PG);
		}

		/* An offset. */
		char *off = mmap(NULL, PG, PROT_READ | PROT_WRITE, MAP_SHARED, f, PG);
		CHECK(off != MAP_FAILED && memcmp(off + 10, "child", 5) == 0, "mapped at offset 4096: page 1");
		if (off != MAP_FAILED) {
			off[50] = 'O';
			CHECK(m[PG + 50] == 'O', "a store at the offset mapping is seen in the whole one");
			munmap(off, PG);
		}

		/* munmap the middle page: the others stay shared, the hole faults. */
		CHECK(munmap(m + PG, PG) == 0, "munmap the middle page");
		fflush(stdout);
		if ((pid = fork()) == 0) { m[2 * PG + 1] = 'Z'; m[1] = 'Y'; _exit(0); }
		waitpid(pid, &status, 0);
		CHECK(m[2 * PG + 1] == 'Z' && m[1] == 'Y', "the pages either side are still shared");
		status = in_child(touch_write, m + PG);
		CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGSEGV, "the hole: SIGSEGV");

		/* mprotect. */
		CHECK(mprotect(m, PG, PROT_READ) == 0, "mprotect the first page read-only");
		status = in_child(touch_write, m);
		CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGSEGV, "a store to it: SIGSEGV");
		status = in_child(touch_read, m);
		CHECK(WIFEXITED(status), "a load from it is fine");
		CHECK(mprotect(m, PG, PROT_READ | PROT_WRITE) == 0, "mprotect back to read-write");
		fflush(stdout);
		if ((pid = fork()) == 0) { m[2] = 'W'; _exit(0); }
		waitpid(pid, &status, 0);
		CHECK(m[2] == 'W' && pread(f, buf, 1, 2) == 1 && buf[0] == 'W', "after: stores are shared and reach the file");
		munmap(m, PG);
		munmap(m + 2 * PG, PG);
		close(f);
		f = open(FILE1, O_RDONLY);
		/* "synced" at page 2, its second byte then 'Z' from the child. */
		memset(buf, 0, 8);
		r = f >= 0 ? (int)pread(f, buf, 6, 2 * PG) : -1;
		if (r != 6 || memcmp(buf, "sZnced", 6) != 0) printf("     (read %d: \"%.6s\")\n", r, buf);
		CHECK(r == 6 && memcmp(buf, "sZnced", 6) == 0, "unmapped and closed: the file keeps the stores");
		close(f);
		unlink(FILE1);
		close(ab[0]); close(ab[1]); close(ba[0]); close(ba[1]);
	}

	/* 4. Wayland's wl_shm: a memfd passed over a socket to a process that
	 * did not have it, mapped there, written both ways, then grown. */
	{
		int sv[2], mfd;
		char *m;
		CHECK(socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sv) == 0 && pipe(ab) == 0 && pipe(ba) == 0,
		      "a socket pair to the compositor");
		fflush(stdout);
		if ((pid = fork()) == 0) {                  /* the compositor */
			int r = 0, fd = recv_fd(sv[1]);
			volatile char *c;
			if (fd < 0) _exit(20);
			c = mmap(NULL, 16 * PG, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
			if (c == MAP_FAILED) _exit(21);
			if (memcmp((char *)c, "pixels", 6) != 0 || c[15 * PG] != 'e') r |= 1;
			c[8 * PG] = 'R';                          /* a release */
			sync_post(ba[1]);
			sync_wait(ab[0]);                         /* the client grew the pool */
			c = mremap((void *)c, 16 * PG, 32 * PG, MREMAP_MAYMOVE);
			if (c == MAP_FAILED) _exit(22);
			if (c[0] != 'p' || c[31 * PG] != 'g') r |= 2;
			c[30 * PG] = 'G';
			sync_post(ba[1]);
			_exit(r);
		}
		close(ab[0]); close(ba[1]);             /* a compositor that ends early: end of file */
		mfd = memfd_create("wl_shm", MFD_CLOEXEC | MFD_ALLOW_SEALING);
		CHECK(mfd >= 0 && ftruncate(mfd, 16 * PG) == 0, "memfd_create and ftruncate 64 KB");
		m = mmap(NULL, 16 * PG, PROT_READ | PROT_WRITE, MAP_SHARED, mfd, 0);
		CHECK(m != MAP_FAILED, "the client maps it MAP_SHARED");
		memcpy(m, "pixels", 6);
		m[15 * PG] = 'e';
		CHECK(send_fd(sv[0], mfd) == 0, "sent with SCM_RIGHTS");
		sync_wait(ba[0]);
		CHECK(m[8 * PG] == 'R', "the receiver's store through its mapping is seen by the sender");
		CHECK(ftruncate(mfd, 32 * PG) == 0, "the client grows the pool to 128 KB");
		m = mremap(m, 16 * PG, 32 * PG, MREMAP_MAYMOVE);
		CHECK(m != MAP_FAILED, "and mremaps its mapping (MREMAP_MAYMOVE)");
		if (m != MAP_FAILED) {
			CHECK(m[0] == 'p' && m[8 * PG] == 'R', "the old contents moved with it");
			m[31 * PG] = 'g';
		}
		sync_post(ab[1]);
		sync_wait(ba[0]);
		CHECK(m != MAP_FAILED && m[30 * PG] == 'G', "the receiver's store in the grown part is seen");
		if (m != MAP_FAILED) munmap(m, 32 * PG);
		waitpid(pid, &status, 0);
		if (!WIFEXITED(status) || WEXITSTATUS(status)) printf("     (compositor status %#x)\n", status);
		CHECK(WIFEXITED(status) && !(WEXITSTATUS(status) & ~3) && WEXITSTATUS(status) < 20,
		      "the receiver mapped the passed memfd");
		CHECK(WIFEXITED(status) && !(WEXITSTATUS(status) & 1), "the receiver saw the sender's pixels");
		CHECK(WIFEXITED(status) && !(WEXITSTATUS(status) & 2) && WEXITSTATUS(status) < 20,
		      "the receiver's mremap of the grown pool sees the sender's store");
		close(mfd); close(sv[0]); close(sv[1]);
		close(ab[1]); close(ba[0]);
	}

	/* 5. shm_open in two processes. */
	{
		int fd;
		char *m;
		shm_unlink("/mapsharedtest");
		fd = shm_open("/mapsharedtest", O_RDWR | O_CREAT | O_EXCL, 0600);
		CHECK(fd >= 0 && ftruncate(fd, PG) == 0, "shm_open and ftruncate");
		m = mmap(NULL, PG, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
		CHECK(m != MAP_FAILED, "mapped shared");
		fflush(stdout);
		if ((pid = fork()) == 0) {
			int g = shm_open("/mapsharedtest", O_RDWR, 0);
			char *n = g < 0 ? MAP_FAILED : mmap(NULL, PG, PROT_READ | PROT_WRITE, MAP_SHARED, g, 0);
			if (n == MAP_FAILED) _exit(1);
			strcpy(n + 8, "shm-child");
			_exit(0);
		}
		waitpid(pid, &status, 0);
		CHECK(m != MAP_FAILED && WIFEXITED(status) && WEXITSTATUS(status) == 0 && strcmp(m + 8, "shm-child") == 0,
		      "another process's shm_open mapping is the same memory");
		shm_unlink("/mapsharedtest");
		close(fd);
	}

	printf("mapsharedtest: %d failed\n", fails);
	return fails;
}
