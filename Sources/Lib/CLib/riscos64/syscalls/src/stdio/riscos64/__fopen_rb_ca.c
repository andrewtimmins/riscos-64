#include "stdio_impl.h"
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include "../../riscos/riscos.h"

/* RiscOS-64: with no /etc/hosts or /etc/services, the ones !Internet keeps,
 * InetDBase:Hosts and InetDBase:Services (5.30's !Boot.Resources.!Internet.
 * files, the same formats), as resolv.conf falls back to the Resolver's
 * variables (network/riscos64/resolvconf.c; Doc.Plans.Boot 3.5).  A RISC
 * OS name is opened as its POSIX name by the system call layer
 * (riscos/sys_names.c, __riscos_os_name). */
FILE *__fopen_rb_ca(const char *filename, FILE *f, unsigned char *buf, size_t len)
{
	memset(f, 0, sizeof *f);

	f->fd = sys_open(filename, O_RDONLY|O_CLOEXEC);
	if (f->fd == -ENOENT || f->fd == -ENOTDIR) {
		const char *alt = !strcmp(filename, "/etc/hosts") ? "InetDBase:Hosts"
			: !strcmp(filename, "/etc/services") ? "InetDBase:Services" : 0;
		if (alt) f->fd = sys_open(alt, O_RDONLY|O_CLOEXEC);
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
