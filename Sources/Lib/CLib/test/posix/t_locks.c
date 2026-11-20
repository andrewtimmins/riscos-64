/* locks: record locks (fcntl) between tasks, and flock.  A write lock
 * another task holds is EAGAIN to F_SETLK and waited for by F_SETLKW;
 * F_GETLK names its holder; a task's locks go when it closes any
 * descriptor on the file and when it ends.  flock belongs to the open
 * file, as Linux's: a second open of the file is refused even in the
 * same task, a forked child shares it, closing another descriptor on
 * the file leaves it, and it is apart from the record locks. */
#define _GNU_SOURCE
#include "common.h"
#include <errno.h>
#include <poll.h>
#include <sys/file.h>
#include <sys/wait.h>

static char file[700];

static int lock(int fd, int cmd, short type)
{
	struct flock l = { .l_type = type, .l_whence = SEEK_SET, .l_start = 0, .l_len = 0 };
	return fcntl(fd, cmd, &l);
}

static int child_status(pid_t c)
{
	int st = -1;
	if (c <= 0 || waitpid(c, &st, 0) != c || !WIFEXITED(st)) return -1;
	return WEXITSTATUS(st);
}

int main(int argc, char **argv)
{
	int fd, fd2, fd3, p[2];
	pid_t c, me = getpid();
	char b;

	test_start(argc, argv);
	snprintf(file, sizeof file, "%s/locks.tmp", test_dir);
	fd = open(file, O_RDWR | O_CREAT | O_TRUNC, 0644);
	CHECK(fd >= 0);
	CHECK(write(fd, "0123456789", 10) == 10);

	/* Another task: EAGAIN, and F_GETLK says who. */
	CHECK(lock(fd, F_SETLK, F_WRLCK) == 0);
	c = fork();
	if (c == 0) {
		struct flock l = { .l_type = F_WRLCK, .l_whence = SEEK_SET };
		int f = open(file, O_RDWR);
		if (f < 0) _exit(1);
		errno = 0;
		if (lock(f, F_SETLK, F_WRLCK) != -1 || (errno != EAGAIN && errno != EACCES)) _exit(2);
		if (lock(f, F_SETLK, F_RDLCK) != -1) _exit(3);
		if (fcntl(f, F_GETLK, &l) != 0 || l.l_type != F_WRLCK || l.l_pid != me) _exit(4);
		_exit(0);
	}
	CHECK(child_status(c) == 0);
	printf("fcntl: another task's write lock is EAGAIN, F_GETLK names it\n");

	/* F_SETLKW waits until the holder closes a descriptor on the file. */
	CHECK(pipe(p) == 0);
	c = fork();
	if (c == 0) {
		int f = open(file, O_RDWR);
		close(p[0]);
		if (f < 0 || lock(f, F_SETLKW, F_WRLCK) != 0) _exit(1);
		(void)!write(p[1], "L", 1);
		_exit(0);
	}
	close(p[1]);
	{
		struct pollfd w = { .fd = p[0], .events = POLLIN };
		CHECK(poll(&w, 1, 300) == 0);          /* still waiting */
		fd2 = open(file, O_RDONLY);
		CHECK(fd2 >= 0);
		close(fd2);                            /* any close lets go */
		CHECK(poll(&w, 1, 5000) == 1 && read(p[0], &b, 1) == 1 && b == 'L');
	}
	CHECK(child_status(c) == 0);
	close(p[0]);
	printf("fcntl: F_SETLKW waits for the holder's close\n");

	/* A task's locks go as it ends. */
	CHECK(pipe(p) == 0);
	c = fork();
	if (c == 0) {
		int f = open(file, O_RDWR);
		close(p[0]);
		if (f < 0 || lock(f, F_SETLK, F_WRLCK) != 0) _exit(1);
		(void)!write(p[1], "L", 1);
		pause();
		_exit(0);
	}
	close(p[1]);
	CHECK(read(p[0], &b, 1) == 1);
	close(p[0]);
	errno = 0;
	CHECK(lock(fd, F_SETLK, F_WRLCK) == -1 && (errno == EAGAIN || errno == EACCES));
	CHECK(kill(c, SIGKILL) == 0);
	{
		int st;
		CHECK(waitpid(c, &st, 0) == c);
	}
	CHECK(lock(fd, F_SETLK, F_WRLCK) == 0);
	CHECK(lock(fd, F_SETLK, F_UNLCK) == 0);
	printf("fcntl: a task's locks go as it ends\n");

	/* flock: the open file's. */
	CHECK(flock(fd, LOCK_EX) == 0);
	fd2 = open(file, O_RDWR);
	CHECK(fd2 >= 0);
	errno = 0;
	CHECK(flock(fd2, LOCK_EX | LOCK_NB) == -1 && errno == EWOULDBLOCK);
	CHECK(flock(fd2, LOCK_SH | LOCK_NB) == -1 && errno == EWOULDBLOCK);
	printf("flock: a second open file is refused, in the same task\n");
	c = fork();
	if (c == 0) {
		int f = open(file, O_RDWR);
		if (flock(fd, LOCK_EX | LOCK_NB) != 0) _exit(1);       /* shared with the parent */
		if (f < 0 || flock(f, LOCK_EX | LOCK_NB) != -1 || errno != EWOULDBLOCK) _exit(2);
		if (lock(f, F_SETLK, F_WRLCK) != 0) _exit(3);         /* apart from record locks */
		_exit(0);
	}
	CHECK(child_status(c) == 0);
	printf("flock: a forked child shares it; record locks are apart\n");
	fd3 = open(file, O_RDONLY);
	CHECK(fd3 >= 0);
	close(fd3);                                    /* another descriptor's close */
	CHECK(flock(fd2, LOCK_EX | LOCK_NB) == -1 && errno == EWOULDBLOCK);
	c = fork();
	if (c == 0) {
		int f = open(file, O_RDWR);
		_exit(f >= 0 && flock(f, LOCK_SH | LOCK_NB) == -1 && errno == EWOULDBLOCK ? 0 : 1);
	}
	CHECK(child_status(c) == 0);
	printf("flock: kept through another descriptor's close, refused to another task\n");
	close(fd);                                     /* its open file's last descriptor */
	CHECK(flock(fd2, LOCK_EX | LOCK_NB) == 0);
	CHECK(flock(fd2, LOCK_SH) == 0);               /* a change of kind */
	CHECK(flock(fd2, LOCK_UN) == 0);
	close(fd2);
	printf("flock: goes with its open file's last descriptor\n");
	unlink(file);
	return test_end("t_locks");
}
