/* Sockets, on the Internet module's SWIs (Sources.Networking.Internet,
 * 5.30's interface).  A socket's descriptor is its handle past the
 * kernel's descriptors (riscos.h).
 *
 * Linux's struct sockaddr_in is 4.3BSD's shape, a 16-bit family then the
 * port and address, which the module takes and gives through its
 * original SWIs (c.socket get_sockaddr, put_sockaddr), so addresses pass
 * as they are.  Option levels and names, message flags and ioctls are
 * 4.4BSD's in the module and are given it as such; its errors are
 * 4.4BSD's errno, which __riscos_error turns into Linux's. */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include "syscall.h"
#include "riscos.h"

/* 4.4BSD's, as Networking.Internet h.inet has them. */
#define BSD_SOL_SOCKET    0xFFFF
#define BSD_SO_DEBUG      0x0001
#define BSD_SO_ACCEPTCONN 0x0002
#define BSD_SO_REUSEADDR  0x0004
#define BSD_SO_KEEPALIVE  0x0008
#define BSD_SO_DONTROUTE  0x0010
#define BSD_SO_BROADCAST  0x0020
#define BSD_SO_LINGER     0x0080
#define BSD_SO_OOBINLINE  0x0100
#define BSD_SO_REUSEPORT  0x0200
#define BSD_SO_SNDBUF     0x1001
#define BSD_SO_RCVBUF     0x1002
#define BSD_SO_SNDTIMEO   0x1005
#define BSD_SO_RCVTIMEO   0x1006
#define BSD_SO_ERROR      0x1007
#define BSD_SO_TYPE       0x1008
#define BSD_MSG_OOB       0x1
#define BSD_MSG_PEEK      0x2
#define BSD_MSG_DONTROUTE 0x4
#define BSD_MSG_WAITALL   0x40
#define BSD_MSG_DONTWAIT  0x80
#define BSD_FIONBIO       0x8004667Eul
#define BSD_FIONREAD      0x4004667Ful

#define SOCKETS 96                         /* the module's SOCKTABSIZE */

/* Whether each socket was made non-blocking, for F_GETFL. */
static unsigned char nonblocking[SOCKETS];

/* Whether each is closed by exec (SOCK_CLOEXEC, FD_CLOEXEC).  A socket
 * is the Internet module's, not the kernel's, so the kernel's exec does
 * not see it; this library's exec closes these before it starts the new
 * program (__riscos_socket_exec). */
static unsigned char close_on_exec[SOCKETS];

static long sock(unsigned long swi, long r0, long r1, long r2, long r3, long r4, long r5)
{
	long r[10], e;
	__riscos_regs(r);
	r[0] = r0; r[1] = r1; r[2] = r2; r[3] = r3; r[4] = r4; r[5] = r5;
	if ((e = __riscos_call(swi, r)) < 0) return e;
	return r[0];
}

static long handle(long fd)
{
	long h = RISCOS_SOCKET(fd);
	return h >= 0 && h < SOCKETS ? h : -1;
}

static long bsd_flags(long flags)
{
	long out = 0;
	if (flags & MSG_OOB) out |= BSD_MSG_OOB;
	if (flags & MSG_PEEK) out |= BSD_MSG_PEEK;
	if (flags & MSG_DONTROUTE) out |= BSD_MSG_DONTROUTE;
	if (flags & MSG_WAITALL) out |= BSD_MSG_WAITALL;
	if (flags & MSG_DONTWAIT) out |= BSD_MSG_DONTWAIT;
	/* MSG_NOSIGNAL: the module sends no SIGPIPE.  The rest are refused. */
	if (flags & ~(MSG_OOB | MSG_PEEK | MSG_DONTROUTE | MSG_WAITALL | MSG_DONTWAIT | MSG_NOSIGNAL))
		return -1;
	return out;
}

static long bsd_option(long level, long name, long *bsd_level)
{
	if (level == IPPROTO_TCP) {
		*bsd_level = IPPROTO_TCP;
		return name == TCP_NODELAY ? TCP_NODELAY : -1;
	}
	if (level == IPPROTO_IP) {
		*bsd_level = IPPROTO_IP;
		return name;
	}
	if (level != SOL_SOCKET) return -1;
	*bsd_level = BSD_SOL_SOCKET;
	switch (name) {
	case SO_DEBUG: return BSD_SO_DEBUG;
	case SO_ACCEPTCONN: return BSD_SO_ACCEPTCONN;
	case SO_REUSEADDR: return BSD_SO_REUSEADDR;
	case SO_KEEPALIVE: return BSD_SO_KEEPALIVE;
	case SO_DONTROUTE: return BSD_SO_DONTROUTE;
	case SO_BROADCAST: return BSD_SO_BROADCAST;
	case SO_LINGER: return BSD_SO_LINGER;
	case SO_OOBINLINE: return BSD_SO_OOBINLINE;
	case SO_REUSEPORT: return BSD_SO_REUSEPORT;
	case SO_SNDBUF: return BSD_SO_SNDBUF;
	case SO_RCVBUF: return BSD_SO_RCVBUF;
	case SO_SNDTIMEO: return BSD_SO_SNDTIMEO;   /* struct timeval: two 64-bit words, as the module's */
	case SO_RCVTIMEO: return BSD_SO_RCVTIMEO;
	case SO_ERROR: return BSD_SO_ERROR;
	case SO_TYPE: return BSD_SO_TYPE;
	default: return -1;
	}
}

hidden long __riscos_socket_nonblock(long fd, int on)
{
	long h = handle(fd), e;
	int value = on;

	if (h < 0) return -EBADF;
	if (on < 0) return nonblocking[h];
	if ((e = sock(Socket_Ioctl, h, (long)BSD_FIONBIO, (long)&value, 0, 0, 0)) < 0) return e;
	nonblocking[h] = (unsigned char)(on != 0);
	return 0;
}

hidden long __riscos_socket_read(long fd, void *buffer, size_t length)
{
	long h = handle(fd);
	if (h < 0) return -EBADF;
	return sock(Socket_Read, h, (long)buffer, (long)length, 0, 0, 0);
}

hidden long __riscos_socket_write(long fd, const void *buffer, size_t length)
{
	long h = handle(fd);
	if (h < 0) return -EBADF;
	return sock(Socket_Write, h, (long)buffer, (long)length, 0, 0, 0);
}

hidden long __riscos_socket_close(long fd)
{
	long h = handle(fd), e;
	if (h < 0) return -EBADF;
	if ((e = sock(Socket_Close, h, 0, 0, 0, 0, 0)) < 0) return e;
	nonblocking[h] = 0;
	close_on_exec[h] = 0;
	return 0;
}

hidden long __riscos_socket_cloexec(long fd, int on)
{
	long h = handle(fd);
	if (h < 0) return -EBADF;
	if (on < 0) return close_on_exec[h];
	close_on_exec[h] = (unsigned char)(on != 0);
	return 0;
}

hidden void __riscos_socket_exec(void)
{
	for (long h = 0; h < SOCKETS; h++)
		if (close_on_exec[h]) (void)__riscos_socket_close(h + RISCOS_FD_LIMIT);
}

hidden long __riscos_socket_ioctl(long fd, unsigned long request, void *arg)
{
	long h = handle(fd), e;
	int value;

	if (h < 0) return -EBADF;
	switch (request) {
	case FIONBIO:
		return __riscos_socket_nonblock(fd, *(int *)arg != 0);
	case FIONREAD:
		if ((e = sock(Socket_Ioctl, h, (long)BSD_FIONREAD, (long)&value, 0, 0, 0)) < 0) return e;
		*(int *)arg = value;
		return 0;
	default:
		return -ENOTTY;
	}
}

static long made(long h, long flags)
{
	long fd;
	if (h < 0) return h;
	if (h >= SOCKETS) return -EMFILE;
	fd = h + RISCOS_FD_LIMIT;
	nonblocking[h] = 0;
	close_on_exec[h] = (flags & SOCK_CLOEXEC) != 0;
	if (flags & SOCK_NONBLOCK) {
		long e = __riscos_socket_nonblock(fd, 1);
		if (e < 0) { (void)__riscos_socket_close(fd); return e; }
	}
	return fd;
}

/* sendmsg and recvmsg through one buffer: the module's msghdr is not
 * Linux's, and control messages are not in it. */
static long send_message(long h, const struct msghdr *m, long flags)
{
	size_t total = 0, at = 0;
	char *buffer;
	long e;

	if (m->msg_controllen != 0) return -EOPNOTSUPP;
	for (int i = 0; i < m->msg_iovlen; i++) total += m->msg_iov[i].iov_len;
	if ((buffer = malloc(total ? total : 1)) == NULL) return -ENOMEM;
	for (int i = 0; i < m->msg_iovlen; i++) {
		memcpy(buffer + at, m->msg_iov[i].iov_base, m->msg_iov[i].iov_len);
		at += m->msg_iov[i].iov_len;
	}
	e = m->msg_name ? sock(Socket_Sendto, h, (long)buffer, (long)total, flags, (long)m->msg_name,
	                       m->msg_namelen)
	                : sock(Socket_Send, h, (long)buffer, (long)total, flags, 0, 0);
	free(buffer);
	return e;
}

static long receive_message(long h, struct msghdr *m, long flags)
{
	size_t total = 0, at = 0;
	char *buffer;
	long got;
	int namelen = (int)m->msg_namelen;

	for (int i = 0; i < m->msg_iovlen; i++) total += m->msg_iov[i].iov_len;
	if ((buffer = malloc(total ? total : 1)) == NULL) return -ENOMEM;
	got = m->msg_name ? sock(Socket_Recvfrom, h, (long)buffer, (long)total, flags,
	                         (long)m->msg_name, (long)&namelen)
	                  : sock(Socket_Recv, h, (long)buffer, (long)total, flags, 0, 0);
	if (got >= 0) {
		for (int i = 0; i < m->msg_iovlen && at < (size_t)got; i++) {
			size_t n = m->msg_iov[i].iov_len;
			if (n > (size_t)got - at) n = (size_t)got - at;
			memcpy(m->msg_iov[i].iov_base, buffer + at, n);
			at += n;
		}
		if (m->msg_name) m->msg_namelen = (socklen_t)namelen;
		m->msg_controllen = 0;
		m->msg_flags = 0;
	}
	free(buffer);
	return got;
}

hidden long __riscos_sys_socket(long n, long a, long b, long c, long d, long e, long f)
{
	long h = -1, flags, level, name;

	if (n != SYS_socket && n != SYS_socketpair && !RISCOS_IS_SOCKET(a))
		return __riscos_unix_pair(n, a, b, c, d, e, f);
	if (n != SYS_socket && n != SYS_socketpair && (h = handle(a)) < 0)
		return -EBADF;
	switch (n) {
	case SYS_socket:
		if (a != AF_INET) return -EAFNOSUPPORT;
		if (b & ~(0xf | SOCK_NONBLOCK | SOCK_CLOEXEC)) return -EINVAL;
		return made(sock(Socket_Creat, a, b & 0xf, c, 0, 0, 0), b);
	case SYS_socketpair:
		/* AF_UNIX: the kernel's (sys_unix.c), not the Internet module's. */
		return __riscos_unix_pair(n, a, b, c, d, e, f);
	case SYS_bind:
		return (flags = sock(Socket_Bind, h, b, c, 0, 0, 0)) < 0 ? flags : 0;
	case SYS_listen:
		return (flags = sock(Socket_Listen, h, b, 0, 0, 0, 0)) < 0 ? flags : 0;
	case SYS_accept:
	case SYS_accept4:
		if (n == SYS_accept4 && (d & ~(SOCK_NONBLOCK | SOCK_CLOEXEC))) return -EINVAL;
		return made(sock(Socket_Accept, h, b, c, 0, 0, 0), n == SYS_accept4 ? d : 0);
	case SYS_connect:
		return (flags = sock(Socket_Connect, h, b, c, 0, 0, 0)) < 0 ? flags : 0;
	case SYS_getsockname:
		return (flags = sock(Socket_Getsockname, h, b, c, 0, 0, 0)) < 0 ? flags : 0;
	case SYS_getpeername:
		return (flags = sock(Socket_Getpeername, h, b, c, 0, 0, 0)) < 0 ? flags : 0;
	case SYS_sendto:
		if ((flags = bsd_flags(d)) < 0) return -EOPNOTSUPP;
		return e ? sock(Socket_Sendto, h, b, c, flags, e, f)
		         : sock(Socket_Send, h, b, c, flags, 0, 0);
	case SYS_recvfrom:
		if ((flags = bsd_flags(d)) < 0) return -EOPNOTSUPP;
		return e ? sock(Socket_Recvfrom, h, b, c, flags, e, f)
		         : sock(Socket_Recv, h, b, c, flags, 0, 0);
	case SYS_sendmsg:
		if ((flags = bsd_flags(c)) < 0) return -EOPNOTSUPP;
		return send_message(h, (const struct msghdr *)b, flags);
	case SYS_recvmsg:
		if ((flags = bsd_flags(c)) < 0) return -EOPNOTSUPP;
		return receive_message(h, (struct msghdr *)b, flags);
	case SYS_shutdown:
		return (flags = sock(Socket_Shutdown, h, b, 0, 0, 0, 0)) < 0 ? flags : 0;
	case SYS_setsockopt:
		if ((name = bsd_option(b, c, &level)) < 0) return -ENOPROTOOPT;
		return (flags = sock(Socket_Setsockopt, h, level, name, d, e, 0)) < 0 ? flags : 0;
	case SYS_getsockopt: {
		int length;
		if ((name = bsd_option(b, c, &level)) < 0) return -ENOPROTOOPT;
		length = (int)*(socklen_t *)e;
		if ((flags = sock(Socket_Getsockopt, h, level, name, d, (long)&length, 0)) < 0)
			return flags;
		if (b == SOL_SOCKET && c == SO_ERROR && length >= 4 && *(int *)d != 0) {
			/* The module's pending error is 4.4BSD's errno too. */
			unsigned bsd = (unsigned)*(int *)d;
			*(int *)d = (int)-__riscos_error(&(unsigned){ 0x20E00u + bsd });
		}
		*(socklen_t *)e = (socklen_t)length;
		return 0;
	}
	default:
		/* sendmmsg, recvmmsg. */
		return -ENOSYS;
	}
}
