/* posix: what libc-test found missing (Sources.Lib.CLib ReadMe): "." and
 * "..", a relative chdir and getcwd, /tmp, /dev/null, /dev/zero and
 * /dev/shm, futimens with UTIME_NOW and UTIME_OMIT, setrlimit kept and
 * RLIMIT_NOFILE enforced, SOCK_CLOEXEC, and MAP_POPULATE. */
#include "common.h"
#include <errno.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>

int main(int argc, char **argv)
{
	char start[512], here[512], want[600];
	struct stat st;
	struct rlimit rl;
	char buffer[16];
	int fd, s;
	FILE *f;
	time_t t;

	test_start(argc, argv);

	/* "." and "..", chdir and getcwd. */
	CHECK(chdir(test_dir) == 0);
	CHECK(getcwd(start, sizeof start) != NULL);
	CHECK(strcmp(start, test_dir) == 0);
	CHECK(stat(".", &st) == 0 && S_ISDIR(st.st_mode));
	CHECK(mkdir("pdir", 0755) == 0 || errno == EEXIST);
	CHECK(chdir("pdir") == 0);
	CHECK(getcwd(here, sizeof here) != NULL);
	snprintf(want, sizeof want, "%s/pdir", start);
	CHECK(strcmp(here, want) == 0);
	CHECK(chdir("./../pdir/..") == 0);
	CHECK(getcwd(here, sizeof here) != NULL && strcmp(here, start) == 0);
	CHECK(stat("pdir/../pdir/.", &st) == 0 && S_ISDIR(st.st_mode));
	CHECK(stat("/..", &st) == 0 && S_ISDIR(st.st_mode));
	CHECK(rmdir("pdir") == 0);
	printf("dot and dotdot: done\n");

	/* /dev. */
	CHECK(stat("/dev/null", &st) == 0 && S_ISCHR(st.st_mode));
	CHECK(stat("/dev", &st) == 0 && S_ISDIR(st.st_mode));
	CHECK(stat("/dev/null/x", &st) != 0 && errno == ENOTDIR);
	CHECK(unlink("/dev/null") != 0 && errno == EPERM);
	fd = open("/dev/null", O_RDWR);
	CHECK(fd >= 0);
	CHECK(write(fd, "gone", 4) == 4);
	CHECK(read(fd, buffer, sizeof buffer) == 0);
	CHECK(fstat(fd, &st) == 0 && S_ISCHR(st.st_mode));
	close(fd);
	fd = open("/dev/zero", O_RDONLY);
	memset(buffer, 'x', sizeof buffer);
	CHECK(fd >= 0 && read(fd, buffer, 8) == 8 && buffer[0] == 0 && buffer[7] == 0 && buffer[8] == 'x');
	close(fd);
	printf("dev: done\n");

	/* /tmp and /dev/shm. */
	CHECK(stat("/tmp", &st) == 0 && S_ISDIR(st.st_mode));
	f = tmpfile();
	CHECK(f != NULL);
	if (f) {
		fputs("hello", f);
		fflush(f);
		CHECK(fstat(fileno(f), &st) == 0 && st.st_size == 5);
		rewind(f);
		CHECK(fgets(buffer, sizeof buffer, f) && strcmp(buffer, "hello") == 0);
		fclose(f);
	}
	fd = shm_open("/t_posix_shm", O_RDWR | O_CREAT, 0666);
	CHECK(fd >= 0);
	if (fd >= 0) {
		close(fd);
		CHECK(stat("/dev/shm/t_posix_shm", &st) == 0);
		CHECK(shm_unlink("/t_posix_shm") == 0);
	}
	/* Removed while open: still read and written until it is closed. */
	fd = open("gone", O_RDWR | O_CREAT | O_TRUNC, 0644);
	CHECK(fd >= 0 && write(fd, "abc", 3) == 3);
	CHECK(unlink("gone") == 0);
	CHECK(stat("gone", &st) != 0 && errno == ENOENT);
	CHECK(lseek(fd, 0, SEEK_SET) == 0 && read(fd, buffer, 3) == 3 && memcmp(buffer, "abc", 3) == 0);
	CHECK(fstat(fd, &st) == 0 && st.st_size == 3);
	s = open("gone", O_RDWR | O_CREAT | O_EXCL, 0644);
	CHECK(s >= 0);
	if (s >= 0) { close(s); unlink("gone"); }
	close(fd);
	printf("tmp: done\n");

	/* Record locks: a child sees the parent's, and its own is refused. */
	fd = open("locked", O_RDWR | O_CREAT | O_TRUNC, 0644);
	CHECK(fd >= 0);
	{
		struct flock fl = { .l_type = F_WRLCK, .l_whence = SEEK_SET, .l_start = 0, .l_len = 10 };
		pid_t child;
		int status = -1;
		CHECK(fcntl(fd, F_SETLK, &fl) == 0);
		child = fork();
		if (child == 0) {
			struct flock want = { .l_type = F_WRLCK, .l_whence = SEEK_SET, .l_start = 5, .l_len = 1 };
			struct flock other = { .l_type = F_RDLCK, .l_whence = SEEK_SET, .l_start = 20, .l_len = 0 };
			int bad = fcntl(fd, F_SETLK, &want) == 0 || errno != EAGAIN;
			bad |= fcntl(fd, F_GETLK, &want) != 0 || want.l_type != F_WRLCK || want.l_pid != getppid() ||
			       want.l_start != 0 || want.l_len != 10;
			bad |= fcntl(fd, F_SETLK, &other) != 0;
			_exit(bad);
		}
		CHECK(child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
		fl.l_type = F_UNLCK;
		CHECK(fcntl(fd, F_SETLK, &fl) == 0);
	}
	close(fd);
	CHECK(unlink("locked") == 0);
	printf("locks: done\n");

	/* futimens. */
	fd = open("times", O_RDWR | O_CREAT | O_TRUNC, 0644);
	CHECK(fd >= 0);
	/* A time FAT can hold (from 1980, to 2 s), since the test directory
	 * is on the card. */
	CHECK(futimens(fd, (struct timespec[2]){ { 0 }, { 1600000000, 0 } }) == 0);
	CHECK(fstat(fd, &st) == 0 && st.st_mtime == 1600000000);
	t = time(0);
	CHECK(futimens(fd, (struct timespec[2]){ { .tv_nsec = UTIME_OMIT }, { .tv_nsec = UTIME_NOW } }) == 0);
	CHECK(fstat(fd, &st) == 0 && st.st_mtime >= t - 2 && st.st_mtime <= t + 2);
	CHECK(futimens(fd, (struct timespec[2]){ { .tv_nsec = UTIME_OMIT }, { .tv_nsec = UTIME_OMIT } }) == 0);
	CHECK(fstat(fd, &st) == 0 && st.st_mtime >= t - 2 && st.st_mtime <= t + 2);
	CHECK(futimens(-1, (struct timespec[2]){ { 0 }, { 0 } }) != 0 && errno == EBADF);
	close(fd);
	CHECK(unlink("times") == 0);
	printf("futimens: done\n");

	/* Limits. */
	CHECK(getrlimit(RLIMIT_NOFILE, &rl) == 0 && rl.rlim_cur == 64);
	CHECK(getrlimit(RLIMIT_STACK, &rl) == 0 && rl.rlim_cur == RLIM_INFINITY);
	CHECK(setrlimit(RLIMIT_STACK, &(struct rlimit){ 102400, 102400 }) == 0);
	CHECK(getrlimit(RLIMIT_STACK, &rl) == 0 && rl.rlim_cur == 102400 && rl.rlim_max == 102400);
	CHECK(setrlimit(RLIMIT_NOFILE, &(struct rlimit){ 65, 65 }) != 0 && errno == EPERM);
	CHECK(setrlimit(RLIMIT_NOFILE, &(struct rlimit){ 9, 8 }) != 0 && errno == EINVAL);
	CHECK(setrlimit(RLIMIT_NOFILE, &(struct rlimit){ 3, 64 }) == 0);
	fd = open("/dev/null", O_RDONLY);
	CHECK(fd < 0 && errno == EMFILE);
	CHECK(dup(1) < 0 && errno == EMFILE);
	CHECK(setrlimit(RLIMIT_NOFILE, &(struct rlimit){ 64, 64 }) == 0);
	fd = open("/dev/null", O_RDONLY);
	CHECK(fd >= 3);
	close(fd);
	printf("limits: done\n");

	/* SOCK_CLOEXEC. */
	s = socket(PF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
	CHECK(s >= 0 && (fcntl(s, F_GETFD) & FD_CLOEXEC) != 0);
	if (s >= 0) {
		CHECK(fcntl(s, F_SETFD, 0) == 0 && fcntl(s, F_GETFD) == 0);
		close(s);
	}
	s = socket(PF_INET, SOCK_STREAM, 0);
	CHECK(s >= 0 && fcntl(s, F_GETFD) == 0);
	if (s >= 0) close(s);
	printf("cloexec: done\n");

	/* MAP_POPULATE (OS_VM 6 R6 bit 2): a private writable mapping has its
	 * own copy of each page before mmap returns, so a later write through
	 * the descriptor is not seen in it; without the flag the page is
	 * filled from the file when first touched, and is. */
	for (int populate = 0; populate < 2; populate++) {
		char *map;
		fd = open("populate", O_RDWR | O_CREAT | O_TRUNC, 0644);
		CHECK(fd >= 0 && write(fd, "abcdefgh", 8) == 8);
		map = mmap(NULL, 4096, PROT_READ | PROT_WRITE,
		           MAP_PRIVATE | (populate ? MAP_POPULATE : 0), fd, 0);
		CHECK(map != MAP_FAILED);
		CHECK(pwrite(fd, "Z", 1, 3) == 1);
		if (map != MAP_FAILED) {
			CHECK(map[0] == 'a' && map[3] == (populate ? 'd' : 'Z'));
			map[0] = 'Q';
			CHECK(pread(fd, buffer, 1, 0) == 1 && buffer[0] == 'a');
			CHECK(munmap(map, 4096) == 0);
		}
		close(fd);
		CHECK(unlink("populate") == 0);
	}
	printf("populate: done\n");

	return test_end("t_posix");
}
