/* procfd: /proc/self/fd/<n> followed is the object n has open, as on
 * Linux, whatever the link's text is: stat and fstatat of it give what
 * fstat of n gives for a pipe, a socket pair, an event counter, an event
 * queue and a file since unlinked, none of which the text leads to;
 * lstat and readlink give the link itself ("pipe:[n]", "socket:[n]",
 * "anon_inode:[eventfd]").  The same by /proc/<own id>/fd/<n>, and
 * relative to a descriptor open on /proc/self/fd, as Chromium's sandbox
 * code looks at each of its descriptors before it starts (sandbox/linux/
 * services/proc_util.cc; Visual Studio Code's GPU process ended there,
 * 08/12/2026).  A descriptor that is not open is ENOENT. */
#define _GNU_SOURCE
#include "common.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/socket.h>
#include <sys/stat.h>

static int dirfd_;

/* fd's object by each of its three names, against fstat; then its link. */
static void same(const char *what, int fd, const char *text)
{
	struct stat by_fd, by_name, by_id, by_at, link;
	char name[64], leaf[16], got[128];
	ssize_t n;

	snprintf(leaf, sizeof leaf, "%d", fd);
	CHECK(fstat(fd, &by_fd) == 0);
	snprintf(name, sizeof name, "/proc/self/fd/%d", fd);
	errno = 0;
	if (stat(name, &by_name) != 0) printf("%s: stat %s: errno %d\n", what, name, errno);
	CHECK(errno == 0 && by_name.st_mode == by_fd.st_mode && by_name.st_ino == by_fd.st_ino);
	CHECK(lstat(name, &link) == 0 && S_ISLNK(link.st_mode));
	n = readlink(name, got, sizeof got - 1);
	CHECK(n > 0);
	got[n > 0 ? n : 0] = '\0';
	if (strncmp(got, text, strlen(text)) != 0) printf("%s: readlink gave %s\n", what, got);
	CHECK(strncmp(got, text, strlen(text)) == 0);
	snprintf(name, sizeof name, "/proc/%d/fd/%d", (int)getpid(), fd);
	errno = 0;
	if (stat(name, &by_id) != 0) printf("%s: stat %s: errno %d\n", what, name, errno);
	CHECK(errno == 0 && by_id.st_mode == by_fd.st_mode);
	errno = 0;
	if (fstatat(dirfd_, leaf, &by_at, 0) != 0) printf("%s: fstatat %s: errno %d\n", what, leaf, errno);
	CHECK(errno == 0 && by_at.st_mode == by_fd.st_mode);
	CHECK(fstatat(dirfd_, leaf, &link, AT_SYMLINK_NOFOLLOW) == 0 && S_ISLNK(link.st_mode));
	printf("%s: stat, by id and fstatat as fstat; the link %s\n", what, text);
}

int main(int argc, char **argv)
{
	int p[2], sv[2], ev, ep, f, again;
	char name[700];
	struct stat st;
	DIR *d;
	struct dirent *e;
	int entries = 0, bad = 0;

	test_start(argc, argv);
	dirfd_ = open("/proc/self/fd/", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	CHECK(dirfd_ >= 0);
	CHECK(pipe(p) == 0);
	same("a pipe", p[0], "pipe:[");
	CHECK(socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0);
	same("a socket pair", sv[0], "socket:[");
	CHECK((ev = eventfd(0, EFD_NONBLOCK)) >= 0);
	same("an event counter", ev, "anon_inode:[eventfd]");
	CHECK((ep = epoll_create1(0)) >= 0);
	same("an event queue", ep, "anon_inode:[eventpoll]");
	snprintf(name, sizeof name, "%s/procfd.tmp", test_dir);
	CHECK((f = open(name, O_RDWR | O_CREAT | O_TRUNC, 0644)) >= 0);
	CHECK(write(f, "abc", 3) == 3);
	CHECK(unlink(name) == 0);
	same("an unlinked file", f, "/");
	snprintf(name, sizeof name, "/proc/self/fd/%d", f);
	CHECK(stat(name, &st) == 0 && S_ISREG(st.st_mode) && st.st_size == 3);
	/* And opened again through the directory, as by its whole name. */
	snprintf(name, sizeof name, "%d", f);
	CHECK((again = openat(dirfd_, name, O_RDONLY)) >= 0);
	CHECK(read(again, name, 3) == 3 && memcmp(name, "abc", 3) == 0);
	close(again);
	printf("an unlinked file: its size, and opened again from the directory\n");
	/* Every entry, as Chromium walks them. */
	CHECK((d = fdopendir(dup(dirfd_))) != NULL);
	while (d != NULL && (e = readdir(d)) != NULL) {
		if (e->d_name[0] == '.') continue;
		entries++;
		if (fstatat(dirfd_, e->d_name, &st, 0) != 0) {
			printf("fstatat of entry %s: errno %d\n", e->d_name, errno);
			bad++;
		}
	}
	if (d != NULL) closedir(d);
	CHECK(entries >= 8 && bad == 0);
	printf("every entry of /proc/self/fd stats\n");
	close(ev);
	snprintf(name, sizeof name, "/proc/self/fd/%d", ev);
	errno = 0;
	CHECK(stat(name, &st) == -1 && errno == ENOENT);
	printf("a closed descriptor: ENOENT\n");
	return test_end("t_procfd");
}
