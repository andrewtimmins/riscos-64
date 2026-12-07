/* Data moved from one descriptor to another by the system: sendfile and
 * copy_file_range (Doc.Plans.WSLStyle, W1).  No descriptor here moves
 * data without a copy, so both are a read and a write through a buffer,
 * as Linux's own fallbacks are (a splice through a pipe); what the
 * caller sees is the same: how many bytes went, the offsets as Linux
 * moves them, and a short count when either end has no more. */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include "syscall.h"
#include "kstat.h"
#include "riscos.h"

#define CHUNK 65536

/* One read: at *offset if offset is given (pread, the descriptor's own
 * position untouched), else from where the descriptor is. */
static long take(long fd, void *buffer, size_t length, long *offset)
{
	if (offset) return __riscos_sys_file(SYS_pread64, fd, (long)buffer, (long)length, *offset, 0, 0);
	return __riscos_sys_file(SYS_read, fd, (long)buffer, (long)length, 0, 0, 0);
}

static long give(long fd, const void *buffer, size_t length, long *offset)
{
	if (offset) return __riscos_sys_file(SYS_pwrite64, fd, (long)buffer, (long)length, *offset, 0, 0);
	return __riscos_sys_file(SYS_write, fd, (long)buffer, (long)length, 0, 0, 0);
}

/* Up to count bytes from in to out, with the offsets as given (NULL: the
 * descriptor's own position).  What was read and not written is put back
 * on in's side (its offset, or its position by a seek), so a short write
 * loses nothing, as Linux's sendfile leaves the position after the bytes
 * that went. */
static long move(long in, long *in_off, long out, long *out_off, size_t count)
{
	char local[1024], *b = local, *mapped = NULL;
	size_t size = sizeof local, done = 0;
	long result;

	/* A buffer of its own for anything bigger, never TLS (a static Linux
	 * program's TLS is its own, libc.so has none) and never much stack
	 * (the helper answers on the caller's stack, a goroutine's perhaps). */
	if (count > sizeof local) {
		long m = __riscos_sys_memory(SYS_mmap, 0, CHUNK, 3, 0x22, -1, 0);
		if (m > 0) { mapped = b = (char *)m; size = CHUNK; }
	}
	while (done < count) {
		size_t want = count - done < size ? count - done : size;
		long got = take(in, b, want, in_off), put = 0;
		if (got < 0) { result = done ? (long)done : got; goto end; }
		if (got == 0) break;
		while (put < got) {
			long w = give(out, b + put, (size_t)(got - put), out_off);
			if (w < 0) {
				/* Give back what was read and not written. */
				if (in_off) *in_off += put;
				else (void)__riscos_sys_file(SYS_lseek, in, -(got - put), SEEK_CUR, 0, 0, 0);
				done += (size_t)put;
				result = done ? (long)done : w;
				goto end;
			}
			put += w;
			if (out_off) *out_off += w;
		}
		if (in_off) *in_off += got;
		done += (size_t)got;
		if ((size_t)got < want) break;
	}
	result = (long)done;
end:
	if (mapped) (void)__riscos_sys_memory(SYS_munmap, (long)mapped, CHUNK, 0, 0, 0, 0);
	return result;
}

static int is_regular(long fd)
{
	struct kstat st;
	return __riscos_sys_file(SYS_fstat, fd, (long)&st, 0, 0, 0, 0) == 0 && S_ISREG(st.st_mode);
}

static int access_mode(long fd)
{
	long fl = __riscos_sys_file(SYS_fcntl, fd, F_GETFL, 0, 0, 0, 0);
	return fl < 0 ? -1 : (int)(fl & (O_ACCMODE | O_APPEND));
}

/* sendfile(out, in, offset, count): in must be something that can be read
 * at a position (a file; Linux 5.12 on takes any), out anything. */
static long send_file(long out, long in, long *offset, size_t count)
{
	long mode_in = access_mode(in), mode_out = access_mode(out), pos;

	if (mode_in < 0 || mode_out < 0) return -EBADF;
	if ((mode_in & O_ACCMODE) == O_WRONLY || (mode_out & O_ACCMODE) == O_RDONLY) return -EBADF;
	if (mode_out & O_APPEND) return -EINVAL;
	if (offset) {
		if (*offset < 0) return -EINVAL;
		pos = *offset;
		count = move(in, &pos, out, NULL, count);
		if ((long)count >= 0) *offset = pos;
		return (long)count;
	}
	return move(in, NULL, out, NULL, count);
}

/* copy_file_range: both ends files, flags 0; the same file only if the
 * ranges do not overlap. */
static long copy_range(long in, long *in_off, long out, long *out_off, size_t count, long flags)
{
	long mode_in = access_mode(in), mode_out = access_mode(out), pi, po, got;
	struct kstat a, b;

	if (flags != 0) return -EINVAL;
	if (mode_in < 0 || mode_out < 0) return -EBADF;
	if ((mode_in & O_ACCMODE) == O_WRONLY || (mode_out & O_ACCMODE) == O_RDONLY) return -EBADF;
	if (mode_out & O_APPEND) return -EBADF;
	if (__riscos_sys_file(SYS_fstat, in, (long)&a, 0, 0, 0, 0) < 0 ||
	    __riscos_sys_file(SYS_fstat, out, (long)&b, 0, 0, 0, 0) < 0)
		return -EBADF;
	if (S_ISDIR(a.st_mode) || S_ISDIR(b.st_mode)) return -EISDIR;
	if (!S_ISREG(a.st_mode) || !S_ISREG(b.st_mode)) return -EINVAL;
	if ((in_off && *in_off < 0) || (out_off && *out_off < 0)) return -EINVAL;
	pi = in_off ? *in_off : __riscos_sys_file(SYS_lseek, in, 0, SEEK_CUR, 0, 0, 0);
	po = out_off ? *out_off : __riscos_sys_file(SYS_lseek, out, 0, SEEK_CUR, 0, 0, 0);
	if (pi < 0 || po < 0) return pi < 0 ? pi : po;
	if (a.st_ino == b.st_ino && a.st_dev == b.st_dev && pi < po + (long)count && po < pi + (long)count)
		return -EINVAL;
	if (pi >= a.st_size) return 0;
	got = move(in, &pi, out, &po, count);
	if (got < 0) return got;
	if (in_off) *in_off = pi;
	else (void)__riscos_sys_file(SYS_lseek, in, pi, SEEK_SET, 0, 0, 0);
	if (out_off) *out_off = po;
	else (void)__riscos_sys_file(SYS_lseek, out, po, SEEK_SET, 0, 0, 0);
	return got;
}

hidden long __riscos_sys_copy(long n, long a, long b, long c, long d, long e, long f)
{
	(void)f;
	switch (n) {
	case SYS_sendfile:
		if (!is_regular(b) && c) return -ESPIPE;
		return send_file(a, b, (long *)c, (size_t)d);
	case SYS_copy_file_range:
		return copy_range(a, (long *)b, c, (long *)d, (size_t)e, f);
	default:
		return -ENOSYS;
	}
}
