/* RiscOS-64: musl 1.2.6's strerror_r, defined as __xpg_strerror_r with
 * strerror_r a weak alias of it.  libc.so's strerror_r is glibc's GNU one
 * (ldso/riscos64/glibc_string.c, which returns the message), for
 * glibc-built programs; our headers bind strerror_r to __xpg_strerror_r
 * (include/string.h), so native programs keep POSIX's
 * (Doc.Plans.LinuxBinaries 2.4). */
#include <string.h>
#include <errno.h>

int __xpg_strerror_r(int err, char *buf, size_t buflen)
{
	char *msg = strerror(err);
	size_t l = strlen(msg);
	if (l >= buflen) {
		if (buflen) {
			memcpy(buf, msg, buflen-1);
			buf[buflen-1] = 0;
		}
		return ERANGE;
	}
	memcpy(buf, msg, l+1);
	return 0;
}

/* strerror_r by its symbol, not its declaration, which our string.h binds
 * to __xpg_strerror_r. */
__asm__(".weak strerror_r\n.type strerror_r, %function\n.set strerror_r, __xpg_strerror_r");
