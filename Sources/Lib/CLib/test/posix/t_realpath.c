/* realpath: musl's asks readlink of each component in turn, and any
 * answer but EINVAL ("not a link") fails the whole name.  /dev, made up
 * by the kernel, answered EPERM, so every name under /dev failed, /dev/shm
 * included (20/11/2026: GTK lost its config directory).  POSIX: the name
 * with no ".", ".." or link left in it, ENOENT for a name that is not
 * there, ENOTDIR for one that goes on through a file. */
#include "common.h"
#include <errno.h>
#include <limits.h>
#include <sys/stat.h>

static void same(const char *name, const char *want)
{
	char got[PATH_MAX];

	errno = 0;
	if (realpath(name, got) == NULL) {
		printf("realpath %s: NULL, errno %d\n", name, errno);
		CHECK(0);
		return;
	}
	if (strcmp(got, want) != 0) {
		printf("realpath %s: %s, wanted %s\n", name, got, want);
		CHECK(0);
		return;
	}
	printf("%s -> %s\n", name, got);
}

static void fails(const char *name, int want)
{
	char got[PATH_MAX];
	char *r;

	errno = 0;
	r = realpath(name, got);
	if (r != NULL || errno != want) {
		printf("realpath %s: %s, errno %d, wanted errno %d\n", name, r ? got : "NULL", errno, want);
		CHECK(0);
		return;
	}
	printf("%s: errno %s\n", name, want == ENOENT ? "ENOENT" : want == ENOTDIR ? "ENOTDIR" : "?");
}

/* Two names for one object: the same device and number. */
static int identical(const char *a, const char *b)
{
	struct stat sa, sb;

	return stat(a, &sa) == 0 && stat(b, &sb) == 0 && sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino;
}

int main(int argc, char **argv)
{
	char cwd[PATH_MAX], want[PATH_MAX + 16], got[PATH_MAX], buf[64];
	int fd;

	test_start(argc, argv);
	unlink("/dev/shm/rp.lnk");
	unlink("/dev/shm/rp.tmp");
	fd = open("/dev/shm/rp.tmp", O_WRONLY | O_CREAT | O_TRUNC, 0644);
	CHECK(fd >= 0);
	if (fd >= 0) close(fd);
	CHECK(symlink("rp.tmp", "/dev/shm/rp.lnk") == 0);

	/* readlink itself: EINVAL for what is not a link, made-up or not. */
	errno = 0;
	CHECK(readlink("/dev", buf, sizeof buf) == -1 && errno == EINVAL);
	errno = 0;
	CHECK(readlink("/dev/null", buf, sizeof buf) == -1 && errno == EINVAL);
	errno = 0;
	CHECK(readlink("/dev/shm/rp.tmp", buf, sizeof buf) == -1 && errno == EINVAL);
	errno = 0;
	CHECK(readlink("/dev/shm/none", buf, sizeof buf) == -1 && errno == ENOENT);
	CHECK(readlink("/dev/shm/rp.lnk", buf, sizeof buf) == 6 && memcmp(buf, "rp.tmp", 6) == 0);
	printf("readlink: EINVAL for /dev, /dev/null and a file, ENOENT, a link's text\n");

	same("/", "/");
	same("/dev", "/dev");
	same("/dev/", "/dev");
	same("/dev/null", "/dev/null");
	same("/dev/shm", "/dev/shm");
	same("/dev/shm/rp.tmp", "/dev/shm/rp.tmp");
	same("/dev/shm/rp.lnk", "/dev/shm/rp.tmp");
	same("/dev/shm/./rp.tmp", "/dev/shm/rp.tmp");
	same("/dev/shm/../shm/rp.lnk", "/dev/shm/rp.tmp");
	/* Three or more leading slashes are one (POSIX 4.16); exactly two are
	 * implementation-defined, and musl keeps them (src/misc/realpath.c). */
	same("///dev///shm/", "/dev/shm");
	same("//dev///shm/", "//dev/shm");

	/* Relative names, from /dev/shm: by the current directory's name,
	 * whatever getcwd calls it. */
	CHECK(chdir("/dev/shm") == 0);
	CHECK(getcwd(cwd, sizeof cwd) != NULL);
	CHECK(realpath(".", got) != NULL && strcmp(got, cwd) == 0);
	snprintf(want, sizeof want, "%s/rp.tmp", cwd);
	CHECK(realpath("rp.lnk", got) != NULL && strcmp(got, want) == 0);
	CHECK(realpath("..", got) != NULL && identical(got, ".."));
	printf(". is getcwd, rp.lnk is getcwd/rp.tmp, .. is the directory above\n");

	fails("", ENOENT);
	fails("/none", ENOENT);
	fails("/dev/none", ENOENT);
	fails("/dev/shm/none", ENOENT);
	fails("/dev/shm/none/x", ENOENT);
	fails("/dev/shm/rp.tmp/x", ENOTDIR);

	CHECK(unlink("/dev/shm/rp.lnk") == 0);
	CHECK(unlink("/dev/shm/rp.tmp") == 0);
	return test_end("t_realpath");
}
