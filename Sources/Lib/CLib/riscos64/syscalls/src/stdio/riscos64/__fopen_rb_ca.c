#include "stdio_impl.h"
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include "../../riscos/riscos.h"

/* RiscOS-64: with no /etc/hosts or /etc/services, the ones !Internet keeps,
 * InetDBase:Hosts and InetDBase:Services (5.30's !Boot.Resources.!Internet.
 * files, the same formats), as resolv.conf falls back to the Resolver's
 * variables (network/riscos64/resolvconf.c; Doc.Plans.Boot 3.5).  The RISC
 * OS name is made canonical (OS_FSControl 37) and given as its POSIX name,
 * "FS::Disc.$.a.b/c" as /FS/Disc/a/b.c and "FS:$.a" as /FS/a. */
static int riscos_posix(const char *riscos, char *out, size_t size)
{
	char canon[512], *p, *q;
	size_t n = 0;
	long r[10];

	__riscos_regs(r);
	r[0] = 37; r[1] = (long)riscos; r[2] = (long)canon; r[5] = sizeof canon;
	if (__riscos_call(OS_FSControl, r) != 0) return -1;
	if (!(p = strchr(canon, ':'))) return -1;
	if (size < 2) return -1;
	out[n++] = '/';
	for (q = canon; q < p && n + 1 < size; q++) out[n++] = *q;   /* FS */
	p++;
	if (*p == ':') {                                              /* ::Disc */
		p++;
		if (n + 1 < size) out[n++] = '/';
		while (*p && *p != '.' && n + 1 < size) out[n++] = *p++;
	}
	if (*p == '.') p++;
	if (*p == '$') p++;
	for (; *p && n + 1 < size; p++)
		out[n++] = *p == '.' ? '/' : *p == '/' ? '.' : *p == '\xF7' ? ':' : *p;
	out[n] = 0;
	return n + 1 < size ? 0 : -1;
}

FILE *__fopen_rb_ca(const char *filename, FILE *f, unsigned char *buf, size_t len)
{
	memset(f, 0, sizeof *f);

	f->fd = sys_open(filename, O_RDONLY|O_CLOEXEC);
	if (f->fd == -ENOENT || f->fd == -ENOTDIR) {
		const char *alt = !strcmp(filename, "/etc/hosts") ? "InetDBase:Hosts"
			: !strcmp(filename, "/etc/services") ? "InetDBase:Services" : 0;
		char posix[512];
		if (alt && riscos_posix(alt, posix, sizeof posix) == 0)
			f->fd = sys_open(posix, O_RDONLY|O_CLOEXEC);
	}
	if (f->fd < 0) return 0;
	__syscall(SYS_fcntl, f->fd, F_SETFD, FD_CLOEXEC);

	f->flags = F_NOWR | F_PERM;
	f->buf = buf + UNGET;
	f->buf_size = len - UNGET;
	f->read = __stdio_read;
	f->seek = __stdio_seek;
	f->close = __stdio_close;
	f->lock = -1;

	return f;
}
