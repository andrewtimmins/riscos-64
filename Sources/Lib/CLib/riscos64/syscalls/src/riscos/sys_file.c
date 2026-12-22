/* Descriptors: reading, writing, seeking, closing, duplicating, opening,
 * describing and the rest of what Linux does with a file descriptor, on
 * OS_Descriptor and OS_Path (Doc.Interface.Programs, "Files and I/O";
 * ReadMe, "The system calls").
 *
 * Every descriptor is the kernel's, a socket too: one on a module's handle
 * (OS_Descriptor 25), whose reads and writes the kernel hands back to be
 * made through the module's SWIs (sys_socket.c). */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <string.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/statvfs.h>
#include <sys/signalfd.h>
#include <sys/timerfd.h>
#include <sys/uio.h>
#include <time.h>
#include "syscall.h"
#include "kstat.h"
#include "riscos.h"

/* OS_Descriptor's reasons. */
enum {
	D_READ = 0, D_WRITE = 1, D_SEEK = 2, D_CLOSE = 3, D_DUPLICATE = 4, D_CONTROL = 5, D_SYNC = 24,
	D_STAT = 6, D_TRUNCATE = 7, D_ISTERMINAL = 8, D_PIPE = 9, D_TIMERCREATE = 13,
	D_TIMERSET = 14, D_SIGNALCREATE = 15, D_TERMINAL = 16, D_EVENTCREATE = 17,
	D_PTYNUMBER = 30, D_TIMERREAD = 32, D_SIGNALCHANGE = 33,
	D_WATCHCREATE = 36, D_WATCH = 37, D_UNWATCH = 38, D_WATCHPENDING = 39,
};

/* OS_Path's reasons used here. */
enum { P_OPENAT = 6, P_STATAT = 7, P_CHANGEMODE = 14, P_CHANGEOWNER = 15, P_SETTIMES = 16,
       P_ACCESS = 18, P_GETXATTR = 20, P_SETXATTR = 21, P_LISTXATTR = 22,
       P_REMOVEXATTR = 23, P_FILEMASK = 24, P_SPACE = 25 };

/* The flags OS_Path's Open and OS_Descriptor's makers know (Kernel
 * h.descriptor); they are Linux's AArch64 values. */
#define KNOWN_OPEN_FLAGS (O_ACCMODE | O_CREAT | O_EXCL | O_TRUNC | O_APPEND | O_NONBLOCK | \
                          O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC | O_PATH | O_NOCTTY)

/* What a descriptor is on, as OS_Descriptor 5's 2 gives it in R1 (Kernel
 * h.descriptor DESCRIPTOR_), with a timer's clock in R2: a signalfd's
 * reads are converted (below), and a timerfd's clock is for
 * TFD_TIMER_ABSTIME.  The kernel keeps them, so dup, fork and exec carry
 * them as they carry the descriptor. */
enum { KIND_SIGNALFD = 6, KIND_SOURCE = 12, KIND_INOTIFY = 16 };

/* OS_Descriptor's IsSource: a module's handle, R1 the handle, R2 its
 * source (Kernel SWIs, &4ED). */
#define ERROR_IS_SOURCE 0x4EDu

static long call(unsigned long swi, long r[10])
{
	return __riscos_call(swi, r);
}

static long descriptor(long reason, long fd, long r2, long r3, long *out)
{
	long r[10], e;
	__riscos_regs(r);
	r[0] = reason; r[1] = fd; r[2] = r2; r[3] = r3;
	if ((e = call(OS_Descriptor, r)) < 0) return e;
	if (out) *out = r[0];
	return 0;
}

static long dirfd_of(long fd)
{
	return fd == AT_FDCWD ? -1 : fd;
}

/* OS_Path's 128-byte description (Kernel c.ospath path_stat_block) as
 * Linux's struct stat.  The object's number on its disc and its disc are
 * at +88 and +96 (path_stat_identity), 0 for what is on no disc. */
static void kstat_of(const unsigned char *b, struct kstat *st)
{
	uint32_t mode, links, uid, gid;
	uint64_t size;
	int64_t  t[6];

	memcpy(&mode, b + 0, 4);
	memcpy(&links, b + 4, 4);
	memcpy(&size, b + 8, 8);
	memcpy(&uid, b + 32, 4);
	memcpy(&gid, b + 36, 4);
	uint64_t ino, dev;
	memcpy(t, b + 40, sizeof t);
	memcpy(&ino, b + 88, 8);
	memcpy(&dev, b + 96, 8);
	memset(st, 0, sizeof *st);
	st->st_ino = ino;
	st->st_dev = dev;
	st->st_mode = mode;
	st->st_nlink = links;
	st->st_uid = uid;
	st->st_gid = gid;
	st->st_size = (off_t)size;
	{
		/* +104: a character device's number (Kernel h.ospath STAT_RDEV). */
		uint32_t rdev;
		memcpy(&rdev, b + 104, 4);
		st->st_rdev = rdev;
	}
	st->st_blksize = 4096;
	st->st_blocks = (blkcnt_t)((size + 511) / 512);
	st->st_atime_sec = t[0]; st->st_atime_nsec = t[1];
	st->st_mtime_sec = t[2]; st->st_mtime_nsec = t[3];
	st->st_ctime_sec = t[4]; st->st_ctime_nsec = t[5];
}

/* The kernel's 128-byte block for dirfd and name, as fstatat's flags say. */
static long stat_block(long dirfd, const char *name, unsigned char *block, long flags)
{
	char stem[RISCOS_TYPED_STEM];
	long r[10], e;

	if ((flags & AT_EMPTY_PATH) && name != NULL && *name == 0)
		return descriptor(D_STAT, dirfd, (long)block, 0, NULL);
	name = __riscos_typed_name(dirfd, name, stem, sizeof stem);   /* "foo,ffb" (sys_types.c) */
	__riscos_regs(r);
	r[0] = P_STATAT; r[1] = (long)name; r[2] = (long)block;
	r[6] = dirfd_of(dirfd); r[7] = flags & AT_SYMLINK_NOFOLLOW;
	if ((e = call(OS_Path, r)) < 0) return e;
	return 0;
}

static long stat_at(long dirfd, const char *name, struct kstat *st, long flags)
{
	unsigned char block[128];
	long e;

	if ((e = stat_block(dirfd, name, block, flags)) < 0) return e;
	kstat_of(block, st);
	return 0;
}

/* statx: the same block, with when the object was made (stx_btime) where
 * its disc keeps that: the kernel's +108 bit 0, then seconds at +112 and
 * nanoseconds at +120 (Kernel h.ospath STAT_HAVE; Doc.Plans.CreationTime).
 * Without it STATX_BTIME is left out of stx_mask, as Linux leaves it for a
 * filing system that keeps no such time. */
static long statx_at(long dirfd, const char *name, long flags, struct statx *stx)
{
	unsigned char block[128];
	struct kstat st;
	uint32_t have;
	int64_t bt[2];
	long e;

	if (stx == NULL) return -EFAULT;
	if (name == NULL) return -EFAULT;
	if ((e = stat_block(dirfd, name, block, flags)) < 0) return e;
	kstat_of(block, &st);
	memset(stx, 0, sizeof *stx);
	stx->stx_mask = STATX_BASIC_STATS;
	stx->stx_blksize = st.st_blksize;
	stx->stx_nlink = st.st_nlink;
	stx->stx_uid = st.st_uid;
	stx->stx_gid = st.st_gid;
	stx->stx_mode = st.st_mode;
	stx->stx_ino = st.st_ino;
	stx->stx_size = st.st_size;
	stx->stx_blocks = st.st_blocks;
	stx->stx_atime.tv_sec = st.st_atime_sec; stx->stx_atime.tv_nsec = st.st_atime_nsec;
	stx->stx_mtime.tv_sec = st.st_mtime_sec; stx->stx_mtime.tv_nsec = st.st_mtime_nsec;
	stx->stx_ctime.tv_sec = st.st_ctime_sec; stx->stx_ctime.tv_nsec = st.st_ctime_nsec;
	stx->stx_rdev_major = (uint32_t)((st.st_rdev >> 8) & 0xfff) | (uint32_t)((st.st_rdev >> 32) & ~0xfffu);
	stx->stx_rdev_minor = (uint32_t)(st.st_rdev & 0xff) | (uint32_t)((st.st_rdev >> 12) & ~0xffu);
	stx->stx_dev_major = (uint32_t)((st.st_dev >> 8) & 0xfff) | (uint32_t)((st.st_dev >> 32) & ~0xfffu);
	stx->stx_dev_minor = (uint32_t)(st.st_dev & 0xff) | (uint32_t)((st.st_dev >> 12) & ~0xffu);
	memcpy(&have, block + 108, 4);
	if (have & 1u) {
		memcpy(bt, block + 112, sizeof bt);
		stx->stx_btime.tv_sec = bt[0];
		stx->stx_btime.tv_nsec = (uint32_t)bt[1];
		stx->stx_mask |= STATX_BTIME;
	}
	return 0;
}

/* /proc/self/fd/<n>, /proc/thread-self/fd/<n> or /proc/<our pid>/fd/<n>:
 * n, else -1.  On Linux such a name is a "magic" link: opening it opens
 * the very file n has open, even one with no name left (a memfd, an
 * unlinked file). */
static long duplicate(long fd, long to, long least, long flags);

static long proc_fd_of(const char *name)
{
	const char *p;
	long n = 0, pid = 0;

	if (name == NULL || strncmp(name, "/proc/", 6) != 0) return -1;
	p = name + 6;
	if (strncmp(p, "self/", 5) == 0) p += 5;
	else if (strncmp(p, "thread-self/", 12) == 0) p += 12;
	else {
		while (*p >= '0' && *p <= '9') pid = pid * 10 + (*p++ - '0');
		if (*p != '/' || pid != __riscos_sys_process(SYS_getpid, 0, 0, 0, 0, 0, 0)) return -1;
		p++;
	}
	if (strncmp(p, "fd/", 3) != 0) return -1;
	p += 3;
	if (*p < '0' || *p > '9') return -1;
	while (*p >= '0' && *p <= '9' && n < 0x100000) n = n * 10 + (*p++ - '0');
	return *p == '\0' ? n : -1;
}

/* Descriptors made read-only by a reopen of /proc/self/fd/<n> (open_at,
 * below), which the kernel gives as another descriptor on the same open
 * file, whose access is the original's.  Chromium makes the read-only half
 * of its shared memory regions this way and checks that F_GETFL says
 * O_RDONLY (PlatformSharedMemoryRegion, a CHECK: tgbm, 24/11/2026); so
 * F_GETFL says so, and a write through one is refused (EBADF) as Linux's
 * would be.  Kept in the task's memory only: an exec forgets them (a
 * kernel reopen is the whole answer).  dup carries a mark, close drops it. */
#define RDONLY_MAX 64
static int rdonly[RDONLY_MAX];		/* descriptor + 1, or 0 */
static volatile int rdonly_lock, rdonly_count;

static int rdonly_find(long fd)
{
	for (int i = 0; i < RDONLY_MAX; i++)
		if (rdonly[i] == (int)fd + 1) return i;
	return -1;
}

static void rdonly_set(long fd, int on)
{
	int i;

	if (!on && __atomic_load_n(&rdonly_count, __ATOMIC_RELAXED) == 0) return;
	while (__atomic_exchange_n(&rdonly_lock, 1, __ATOMIC_ACQUIRE)) ;
	i = rdonly_find(fd);
	if (on && i < 0 && (i = rdonly_find(-1)) >= 0) {
		rdonly[i] = (int)fd + 1;
		rdonly_count++;
	} else if (!on && i >= 0) {
		rdonly[i] = 0;
		rdonly_count--;
	}
	__atomic_store_n(&rdonly_lock, 0, __ATOMIC_RELEASE);
}

static int rdonly_is(long fd)
{
	int i;

	if (__atomic_load_n(&rdonly_count, __ATOMIC_RELAXED) == 0) return 0;
	while (__atomic_exchange_n(&rdonly_lock, 1, __ATOMIC_ACQUIRE)) ;
	i = rdonly_find(fd);
	__atomic_store_n(&rdonly_lock, 0, __ATOMIC_RELEASE);
	return i >= 0;
}

static long open_at(long dirfd, const char *name, long flags, long mode)
{
	char stem[RISCOS_TYPED_STEM];
	const char *as = name;
	long r[10], e, n;
	int type = -1, was = 0;

	/* O_EXCL without O_CREAT means nothing, as on Linux. */
	if ((flags & (O_CREAT | O_EXCL)) != (O_CREAT | O_EXCL)) flags &= ~O_EXCL;
	/* "foo,ffb" is foo, of type &FFB if this makes it (sys_types.c). */
	if (flags & O_CREAT) as = __riscos_typed_make(dirfd, name, stem, sizeof stem, &type, &was);
	else as = __riscos_typed_name(dirfd, name, stem, sizeof stem);
	__riscos_regs(r);
	r[0] = P_OPENAT; r[1] = (long)as; r[2] = flags & KNOWN_OPEN_FLAGS;
	/* The kernel takes the task's umask from it (OS_Path 24). */
	r[3] = (flags & O_CREAT) ? (mode & 07777) : 0;
	r[6] = dirfd_of(dirfd);
	if ((e = call(OS_Path, r)) >= 0) {
		/* The file is open whether or not it takes the type: what the
		 * program asked for is the file. */
		if (type >= 0 && (!was || (flags & O_TRUNC))) (void)__riscos_type_set(dirfd, as, type);
		return r[0];
	}
	/* A /proc/self/fd/<n> whose file has no name to follow (ProcFS's link
	 * text leads nowhere): another descriptor on the same open file, as
	 * near as the kernel has to Linux's reopen.  Firefox makes the
	 * read-only copy of a sealed memfd this way (shared memory for its
	 * content processes, the JS self-hosted code among it). */
	if (e == -ENOENT && (n = proc_fd_of(name)) >= 0 && !(flags & (O_CREAT | O_DIRECTORY))) {
		long d = duplicate(n, -1, 0, flags & O_CLOEXEC);
		if (d >= 0 && (flags & O_ACCMODE) == O_RDONLY) rdonly_set(d, 1);
		return d;
	}
	return e;
}

static long rw(long fd, int write, void *buffer, size_t length);

/* Linux's struct signalfd_siginfo from the siginfo_t the kernel gives
 * (OS_Descriptor 15: "its 128-byte siginfo_t, as OS_Signal 4 does"). */
static void signalfd_info(unsigned char *buffer)
{
	unsigned char in[128], out[128];
	int32_t  signo, err, code, pid_or_tid, uid_or_overrun, value32;
	uint64_t value, addr, utime, stime;

	memcpy(in, buffer, sizeof in);
	memset(out, 0, sizeof out);
	memcpy(&signo, in + 0, 4);
	memcpy(&err, in + 4, 4);
	memcpy(&code, in + 8, 4);
	memcpy(&pid_or_tid, in + 16, 4);
	memcpy(&uid_or_overrun, in + 20, 4);
	memcpy(&value, in + 24, 8);
	memcpy(&value32, in + 24, 4);
	memcpy(&addr, in + 16, 8);
	memcpy(&utime, in + 32, 8);
	memcpy(&stime, in + 40, 8);
	memcpy(out + 0, &signo, 4);
	memcpy(out + 4, &err, 4);
	memcpy(out + 8, &code, 4);
	if (code == SI_TIMER) {
		memcpy(out + 24, &pid_or_tid, 4);          /* ssi_tid */
		memcpy(out + 32, &uid_or_overrun, 4);      /* ssi_overrun */
		memcpy(out + 44, &value32, 4);             /* ssi_int */
		memcpy(out + 48, &value, 8);               /* ssi_ptr */
	} else if (signo == SIGSEGV || signo == SIGBUS || signo == SIGILL ||
	           signo == SIGFPE || signo == SIGTRAP) {
		memcpy(out + 72, &addr, 8);                /* ssi_addr */
	} else {
		memcpy(out + 12, &pid_or_tid, 4);          /* ssi_pid */
		memcpy(out + 16, &uid_or_overrun, 4);      /* ssi_uid */
		if (signo == SIGCHLD) {
			memcpy(out + 40, &value32, 4);     /* ssi_status */
			memcpy(out + 56, &utime, 8);
			memcpy(out + 64, &stime, 8);
		} else {
			memcpy(out + 44, &value32, 4);
			memcpy(out + 48, &value, 8);
		}
	}
	memcpy(buffer, out, sizeof out);
}

/* What fd is on (KIND_), and a timer's clock. */
static long kind_of(long fd, long *clock)
{
	long r[10], e;
	__riscos_regs(r);
	r[0] = D_CONTROL; r[1] = fd; r[2] = 2;
	if ((e = call(OS_Descriptor, r)) < 0) return e;
	if (clock) *clock = r[2];
	return r[1];
}

static long rw(long fd, int write, void *buffer, size_t length)
{
	long r[10], e;

	if (write && rdonly_is(fd)) return -EBADF;

	__riscos_regs(r);
	r[0] = write ? D_WRITE : D_READ; r[1] = fd; r[2] = (long)buffer; r[3] = (long)length;
	if ((e = call(OS_Descriptor, r)) < 0) {
		/* A socket: through the module's SWIs, with the handle the
		 * kernel gave (IsSource's R1 and R2). */
		if (e == -EINVAL && *(const unsigned *)r[0] == ERROR_IS_SOURCE)
			return __riscos_socket_rw(r[2], r[1], write, buffer, length);
		return e;
	}
	/* Only a signalfd's read gives 128 bytes of the kernel's siginfo_t
	 * that wants converting; a file's read of 128 asks once more. */
	if (!write && r[0] == 128 && kind_of(fd, NULL) == KIND_SIGNALFD)
		signalfd_info(buffer);
	return r[0];
}

static long rwv(long fd, int write, const struct iovec *iov, long count)
{
	long total = 0;

	if (count < 0 || count > 1024) return -EINVAL;
	for (long i = 0; i < count; i++) {
		long n;
		if (iov[i].iov_len == 0) continue;
		n = rw(fd, write, iov[i].iov_base, iov[i].iov_len);
		if (n < 0) return total != 0 ? total : n;
		total += n;
		if ((size_t)n < iov[i].iov_len) break;
	}
	return total;
}

/* pread and pwrite: a seek, the transfer, and the place put back.  Not
 * atomic against another thread using the same descriptor (ReadMe). */
/* pread, pwrite and their vectors: OS_Descriptor's ReadAt and WriteAt
 * (22, 23), which leave the descriptor's position alone, so threads
 * using one descriptor at positions of their own (musl's aio) do not
 * move each other's.  Until 16/11/2026 this was Seek, Read, Seek back,
 * which two threads interleaved. */
static long prw(long fd, int write, const struct iovec *iov, long count, long offset)
{
	long total = 0, got, r[10];

	if (count < 0 || count > 1024) return -EINVAL;
	if (offset < 0) return -EINVAL;
	for (long i = 0; i < count; i++) {
		if (iov[i].iov_len == 0) continue;
		__riscos_regs(r);
		r[0] = write ? 23 : 22; r[1] = fd; r[2] = (long)iov[i].iov_base;
		r[3] = (long)iov[i].iov_len; r[4] = offset + total;
		if ((got = __riscos_call(OS_Descriptor, r)) < 0) return total ? total : got;
		got = r[0];
		total += got;
		if ((size_t)got < iov[i].iov_len) break;
	}
	return total;
}

/* dup, dup3 (to), and F_DUPFD (to -1, the lowest at or above least). */
static long duplicate(long fd, long to, long least, long flags)
{
	long made, e;

	if ((e = descriptor(D_DUPLICATE, fd, to, least, &made)) < 0) return e;
	if (flags & O_CLOEXEC) (void)descriptor(D_CONTROL, made, 1, 1, NULL);
	rdonly_set(made, rdonly_is(fd));
	return made;
}

hidden long __riscos_seals(long fd, long command, long argument);

static long control(long fd, long command, long argument)
{
	long answer, e, h, source;

	switch (command) {
	case F_GETFD:
		if ((e = descriptor(D_CONTROL, fd, 0, 0, &answer)) < 0) return e;
		return answer ? FD_CLOEXEC : 0;
	case F_SETFD:
		return descriptor(D_CONTROL, fd, 1, (argument & FD_CLOEXEC) ? 1 : 0, NULL);
	case F_GETFL:
		if ((e = descriptor(D_CONTROL, fd, 2, 0, &answer)) < 0) return e;
		if (rdonly_is(fd)) answer = (answer & ~O_ACCMODE) | O_RDONLY;
		return answer & ~(O_CREAT | O_EXCL | O_TRUNC | O_CLOEXEC | O_NOCTTY);
	case F_SETFL:
		/* O_APPEND and O_NONBLOCK, the open file's (OS_Descriptor 5's
		 * 6), as Linux sets them; a socket's blocking is the module's
		 * too, so it is told. */
		if ((h = __riscos_socket_handle(fd, &source)) >= 0 && source == RISCOS_SOCKET_SOURCE)
			return __riscos_socket_setfl(fd, h, argument);
		if (h == -EBADF) return h;
		return descriptor(D_CONTROL, fd, 6, argument, NULL);
	case F_DUPFD:
	case F_DUPFD_CLOEXEC:
		/* The lowest free at or above argument (OS_Descriptor 4's R3). */
		if (argument < 0) return -EINVAL;
		return duplicate(fd, -1, argument, command == F_DUPFD_CLOEXEC ? O_CLOEXEC : 0);
	case F_GETLK:
		return descriptor(D_CONTROL, fd, 3, argument, NULL);
	case F_SETLK:
		return descriptor(D_CONTROL, fd, 4, argument, NULL);
	case F_SETLKW:
		return descriptor(D_CONTROL, fd, 5, argument, NULL);
	case F_ADD_SEALS: case F_GET_SEALS:
		/* A memfd's seals, recorded by sys_memory.c; any other file takes
		 * none (EINVAL, as Linux). */
		return __riscos_seals(fd, command, argument);
	default:
		/* The open file description's own locks (F_OFD_*), and owners and
		 * signals for I/O: not in the kernel. */
		return -ENOSYS;
	}
}

static long terminal(long fd, long how, void *block)
{
	return descriptor(D_TERMINAL, fd, how, (long)block, NULL);
}

static long io_control(long fd, unsigned long request, void *arg)
{
	long e, h, source;

	switch (request) {
	case FIONBIO:
	case FIONREAD:
		/* A socket's are the module's; FIONBIO on anything else is
		 * F_SETFL's O_NONBLOCK, as Linux's is. */
		if ((h = __riscos_socket_handle(fd, &source)) >= 0) {
			if (source != RISCOS_SOCKET_SOURCE) return -ENOTTY;
			return __riscos_socket_ioctl(fd, h, request, arg);
		}
		if (h != -ENOTSOCK) return h;
		/* An inotify queue's bytes waiting (OS_Descriptor 39); an
		 * AF_UNIX socket's, the kernel's (sys_unix.c); else none. */
		if (request == FIONREAD && kind_of(fd, NULL) == KIND_INOTIFY) {
			if ((e = descriptor(D_WATCHPENDING, fd, 0, 0, &h)) < 0) return e;
			*(int *)arg = h > 0x7fffffff ? 0x7fffffff : (int)h;
			return 0;
		}
		if (request == FIONREAD) return __riscos_unix_fionread(fd, arg);
		if ((e = descriptor(D_CONTROL, fd, 2, 0, &h)) < 0) return e;
		return descriptor(D_CONTROL, fd, 6,
		                  *(int *)arg ? (h | O_NONBLOCK) : (h & ~(long)O_NONBLOCK), NULL);
	case TCGETS: return terminal(fd, 0, arg);
	case TCSETS: case TCSETSW: case TCSETSF: return terminal(fd, 1, arg);
	case TIOCGWINSZ: return terminal(fd, 2, arg);
	case TIOCSWINSZ: return terminal(fd, 3, arg);
	case TIOCGPTN: {
		/* /dev/pts/<n>'s n, for ptsname (OS_Descriptor 30). */
		long n;
		if ((e = descriptor(D_PTYNUMBER, fd, 0, 0, &n)) < 0) return e;
		*(int *)arg = (int)n;
		return 0;
	}
	case TIOCSPTLCK:
		/* Nothing locks a terminal end here: unlockpt has nothing to do,
		 * once the descriptor is shown to be a pseudo-terminal's. */
		return descriptor(D_PTYNUMBER, fd, 0, 0, &h);
	case TIOCSCTTY:
		/* The session's controlling terminal (OS_Descriptor 16's 6,
		 * 20/11/2026): Linux's job control, kept by the kernel for each
		 * pseudo-terminal. */
		return descriptor(D_TERMINAL, fd, 6, (long)arg, NULL);
	case TIOCNOTTY:
		return descriptor(D_TERMINAL, fd, 7, 0, NULL);
	case TIOCGPGRP:
	case TIOCGSID: {
		/* The terminal's foreground group, or its session (4, 8). */
		long n;
		if ((e = descriptor(D_TERMINAL, fd, request == TIOCGPGRP ? 4 : 8, 0, &n)) < 0)
			return e;
		*(int *)arg = (int)n;
		return 0;
	}
	case TIOCSPGRP:
		/* Its foreground group, for its own session only (5). */
		return descriptor(D_TERMINAL, fd, 5, *(int *)arg, NULL);
	default: {
		/* A device's (a GPU's DRM, V4L2, evdev; sys_device.c): the
		 * request and its block as they are, Linux's (the module's
		 * device SWI 0).  Anything else knows no other request. */
		long r[10];
		unsigned long swi;
		if ((h = __riscos_socket_handle(fd, &source)) < 0)
			return h == -ENOTSOCK ? -ENOTTY : h;
		if ((swi = riscos_drm_swi(source)) == 0) return -ENOTTY;
		__riscos_regs(r);
		r[0] = 0; r[1] = h; r[2] = (long)(unsigned)request; r[3] = (long)arg;
		if ((e = __riscos_call(swi, r)) < 0) return e;
		/* evdev's answers that are lengths (Joystick_Evdev's R0). */
		return riscos_device_is_input(source) ? r[0] : 0;
	}
	}
}

/* faccessat and faccessat2: OS_Path 18, which checks the mode and owner
 * Stat gives against the caller's real ids, or with AT_EACCESS its
 * effective ones (Kernel h.cred), so musl's fork for AT_EACCESS is not
 * needed: faccessat2 is tried first and answers. */
static long access_at(long dirfd, const char *name, long mode, long flags)
{
	long r[10];

	char stem[RISCOS_TYPED_STEM];

	if (flags & ~(AT_SYMLINK_NOFOLLOW | AT_EACCESS)) return -EINVAL;
	name = __riscos_typed_name(dirfd, name, stem, sizeof stem);
	__riscos_regs(r);
	r[0] = P_ACCESS; r[1] = (long)name; r[2] = mode;
	r[6] = dirfd_of(dirfd); r[7] = flags;
	return call(OS_Path, r);
}

/* utimensat and futimens (a NULL name: the object fd is open on).
 * OS_Path 16 takes Linux's two timespecs as they are, UTIME_NOW and
 * UTIME_OMIT included. */
static long set_times(long dirfd, const char *name, const struct timespec *times, long flags)
{
	char stem[RISCOS_TYPED_STEM];
	long r[10];

	if (name == NULL && dirfd == AT_FDCWD) return -EBADF;
	/* An empty name with AT_EMPTY_PATH is the descriptor's own object;
	 * without it, ENOENT from the kernel, as Linux's. */
	if (name != NULL && *name == 0 && (flags & AT_EMPTY_PATH)) {
		if (dirfd == AT_FDCWD) return -EBADF;
		name = NULL;
	}
	if (name != NULL) name = __riscos_typed_name(dirfd, name, stem, sizeof stem);
	__riscos_regs(r);
	r[0] = P_SETTIMES; r[1] = (long)name; r[2] = (long)times;
	r[6] = dirfd_of(dirfd); r[7] = flags & AT_SYMLINK_NOFOLLOW;
	return call(OS_Path, r);
}

/* The extended attribute calls, OS_Path 20 to 23 (Doc.Interface.Discs,
 * "Extended attributes").  Each comes in three: by name (following a
 * symbolic link), by name not following one (the l ones, R7
 * AT_SYMLINK_NOFOLLOW), and by descriptor (the f ones, R1 0 and the
 * descriptor in R6).  The kernel gives Linux's errors: ENODATA, ERANGE,
 * E2BIG, ENOTSUP. */
static long xattr(long reason, int how, long target, long a, long b, long c, long d)
{
	char stem[RISCOS_TYPED_STEM];
	long r[10], e;

	__riscos_regs(r);
	r[0] = reason;
	if (how == 'f') {
		r[1] = 0; r[6] = target;
	} else {
		target = (long)__riscos_typed_name(AT_FDCWD, (const char *)target, stem, sizeof stem);
		r[1] = target; r[6] = -1; r[7] = how == 'l' ? AT_SYMLINK_NOFOLLOW : 0;
	}
	r[2] = a; r[3] = b; r[4] = c; r[5] = d;
	if ((e = call(OS_Path, r)) < 0) return e;
	return reason == P_GETXATTR || reason == P_LISTXATTR ? r[0] : 0;
}

/* What a timer descriptor has left and repeats at (OS_Descriptor 32,
 * TimerRead), as timerfd_gettime gives them: always relative. */
static long timerfd_get(long fd, struct itimerspec *now)
{
	long r[10], e;

	__riscos_regs(r);
	r[0] = D_TIMERREAD; r[1] = fd;
	if ((e = call(OS_Descriptor, r)) < 0) return e;
	now->it_value.tv_sec = r[2] / 1000000000; now->it_value.tv_nsec = r[2] % 1000000000;
	now->it_interval.tv_sec = r[3] / 1000000000; now->it_interval.tv_nsec = r[3] % 1000000000;
	return 0;
}

static long timerfd_set(long fd, long flags, const struct itimerspec *new, struct itimerspec *old)
{
	long first, interval, e;

	if (flags & ~(long)(TFD_TIMER_ABSTIME | TFD_TIMER_CANCEL_ON_SET)) return -EINVAL;
	if (new->it_value.tv_nsec < 0 || new->it_value.tv_nsec >= 1000000000L || new->it_value.tv_sec < 0 ||
	    new->it_interval.tv_nsec < 0 || new->it_interval.tv_nsec >= 1000000000L ||
	    new->it_interval.tv_sec < 0)
		return -EINVAL;
	if (old != NULL && (e = timerfd_get(fd, old)) < 0) return e;
	first = new->it_value.tv_sec * 1000000000 + new->it_value.tv_nsec;
	interval = new->it_interval.tv_sec * 1000000000 + new->it_interval.tv_nsec;
	if ((flags & TFD_TIMER_ABSTIME) && first != 0) {
		long r[10], e, clock = 0;
		if ((e = kind_of(fd, &clock)) < 0) return e;
		__riscos_regs(r);
		r[0] = 0; r[1] = clock;
		if ((e = call(OS_Clock, r)) < 0) return e;
		first -= r[0];
		if (first <= 0) first = 1;        /* already passed: at once, not disarmed */
	}
	return descriptor(D_TIMERSET, fd, first, interval, NULL);
}

/* statfs and fstatfs on OS_Path 25, Space (Kernel SWIs): the free space
 * and size of the disc the object is on, the same the disc's driver gives
 * FileSwitch's ReadFreeSpace64 (OS_FSControl 55), so there is nothing
 * further to ask when it cannot say.  Blocks of 4 KB, all free ones
 * available (no disc here keeps blocks back for root); no counts of
 * files (FAT and ADFS have no inode table to count, as Linux's vfat
 * gives 0).  What is on no disc (the root, /dev, a pipe, a socket) is a
 * filing system of no size, as Linux's pseudo filing systems are; a disc
 * whose driver cannot say is ENOSYS, as Linux's statfs is for a filing
 * system with no statfs. */
#define SPACE_BLOCK 4096u

static unsigned long fs_magic(const char *fs)
{
	if (!strcmp(fs, "RAM")) return 0x01021994;       /* TMPFS_MAGIC: RAMFS is our tmpfs */
	if (!strcmp(fs, "ADFS")) return 0xadf5;          /* ADFS_SUPER_MAGIC */
	if (!strcmp(fs, "Proc")) return 0x9fa0;          /* PROC_SUPER_MAGIC */
	if (!strcmp(fs, "Pipe")) return 0x50495045;      /* PIPEFS_MAGIC */
	return 0x52495343;                               /* "RISC": any other filing system */
}

static long space(long fd, const char *name, struct statfs *st)
{
	unsigned char block[64];
	uint64_t free_bytes, size, dev;
	uint32_t flags, status;
	char fs[17];
	long r[10], err;

	__riscos_regs(r);
	r[0] = P_SPACE; r[1] = (long)name; r[2] = (long)block;
	r[6] = name ? dirfd_of(fd) : fd;
	if ((err = call(OS_Path, r)) < 0) return err;
	memcpy(&free_bytes, block + 0, 8);
	memcpy(&size, block + 8, 8);
	memcpy(&flags, block + 16, 4);
	memcpy(&status, block + 28, 4);
	memcpy(fs, block + 32, 16);
	fs[16] = 0;
	memcpy(&dev, block + 48, 8);
	*st = (struct statfs){ 0 };
	st->f_bsize = SPACE_BLOCK;
	st->f_frsize = SPACE_BLOCK;
	st->f_namelen = 255;
	st->f_flags = 0x20;                              /* ST_VALID, as Linux sets */
	if (!(status & 2)) return 0;                     /* on no disc */
	if (!(status & 1)) return -ENOSYS;
	st->f_type = fs_magic(fs);
	st->f_blocks = size / SPACE_BLOCK;
	st->f_bfree = st->f_bavail = free_bytes / SPACE_BLOCK;
	st->f_fsid.__val[0] = (int)(uint32_t)dev;
	st->f_fsid.__val[1] = (int)(uint32_t)(dev >> 32);
	if (flags & 1u) st->f_flags |= ST_RDONLY;        /* VFS_MOUNT_READ_ONLY */
	if (flags & 0x20000000u) st->f_flags |= ST_NOSUID;   /* VFS_MOUNT_NOSUID */
	return 0;
}

hidden long __riscos_sys_file(long n, long a, long b, long c, long d, long e, long f)
{
	char stem[RISCOS_TYPED_STEM];
	long r[10], made, err;

	(void)f;
	switch (n) {
	case SYS_read:
		return rw(a, 0, (void *)b, (size_t)c);
	case SYS_write:
		return rw(a, 1, (void *)b, (size_t)c);
	case SYS_readv:
		return rwv(a, 0, (const struct iovec *)b, c);
	case SYS_writev:
		return rwv(a, 1, (const struct iovec *)b, c);
	case SYS_pread64:
		return prw(a, 0, &(struct iovec){ (void *)b, (size_t)c }, 1, d);
	case SYS_pwrite64:
		return prw(a, 1, &(struct iovec){ (void *)b, (size_t)c }, 1, d);
	case SYS_preadv:
	case SYS_preadv2:
		if (n == SYS_preadv2 && e != 0) return -EOPNOTSUPP;
		return d == -1 && n == SYS_preadv2 ? rwv(a, 0, (const struct iovec *)b, c)
		                                   : prw(a, 0, (const struct iovec *)b, c, d);
	case SYS_pwritev:
	case SYS_pwritev2:
		if (n == SYS_pwritev2 && e != 0) return -EOPNOTSUPP;
		return d == -1 && n == SYS_pwritev2 ? rwv(a, 1, (const struct iovec *)b, c)
		                                    : prw(a, 1, (const struct iovec *)b, c, d);
	case SYS_lseek:
		/* SEEK_DATA 3 and SEEK_HOLE 4 too: the kernel's (OS_Descriptor 2). */
		if (c < SEEK_SET || c > 4) return -EINVAL;
		if ((err = descriptor(D_SEEK, a, b, c, &made)) < 0) return err;
		return made;
	case SYS_close:
		rdonly_set(a, 0);
		return descriptor(D_CLOSE, a, 0, 0, NULL);
	case SYS_dup:
		return duplicate(a, -1, 0, 0);
	case SYS_dup3:
		if (a == b) return -EINVAL;
		if (c & ~O_CLOEXEC) return -EINVAL;
		return duplicate(a, b, 0, c);
	case SYS_flock: {
		/* flock: the kernel's own (OS_Descriptor 5's 7, 20/11/2026), a
		 * lock belonging to the open file as Linux's does, so a second
		 * open of the file is in its way even in the same task, and a
		 * forked child shares it.  Until then this was a record lock,
		 * the task's, and closing any other descriptor on the file let
		 * it go. */
		int op = (int)b & ~LOCK_NB;
		if (op != LOCK_SH && op != LOCK_EX && op != LOCK_UN) return -EINVAL;
		err = descriptor(D_CONTROL, a, 7, b, NULL);
		return err == -EAGAIN ? -EWOULDBLOCK : err;
	}
	case SYS_fcntl:
		return control(a, b, c);
	case SYS_fstat:
		return stat_at(a, "", (struct kstat *)b, AT_EMPTY_PATH);
	case SYS_newfstatat:
		return stat_at(a, (const char *)b, (struct kstat *)c, d);
	case SYS_statx:
		return statx_at(a, (const char *)b, c, (struct statx *)e);
	case SYS_openat:
		return open_at(a, (const char *)b, c, d);
	case SYS_ftruncate:
		/* Not a file (a pipe, a socket): Linux's EINVAL, not ESPIPE. */
		err = descriptor(D_TRUNCATE, a, b, 0, NULL);
		return err == -ESPIPE ? -EINVAL : err;
	case SYS_fallocate: {
		/* Mode 0 only (posix_fallocate): the file made at least off+len
		 * long, as an ftruncate that only grows; the pages are given when
		 * written, as for any file here.  Any other mode is EOPNOTSUPP,
		 * Linux's answer for a filesystem without it, on which callers
		 * (libwayland's cursor buffers, foot) fall back to ftruncate.
		 * ENOSYS made them fail. */
		struct kstat st;
		if (b != 0) return -EOPNOTSUPP;
		if (c < 0 || d <= 0) return -EINVAL;
		if ((err = stat_at(a, "", &st, AT_EMPTY_PATH)) < 0) return err;
		if (!S_ISREG(st.st_mode)) return S_ISFIFO(st.st_mode) ? -ESPIPE : -ENODEV;
		if (c + d <= st.st_size) return 0;
		err = descriptor(D_TRUNCATE, a, c + d, 0, NULL);
		return err == -ESPIPE ? -ENODEV : err;
	}
	case SYS_truncate:
		if ((made = open_at(AT_FDCWD, (const char *)a, O_WRONLY, 0)) < 0) return made;
		err = descriptor(D_TRUNCATE, made, b, 0, NULL);
		(void)descriptor(D_CLOSE, made, 0, 0, NULL);
		return err;
	case SYS_fsync:
	case SYS_fdatasync:
	case SYS_syncfs:
		/* OS_Descriptor 24, Sync: a mapping's pages and the disc's
		 * write-back cache (tapps4's block cache holds writes back for
		 * up to a second).  Until 16/11/2026 this only checked the
		 * descriptor, and fsync synced nothing. */
		/* R1 -1 is sync()'s every disc (OS_Descriptor 24): a
		 * descriptor below 0 is none, EBADF (fsync 5-1 got success). */
		if ((int)a < 0) return -EBADF;
		return descriptor(D_SYNC, a, 0, 0, NULL);
	case SYS_sync:
		/* Every disc's write-back cache (OS_Descriptor 24, R1 -1);
		 * sync() itself has no way to say it failed. */
		(void)descriptor(D_SYNC, -1, 0, 0, NULL);
		return 0;
	case SYS_statfs:
		if (!a) return -EFAULT;
		return space(AT_FDCWD, (const char *)a, (struct statfs *)b);
	case SYS_fstatfs:
		if ((int)a < 0) return -EBADF;
		return space(a, NULL, (struct statfs *)b);
	case SYS_ioctl:
		/* The request is 32 bits, as Linux takes it (unsigned int cmd):
		 * ioctl's own is an int, so one with its top bit set (every _IOR:
		 * TIOCGPTN is 0x80045430) comes here sign-extended, and matched no
		 * case below.  openpty and forkpty, which ask TIOCGPTN through
		 * ioctl, failed with ENOTTY (ptsname asks by the system call and
		 * was right): no terminal in Visual Studio Code, whose node-pty
		 * uses forkpty (09/12/2026). */
		return io_control(a, (unsigned long)(unsigned int)b, (void *)c);
	case SYS_pipe2:
		if (b & ~(O_NONBLOCK | O_CLOEXEC)) return -EINVAL;
		return descriptor(D_PIPE, (long)a, b, 0, NULL);
	case SYS_faccessat:
		return access_at(a, (const char *)b, c, 0);
	case SYS_faccessat2:
		return access_at(a, (const char *)b, c, d);
	case SYS_fchmodat:
	case SYS_fchmodat2:
		/* An empty name is ENOENT from the kernel, as Linux's, unless
		 * AT_EMPTY_PATH asks for the descriptor's own object (R1 0). */
		if (n == SYS_fchmodat2 && (d & AT_EMPTY_PATH) && b && !*(const char *)b) {
			if (a == AT_FDCWD) return -EBADF;
			b = 0;
		}
		if (b) b = (long)__riscos_typed_name(a, (const char *)b, stem, sizeof stem);
		__riscos_regs(r);
		r[0] = P_CHANGEMODE; r[1] = b; r[2] = c & 07777; r[6] = b ? dirfd_of(a) : a;
		r[7] = n == SYS_fchmodat2 ? (d & AT_SYMLINK_NOFOLLOW) : 0;
		return call(OS_Path, r);
	case SYS_fchownat:
		if ((e & AT_EMPTY_PATH) && b && !*(const char *)b) {
			if (a == AT_FDCWD) return -EBADF;
			b = 0;
		}
		if (b) b = (long)__riscos_typed_name(a, (const char *)b, stem, sizeof stem);
		__riscos_regs(r);
		r[0] = P_CHANGEOWNER; r[1] = b; r[2] = (uint32_t)c; r[3] = (uint32_t)d;
		r[6] = b ? dirfd_of(a) : a; r[7] = e & AT_SYMLINK_NOFOLLOW;
		return call(OS_Path, r);
	case SYS_fchmod:
	case SYS_fchown: {
		/* OS_Path 14 and 15 with no name: the object the descriptor R6
		 * is open on. */
		if ((err = kind_of(a, NULL)) < 0) return err;
		if (err == KIND_SOURCE) return -EINVAL;
		__riscos_regs(r);
		r[0] = n == SYS_fchmod ? 14 : 15; r[1] = 0; r[2] = b; r[3] = c; r[6] = a;
		return (err = __riscos_call(OS_Path, r)) < 0 ? err : 0;
	}
	case SYS_utimensat:
		return set_times(a, (const char *)b, (const struct timespec *)c, d);
	case SYS_getxattr:     return xattr(P_GETXATTR, 'p', a, b, c, d, 0);
	case SYS_lgetxattr:    return xattr(P_GETXATTR, 'l', a, b, c, d, 0);
	case SYS_fgetxattr:    return xattr(P_GETXATTR, 'f', a, b, c, d, 0);
	case SYS_setxattr:     return xattr(P_SETXATTR, 'p', a, b, c, d, e);
	case SYS_lsetxattr:    return xattr(P_SETXATTR, 'l', a, b, c, d, e);
	case SYS_fsetxattr:    return xattr(P_SETXATTR, 'f', a, b, c, d, e);
	case SYS_listxattr:    return xattr(P_LISTXATTR, 'p', a, b, c, 0, 0);
	case SYS_llistxattr:   return xattr(P_LISTXATTR, 'l', a, b, c, 0, 0);
	case SYS_flistxattr:   return xattr(P_LISTXATTR, 'f', a, b, c, 0, 0);
	case SYS_removexattr:  return xattr(P_REMOVEXATTR, 'p', a, b, 0, 0, 0);
	case SYS_lremovexattr: return xattr(P_REMOVEXATTR, 'l', a, b, 0, 0, 0);
	case SYS_fremovexattr: return xattr(P_REMOVEXATTR, 'f', a, b, 0, 0, 0);
	case SYS_umask:
		/* The task's, in the kernel (OS_Path 24), so that a program it
		 * starts keeps it, as POSIX's exec does: a shell's umask 027
		 * was lost by everything it ran. */
		__riscos_regs(r);
		r[0] = P_FILEMASK; r[1] = (long)(a & 0777);
		if ((err = call(OS_Path, r)) < 0) return err;
		return r[0];
	case SYS_eventfd2:
		/* Linux takes EFD_SEMAPHORE, EFD_CLOEXEC and EFD_NONBLOCK only,
		 * and refuses any other bit with EINVAL: programs probe for
		 * eventfd by asking with every bit set (Chromium's mojo
		 * EventFDNotifier::KernelSupported PCHECKs for EINVAL, ENOSYS
		 * or EPERM, so one accepted killed it: tchrome, 14/12/2026). */
		if (b & ~(long)(1 | O_CLOEXEC | O_NONBLOCK)) return -EINVAL;
		if ((err = descriptor(D_EVENTCREATE, a, b, 0, &made)) < 0) return err;
		return made;
	case SYS_inotify_init1:
		/* inotify, in the kernel's VFS core (OS_Descriptor 36 to 39):
		 * IN_NONBLOCK and IN_CLOEXEC are O_NONBLOCK and O_CLOEXEC. */
		if (a & ~(long)(O_NONBLOCK | O_CLOEXEC)) return -EINVAL;
		if ((err = descriptor(D_WATCHCREATE, a, 0, 0, &made)) < 0) return err;
		return made;
	case SYS_inotify_add_watch: {
		long r[10];
		__riscos_regs(r);
		r[0] = D_WATCH; r[1] = a; r[2] = b; r[3] = (unsigned)c; r[4] = -1;
		if ((err = call(OS_Descriptor, r)) < 0) return err;
		return r[0];
	}
	case SYS_inotify_rm_watch:
		return descriptor(D_UNWATCH, a, (int)b, 0, NULL);
	case SYS_timerfd_create:
		if (a != CLOCK_REALTIME && a != CLOCK_MONOTONIC && a != CLOCK_BOOTTIME) return -EINVAL;
		if ((err = descriptor(D_TIMERCREATE, a, b, 0, &made)) < 0) return err;
		return made;
	case SYS_timerfd_settime:
		return timerfd_set(a, b, (const struct itimerspec *)c, (struct itimerspec *)d);
	case SYS_timerfd_gettime:
		return timerfd_get(a, (struct itimerspec *)b);
	case SYS_signalfd4:
		if (c != 8) return -EINVAL;
		if (d & ~(long)(SFD_NONBLOCK | SFD_CLOEXEC)) return -EINVAL;
		if (a != -1) {
			/* A new set for a signalfd the caller has (OS_Descriptor 33);
			 * the flags are ignored, as Linux ignores them then. */
			if ((err = kind_of(a, NULL)) < 0) return err;
			if (err != KIND_SIGNALFD) return -EINVAL;
			if ((err = descriptor(D_SIGNALCHANGE, a, *(const long *)b, 0, NULL)) < 0) return err;
			return a;
		}
		if ((err = descriptor(D_SIGNALCREATE, *(const long *)b, d, 0, &made)) < 0) return err;
		return made;
	case SYS_fadvise64:
		return 0;                             /* advice */
	case SYS_splice: case SYS_tee: case SYS_vmsplice:
		/* No descriptor here moves data without a copy: EINVAL, what
		 * Linux gives for a descriptor that cannot be spliced, so that a
		 * program falls back to read and write.  GNU grep drains a pipe
		 * into /dev/null with splice and took ENOSYS as an error. */
		return -EINVAL;
	default:
		return -ENOSYS;
	}
}
