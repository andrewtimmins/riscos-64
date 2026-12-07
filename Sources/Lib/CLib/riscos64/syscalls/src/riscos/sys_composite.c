/* Linux calls answered by putting together calls this layer already
 * answers: close_range, openat2 and execveat (Doc.Plans.WSLStyle, W1).
 * Each says what it does that Linux's does differently. */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include "syscall.h"
#include "kstat.h"
#include "riscos.h"

#define CLOSE_RANGE_UNSHARE 2u
#define CLOSE_RANGE_CLOEXEC 4u

/* The most descriptors a task may have open: the soft RLIMIT_NOFILE. */
static unsigned long descriptor_limit(void)
{
	struct rlimit rl;
	if (__riscos_sys_system(SYS_prlimit64, 0, RLIMIT_NOFILE, 0, (long)&rl, 0, 0) < 0) return 1024;
	return rl.rlim_cur > 1u << 20 ? 1u << 20 : rl.rlim_cur;
}

static void close_one(unsigned fd, unsigned flags)
{
	if (flags & CLOSE_RANGE_CLOEXEC) {
		long was = __riscos_sys_file(SYS_fcntl, fd, F_GETFD, 0, 0, 0, 0);
		if (was >= 0 && !(was & FD_CLOEXEC))
			(void)__riscos_sys_file(SYS_fcntl, fd, F_SETFD, was | FD_CLOEXEC, 0, 0, 0);
	} else
		(void)__riscos_sys_file(SYS_close, fd, 0, 0, 0, 0, 0);
}

/* close_range: the open descriptors from first to last closed, or marked
 * close-on-exec.  Which are open is read from /proc/self/fd (ProcFS), so
 * close_range(3, ~0U), what every spawner calls, costs what is open and
 * not RLIMIT_NOFILE's worth of calls; without ProcFS each number up to
 * the limit is tried.  CLOSE_RANGE_UNSHARE changes nothing: a task's
 * table is never shared with another here (clone without CLONE_FILES). */
static long close_range_(unsigned first, unsigned last, unsigned flags)
{
	unsigned long limit = descriptor_limit();
	long dir;

	if (flags & ~(CLOSE_RANGE_UNSHARE | CLOSE_RANGE_CLOEXEC)) return -EINVAL;
	if (first > last) return -EINVAL;
	if (first >= limit) return 0;
	if (last >= limit) last = (unsigned)limit - 1;
	dir = __riscos_sys_file(SYS_openat, AT_FDCWD, (long)"/proc/self/fd",
	                        O_RDONLY | O_DIRECTORY | O_CLOEXEC, 0, 0, 0);
	if (dir >= 0) {
		/* The numbers first, then closed: closing while reading would
		 * change what the directory says under the reader. */
		for (;;) {
			char buffer[2048];
			unsigned list[256], found = 0;
			int more = 0;
			long got;
			(void)__riscos_sys_file(SYS_lseek, dir, 0, SEEK_SET, 0, 0, 0);
			while ((got = __riscos_sys_dir(SYS_getdents64, dir, (long)buffer, sizeof buffer, 0, 0, 0)) > 0) {
				for (long at = 0; at < got;) {
					const unsigned char *d = (const unsigned char *)buffer + at;
					uint16_t length;
					const char *name = (const char *)d + 19;
					unsigned long number = 0;
					int digits = 0;
					memcpy(&length, d + 16, 2);
					if (length == 0) break;
					at += length;
					for (; *name >= '0' && *name <= '9' && digits < 10; name++, digits++)
						number = number * 10 + (unsigned long)(*name - '0');
					if (!digits || *name || number < first || number > last ||
					    number == (unsigned long)dir)
						continue;
					if (found < sizeof list / sizeof list[0]) list[found++] = (unsigned)number;
					else more = 1;
				}
			}
			for (unsigned i = 0; i < found; i++) close_one(list[i], flags);
			if (!more || (flags & CLOSE_RANGE_CLOEXEC)) {
				if (more)
					for (unsigned long fd = first; fd <= last; fd++)
						if (fd != (unsigned long)dir) close_one((unsigned)fd, flags);
				break;
			}
		}
		(void)__riscos_sys_file(SYS_close, dir, 0, 0, 0, 0, 0);
		return 0;
	}
	for (unsigned long fd = first; fd <= last; fd++) close_one((unsigned)fd, flags);
	return 0;
}

/* openat2's struct open_how. */
struct open_how_ { uint64_t flags, mode, resolve; };

#define RESOLVE_NO_XDEV       0x01u
#define RESOLVE_NO_MAGICLINKS 0x02u
#define RESOLVE_NO_SYMLINKS   0x04u
#define RESOLVE_BENEATH       0x08u
#define RESOLVE_IN_ROOT       0x10u
#define RESOLVE_CACHED        0x20u

/* The flags openat2 takes: every flag openat knows; anything else is
 * EINVAL here, where openat ignores it. */
#define OPEN2_FLAGS (O_ACCMODE | O_CREAT | O_EXCL | O_NOCTTY | O_TRUNC | O_APPEND | O_NONBLOCK | \
                     O_DSYNC | O_SYNC | O_ASYNC | O_DIRECT | O_LARGEFILE | O_DIRECTORY | \
                     O_NOFOLLOW | O_NOATIME | O_CLOEXEC | O_PATH | O_TMPFILE)

/* RESOLVE_NO_SYMLINKS, BENEATH, IN_ROOT and NO_XDEV, checked component by
 * component before the open, from dirfd, by name: a symbolic link on the
 * way is ELOOP (NO_SYMLINKS) or, for BENEATH and IN_ROOT, EXDEV, since
 * these are not followed inside the root here (Linux follows a relative
 * one that stays beneath); ".." above dirfd is EXDEV (BENEATH) or stays
 * at dirfd (IN_ROOT, which also takes an absolute name as from dirfd);
 * another disc is EXDEV (NO_XDEV).  What does not exist yet ends the
 * checks, and the open says.  Between the checks and the open a name can
 * change: Linux's is one walk, this is two. */
static long resolve_check(long dirfd, const char *name, unsigned resolve, char *out, size_t size)
{
	struct kstat st, base;
	size_t at = 0, depth = 0, kept = 0;
	const char *p = name;
	if (*name == '/') {
		if (resolve & RESOLVE_BENEATH) return -EXDEV;
	}
	if (__riscos_sys_file(SYS_newfstatat, dirfd, (long)((*name == '/' && !(resolve & RESOLVE_IN_ROOT)) ? "/" : "."),
	                      (long)&base, 0, 0, 0) < 0)
		memset(&base, 0, sizeof base);
	if (*name == '/' && !(resolve & RESOLVE_IN_ROOT)) out[at++] = '/';
	out[at] = 0;
	while (*p) {
		const char *s;
		size_t n;
		while (*p == '/') p++;
		if (!*p) break;
		for (s = p; *p && *p != '/'; p++) ;
		n = (size_t)(p - s);
		if (n == 1 && s[0] == '.') continue;
		if (n == 2 && s[0] == '.' && s[1] == '.') {
			if (depth == 0) {
				if (resolve & RESOLVE_BENEATH) return -EXDEV;
				if (resolve & RESOLVE_IN_ROOT) continue;
			} else if (resolve & (RESOLVE_BENEATH | RESOLVE_IN_ROOT)) {
				/* Lexically up one: the walk below never left the root. */
				while (at > kept && out[at - 1] != '/') at--;
				if (at > kept) at--;
				out[at] = 0;
				depth--;
				continue;
			}
		} else
			depth++;
		if (at + n + 2 >= size) return -ENAMETOOLONG;
		if (at > 0 && out[at - 1] != '/') out[at++] = '/';
		memcpy(out + at, s, n);
		at += n;
		out[at] = 0;
		if (__riscos_sys_file(SYS_newfstatat, dirfd, (long)out, (long)&st, AT_SYMLINK_NOFOLLOW, 0, 0) < 0)
			break;                              /* not there: the open says */
		if (S_ISLNK(st.st_mode)) {
			if (resolve & RESOLVE_NO_SYMLINKS) return -ELOOP;
			if (resolve & (RESOLVE_BENEATH | RESOLVE_IN_ROOT)) return -EXDEV;
		}
		if ((resolve & RESOLVE_NO_XDEV) && base.st_dev != 0 && st.st_dev != base.st_dev) return -EXDEV;
	}
	/* The rest of the name, unchecked, after a component that is not
	 * there. */
	if (*p) {
		size_t n = strlen(p);
		if (at + n + 2 >= size) return -ENAMETOOLONG;
		if (at > 0 && out[at - 1] != '/') out[at++] = '/';
		memcpy(out + at, p, n + 1);
		at += n;
	}
	if (at == 0) { out[0] = '.'; out[1] = 0; }
	return 0;
}

static long open2(long dirfd, const char *name, const struct open_how_ *how, size_t size)
{
	struct open_how_ h;
	char checked[PATH_MAX];

	if (size < sizeof h) return -EINVAL;
	if (size > 4096) return -E2BIG;
	for (size_t i = sizeof h; i < size; i++)
		if (((const unsigned char *)how)[i] != 0) return -E2BIG;
	memcpy(&h, how, sizeof h);
	if (h.flags & ~(uint64_t)OPEN2_FLAGS) return -EINVAL;
	if (h.mode & ~(uint64_t)07777) return -EINVAL;
	if (h.mode && !(h.flags & O_CREAT) && (h.flags & O_TMPFILE) != O_TMPFILE) return -EINVAL;
	if (h.resolve & ~(uint64_t)0x3f) return -EINVAL;
	if ((h.resolve & RESOLVE_BENEATH) && (h.resolve & RESOLVE_IN_ROOT)) return -EINVAL;
	if (h.resolve & RESOLVE_CACHED)
		return -EAGAIN;                         /* "try again without": nothing is cached */
	if (h.resolve & (RESOLVE_NO_XDEV | RESOLVE_NO_SYMLINKS | RESOLVE_BENEATH | RESOLVE_IN_ROOT)) {
		long e = resolve_check(dirfd, name, (unsigned)h.resolve, checked, sizeof checked);
		if (e < 0) return e;
		name = checked;
		if (h.resolve & RESOLVE_NO_SYMLINKS) h.flags |= O_NOFOLLOW;
	}
	return __riscos_sys_file(SYS_openat, dirfd, (long)name, (long)h.flags, (long)h.mode, 0, 0);
}

/* The name a descriptor was opened by, from /proc/self/fd (ProcFS). */
static long name_of_descriptor(long fd, char *out, size_t size)
{
	char link[32];
	long got;
	unsigned long n = (unsigned long)fd;
	char digits[12];
	int k = 0;

	if (fd < 0) return -EBADF;
	do digits[k++] = (char)('0' + n % 10); while ((n /= 10) && k < 11);
	memcpy(link, "/proc/self/fd/", 14);
	for (int i = 0; i < k; i++) link[14 + i] = digits[k - 1 - i];
	link[14 + k] = 0;
	got = __riscos_sys_dir(SYS_readlinkat, AT_FDCWD, (long)link, (long)out, (long)size - 1, 0, 0);
	if (got < 0) return got == -ENOENT ? -EBADF : got;
	out[got] = 0;
	if (out[0] != '/') return -ENOENT;          /* "pipe:[n]" and the like: nothing to run */
	return 0;
}

/* execveat: execve of the name dirfd and path make, or with
 * AT_EMPTY_PATH and "" of the file dirfd is open on (fexecve), by its
 * name.  AT_SYMLINK_NOFOLLOW refuses a symbolic link (ELOOP). */
static long exec_at(long dirfd, const char *path, char *const argv[], char *const envp[], long flags)
{
	char name[PATH_MAX];
	struct kstat st;

	if (flags & ~(long)(AT_EMPTY_PATH | AT_SYMLINK_NOFOLLOW)) return -EINVAL;
	if (path == NULL) return -EFAULT;
	if (*path == 0) {
		long e;
		if (!(flags & AT_EMPTY_PATH)) return -ENOENT;
		if ((e = name_of_descriptor(dirfd, name, sizeof name)) < 0) return e;
	} else if (*path == '/' || dirfd == AT_FDCWD) {
		if (strlen(path) >= sizeof name) return -ENAMETOOLONG;
		strcpy(name, path);
	} else {
		size_t at;
		long e;
		if ((e = name_of_descriptor(dirfd, name, sizeof name)) < 0) return e;
		at = strlen(name);
		if (at + 1 + strlen(path) >= sizeof name) return -ENAMETOOLONG;
		name[at++] = '/';
		strcpy(name + at, path);
	}
	if ((flags & AT_SYMLINK_NOFOLLOW) &&
	    __riscos_sys_file(SYS_newfstatat, AT_FDCWD, (long)name, (long)&st, AT_SYMLINK_NOFOLLOW, 0, 0) == 0 &&
	    S_ISLNK(st.st_mode))
		return -ELOOP;
	return __riscos_sys_process(SYS_execve, (long)name, (long)argv, (long)envp, 0, 0, 0);
}

hidden long __riscos_sys_more(long n, long a, long b, long c, long d, long e, long f)
{
	(void)f;
	switch (n) {
	case SYS_close_range:
		return close_range_((unsigned)a, (unsigned)b, (unsigned)c);
	case SYS_openat2:
		return open2(a, (const char *)b, (const struct open_how_ *)c, (size_t)d);
	case SYS_execveat:
		return exec_at(a, (const char *)b, (char *const *)c, (char *const *)d, e);
	default:
		return -ENOSYS;
	}
}
