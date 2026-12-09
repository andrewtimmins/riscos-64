/* inotify (Doc.Plans.WSLStyle, stage W2): a queue watching a directory
 * and a file in it hears a POSIX program's changes (open, write, rename,
 * chmod, unlink) and a RISC OS program's through FileSwitch (OS_File's
 * save and delete), as Linux's inotify gives them; poll, epoll and
 * FIONREAD see the queue; the errors are Linux's.  Each line of output is
 * one group; a failure prints FAIL with the line. */
#define _GNU_SOURCE
#include "common.h"
#include <errno.h>
#include <poll.h>
#include <stdint.h>
#include <sys/epoll.h>
#include <sys/inotify.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include "swis.h"

#define EVENTS_MOST 64

static struct got {
	int wd;
	uint32_t mask, cookie;
	char name[64];
} got[EVENTS_MOST];
static int got_count;

static char dir[600], name_a[700], name_b[700], name_c[700];

/* Everything waiting on fd, into got. */
static void take(int fd)
{
	static char buffer[4096] __attribute__((aligned(8)));
	ssize_t done, at = 0;

	got_count = 0;
	done = read(fd, buffer, sizeof buffer);
	while (done > 0 && at + (ssize_t)sizeof(struct inotify_event) <= done &&
	       got_count < EVENTS_MOST) {
		struct inotify_event *e = (struct inotify_event *)(buffer + at);
		struct got *g = &got[got_count++];
		g->wd = e->wd;
		g->mask = e->mask;
		g->cookie = e->cookie;
		snprintf(g->name, sizeof g->name, "%s", e->len ? e->name : "");
		at += sizeof *e + e->len;
	}
}

/* The first event from index from on for wd with every bit of mask and
 * that name ("" for none), or -1. */
static int find(int from, int wd, uint32_t mask, const char *name)
{
	for (int i = from; i < got_count; i++)
		if (got[i].wd == wd && (got[i].mask & mask) == mask && strcmp(got[i].name, name) == 0)
			return i;
	return -1;
}

static void show(void)
{
	for (int i = 0; i < got_count; i++)
		printf("  event wd %d mask %#x cookie %u name \"%s\"\n", got[i].wd, got[i].mask,
		       got[i].cookie, got[i].name);
}

/* A POSIX name from the root as RISC OS's: "/FS/Disc/a/b.c" is
 * "FS::Disc.$.a.b/c". */
static void riscos_name(const char *posix, char *out, size_t size)
{
	const char *p = posix + 1, *slash = strchr(p, '/');
	size_t at = 0;

	at += snprintf(out, size, "%.*s::", (int)(slash - p), p);
	p = slash + 1;
	slash = strchr(p, '/');
	at += snprintf(out + at, size - at, "%.*s.$", (int)(slash - p), p);
	for (p = slash; *p && at + 2 < size; p++)
		out[at++] = *p == '/' ? '.' : *p == '.' ? '/' : *p;
	out[at] = 0;
}

int main(int argc, char **argv)
{
	int fd, wd, wd_c, ep, a, b, c, f, n = 0;
	char riscos[800], small[8];
	struct epoll_event ev = { .events = EPOLLIN };
	struct pollfd pfd;

	test_start(argc, argv);
	snprintf(dir, sizeof dir, "%s/inotify_dir", test_dir);
	snprintf(name_a, sizeof name_a, "%s/a.txt", dir);
	snprintf(name_b, sizeof name_b, "%s/b", dir);
	snprintf(name_c, sizeof name_c, "%s/c.txt", dir);
	unlink(name_a); unlink(name_b); unlink(name_c); rmdir(dir);

	/* A queue, and its errors. */
	fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
	CHECK(fd >= 0);
	CHECK(inotify_init1(0x1234) == -1 && errno == EINVAL);
	CHECK(read(fd, small, sizeof small) == -1 && errno == EAGAIN);
	CHECK(mkdir(dir, 0755) == 0);
	wd = inotify_add_watch(fd, dir, IN_ALL_EVENTS);
	CHECK(wd > 0);
	CHECK(inotify_add_watch(fd, dir, 0) == -1 && errno == EINVAL);
	CHECK(inotify_add_watch(fd, name_a, IN_MODIFY) == -1 && errno == ENOENT);
	CHECK(inotify_add_watch(1, dir, IN_MODIFY) == -1 && errno == EINVAL);
	CHECK(inotify_add_watch(fd, dir, IN_MODIFY | IN_MASK_CREATE) == -1 && errno == EEXIST);
	CHECK(inotify_add_watch(fd, dir, IN_ALL_EVENTS) == wd);
	CHECK(inotify_rm_watch(fd, wd + 100) == -1 && errno == EINVAL);
	CHECK(write(fd, "x", 1) == -1 && errno == EINVAL);
	printf("queue: ok\n");

	/* A POSIX program's new file. */
	f = open(name_a, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	CHECK(f >= 0 && write(f, "hello\n", 6) == 6 && close(f) == 0);
	pfd.fd = fd; pfd.events = POLLIN; pfd.revents = 0;
	CHECK(poll(&pfd, 1, 0) == 1 && (pfd.revents & POLLIN));
	ep = epoll_create1(EPOLL_CLOEXEC);
	CHECK(ep >= 0 && epoll_ctl(ep, EPOLL_CTL_ADD, fd, &ev) == 0);
	CHECK(epoll_wait(ep, &ev, 1, 0) == 1 && ev.events == EPOLLIN);
	CHECK(ioctl(fd, FIONREAD, &n) == 0 && n >= (int)(4 * sizeof(struct inotify_event)));
	CHECK(read(fd, small, sizeof small) == -1 && errno == EINVAL);
	take(fd);
	a = find(0, wd, IN_CREATE, "a.txt");
	b = a < 0 ? -1 : find(a, wd, IN_OPEN, "a.txt");
	c = b < 0 ? -1 : find(b, wd, IN_MODIFY, "a.txt");
	CHECK(a >= 0 && b > a && c > b && find(c, wd, IN_CLOSE_WRITE, "a.txt") > c);
	if (c < 0) show();
	CHECK(poll(&pfd, 1, 0) == 0);
	CHECK(epoll_wait(ep, &ev, 1, 0) == 0);
	printf("posix write: ok\n");

	/* A RISC OS program's save and delete, through FileSwitch. */
	riscos_name(name_b, riscos, sizeof riscos);
	CHECK(_swix(OS_File, _INR(0, 2) | _INR(4, 5), 10, riscos, 0xFFF, "data", "data" + 4) == NULL);
	take(fd);
	a = find(0, wd, IN_CREATE, "b");
	b = a < 0 ? -1 : find(a, wd, IN_MODIFY, "b");
	CHECK(a >= 0 && b > a && find(b, wd, IN_CLOSE_WRITE, "b") > b);
	if (b < 0) show();
	CHECK(_swix(OS_File, _INR(0, 1), 6, riscos) == NULL);
	take(fd);
	CHECK(find(0, wd, IN_DELETE, "b") >= 0);
	printf("riscos save and delete: ok\n");

	/* rename, and a watch on the file itself. */
	CHECK(rename(name_a, name_c) == 0);
	take(fd);
	a = find(0, wd, IN_MOVED_FROM, "a.txt");
	b = find(0, wd, IN_MOVED_TO, "c.txt");
	CHECK(a >= 0 && b > a && got[a].cookie != 0 && got[a].cookie == got[b].cookie);
	wd_c = inotify_add_watch(fd, name_c, IN_ATTRIB | IN_DELETE_SELF);
	CHECK(wd_c > wd);
	CHECK(chmod(name_c, 0600) == 0);
	take(fd);
	CHECK(find(0, wd, IN_ATTRIB, "c.txt") >= 0 && find(0, wd_c, IN_ATTRIB, "") >= 0);
	CHECK(unlink(name_c) == 0);
	take(fd);
	a = find(0, wd_c, IN_DELETE_SELF, "");
	CHECK(find(0, wd, IN_DELETE, "c.txt") >= 0 && a >= 0 && find(a, wd_c, IN_IGNORED, "") > a);
	if (a < 0) show();
	CHECK(inotify_rm_watch(fd, wd_c) == -1 && errno == EINVAL);
	printf("rename, chmod, unlink: ok\n");

	/* The directory's own watch: a subdirectory is IN_ISDIR, and taking
	 * the watch off is IN_IGNORED. */
	snprintf(name_a, sizeof name_a, "%s/sub", dir);
	CHECK(mkdir(name_a, 0755) == 0 && rmdir(name_a) == 0);
	take(fd);
	CHECK(find(0, wd, IN_CREATE | IN_ISDIR, "sub") >= 0 && find(0, wd, IN_DELETE | IN_ISDIR, "sub") >= 0);
	CHECK(inotify_rm_watch(fd, wd) == 0);
	take(fd);
	CHECK(got_count == 1 && got[0].wd == wd && got[0].mask == IN_IGNORED);
	CHECK(rmdir(dir) == 0);
	CHECK(close(ep) == 0 && close(fd) == 0);
	printf("directories and ignored: ok\n");
	return test_end("t_inotify");
}
