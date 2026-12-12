/* Memory: mmap and the rest, on OS_VM, in the task's private range
 * (Doc.Interface.Programs, "Memory").  OS_VM gives addresses (Reserve)
 * and memory for them (Commit) in two steps; mmap is both at once. */

#define _GNU_SOURCE
#include <errno.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "syscall.h"
#include "riscos.h"
#include "sys_mlock.h"

enum { VM_RESERVE = 0, VM_RELEASE = 1, VM_COMMIT = 2, VM_DECOMMIT = 3, VM_PROTECT = 4,
       VM_QUERY = 5, VM_MAPFILE = 6, VM_SYNC = 7 };

/* OS_VM's protections are Linux's: 1 read, 2 write, 4 execute. */
#define PROTECTIONS (PROT_READ | PROT_WRITE | PROT_EXEC)

static long vm(long reason, long r1, long r2, long r3, long r4, long r5, long r6, long out[10])
{
	long r[10], e;
	__riscos_regs(r);
	r[0] = reason; r[1] = r1; r[2] = r2; r[3] = r3; r[4] = r4; r[5] = r5; r[6] = r6;
	if ((e = __riscos_call(OS_VM, r)) < 0) return e;
	if (out) for (int i = 0; i < 10; i++) out[i] = r[i];
	return 0;
}

/* The shared window above 4 GB (Kernel h.memmap, SHARED_HIGH_BASE): dynamic
 * areas only native code uses, mapped the same in every task, never OS_VM's
 * (the GPU pool's buffer objects, tmpfs's store). */
#define SHARED_HIGH_BASE 0x00007F0000000000ul
/* The upper application range's bottom (Kernel h.process APP_UPPER_BASE):
 * below it, application space and the shared 32-bit module area only. */
#define APP_UPPER_BASE   0x0000000003000000ul
#define SHARED_HIGH_END  0x00007F8000000000ul

static int in_shared_high(unsigned long at, unsigned long length)
{
	return at < SHARED_HIGH_END && at + length > SHARED_HIGH_BASE;
}

/* Whether the task may write [at, at + length): what Linux's copy to the
 * user finds out by faulting, for a call that writes a result through a
 * pointer the caller gave and must say EFAULT for memory that is not
 * writable.  Chromium's base asks getrlimit to write into its protected
 * memory, made read-only, and takes EFAULT as the proof that it is.  In
 * OS_VM's range (4 GB up) the runs say; application space below it is
 * the task's, readable and writable. */
hidden int __riscos_user_writable(const void *where, unsigned long length)
{
	unsigned long at = (unsigned long)where, end = at + length;
	long q[10];

	if (end < at) return 0;
	if (end <= 0x100000000ul) return at != 0;
	if (at >= SHARED_HIGH_BASE && end <= SHARED_HIGH_END) return 1;   /* a shared area's */
	if (at < 0x100000000ul) at = 0x100000000ul;
	while (at < end) {
		unsigned long run_end;
		if (vm(VM_QUERY, (long)at, 0, 0, 0, 0, 0, q) < 0) return 0;
		if (q[0] != 2 || (q[4] & PROT_WRITE) == 0) return 0;
		run_end = (unsigned long)q[2] + (unsigned long)q[3];
		if (run_end <= at) return 0;
		at = run_end;
	}
	return 1;
}

static long shared_anonymous(long where, long length, long protect, long fixed)
{
	static volatile int made;
	char name[64];
	long fd, e, out[10];
	struct timespec ts;

	for (int tries = 0; ; tries++) {
		int n = __atomic_add_fetch(&made, 1, __ATOMIC_RELAXED);
		__riscos_sys_time(SYS_clock_gettime, CLOCK_MONOTONIC, (long)&ts, 0, 0, 0, 0);
		snprintf(name, sizeof name, "/dev/shm/anon-%ld-%d-%ld", __riscos_tid(), n, (long)ts.tv_nsec);
		fd = __riscos_sys_file(SYS_openat, AT_FDCWD, (long)name,
		                       O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0600, 0, 0);
		if (fd >= 0) break;
		if (fd != -EEXIST || tries == 16) return fd == -EEXIST ? -ENOMEM : fd;
	}
	(void)__riscos_sys_dir(SYS_unlinkat, AT_FDCWD, (long)name, 0, 0, 0, 0);
	if ((e = __riscos_sys_file(SYS_ftruncate, fd, length, 0, 0, 0, 0)) < 0 ||
	    (e = vm(VM_MAPFILE, where, length, protect, fd, 0, (fixed ? 1 : 0) | 2, out)) < 0) {
		__riscos_sys_file(SYS_close, fd, 0, 0, 0, 0, 0);
		return e;
	}
	__riscos_sys_file(SYS_close, fd, 0, 0, 0, 0, 0);
	return out[0];
}

/* A DRM device's buffer object (/dev/dri/renderD128, the V3D module's or
 * the Panfrost module's): MMAP_BO's offset is the BO's address in the
 * shared space already, so the module's DRM SWI 1 checks it is this
 * file's BO and gives it back; nothing is mapped.  -ENOTSOCK if fd is
 * not a GPU driver's. */
static long drm_map(long where, long length, long flags, long fd, long offset)
{
	long r[10], source = 0, h = __riscos_socket_handle(fd, &source), e;
	unsigned long swi;

	if (h < 0 || (swi = riscos_drm_swi(source)) == 0) return -ENOTSOCK;
	if ((flags & MAP_TYPE) != MAP_SHARED && (flags & MAP_TYPE) != MAP_SHARED_VALIDATE)
		return -EINVAL;
	if ((flags & (MAP_FIXED | MAP_FIXED_NOREPLACE)) && where != offset) return -EINVAL;
	__riscos_regs(r);
	r[0] = 1; r[1] = h; r[2] = offset; r[3] = length;
	if ((e = __riscos_call(swi, r)) < 0) return e;
	return r[0];
}

/* Whether every page of [at, at+length) is the task's own memory, reserved
 * or committed (OS_VM's Query: not free, nothing behind it). */
static int own_memory(unsigned long at, unsigned long length)
{
	unsigned long end = at + length;
	long q[10];

	while (at < end) {
		if (vm(VM_QUERY, (long)at, 0, 0, 0, 0, 0, q) < 0 || q[0] == 0 || q[5] != 0) return 0;
		if ((unsigned long)q[2] + (unsigned long)q[3] <= at) return 0;
		at = (unsigned long)q[2] + (unsigned long)q[3];
	}
	return 1;
}

static long map(long where, long length, long protect, long flags, long fd, long offset)
{
	long out[10], e, fixed = (flags & (MAP_FIXED | MAP_FIXED_NOREPLACE)) != 0;

	if (length <= 0) return -EINVAL;
	if (protect & ~PROTECTIONS) return -EINVAL;
	if ((flags & MAP_TYPE) != MAP_SHARED && (flags & MAP_TYPE) != MAP_PRIVATE &&
	    (flags & MAP_TYPE) != MAP_SHARED_VALIDATE)
		return -EINVAL;
	/* MAP_FIXED, private and anonymous, over memory that is already the
	 * task's own: emptied where it is (Decommit) and given memory again
	 * if asked, the addresses never let go.  Releasing and reserving
	 * again left a moment in which another thread's mmap could take the
	 * range, and the reserve then failed (EEXIST): mozjemalloc decommits
	 * pages this way from every thread, and stops on any failure. */
	if ((flags & MAP_FIXED) && !(flags & MAP_FIXED_NOREPLACE) && (flags & MAP_ANONYMOUS) &&
	    (flags & MAP_TYPE) == MAP_PRIVATE && !(where & 4095) &&
	    own_memory((unsigned long)where, (unsigned long)length)) {
		if ((e = vm(VM_DECOMMIT, where, length, 0, 0, 0, 0, NULL)) < 0) return e;
		if (protect != PROT_NONE && (e = vm(VM_COMMIT, where, length, protect, 0, 0, 0, NULL)) < 0)
			return e;
		return where;
	}
	/* MAP_FIXED takes the place of whatever was there, as Linux's does;
	 * MAP_FIXED_NOREPLACE fails instead (OS_VM's Taken, EEXIST). */
	if ((flags & MAP_FIXED) && !(flags & MAP_FIXED_NOREPLACE))
		(void)vm(VM_RELEASE, where, length, 0, 0, 0, 0, NULL);
	if (!(flags & MAP_ANONYMOUS)) {
		if (offset & 4095) return -EINVAL;
		/* MAP_POPULATE is OS_VM's bit 2: the pages now, not as touched
		 * (musl's loader asks it for a library's data). */
		if ((e = vm(VM_MAPFILE, where, length, protect, fd, offset,
		            (fixed ? 1 : 0) | ((flags & MAP_TYPE) != MAP_PRIVATE ? 2 : 0) |
		            ((flags & MAP_POPULATE) ? 4 : 0), out)) < 0) {
			long dm = drm_map(where, length, flags, fd, offset);
			return dm == -ENOTSOCK ? e : dm;
		}
		return out[0];
	}
	/* Memory shared with the children a fork makes: OS_VM's anonymous
	 * memory is the task's own, copied on a write after a fork, so this
	 * is an object of its own in /dev/shm (RAMFS, in memory), made,
	 * sized, mapped shared and unlinked at once, as Linux's is a tmpfs
	 * object nobody can name (Doc.Interface.Programs, "Memory": Share). */
	if ((flags & MAP_TYPE) != MAP_PRIVATE) return shared_anonymous(where, length, protect, fixed);
	if ((e = vm(VM_RESERVE, where, length, fixed, 0, 0, 0, out)) < 0) return e;
	/* PROT_NONE stays reserved and uncommitted, which is what a guard is. */
	if (protect != PROT_NONE &&
	    (e = vm(VM_COMMIT, out[0], length, protect, 0, 0, 0, NULL)) < 0) {
		(void)vm(VM_RELEASE, out[0], length, 0, 0, 0, 0, NULL);
		return e;
	}
	return out[0];
}

/* Applies a protection run by run, as OS_VM's Query gives them: a
 * reserved run is given memory (Commit), a committed one has its
 * protection changed (Protect, which keeps what is in it), and PROT_NONE
 * on a reserved run leaves it as it is. */
static long protect_range(unsigned long at, unsigned long length, long protect)
{
	unsigned long end = at + length;
	long q[10], e;

	if (protect & ~PROTECTIONS) return -EINVAL;
	while (at < end) {
		unsigned long run_end;
		if ((e = vm(VM_QUERY, (long)at, 0, 0, 0, 0, 0, q)) < 0) return e;
		if (q[0] == 0) return -ENOMEM;            /* free: not mapped */
		run_end = (unsigned long)q[2] + (unsigned long)q[3];
		if (run_end > end || run_end <= at) run_end = end;
		if (q[0] == 1) {
			if (protect != PROT_NONE &&
			    (e = vm(VM_COMMIT, (long)at, (long)(run_end - at), protect, 0, 0, 0, NULL)) < 0)
				return e;
		} else if ((e = vm(VM_PROTECT, (long)at, (long)(run_end - at), protect, 0, 0, 0,
		                   NULL)) < 0)
			return e;
		at = run_end;
	}
	return 0;
}

/* MADV_DONTNEED: the pages read as zero afterwards, so they are given
 * back and committed again with the protection they had. */
static long dont_need(unsigned long at, unsigned long length)
{
	unsigned long end = at + length;
	long q[10], e;

	while (at < end) {
		unsigned long run_end;
		if ((e = vm(VM_QUERY, (long)at, 0, 0, 0, 0, 0, q)) < 0) return e;
		if (q[0] == 0) return -ENOMEM;
		run_end = (unsigned long)q[2] + (unsigned long)q[3];
		if (run_end > end || run_end <= at) run_end = end;
		if (q[0] == 2) {
			if ((e = vm(VM_DECOMMIT, (long)at, (long)(run_end - at), 0, 0, 0, 0, NULL)) < 0)
				return e;
			if ((e = vm(VM_COMMIT, (long)at, (long)(run_end - at), q[4], 0, 0, 0, NULL)) < 0)
				return e;
		}
		at = run_end;
	}
	return 0;
}

/* memfd_create: a file in /dev/shm (RAMFS, in memory), made, unlinked and
 * given back, as shared anonymous memory is above: an object nobody can
 * name, as Linux's is.  MFD_CLOEXEC is honoured; MFD_ALLOW_SEALING is
 * honoured as far as recording seals (below) goes. */
/* Seals (F_ADD_SEALS, F_GET_SEALS), kept here per descriptor of a memfd:
 * recorded and given back, as Linux does, not enforced by the kernel.
 * Clients seal their own buffers before passing them to a compositor;
 * foot treats a refused seal as fatal ("failed to seal SHM backing
 * memory file: Invalid argument", and Neovim's window went with it,
 * 23/11/2026).  A memfd made without MFD_ALLOW_SEALING has F_SEAL_SEAL,
 * as on Linux; any other file takes no seals (EINVAL). */
#define SEALED_MAX 64
static struct { int fd; unsigned seals; } sealed[SEALED_MAX];
static volatile int sealed_lock;

static void seal_note(long fd, unsigned seals)
{
	int free_at = -1;

	while (__atomic_exchange_n(&sealed_lock, 1, __ATOMIC_ACQUIRE)) ;
	for (int i = 0; i < SEALED_MAX; i++) {
		if (sealed[i].fd == (int)fd + 1) { free_at = i; break; }
		if (free_at < 0 && sealed[i].fd == 0) free_at = i;
	}
	if (free_at >= 0) { sealed[free_at].fd = (int)fd + 1; sealed[free_at].seals = seals; }
	__atomic_store_n(&sealed_lock, 0, __ATOMIC_RELEASE);
}

hidden long __riscos_seals(long fd, long command, long argument)
{
	long answer = -EINVAL;

	while (__atomic_exchange_n(&sealed_lock, 1, __ATOMIC_ACQUIRE)) ;
	for (int i = 0; i < SEALED_MAX; i++)
		if (sealed[i].fd == (int)fd + 1) {
			if (command == F_GET_SEALS)
				answer = (long)sealed[i].seals;
			else if (sealed[i].seals & F_SEAL_SEAL)
				answer = -EPERM;
			else {
				sealed[i].seals |= (unsigned)argument &
				                   (F_SEAL_SEAL | F_SEAL_SHRINK | F_SEAL_GROW | F_SEAL_WRITE |
				                    F_SEAL_FUTURE_WRITE);
				answer = 0;
			}
			break;
		}
	__atomic_store_n(&sealed_lock, 0, __ATOMIC_RELEASE);
	return answer;
}

static long memfd(const char *what, unsigned flags)
{
	static volatile int made;
	char name[96];
	long fd;
	struct timespec ts;

	if (flags & ~(unsigned)(MFD_CLOEXEC | MFD_ALLOW_SEALING)) return -EINVAL;
	for (int tries = 0; ; tries++) {
		int k = __atomic_add_fetch(&made, 1, __ATOMIC_RELAXED);
		__riscos_sys_time(SYS_clock_gettime, CLOCK_MONOTONIC, (long)&ts, 0, 0, 0, 0);
		snprintf(name, sizeof name, "/dev/shm/memfd-%.32s-%ld-%d-%ld", what ? what : "",
		         __riscos_tid(), k, (long)ts.tv_nsec);
		for (char *p = name + 9; *p; p++)
			if (*p == '/' || *p <= ' ') *p = '_';
		fd = __riscos_sys_file(SYS_openat, AT_FDCWD, (long)name,
		                       O_RDWR | O_CREAT | O_EXCL | ((flags & MFD_CLOEXEC) ? O_CLOEXEC : 0),
		                       0600, 0, 0);
		if (fd >= 0) break;
		if (fd != -EEXIST || tries == 16) return fd == -EEXIST ? -ENOMEM : fd;
	}
	(void)__riscos_sys_dir(SYS_unlinkat, AT_FDCWD, (long)name, 0, 0, 0, 0);
	seal_note(fd, (flags & MFD_ALLOW_SEALING) ? 0u : (unsigned)F_SEAL_SEAL);
	return fd;
}

/* mremap, for private anonymous memory in OS_VM's range (what malloc and
 * every allocator grows): shrinking releases the tail; growing first
 * takes the addresses after it, if they are free, and gives them the
 * protection of the last run; else, with MREMAP_MAYMOVE, a new range is
 * reserved, each run of the old one copied into it with the protection
 * it had (a reserved run stays reserved), and the old one released, or
 * with MREMAP_DONTUNMAP emptied where it is.  A file's or a shared
 * mapping (OS_VM's Query: something behind it) cannot be grown or moved
 * here, since the file and offset are not kept: ENOMEM for a grow, which
 * is what Linux says when it cannot, and an allocator then copies itself.
 * Application space, below 4 GB, is not a mapping: EFAULT. */
#define VM_FLOOR 0x100000000ul
#define APP_SPACE_BASE 0x8000ul

static long copy_runs(unsigned long from, unsigned long to, unsigned long length)
{
	unsigned long at = from, end = from + length;
	long q[10], e;

	while (at < end) {
		unsigned long run_end, n;
		if ((e = vm(VM_QUERY, (long)at, 0, 0, 0, 0, 0, q)) < 0) return e;
		if (q[0] == 0 || q[5] != 0) return -EFAULT;
		run_end = (unsigned long)q[2] + (unsigned long)q[3];
		if (run_end > end || run_end <= at) run_end = end;
		n = run_end - at;
		if (q[0] == 2) {
			unsigned long dest = to + (at - from);
			if ((e = vm(VM_COMMIT, (long)dest, (long)n, PROT_READ | PROT_WRITE, 0, 0, 0, NULL)) < 0)
				return e;
			if (!(q[4] & PROT_READ) &&
			    (e = vm(VM_PROTECT, (long)at, (long)n, q[4] | PROT_READ, 0, 0, 0, NULL)) < 0)
				return e;
			memcpy((void *)dest, (const void *)at, n);
			if (!(q[4] & PROT_READ)) (void)vm(VM_PROTECT, (long)at, (long)n, q[4], 0, 0, 0, NULL);
			if (q[4] != (PROT_READ | PROT_WRITE) &&
			    (e = vm(VM_PROTECT, (long)dest, (long)n, q[4], 0, 0, 0, NULL)) < 0)
				return e;
		}
		at = run_end;
	}
	return 0;
}

static long remap(unsigned long old, unsigned long old_size, unsigned long new_size,
                  long flags, unsigned long fixed_at)
{
	long q[10], out[10], e;
	unsigned long to;

	if (old & 4095) return -EINVAL;
	if (flags & ~(long)(MREMAP_MAYMOVE | MREMAP_FIXED | MREMAP_DONTUNMAP)) return -EINVAL;
	if ((flags & (MREMAP_FIXED | MREMAP_DONTUNMAP)) && !(flags & MREMAP_MAYMOVE)) return -EINVAL;
	if ((flags & MREMAP_DONTUNMAP) && old_size != new_size) return -EINVAL;
	if (new_size == 0) return -EINVAL;
	old_size = (old_size + 4095) & ~4095ul;
	new_size = (new_size + 4095) & ~4095ul;
	if (old_size == 0) return -EINVAL;          /* a shared mapping's second view: not here */
	if ((flags & MREMAP_FIXED) && ((fixed_at & 4095) || fixed_at < VM_FLOOR ||
	                               (fixed_at < old + old_size && fixed_at + new_size > old)))
		return -EINVAL;
	if (old < VM_FLOOR || !own_memory(old, old_size)) return -EFAULT;
	if (vm(VM_QUERY, (long)old, 0, 0, 0, 0, 0, q) < 0 || q[5] != 0) {
		/* A file's or shared: only shrinking, in place. */
		if (new_size > old_size || (flags & (MREMAP_FIXED | MREMAP_DONTUNMAP))) return -ENOMEM;
	}
	if (!(flags & (MREMAP_FIXED | MREMAP_DONTUNMAP))) {
		if (new_size <= old_size) {
			if (new_size < old_size &&
			    (e = vm(VM_RELEASE, (long)(old + new_size), (long)(old_size - new_size), 0, 0, 0, 0,
			            NULL)) < 0)
				return e;
			return (long)old;
		}
		/* Growing where it is: the addresses after it, if free. */
		if (vm(VM_QUERY, (long)(old + old_size - 4096), 0, 0, 0, 0, 0, q) == 0 &&
		    vm(VM_RESERVE, (long)(old + old_size), (long)(new_size - old_size), 1, 0, 0, 0, out) == 0) {
			if (out[0] != (long)(old + old_size)) {
				(void)vm(VM_RELEASE, out[0], (long)(new_size - old_size), 0, 0, 0, 0, NULL);
			} else {
				if (q[0] == 2 && q[4] != PROT_NONE &&
				    (e = vm(VM_COMMIT, (long)(old + old_size), (long)(new_size - old_size), q[4], 0,
				            0, 0, NULL)) < 0) {
					(void)vm(VM_RELEASE, (long)(old + old_size), (long)(new_size - old_size), 0, 0,
					         0, 0, NULL);
					return e;
				}
				return (long)old;
			}
		}
		if (!(flags & MREMAP_MAYMOVE)) return -ENOMEM;
	}
	/* Moving: a new range, the runs copied, the old let go. */
	if (flags & MREMAP_FIXED) (void)vm(VM_RELEASE, (long)fixed_at, (long)new_size, 0, 0, 0, 0, NULL);
	if ((e = vm(VM_RESERVE, (flags & MREMAP_FIXED) ? (long)fixed_at : 0, (long)new_size,
	            (flags & MREMAP_FIXED) ? 1 : 0, 0, 0, 0, out)) < 0)
		return e == -EEXIST ? -ENOMEM : e;
	to = (unsigned long)out[0];
	if ((e = copy_runs(old, to, new_size < old_size ? new_size : old_size)) < 0) {
		(void)vm(VM_RELEASE, (long)to, (long)new_size, 0, 0, 0, 0, NULL);
		return e;
	}
	if (new_size > old_size) {
		/* The part beyond what was copied: the protection of the old
		 * range's last run, as growing in place gives. */
		if (vm(VM_QUERY, (long)(old + old_size - 4096), 0, 0, 0, 0, 0, q) == 0 && q[0] == 2 &&
		    q[4] != PROT_NONE)
			(void)vm(VM_COMMIT, (long)(to + old_size), (long)(new_size - old_size), q[4], 0, 0, 0,
			         NULL);
	}
	if (flags & MREMAP_DONTUNMAP) (void)dont_need(old, old_size);
	else (void)vm(VM_RELEASE, (long)old, (long)old_size, 0, 0, 0, 0, NULL);
	return (long)to;
}

/* mincore: whether each page is in memory.  OS_VM's committed pages are
 * (it has no swap); a reserved page is not; a free one is ENOMEM.
 * Application space below 4 GB is the task's, paged in as touched, and
 * said to be in; below it (&8000) is ENOMEM. */
static long in_core(unsigned long at, unsigned long length, unsigned char *vec)
{
	unsigned long end, pages, i = 0;
	long q[10], e;

	if (at & 4095) return -EINVAL;
	end = at + length;
	if (end < at) return -ENOMEM;
	pages = (length + 4095) / 4096;
	while (i < pages) {
		unsigned long page = at + i * 4096, run_end;
		/* Below application space (&8000) is never the task's: ENOMEM,
		 * as Linux for an unmapped page.  Mesa's EGL asks mincore
		 * whether a wl_egl_window's first word is a pointer (version 3
		 * puts the number 3 there, _eglPointerIsDereferenceable), and
		 * "in" for page 0 sent every Wayland GL program to
		 * wl_proxy_create_wrapper((void *)3) (tpi53d, 12/12/2026). */
		if (page < APP_SPACE_BASE) return -ENOMEM;
		if (page < VM_FLOOR) {
			if (!__riscos_user_writable(vec + i, 1)) return -EFAULT;
			vec[i++] = 1;
			continue;
		}
		if ((e = vm(VM_QUERY, (long)page, 0, 0, 0, 0, 0, q)) < 0) return -ENOMEM;
		if (q[0] == 0) return -ENOMEM;
		run_end = (unsigned long)q[2] + (unsigned long)q[3];
		if (run_end <= page) return -ENOMEM;
		for (; i < pages && at + i * 4096 < run_end; i++) vec[i] = q[0] == 2 ? 1 : 0;
	}
	return 0;
}

hidden long __riscos_sys_memory(long n, long a, long b, long c, long d, long e, long f)
{
	switch (n) {
	case SYS_memfd_create:
		return memfd((const char *)a, (unsigned)b);
	case SYS_mmap: {
		long locked = __riscos_mlock_map((unsigned long)b, d);   /* sys_mlock.c */
		if (locked < 0) return locked;
		return map(a, b, c, d, e, f);
	}
	case SYS_munmap: {
		long r[10];
		if (a & 4095) return -EINVAL;
		/* A DRM buffer object's (drm_map) is in a shared window, below
		 * OS_VM's addresses (Kernel h.vm VM_BASE, 4 GB) or above 4 GB
		 * (Kernel h.memmap SHARED_HIGH_BASE, where the Panfrost pool
		 * has been since 25/11/2026): nothing was mapped, and the GPU
		 * driver (V3D's or Panfrost's, whichever is there) says
		 * whether it is a BO's. */
		if ((unsigned long)a < 0x100000000ul || in_shared_high((unsigned long)a, 1)) {
			__riscos_regs(r);
			r[0] = 3; r[1] = a; r[2] = b;
			if (__riscos_call(V3D_DRM, r) == 0 && r[0] == 1) return 0;
			__riscos_regs(r);
			r[0] = 3; r[1] = a; r[2] = b;
			if (__riscos_call(PANFROST_DRM, r) == 0 && r[0] == 1) return 0;
			/* A V4L2 buffer (VideoDecode's /dev/video10, mapped by
			 * drm_map too): the module says. */
			__riscos_regs(r);
			r[0] = 3; r[1] = a; r[2] = b;
			if (__riscos_call(VDEC_V4L2, r) == 0 && r[0] == 1) return 0;
			/* The Camera module's /dev/video0 buffers: the same. */
			__riscos_regs(r);
			r[0] = 3; r[1] = a; r[2] = b;
			if (__riscos_call(CAMERA_V4L2, r) == 0 && r[0] == 1) return 0;
			/* VideoEncode's /dev/video11: the same question. */
			__riscos_regs(r);
			r[0] = 3; r[1] = a; r[2] = b;
			if (__riscos_call(VENC_V4L2, r) == 0 && r[0] == 1) return 0;
		}
		return vm(VM_RELEASE, a, b, 0, 0, 0, 0, NULL);
	}
	case SYS_mprotect:
		if (a & 4095) return -EINVAL;
		/* Application space (below OS_VM's range, Kernel h.vm VM_BASE,
		 * 4 GB) has no protection of its own to change: succeed and
		 * change nothing but a program's own segments (below), as LinuxSubsystem's helper does, so the
		 * loader's RELRO for a PIE program the kernel put there (a
		 * Debian program's) is not refused.  OS_VM would say it is
		 * not its range. */
		if ((unsigned long)a + (unsigned long)b <= 0x100000000ul) {
			/* Except the low window (Kernel h.vm, vm_in_low_window;
			 * Doc.Plans.WindowsSubsystem 2.3): above the upper
			 * application range's program segments a native task
			 * may hold OS_VM's memory below 4 GB, at addresses it
			 * asked for (Wine's), and that has protections.  What
			 * OS_VM says is not its own is application space, as
			 * before. */
			long q[10];
			if ((unsigned long)a < APP_UPPER_BASE ||
			    vm(VM_QUERY, a, 0, 0, 0, 0, 0, q) < 0 || q[0] == 0) {
				/* The pages of the program's own segments take
				 * the protection (Kernel c.progimage,
				 * progimage_protect): .NET's runtime makes a
				 * page of its image writable and stores to it.
				 * A kernel without that says it is not OS_VM's
				 * range, and the call succeeds as before. */
				(void)vm(VM_PROTECT, a, b, c & PROTECTIONS, 0, 0, 0, NULL);
				return 0;
			}
		}
		return protect_range((unsigned long)a, (unsigned long)b, c);
	case SYS_msync:
		if ((c & MS_INVALIDATE) && __riscos_mlocked(a, b)) return -EBUSY;   /* sys_mlock.c */
		/* Application space (a stack, the program's image: below OS_VM's
		 * range) has nothing to write back, and is what a caller asking
		 * "is this address mapped?" asks about (libunwind's validate_mem,
		 * which .NET's runtime unwinds by): answer 0, as mincore does,
		 * not OS_VM's "not my range", which that caller reads as an
		 * address that must not be touched and stops unwinding. */
		if ((unsigned long)a < VM_FLOOR && (unsigned long)a + (unsigned long)b <= VM_FLOOR)
			return (a & 4095) ? -EINVAL : 0;
		return vm(VM_SYNC, a, b, 0, 0, 0, 0, NULL);
	case SYS_madvise:
		/* MADV_FREE as MADV_DONTNEED: what was there may read as zeros
		 * after either, so giving the pages back at once is allowed, and
		 * is what an allocator that frees with it (mimalloc's purge)
		 * needs, or nothing it frees ever comes back. */
		if (c == MADV_DONTNEED || c == MADV_FREE)
			return dont_need((unsigned long)a, (unsigned long)b);
		return 0;                         /* advice: nothing else changes what is read */
	case SYS_brk:
		/* No break: application space is RISC OS's.  musl's malloc
		 * takes 0 as "none" and uses mmap. */
		return 0;
	case SYS_mlock:
	case SYS_mlock2:
	case SYS_munlock:
	case SYS_mlockall:
	case SYS_munlockall:
		return __riscos_sys_mlock(n, a, b, c);
	case SYS_mremap:
		return remap((unsigned long)a, (unsigned long)b, (unsigned long)c, d, (unsigned long)e);
	case SYS_mincore:
		return in_core((unsigned long)a, (unsigned long)b, (unsigned char *)c);
	default:
		/* remap_file_pages and the rest. */
		return -ENOSYS;
	}
}
