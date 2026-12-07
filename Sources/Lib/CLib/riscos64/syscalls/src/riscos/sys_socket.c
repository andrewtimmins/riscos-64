/* Sockets, on the Internet module's SWIs (Sources.Networking.Internet,
 * 5.30's interface).  A socket is a descriptor like any other: the
 * module's handle attached to the task's table as the lowest free
 * descriptor (OS_Descriptor 25; Kernel h.descriptor; Doc/Plans/
 * Descriptors), so dup, fork, close-on-exec, poll and select are the
 * kernel's, and close is the kernel's only: the module closes the handle
 * when the last descriptor on it goes.  A call on a socket asks the
 * kernel which handle the descriptor is (OS_Descriptor 26).
 *
 * Linux's struct sockaddr_in is 4.3BSD's shape, a 16-bit family then the
 * port and address, which the module takes and gives through its
 * original SWIs (c.socket get_sockaddr, put_sockaddr), so addresses pass
 * as they are; sockaddr_in6 likewise (Linux's 28 bytes, family 10).
 * Option levels and names, message flags and ioctls are
 * 4.4BSD's in the module and are given it as such; its errors are
 * 4.4BSD's errno, which __riscos_error turns into Linux's. */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <time.h>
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

enum { D_CONTROL = 5, D_ATTACH = 25, D_HANDLE = 26 };

static long sock(unsigned long swi, long r0, long r1, long r2, long r3, long r4, long r5)
{
	long r[10], e;
	__riscos_regs(r);
	r[0] = r0; r[1] = r1; r[2] = r2; r[3] = r3; r[4] = r4; r[5] = r5;
	if ((e = __riscos_call(swi, r)) < 0) return e;
	return r[0];
}

hidden long __riscos_socket_handle(long fd, long *source)
{
	long r[10], e;
	__riscos_regs(r);
	r[0] = D_HANDLE; r[1] = fd;
	if ((e = __riscos_call(OS_Descriptor, r)) < 0) return e;
	if (source) *source = r[0];
	return r[1];
}

/* The socket's handle, or -ENOTSOCK if fd is a descriptor of another
 * kind, or of another module's. */
static long handle(long fd)
{
	long source = 0, h = __riscos_socket_handle(fd, &source);
	if (h >= 0 && source != RISCOS_SOCKET_SOURCE) return -ENOTSOCK;
	return h;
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
		/* Linux's numbers are not 4.4BSD's (netinet/in.h of each). */
		*bsd_level = IPPROTO_IP;
		switch (name) {
		case IP_OPTIONS: return 1;
		case IP_HDRINCL: return 2;
		case IP_TOS: return 3;
		case IP_TTL: return 4;
		case IP_MULTICAST_IF: return 9;
		case IP_MULTICAST_TTL: return 10;
		case IP_MULTICAST_LOOP: return 11;
		case IP_ADD_MEMBERSHIP: return 12;
		case IP_DROP_MEMBERSHIP: return 13;
		default: return -1;
		}
	}
	if (level == IPPROTO_IPV6) {
		/* Linux's numbers (netinet/in.h) to 4.4BSD/KAME's, which the
		 * module has (Doc.Plans.IPv6). */
		*bsd_level = IPPROTO_IPV6;
		switch (name) {
		case IPV6_UNICAST_HOPS: return 4;
		case IPV6_MULTICAST_IF: return 9;
		case IPV6_MULTICAST_HOPS: return 10;
		case IPV6_MULTICAST_LOOP: return 11;
		case IPV6_ADD_MEMBERSHIP: return 12;    /* = IPV6_JOIN_GROUP */
		case IPV6_DROP_MEMBERSHIP: return 13;   /* = IPV6_LEAVE_GROUP */
		case IPV6_V6ONLY: return 27;
		case IPV6_TCLASS: return 61;
		default: return -1;
		}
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

/* Blocking or not: the socket's own (FIONBIO, which the module's calls
 * heed) and the open file's O_NONBLOCK (OS_Descriptor 5's 6, F_GETFL),
 * both shared by every descriptor on it, as Linux's open file
 * description is. */
static long set_nonblock(long fd, long h, int on)
{
	long r[10], e;
	int value = on;

	if ((e = sock(Socket_Ioctl, h, (long)BSD_FIONBIO, (long)&value, 0, 0, 0)) < 0) return e;
	__riscos_regs(r);
	r[0] = D_CONTROL; r[1] = fd; r[2] = 2;
	if ((e = __riscos_call(OS_Descriptor, r)) < 0) return e;
	r[3] = on ? (r[0] | O_NONBLOCK) : (r[0] & ~(long)O_NONBLOCK);
	r[0] = D_CONTROL; r[1] = fd; r[2] = 6;
	return __riscos_call(OS_Descriptor, r);
}

hidden long __riscos_socket_rw(long source, long h, int write, void *buffer, size_t length)
{
	if (source != RISCOS_SOCKET_SOURCE) return -EOPNOTSUPP;
	return sock(write ? Socket_Write : Socket_Read, h, (long)buffer, (long)length, 0, 0, 0);
}

hidden long __riscos_socket_ioctl(long fd, long h, unsigned long request, void *arg)
{
	long e;
	int value;

	switch (request) {
	case FIONBIO:
		return set_nonblock(fd, h, *(int *)arg != 0);
	case FIONREAD:
		if ((e = sock(Socket_Ioctl, h, (long)BSD_FIONREAD, (long)&value, 0, 0, 0)) < 0) return e;
		*(int *)arg = value;
		return 0;
	default:
		return -ENOTTY;
	}
}

hidden long __riscos_socket_setfl(long fd, long h, long flags)
{
	return set_nonblock(fd, h, (flags & O_NONBLOCK) != 0);
}

/* A handle the module just made, attached as the lowest free descriptor;
 * if there is none, the handle is closed and the call is EMFILE, as
 * Linux's socket and accept are. */
static long made(long h, long flags)
{
	long r[10], e;
	int value = 1;

	if (h < 0) return h;
	if ((flags & SOCK_NONBLOCK) &&
	    (e = sock(Socket_Ioctl, h, (long)BSD_FIONBIO, (long)&value, 0, 0, 0)) < 0) {
		(void)sock(Socket_Close, h, 0, 0, 0, 0, 0);
		return e;
	}
	__riscos_regs(r);
	r[0] = D_ATTACH; r[1] = RISCOS_SOCKET_SOURCE; r[2] = h;
	r[3] = (flags & SOCK_NONBLOCK ? O_NONBLOCK : 0) | (flags & SOCK_CLOEXEC ? O_CLOEXEC : 0);
	if ((e = __riscos_call(OS_Descriptor, r)) < 0) {
		(void)sock(Socket_Close, h, 0, 0, 0, 0, 0);
		return e;
	}
	return r[0];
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

/* recvmmsg and sendmmsg: recvmsg and sendmsg for each message in turn,
 * as Linux does them; the count done if any were, else the first error.
 * MSG_WAITFORONE waits for the first message only.  recvmmsg's time
 * limit is checked between messages, as Linux's is. */
static long many_messages(long n, long fd, struct mmsghdr *vec, unsigned vlen, long flags,
                          const struct timespec *limit)
{
	long done = 0, got, start = 0;
	struct timespec now;

	if (vlen > 1024) vlen = 1024;                  /* UIO_MAXIOV */
	if (limit) {
		if (limit->tv_sec < 0 || limit->tv_nsec < 0 || limit->tv_nsec >= 1000000000L) return -EINVAL;
		__riscos_sys_time(SYS_clock_gettime, CLOCK_MONOTONIC, (long)&now, 0, 0, 0, 0);
		start = now.tv_sec * 1000000000L + now.tv_nsec;
	}
	for (unsigned i = 0; i < vlen; i++) {
		long these = flags & ~MSG_WAITFORONE;
		if ((flags & MSG_WAITFORONE) && i > 0) these |= MSG_DONTWAIT;
		got = __riscos_sys_socket(n == SYS_recvmmsg ? SYS_recvmsg : SYS_sendmsg, fd,
		                          (long)&vec[i].msg_hdr, these, 0, 0, 0);
		if (got < 0) return done ? done : got;
		vec[i].msg_len = (unsigned)got;
		done++;
		if (limit && n == SYS_recvmmsg) {
			__riscos_sys_time(SYS_clock_gettime, CLOCK_MONOTONIC, (long)&now, 0, 0, 0, 0);
			if (now.tv_sec * 1000000000L + now.tv_nsec - start >=
			    limit->tv_sec * 1000000000L + limit->tv_nsec)
				break;
		}
	}
	return done;
}

hidden long __riscos_sys_socket(long n, long a, long b, long c, long d, long e, long f)
{
	long h = -1, flags, level, name;

	if (n == SYS_recvmmsg || n == SYS_sendmmsg)
		return many_messages(n, a, (struct mmsghdr *)b, (unsigned)c, d,
		                     n == SYS_recvmmsg ? (const struct timespec *)e : NULL);
	if (n != SYS_socket && n != SYS_socketpair && (h = handle(a)) < 0)
		return h == -ENOTSOCK ? __riscos_unix_pair(n, a, b, c, d, e, f) : h;
	switch (n) {
	case SYS_socket:
		if (a == AF_UNIX) return __riscos_unix_socket(b, c);   /* the kernel's (sys_unix.c) */
		/* AF_INET6: Linux's 10, which the module takes as it is. */
		if (a != AF_INET && a != AF_INET6) return -EAFNOSUPPORT;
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
