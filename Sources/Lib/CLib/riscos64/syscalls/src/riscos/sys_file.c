/* Descriptors: reading, writing, seeking, closing, duplicating, opening,
 * describing and the rest of what Linux does with a file descriptor, on
 * OS_Descriptor and OS_Path (Doc.Interface.Programs, "Files and I/O";
 * ReadMe, "The system calls").
 *
 * A descriptor below 64 is the kernel's; one from 64 is a socket of the
 * Internet module's (riscos.h), which sys_socket.c does. */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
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
};

/* OS_Path's reasons used here. */
enum { P_OPENAT = 6, P_STATAT = 7, P_CHANGEMODE = 14, P_CHANGEOWNER = 15, P_SETTIMES = 16,
       P_ACCESS = 18 };

/* The flags OS_Path's Open and OS_Descriptor's makers know (Kernel
 * h.descriptor); they are Linux's AArch64 values. */
#define KNOWN_OPEN_FLAGS (O_ACCMODE | O_CREAT | O_EXCL | O_TRUNC | O_APPEND | O_NONBLOCK | \
                          O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)

/* What the kernel does not tell a program about its own descriptors and
 * Linux does: which are signalfds, whose reads are converted (below),
 * and each timerfd's clock, for TFD_TIMER_ABSTIME. */
enum { KIND_PLAIN = 0, KIND_SIGNALFD, KIND_TIMERFD };
static unsigned char fd_kind[RISCOS_FD_LIMIT];
static unsigned char fd_clock[RISCOS_FD_LIMIT];

static mode_t file_mask = 022;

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
	st->st_blksize = 4096;
	st->st_blocks = (blkcnt_t)((size + 511) / 512);
	st->st_atime_sec = t[0]; st->st_atime_nsec = t[1];
	st->st_mtime_sec = t[2]; st->st_mtime_nsec = t[3];
	st->st_ctime_sec = t[4]; st->st_ctime_nsec = t[5];
}

static long stat_at(long dirfd, const char *name, struct kstat *st, long flags)
{
	unsigned char block[128];
	long r[10], e;

	if ((flags & AT_EMPTY_PATH) && name != NULL && *name == 0) {
		if (RISCOS_IS_SOCKET(dirfd)) {
			memset(st, 0, sizeof *st);
			st->st_mode = S_IFSOCK | 0777;
			st->st_nlink = 1;
			return 0;
		}
		if ((e = descriptor(D_STAT, dirfd, (long)block, 0, NULL)) < 0) return e;
		kstat_of(block, st);
		return 0;
	}
	__riscos_regs(r);
	r[0] = P_STATAT; r[1] = (long)name; r[2] = (long)block;
	r[6] = dirfd_of(dirfd); r[7] = flags & AT_SYMLINK_NOFOLLOW;
	if ((e = call(OS_Path, r)) < 0) return e;
	kstat_of(block, st);
	return 0;
}

static long open_at(long dirfd, const char *name, long flags, long mode)
{
	long r[10], e;

	/* O_EXCL without O_CREAT means nothing, as on Linux. */
	if ((flags & (O_CREAT | O_EXCL)) != (O_CREAT | O_EXCL)) flags &= ~O_EXCL;
	__riscos_regs(r);
	r[0] = P_OPENAT; r[1] = (long)name; r[2] = flags & KNOWN_OPEN_FLAGS;
	r[3] = (flags & O_CREAT) ? (mode & ~file_mask & 07777) : 0;
	r[6] = dirfd_of(dirfd);
	if ((e = call(OS_Path, r)) < 0) return e;
	if (r[0] >= 0 && r[0] < RISCOS_FD_LIMIT) fd_kind[r[0]] = KIND_PLAIN;
	return r[0];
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

static long rw(long fd, int write, void *buffer, size_t length)
{
	long done, e;

	if (RISCOS_IS_SOCKET(fd))
		return write ? __riscos_socket_write(fd, buffer, length)
		             : __riscos_socket_read(fd, buffer, length);
	if ((e = descriptor(write ? D_WRITE : D_READ, fd, (long)buffer, (long)length, &done)) < 0)
		return e;
	if (!write && fd >= 0 && fd < RISCOS_FD_LIMIT && fd_kind[fd] == KIND_SIGNALFD &&
	    done == 128)
		signalfd_info(buffer);
	return done;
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

	if (RISCOS_IS_SOCKET(fd)) return -ESPIPE;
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

static long duplicate(long fd, long to, long flags)
{
	long made, e;

	if (RISCOS_IS_SOCKET(fd) || RISCOS_IS_SOCKET(to)) return -EINVAL;
	if ((e = descriptor(D_DUPLICATE, fd, to, 0, &made)) < 0) return e;
	if (flags & O_CLOEXEC) (void)descriptor(D_CONTROL, made, 1, 1, NULL);
	if (made >= 0 && made < RISCOS_FD_LIMIT && fd >= 0 && fd < RISCOS_FD_LIMIT) {
		fd_kind[made] = fd_kind[fd];
		fd_clock[made] = fd_clock[fd];
	}
	return made;
}

static long control(long fd, long command, long argument)
{
	long answer, e;

	if (RISCOS_IS_SOCKET(fd)) {
		switch (command) {
		case F_GETFD: return __riscos_socket_cloexec(fd, -1) ? FD_CLOEXEC : 0;
		case F_SETFD: return __riscos_socket_cloexec(fd, (argument & FD_CLOEXEC) != 0);
		case F_GETFL: return O_RDWR | (__riscos_socket_nonblock(fd, -1) ? O_NONBLOCK : 0);
		case F_SETFL: return __riscos_socket_nonblock(fd, (argument & O_NONBLOCK) != 0);
		default: return -EINVAL;
		}
	}
	switch (command) {
	case F_GETFD:
		if ((e = descriptor(D_CONTROL, fd, 0, 0, &answer)) < 0) return e;
		return answer ? FD_CLOEXEC : 0;
	case F_SETFD:
		return descriptor(D_CONTROL, fd, 1, (argument & FD_CLOEXEC) ? 1 : 0, NULL);
	case F_GETFL:
		if ((e = descriptor(D_CONTROL, fd, 2, 0, &answer)) < 0) return e;
		return answer & ~(O_CREAT | O_EXCL | O_TRUNC | O_CLOEXEC);
	case F_SETFL:
		/* The kernel keeps how a descriptor was opened and cannot change
		 * it, so asking for a different O_APPEND or O_NONBLOCK fails. */
		if ((e = descriptor(D_CONTROL, fd, 2, 0, &answer)) < 0) return e;
		if ((answer ^ argument) & (O_APPEND | O_NONBLOCK)) return -EINVAL;
		return 0;
	case F_DUPFD:
	case F_DUPFD_CLOEXEC: {
		/* The lowest free at or above argument. */
		long made = duplicate(fd, -1, command == F_DUPFD_CLOEXEC ? O_CLOEXEC : 0);
		long held[RISCOS_FD_LIMIT], n = 0;
		while (made >= 0 && made < argument && n < RISCOS_FD_LIMIT) {
			held[n++] = made;
			made = duplicate(fd, -1, command == F_DUPFD_CLOEXEC ? O_CLOEXEC : 0);
		}
		while (n > 0) (void)descriptor(D_CLOSE, held[--n], 0, 0, NULL);
		return made;
	}
	case F_GETLK:
		return descriptor(D_CONTROL, fd, 3, argument, NULL);
	case F_SETLK:
		return descriptor(D_CONTROL, fd, 4, argument, NULL);
	case F_SETLKW:
		return descriptor(D_CONTROL, fd, 5, argument, NULL);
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
	long r[10], e;

	if (RISCOS_IS_SOCKET(fd)) return __riscos_socket_ioctl(fd, request, arg);
	switch (request) {
	case TCGETS: return terminal(fd, 0, arg);
	case TCSETS: case TCSETSW: case TCSETSF: return terminal(fd, 1, arg);
	case TIOCGWINSZ: return terminal(fd, 2, arg);
	case TIOCSWINSZ: return terminal(fd, 3, arg);
	case TIOCGPGRP:
	case TIOCSPGRP: {
		/* The console's foreground group (OS_Process 10), for the
		 * terminal only. */
		long is;
		if ((e = descriptor(D_ISTERMINAL, fd, 0, 0, &is)) < 0) return e;
		if (!is) return -ENOTTY;
		__riscos_regs(r);
		r[0] = 10;
		r[1] = request == TIOCSPGRP;
		r[2] = request == TIOCSPGRP ? *(int *)arg : 0;
		if ((e = call(OS_Process, r)) < 0) return e;
		if (request == TIOCGPGRP) *(int *)arg = (int)r[0];
		return 0;
	}
	default:
		return -ENOTTY;
	}
}

/* faccessat and faccessat2: OS_Path 18, which checks the mode and owner
 * Stat gives against the caller's real ids, or with AT_EACCESS its
 * effective ones (Kernel h.cred), so musl's fork for AT_EACCESS is not
 * needed: faccessat2 is tried first and answers. */
static long access_at(long dirfd, const char *name, long mode, long flags)
{
	long r[10];

	if (flags & ~(AT_SYMLINK_NOFOLLOW | AT_EACCESS)) return -EINVAL;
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
	long r[10];

	if (name == NULL && (dirfd == AT_FDCWD || RISCOS_IS_SOCKET(dirfd))) return -EBADF;
	__riscos_regs(r);
	r[0] = P_SETTIMES; r[1] = (long)name; r[2] = (long)times;
	r[6] = dirfd_of(dirfd); r[7] = flags & AT_SYMLINK_NOFOLLOW;
	return call(OS_Path, r);
}

static long timerfd_set(long fd, long flags, const struct itimerspec *new, struct itimerspec *old)
{
	long first, interval;

	if (old != NULL) return -ENOSYS;      /* the kernel does not read a timerfd back */
	first = new->it_value.tv_sec * 1000000000 + new->it_value.tv_nsec;
	interval = new->it_interval.tv_sec * 1000000000 + new->it_interval.tv_nsec;
	if ((flags & TFD_TIMER_ABSTIME) && first != 0) {
		long r[10], e, clock = fd >= 0 && fd < RISCOS_FD_LIMIT ? fd_clock[fd] : 0;
		__riscos_regs(r);
		r[0] = 0; r[1] = clock;
		if ((e = call(OS_Clock, r)) < 0) return e;
		first -= r[0];
		if (first <= 0) first = 1;        /* already passed: at once, not disarmed */
	}
	return descriptor(D_TIMERSET, fd, first, interval, NULL);
}

hidden long __riscos_sys_file(long n, long a, long b, long c, long d, long e, long f)
{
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
		if (RISCOS_IS_SOCKET(a)) return -ESPIPE;
		if (c < SEEK_SET || c > SEEK_END) return -EINVAL;
		if ((err = descriptor(D_SEEK, a, b, c, &made)) < 0) return err;
		return made;
	case SYS_close:
		if (RISCOS_IS_SOCKET(a)) return __riscos_socket_close(a);
		if (a >= 0 && a < RISCOS_FD_LIMIT) fd_kind[a] = KIND_PLAIN;
		return descriptor(D_CLOSE, a, 0, 0, NULL);
	case SYS_dup:
		return duplicate(a, -1, 0);
	case SYS_dup3:
		if (a == b) return -EINVAL;
		if (c & ~O_CLOEXEC) return -EINVAL;
		return duplicate(a, b, c);
	case SYS_fcntl:
		return control(a, b, c);
	case SYS_fstat:
		return stat_at(a, "", (struct kstat *)b, AT_EMPTY_PATH);
	case SYS_newfstatat:
		return stat_at(a, (const char *)b, (struct kstat *)c, d);
	case SYS_openat:
		return open_at(a, (const char *)b, c, d);
	case SYS_ftruncate:
		if (RISCOS_IS_SOCKET(a)) return -EINVAL;
		return descriptor(D_TRUNCATE, a, b, 0, NULL);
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
		if (RISCOS_IS_SOCKET(a)) return -EINVAL;
		return descriptor(D_SYNC, a, 0, 0, NULL);
	case SYS_sync:
		/* Every disc's write-back cache (OS_Descriptor 24, R1 -1);
		 * sync() itself has no way to say it failed. */
		(void)descriptor(D_SYNC, -1, 0, 0, NULL);
		return 0;
	case SYS_ioctl:
		return io_control(a, (unsigned long)b, (void *)c);
	case SYS_pipe2:
		if (b & ~(O_NONBLOCK | O_CLOEXEC)) return -EINVAL;
		if ((err = descriptor(D_PIPE, (long)a, b, 0, NULL)) < 0) return err;
		for (int i = 0; i < 2; i++) {
			int fd = ((int *)a)[i];
			if (fd >= 0 && fd < RISCOS_FD_LIMIT) fd_kind[fd] = KIND_PLAIN;
		}
		return 0;
	case SYS_faccessat:
		return access_at(a, (const char *)b, c, 0);
	case SYS_faccessat2:
		return access_at(a, (const char *)b, c, d);
	case SYS_fchmodat:
	case SYS_fchmodat2:
		__riscos_regs(r);
		r[0] = P_CHANGEMODE; r[1] = b; r[2] = c & 07777; r[6] = dirfd_of(a);
		r[7] = n == SYS_fchmodat2 ? (d & AT_SYMLINK_NOFOLLOW) : 0;
		return call(OS_Path, r);
	case SYS_fchownat:
		__riscos_regs(r);
		r[0] = P_CHANGEOWNER; r[1] = b; r[2] = (uint32_t)c; r[3] = (uint32_t)d;
		r[6] = dirfd_of(a); r[7] = e & AT_SYMLINK_NOFOLLOW;
		return call(OS_Path, r);
	case SYS_fchmod:
	case SYS_fchown: {
		/* OS_Path 14 and 15 with no name: the object the descriptor R6
		 * is open on. */
		if (RISCOS_IS_SOCKET(a)) return -EINVAL;
		__riscos_regs(r);
		r[0] = n == SYS_fchmod ? 14 : 15; r[1] = 0; r[2] = b; r[3] = c; r[6] = a;
		return (err = __riscos_call(OS_Path, r)) < 0 ? err : 0;
	}
	case SYS_utimensat:
		return set_times(a, (const char *)b, (const struct timespec *)c, d);
	case SYS_umask: {
		mode_t was = file_mask;
		file_mask = (mode_t)a & 0777;
		return was;
	}
	case SYS_eventfd2:
		if ((err = descriptor(D_EVENTCREATE, a, b, 0, &made)) < 0) return err;
		if (made >= 0 && made < RISCOS_FD_LIMIT) fd_kind[made] = KIND_PLAIN;
		return made;
	case SYS_timerfd_create:
		if (a != CLOCK_REALTIME && a != CLOCK_MONOTONIC && a != CLOCK_BOOTTIME) return -EINVAL;
		if ((err = descriptor(D_TIMERCREATE, a, b, 0, &made)) < 0) return err;
		if (made >= 0 && made < RISCOS_FD_LIMIT) {
			fd_kind[made] = KIND_TIMERFD;
			fd_clock[made] = (unsigned char)a;
		}
		return made;
	case SYS_timerfd_settime:
		return timerfd_set(a, b, (const struct itimerspec *)c, (struct itimerspec *)d);
	case SYS_timerfd_gettime:
		return -ENOSYS;
	case SYS_signalfd4:
		if (a != -1) return -ENOSYS;          /* changing one's set: not in the kernel */
		if (c != 8) return -EINVAL;
		if ((err = descriptor(D_SIGNALCREATE, *(const long *)b, d, 0, &made)) < 0) return err;
		if (made >= 0 && made < RISCOS_FD_LIMIT) fd_kind[made] = KIND_SIGNALFD;
		return made;
	case SYS_fadvise64:
		return 0;                             /* advice */
	default:
		return -ENOSYS;
	}
}
