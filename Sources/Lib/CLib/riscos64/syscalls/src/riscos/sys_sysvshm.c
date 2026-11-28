/* System V shared memory (shmget, shmat, shmdt, shmctl), for MIT-SHM: an
 * X client makes a segment, tells the X server its id, and both map it
 * (VLC's video output, modules/video_output/xcb/pictures.c, shows nothing
 * without one; Xwayland's ProcShmAttach maps the client's id;
 * Doc.Plans.Wayland 16).  There is no System V IPC in the kernel: a
 * segment is a file in /dev/shm (tmpfs), named by its id, so any
 * process that knows the id maps the same pages, as memfd_create's files
 * are mapped by the Wayland server.
 *
 *   shmget   IPC_PRIVATE makes a new id (and file); a key names the id
 *            0x40000000 | (key & 0x3fffffff), made with IPC_CREAT
 *   shmat    the file mapped MAP_SHARED (read only with SHM_RDONLY)
 *   shmdt    unmapped (the size kept at shmat, per process)
 *   shmctl   IPC_RMID renames the file .sysvshm-<id>-rm: a removed segment
 *            can still be attached by its id while it is attached, as on
 *            Linux (cairo removes its segment straight after XShmAttach,
 *            before the X server has attached it: GTK 3 on X died of the
 *            BadAccess, txfix 28/11/2026); the next shmdt of it, in any
 *            process, removes the name (the pages last while mapped;
 *            Xwayland detaches a client's segments as the client goes), and
 *            IPC_STAT from
 *            the file (owner, mode, size; one attach), IPC_SET its mode
 *
 * Not here: SHM_LOCK, SHM_INFO, the attach counts, a key's id clashing
 * with another key's. */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/mman.h>
#include <sys/shm.h>
#include <sys/stat.h>
#include <time.h>
#include "syscall.h"
#include "riscos.h"

#define KEYED      0x40000000L
#define ATTACHES   256

static struct { unsigned long addr, size; long id; } attached[ATTACHES];
static volatile int lock;

static void take(void)
{
	while (__atomic_exchange_n(&lock, 1, __ATOMIC_ACQUIRE))
		__riscos_sys_thread(SYS_sched_yield, 0, 0, 0, 0, 0, 0);
}

static void give(void)
{
	__atomic_store_n(&lock, 0, __ATOMIC_RELEASE);
}

static void name_of(long id, char *name, size_t size)
{
	snprintf(name, size, "/dev/shm/.sysvshm-%ld", id);
}

/* The name a removed segment has until its next detach. */
static void removed_name_of(long id, char *name, size_t size)
{
	snprintf(name, size, "/dev/shm/.sysvshm-%ld-rm", id);
}

/* A segment's file by its id, removed or not (shmat, IPC_STAT). */
static long open_existing(long id, long flags)
{
	char name[48];
	long fd;

	if (id <= 0 || id > 0x7fffffffL) return -EINVAL;
	name_of(id, name, sizeof name);
	fd = __riscos_sys_file(SYS_openat, AT_FDCWD, (long)name, flags | O_CLOEXEC, 0, 0, 0);
	if (fd != -ENOENT) return fd;
	removed_name_of(id, name, sizeof name);
	return __riscos_sys_file(SYS_openat, AT_FDCWD, (long)name, flags | O_CLOEXEC, 0, 0, 0);
}

static long open_id(long id, long flags, long mode)
{
	char name[48];

	if (id <= 0 || id > 0x7fffffffL) return -EINVAL;
	name_of(id, name, sizeof name);
	return __riscos_sys_file(SYS_openat, AT_FDCWD, (long)name, flags | O_CLOEXEC, mode, 0, 0);
}

static long close_fd(long fd)
{
	return __riscos_sys_file(SYS_close, fd, 0, 0, 0, 0, 0);
}

static long get(long key, size_t size, long flags)
{
	long mode = flags & 0777, fd, id, e;
	struct stat st;

	if (key == IPC_PRIVATE) {
		static int made;
		struct timespec ts;

		for (int tries = 0;; tries++) {
			__riscos_sys_time(SYS_clock_gettime, CLOCK_MONOTONIC, (long)&ts, 0, 0, 0, 0);
			id = ((__riscos_tid() & 0xfff) << 18 ^ (long)(ts.tv_nsec >> 4) ^
			      __atomic_add_fetch(&made, 1, __ATOMIC_RELAXED)) & 0x3fffffffL;
			if (id == 0) continue;
			fd = open_id(id, O_RDWR | O_CREAT | O_EXCL, mode);
			if (fd >= 0) break;
			if (fd != -EEXIST || tries == 32) return fd == -EEXIST ? -ENOSPC : fd;
		}
	} else {
		id = KEYED | (key & 0x3fffffffL);
		fd = open_id(id, O_RDWR | ((flags & IPC_CREAT) ? O_CREAT : 0) |
		             ((flags & IPC_EXCL) ? O_EXCL : 0), mode);
		if (fd < 0) return fd;
	}
	if ((e = __riscos_sys_file(SYS_fstat, fd, (long)&st, 0, 0, 0, 0)) < 0) {
		close_fd(fd);
		return e;
	}
	if (st.st_size == 0 && size > 0) {
		/* Made now: the segment's size, zeroed. */
		if ((e = __riscos_sys_file(SYS_ftruncate, fd, (long)size, 0, 0, 0, 0)) < 0) {
			close_fd(fd);
			return e;
		}
	} else if ((size_t)st.st_size < size) {
		close_fd(fd);
		return -EINVAL;
	}
	close_fd(fd);
	return id;
}

static long attach(long id, unsigned long addr, long flags)
{
	long fd = open_existing(id, (flags & SHM_RDONLY) ? O_RDONLY : O_RDWR), at, e;
	struct stat st;
	unsigned long size;

	if (fd < 0) return fd == -ENOENT ? -EINVAL : fd;
	if ((e = __riscos_sys_file(SYS_fstat, fd, (long)&st, 0, 0, 0, 0)) < 0) {
		close_fd(fd);
		return e;
	}
	size = ((unsigned long)st.st_size + 4095) & ~4095ul;
	if (addr != 0 && (flags & SHM_RND)) addr &= ~(unsigned long)(SHMLBA - 1);
	at = __riscos_sys_memory(SYS_mmap, (long)addr, (long)size,
	                         PROT_READ | ((flags & SHM_RDONLY) ? 0 : PROT_WRITE),
	                         MAP_SHARED | (addr != 0 ? MAP_FIXED : 0), fd, 0);
	close_fd(fd);
	if (at < 0 && at > -4096) return at;
	take();
	for (int i = 0; i < ATTACHES; i++)
		if (attached[i].addr == 0) {
			attached[i].addr = (unsigned long)at;
			attached[i].size = size;
			attached[i].id = id;
			break;
		}
	give();
	return at;
}

static long detach(unsigned long addr)
{
	unsigned long size = 0;
	long id = 0, e;
	char name[48];

	take();
	for (int i = 0; i < ATTACHES; i++)
		if (attached[i].addr == addr) {
			size = attached[i].size;
			id = attached[i].id;
			attached[i].addr = 0;
			break;
		}
	give();
	if (size == 0) return -EINVAL;
	e = __riscos_sys_memory(SYS_munmap, (long)addr, (long)size, 0, 0, 0, 0);
	/* A removed segment's name goes at its first detach after the removal. */
	if (id > 0) {
		removed_name_of(id, name, sizeof name);
		(void)__riscos_sys_dir(SYS_unlinkat, AT_FDCWD, (long)name, 0, 0, 0, 0);
	}
	return e;
}

static long control(long id, long cmd, struct shmid_ds *buf)
{
	char name[48];
	long fd, e;
	struct stat st;

	switch (cmd & 0xff) {
	case IPC_RMID:
		if (id <= 0) return -EINVAL;
		{
			char removed[48];

			name_of(id, name, sizeof name);
			removed_name_of(id, removed, sizeof removed);
			e = __riscos_sys_dir(SYS_renameat, AT_FDCWD, (long)name, AT_FDCWD, (long)removed, 0, 0);
			if (e < 0 && e != -ENOENT)
				e = __riscos_sys_dir(SYS_unlinkat, AT_FDCWD, (long)name, 0, 0, 0, 0);
		}
		return e == -ENOENT ? -EINVAL : e;
	case IPC_STAT:
	case IPC_SET:
		if ((fd = open_existing(id, O_RDONLY)) < 0) return fd == -ENOENT ? -EINVAL : fd;
		e = __riscos_sys_file(SYS_fstat, fd, (long)&st, 0, 0, 0, 0);
		if (e == 0 && (cmd & 0xff) == IPC_SET && buf)
			e = __riscos_sys_file(SYS_fchmod, fd, buf->shm_perm.mode & 0777, 0, 0, 0, 0);
		close_fd(fd);
		if (e < 0) return e;
		if ((cmd & 0xff) == IPC_STAT && buf) {
			memset(buf, 0, sizeof *buf);
			buf->shm_perm.__ipc_perm_key = (id & KEYED) ? (key_t)(id & 0x3fffffffL) : IPC_PRIVATE;
			buf->shm_perm.uid = buf->shm_perm.cuid = st.st_uid;
			buf->shm_perm.gid = buf->shm_perm.cgid = st.st_gid;
			buf->shm_perm.mode = st.st_mode & 0777;
			buf->shm_segsz = (size_t)st.st_size;
			buf->shm_ctime = st.st_ctime;
			buf->shm_nattch = 1;
		}
		return 0;
	default:
		return -EINVAL;
	}
}

hidden long __riscos_sys_sysvshm(long n, long a, long b, long c, long d, long e, long f)
{
	(void)d; (void)e; (void)f;
	switch (n) {
	case SYS_shmget: return get(a, (size_t)b, c);
	case SYS_shmat:  return attach(a, (unsigned long)b, c);
	case SYS_shmdt:  return detach((unsigned long)a);
	case SYS_shmctl: return control(a, b, (struct shmid_ds *)c);
	default:         return -ENOSYS;
	}
}
