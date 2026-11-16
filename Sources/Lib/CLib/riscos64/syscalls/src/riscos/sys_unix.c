/* socketpair(AF_UNIX): a pair of the kernel's descriptors, each reading
 * what the other writes (OS_MessageQueue 6, Kernel c.mqueue), a stream
 * or datagrams.  The Internet module has no AF_UNIX; these are the
 * kernel's, numbered below RISCOS_FD_LIMIT, so read, write, close, poll
 * and fork treat them as any descriptor.  The socket calls a program
 * makes on them are here: send and recv are write and read, getsockopt
 * answers what the kernel says of the pair.  Named AF_UNIX sockets
 * (bind, connect to a path) are not made yet. */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <sys/socket.h>
#include "syscall.h"
#include "riscos.h"

enum { MQ_SOCKETPAIR = 6, MQ_SOCKETINFO = 7 };

static long info(long fd, long out[10])
{
	long e;
	__riscos_regs(out);
	out[0] = MQ_SOCKETINFO; out[1] = fd;
	if ((e = __riscos_call(OS_MessageQueue, out)) < 0) return e == -EBADF ? -EBADF : e;
	return out[0] == 0 ? -ENOTSOCK : out[0];
}

hidden long __riscos_unix_pair(long n, long a, long b, long c, long d, long e, long f)
{
	long r[10], err, type;
	(void)f;

	if (n == SYS_socketpair) {
		int *fds = (int *)d;
		if (a != AF_UNIX) return a == AF_INET ? -EOPNOTSUPP : -EAFNOSUPPORT;
		if (c != 0) return -EPROTONOSUPPORT;
		type = b & 0xf;
		if (type != SOCK_STREAM && type != SOCK_DGRAM && type != SOCK_SEQPACKET)
			return -ESOCKTNOSUPPORT;
		if (b & ~(0xf | SOCK_NONBLOCK | SOCK_CLOEXEC)) return -EINVAL;
		__riscos_regs(r);
		r[0] = MQ_SOCKETPAIR; r[1] = b;
		if ((err = __riscos_call(OS_MessageQueue, r)) < 0) return err;
		fds[0] = (int)r[0];
		fds[1] = (int)r[1];
		return 0;
	}
	if ((type = info(a, r)) < 0) return type;
	switch (n) {
	case SYS_sendto:
		if (e) return -EISCONN;
		/* fall through */
	case SYS_recvfrom: {
		long fl = d;
		if (fl & ~(MSG_NOSIGNAL | MSG_DONTWAIT)) return -EOPNOTSUPP;
		if (n == SYS_recvfrom && e && f) *(socklen_t *)f = 0;   /* no address */
		if (fl & MSG_DONTWAIT) {
			long was = __riscos_sys_file(SYS_fcntl, a, F_GETFL, 0, 0, 0, 0);
			if (was < 0) return was;
			__riscos_sys_file(SYS_fcntl, a, F_SETFL, was | O_NONBLOCK, 0, 0, 0);
			err = __riscos_sys_file(n == SYS_sendto ? SYS_write : SYS_read, a, b, c, 0, 0, 0);
			__riscos_sys_file(SYS_fcntl, a, F_SETFL, was, 0, 0, 0);
			return err;
		}
		return __riscos_sys_file(n == SYS_sendto ? SYS_write : SYS_read, a, b, c, 0, 0, 0);
	}
	case SYS_getsockopt: {
		int *value = (int *)d;
		socklen_t *len = (socklen_t *)e;
		if (b != SOL_SOCKET) return -ENOPROTOOPT;
		if (!value || !len || *len < (socklen_t)sizeof(int)) return -EINVAL;
		switch (c) {
		case SO_TYPE:   *value = (int)type; break;
		case SO_DOMAIN: *value = AF_UNIX; break;
		case SO_SNDBUF: *value = (int)r[1]; break;
		case SO_RCVBUF: *value = (int)r[2]; break;
		case SO_ERROR:  *value = 0; break;
		default: return -ENOPROTOOPT;
		}
		*len = sizeof(int);
		return 0;
	}
	default:
		/* bind, listen, accept, connect, the names, sendmsg, recvmsg,
		 * shutdown and setsockopt on a pair: not made yet. */
		return -EOPNOTSUPP;
	}
}
