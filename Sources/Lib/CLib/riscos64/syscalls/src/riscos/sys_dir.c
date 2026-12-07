/* Directories and names: listing, the current directory, making,
 * removing, renaming and linking, on OS_Path and OS_Descriptor 19
 * (Doc.Interface.Programs, "Files and I/O"). */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "syscall.h"
#include "kstat.h"
#include "riscos.h"

enum {
	P_CURRENT = 5, P_MKDIRAT = 8, P_REMOVEAT = 9, P_RENAMEAT = 10, P_LINK = 11,
	P_SYMLINK = 12, P_READLINK = 13, P_MAKENODE = 19, P_ROOT = 26,
};

#define D_READDIRECTORY 19   /* OS_Descriptor 19: getdents64's records */

static long dirfd_of(long fd)
{
	return fd == AT_FDCWD ? -1 : fd;
}

static long path(long reason, long r1, long r2, long r3, long r6, long r7, long *out)
{
	long r[10], e;
	__riscos_regs(r);
	r[0] = reason; r[1] = r1; r[2] = r2; r[3] = r3; r[6] = r6; r[7] = r7;
	if ((e = __riscos_call(OS_Path, r)) < 0) return e;
	if (out) *out = r[0];
	return 0;
}

static long current(char *buffer, size_t size)
{
	char where[4096];
	size_t length;
	long e;

	if ((e = path(P_CURRENT, 0, (long)where, sizeof where, 0, 0, NULL)) < 0) return e;
	length = strnlen(where, sizeof where);
	if (length + 1 > size) return -ERANGE;
	memcpy(buffer, where, length + 1);
	return (long)length + 1;
}

/* rename and link: the names "foo,ffb" stands for (sys_types.c), and
 * the type a rename gives the file it moves. */
static long move(long reason, long from_dir, const char *from, long to_dir, const char *to)
{
	char old[RISCOS_TYPED_STEM], new[RISCOS_TYPED_STEM];
	const char *as;
	int type, was;
	long err;

	struct kstat st;

	from = __riscos_typed_name(from_dir, from, old, sizeof old);
	/* A directory's new name is taken as it is: directories have no type. */
	if (__riscos_sys_file(SYS_newfstatat, from_dir, (long)from, (long)&st, AT_SYMLINK_NOFOLLOW, 0, 0) == 0 &&
	    S_ISDIR(st.st_mode)) {
		as = to;
		type = -1;
	} else
		as = __riscos_typed_make(to_dir, to, new, sizeof new, &type, &was);
	if ((err = path(reason, (long)from, (long)as, 0, dirfd_of(from_dir), dirfd_of(to_dir), NULL)) < 0)
		return err;
	if (type >= 0 && reason == P_RENAMEAT) (void)__riscos_type_set(to_dir, as, type);
	return 0;
}

/* linkat with AT_SYMLINK_FOLLOW: the kernel's Link never follows, so the
 * name's symbolic links are followed here first, as many as Linux allows
 * (40), each target taken from the directory its link is in; then the
 * link is made to what they lead to. */
static long link_following(long from_dir, const char *from, long to_dir, const char *to)
{
	char name[4096], target[4096];
	struct kstat st;

	if (strlen(from) >= sizeof name) return -ENAMETOOLONG;
	strcpy(name, from);
	for (int hops = 0; ; hops++) {
		long got;
		if (hops == 40) return -ELOOP;
		if (__riscos_sys_file(SYS_newfstatat, from_dir, (long)name, (long)&st, AT_SYMLINK_NOFOLLOW, 0, 0) < 0 ||
		    !S_ISLNK(st.st_mode))
			break;
		got = __riscos_sys_dir(SYS_readlinkat, from_dir, (long)name, (long)target, sizeof target - 1, 0, 0);
		if (got < 0) return got;
		target[got] = 0;
		if (target[0] == '/') {
			strcpy(name, target);
		} else {
			char *slash = strrchr(name, '/');
			size_t keep = slash ? (size_t)(slash - name) + 1 : 0;
			if (keep + (size_t)got + 1 > sizeof name) return -ENAMETOOLONG;
			memcpy(name + keep, target, (size_t)got + 1);
		}
	}
	return move(P_LINK, from_dir, name, to_dir, to);
}

/* chroot: the task's root (OS_Path 26), for its absolute names from now
 * on and for what it starts; root only, as Linux's CAP_SYS_CHROOT. */
static long change_root(const char *name)
{
	struct kstat st;
	long e;

	if ((e = __riscos_sys_file(SYS_newfstatat, AT_FDCWD, (long)name, (long)&st, 0, 0, 0)) < 0) return e;
	if (!S_ISDIR(st.st_mode)) return -ENOTDIR;
	return path(P_ROOT, 1, (long)name, 0, 0, 0, NULL);
}

hidden long __riscos_sys_dir(long n, long a, long b, long c, long d, long e, long f)
{
	char stem[RISCOS_TYPED_STEM];
	long r[10], err;

	(void)f;
	switch (n) {
	case SYS_getdents64:
		__riscos_regs(r);
		r[0] = D_READDIRECTORY; r[1] = a; r[2] = b; r[3] = c;
		if ((err = __riscos_call(OS_Descriptor, r)) < 0) return err;
		return r[0];
	case SYS_getcwd:
		return current((char *)a, (size_t)b);
	case SYS_chdir:
		return path(P_CURRENT, 1, a, 0, 0, 0, NULL);
	case SYS_fchdir:
		/* The directory a descriptor is open on (OS_Path 5, R1 2), by
		 * the name the kernel kept when it was opened. */
		return path(P_CURRENT, 2, a, 0, 0, 0, NULL);
	case SYS_mkdirat: {
		/* Linux answers EEXIST for a name that exists before anything
		 * else (whether the caller may write the directory holding it,
		 * whether it is a mount point); the kernel gives EPERM, EACCES
		 * or, for "/dev" (a mount point in the root), ENOTDIR, and
		 * "mkdir -p /dev/shm/x" stopped there.  So any failure on a name
		 * that is there is EEXIST. */
		long err = path(P_MKDIRAT, b, c & 07777, 0, dirfd_of(a), 0, NULL), exists;
		struct kstat st;
		if (err < 0 && err != -EEXIST) {
			exists = __riscos_sys_file(SYS_newfstatat, a, b, (long)&st, AT_SYMLINK_NOFOLLOW, 0, 0);
			if (exists == 0) return -EEXIST;
		}
		return err;
	}
	case SYS_unlinkat:
		/* Remove takes a file or an empty directory alike; AT_REMOVEDIR
		 * only says which the caller expects. */
		if (c & ~AT_REMOVEDIR) return -EINVAL;
		b = (long)__riscos_typed_name(a, (const char *)b, stem, sizeof stem);
		return path(P_REMOVEAT, b, 0, 0, dirfd_of(a), 0, NULL);
	case SYS_renameat:
		return move(P_RENAMEAT, a, (const char *)b, c, (const char *)d);
	case SYS_renameat2:
		if (e != 0) return -EINVAL;           /* RENAME_NOREPLACE and the rest */
		return move(P_RENAMEAT, a, (const char *)b, c, (const char *)d);
	case SYS_linkat:
		if (e & ~AT_SYMLINK_FOLLOW) return -EINVAL;
		if (e & AT_SYMLINK_FOLLOW) return link_following(a, (const char *)b, c, (const char *)d);
		return move(P_LINK, a, (const char *)b, c, (const char *)d);
	case SYS_symlinkat:
		return path(P_SYMLINK, a, c, 0, 0, dirfd_of(b), NULL);
	case SYS_readlinkat: {
		long got;
		if (d <= 0) return -EINVAL;
		b = (long)__riscos_typed_name(a, (const char *)b, stem, sizeof stem);
		if ((err = path(P_READLINK, b, c, d, dirfd_of(a), 0, &got)) < 0) return err;
		return got;
	}
	case SYS_chroot:
		return change_root((const char *)a);
	case SYS_mknodat:
		/* FIFOs and files (OS_Path 19); devices, sockets and
		 * directories are EPERM from the kernel. */
		return path(P_MAKENODE, b, c, d, dirfd_of(a), 0, NULL);
	default:
		return -ENOSYS;
	}
}
