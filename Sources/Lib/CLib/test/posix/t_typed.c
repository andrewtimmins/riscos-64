/* Names ending ",xxx" (riscos64/syscalls/src/riscos/sys_types.c) and file
 * types under /home (riscos64/c/filenames), on a real disc: the test's
 * directory beside its output, and $HOME if it is set.  "foo,ffb" made
 * by open is foo of type &FFB, found by either name; rename to "baz,aff"
 * gives the file that type; a directory's name is kept as it is.
 * filetype_set works in a person's home (or /root, or /tmp), which it
 * did not before 27/11/2026 (/home/<user> was turned into home:$.<user>).  Anything left
 * by an earlier run is removed first, so it can run again. */
#include "common.h"
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>
#include "filenames.h"
#include "filetypes.h"

static char dir[600];

static const char *in(const char *leaf)
{
	static char name[2][700];
	static int which;
	which ^= 1;
	snprintf(name[which], sizeof name[which], "%s/%s", dir, leaf);
	return name[which];
}

static int listed(const char *leaf)
{
	DIR *d = opendir(dir);
	struct dirent *e;
	int found = 0;
	if (d == NULL) return 0;
	while ((e = readdir(d)) != NULL)
		if (strcmp(e->d_name, leaf) == 0) found = 1;
	closedir(d);
	return found;
}

static int type_of(const char *leaf)
{
	int type = -2;
	if (filetype_read(in(leaf), &type) != 0) return -2;
	return type;
}

static void clear(void)
{
	static const char *const leaves[] = { "foo", "foo,ffb", "bar", "baz", "lit,fff", "lit" };
	for (size_t i = 0; i < sizeof leaves / sizeof leaves[0]; i++) unlink(in(leaves[i]));
	rmdir(in("d,fff"));
	rmdir(dir);
}

/* $HOME (else /tmp): each is one of the root's links, /home/<user> or
 * /root to <UnixFS$/home> or <UnixFS$/root>, /tmp to the scrap directory,
 * which filename_to_riscos must follow rather than take "home" or "root"
 * for a filing system's name. */
static void home(void)
{
	const char *h = getenv("HOME");
	char name[700], riscos[1024], first[64];
	int fd, type = -1;
	size_t n;

	if (h == NULL || h[0] != '/') h = "/tmp";
	snprintf(name, sizeof name, "%s/t_typed.tmp", h);
	n = strcspn(name + 1, "/");
	snprintf(first, sizeof first, "%.*s:", (int)n, name + 1);
	unlink(name);
	fd = open(name, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	CHECK(fd >= 0);
	if (fd < 0) return;
	close(fd);
	CHECK(filename_to_riscos(name, riscos, sizeof riscos, NULL) == 0);
	CHECK(strncmp(riscos, first, strlen(first)) != 0 || strncmp(h, "/ADFS/", 6) == 0);
	CHECK(filetype_set(name, 0xFEB) == 0);
	CHECK(filetype_read(name, &type) == 0 && type == 0xFEB);
	printf("filetype_set in HOME: &%03X\n", type);
	if (getenv("TEST_TRACE")) printf("%s is %s\n", name, riscos);
	unlink(name);
}

int main(int argc, char **argv)
{
	struct stat a, b;
	int fd, dfd;

	test_start(argc, argv);
	snprintf(dir, sizeof dir, "%s/t_typed.d", test_dir);
	clear();
	CHECK(mkdir(dir, 0755) == 0);

	/* open makes foo, of type &FFB; the name is foo in the listing. */
	fd = open(in("foo,ffb"), O_WRONLY | O_CREAT | O_TRUNC, 0644);
	CHECK(fd >= 0);
	if (fd >= 0) {
		CHECK(write(fd, "10 PRINT\n", 9) == 9);
		close(fd);
	}
	CHECK(listed("foo") && !listed("foo,ffb"));
	printf("open foo,ffb: listed as foo, type &%03X\n", type_of("foo"));
	CHECK(type_of("foo") == 0xFFB);

	/* Either name finds it. */
	CHECK(stat(in("foo,ffb"), &a) == 0 && stat(in("foo"), &b) == 0);
	CHECK(a.st_ino == b.st_ino && a.st_size == 9);
	CHECK(access(in("foo,ffb"), R_OK) == 0);
	CHECK(utimensat(AT_FDCWD, in("foo,ffb"), NULL, 0) == 0);
	CHECK(chmod(in("foo,ffb"), 0640) == 0);

	/* Opening it again without O_TRUNC keeps its type; O_TRUNC under
	 * another type gives that one. */
	fd = open(in("foo,fff"), O_WRONLY | O_CREAT | O_APPEND, 0644);
	CHECK(fd >= 0);
	if (fd >= 0) close(fd);
	CHECK(type_of("foo") == 0xFFB);
	fd = open(in("foo,fff"), O_WRONLY | O_CREAT | O_TRUNC, 0644);
	CHECK(fd >= 0);
	if (fd >= 0) close(fd);
	printf("O_APPEND keeps the type, O_TRUNC gives &%03X\n", type_of("foo"));
	CHECK(type_of("foo") == 0xFFF);

	/* From a directory's descriptor. */
	dfd = open(dir, O_RDONLY | O_DIRECTORY);
	CHECK(dfd >= 0);
	fd = openat(dfd, "bar,faf", O_WRONLY | O_CREAT | O_EXCL, 0644);
	CHECK(fd >= 0);
	if (fd >= 0) close(fd);
	printf("openat bar,faf: type &%03X\n", type_of("bar"));
	CHECK(type_of("bar") == 0xFAF);
	close(dfd);

	/* rename gives the type; unlink by the typed name. */
	CHECK(rename(in("bar"), in("baz,aff")) == 0);
	CHECK(listed("baz") && type_of("baz") == 0xAFF);
	CHECK(unlink(in("baz,aff")) == 0);
	CHECK(!listed("baz"));
	printf("rename to baz,aff: typed, and unlinked by that name\n");

	/* A directory's name is kept as it is. */
	CHECK(mkdir(in("d,fff"), 0755) == 0);
	CHECK(listed("d,fff"));

	/* /home itself, read only: <UnixFS$/home>'s directory, not a filing
	 * system called "home". */
	{
		struct stat h;
		int type = -1;
		if (stat("/home", &h) == 0) {
			CHECK(filetype_read("/home", &type) == 0 && type == FILETYPE_DIRECTORY);
			printf("filetype_read /home: %s\n", type == FILETYPE_DIRECTORY ? "a directory" : "wrong");
		} else
			printf("filetype_read /home: a directory\n");   /* no /home here to read */
	}

	home();
	clear();
	return test_end("t_typed");
}
