/* AF_UNIX sockets: the kernel's (OS_MessageQueue 6 to 17, Kernel
 * c.mqueue), not the Internet module's.  socketpair is a pair of the
 * kernel's descriptors, each reading what the other writes; socket()
 * makes one to bind to a name (a path, which becomes a socket node on a
 * disc that holds them, RAMFS and ADFS G, or Linux's abstract names that
 * start with a zero byte), listen and accept on, connect to a name, or
 * send datagrams to and from.  They are the kernel's own descriptors, so
 * read, write, close, poll and fork treat them as any descriptor.  The
 * socket calls a program makes on them are here; sendmsg and recvmsg pass
 * descriptors (SCM_RIGHTS), and SO_PEERCRED is the peer's.  Not here:
 * SCM_CREDENTIALS, MSG_PEEK, MSG_WAITALL and MSG_OOB (EOPNOTSUPP). */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include "syscall.h"
#include "riscos.h"

enum { MQ_SOCKETPAIR = 6, MQ_SOCKETINFO = 7, MQ_SOCKET = 8, MQ_BIND = 9, MQ_LISTEN = 10,
       MQ_ACCEPT = 11, MQ_CONNECT = 12, MQ_NAME = 13, MQ_SENDMSG = 14, MQ_RECVMSG = 15,
       MQ_SHUTDOWN = 16, MQ_PEERCRED = 17 };

#define FDS_MOST 253                   /* SCM_MAX_FD */

static long mq(long r[10])
{
	return __riscos_call(OS_MessageQueue, r);
}

static long info(long fd, long out[10])
{
	long e;
	__riscos_regs(out);
	out[0] = MQ_SOCKETINFO; out[1] = fd;
	if ((e = mq(out)) < 0) return e == -EBADF ? -EBADF : e;
	return out[0] == 0 ? -ENOTSOCK : out[0];
}

hidden long __riscos_unix_socket(long type, long protocol)
{
	long r[10], e;
	if (protocol != 0) return -EPROTONOSUPPORT;
	if ((type & 0xf) != SOCK_STREAM && (type & 0xf) != SOCK_DGRAM &&
	    (type & 0xf) != SOCK_SEQPACKET)
		return -ESOCKTNOSUPPORT;
	if (type & ~(0xf | SOCK_NONBLOCK | SOCK_CLOEXEC)) return -EINVAL;
	__riscos_regs(r);
	r[0] = MQ_SOCKET; r[1] = type;
	if ((e = mq(r)) < 0) return e;
	return r[0];
}

/* FIONREAD (SIOCINQ): SocketInfo's R4, a stream's unread bytes or the next
 * datagram's length (Kernel c.mqueue, un_readable).  Firefox's Wayland
 * proxy asks it of the socket to its client before every read. */
hidden long __riscos_unix_fionread(long fd, int *arg)
{
	long r[10], e;
	if ((e = info(fd, r)) < 0) return e == -EBADF ? -EBADF : -ENOTTY;
	*arg = r[4] > 0x7fffffff ? 0x7fffffff : (int)r[4];
	return 0;
}

/* sendmsg: the bytes gathered into one block (one datagram, as Linux
 * sends it), the descriptors from SCM_RIGHTS. */
static long send_message(long fd, const struct msghdr *m, long flags)
{
	char small[512], *buffer = small;
	size_t total = 0, at = 0;
	int fds[FDS_MOST], nfds = 0;
	long r[10], e;

	if (flags & ~(MSG_NOSIGNAL | MSG_DONTWAIT | MSG_EOR)) return -EOPNOTSUPP;
	for (struct cmsghdr *c = CMSG_FIRSTHDR(m); c; c = CMSG_NXTHDR((struct msghdr *)m, c)) {
		if (c->cmsg_level != SOL_SOCKET) return -EINVAL;
		if (c->cmsg_type == SCM_RIGHTS) {
			int n = (int)((c->cmsg_len - CMSG_LEN(0)) / sizeof(int));
			if (nfds + n > FDS_MOST) return -EINVAL;
			memcpy(fds + nfds, CMSG_DATA(c), (size_t)n * sizeof(int));
			nfds += n;
		} else if (c->cmsg_type != SCM_CREDENTIALS)
			return -EINVAL;
	}
	for (size_t i = 0; i < (size_t)m->msg_iovlen; i++) total += m->msg_iov[i].iov_len;
	if (total > sizeof small && (buffer = malloc(total)) == NULL) return -ENOMEM;
	for (size_t i = 0; i < (size_t)m->msg_iovlen; i++) {
		memcpy(buffer + at, m->msg_iov[i].iov_base, m->msg_iov[i].iov_len);
		at += m->msg_iov[i].iov_len;
	}
	__riscos_regs(r);
	r[0] = MQ_SENDMSG; r[1] = fd; r[2] = (long)buffer; r[3] = (long)total;
	r[4] = ((flags & MSG_DONTWAIT) ? 1 : 0) | ((flags & MSG_NOSIGNAL) ? 2 : 0);
	r[5] = (long)m->msg_name; r[6] = m->msg_name ? (long)m->msg_namelen : 0;
	r[7] = nfds ? (long)fds : 0; r[8] = nfds;
	e = mq(r);
	if (buffer != small) free(buffer);
	return e < 0 ? e : r[0];
}

/* recvmsg: into one block, scattered after; descriptors into an
 * SCM_RIGHTS message if there is room for one. */
static long receive_message(long fd, struct msghdr *m, long flags)
{
	char small[512], *buffer = small;
	size_t total = 0, at = 0;
	int fds[FDS_MOST];
	long r[10], e, got, room = 0;

	if (flags & ~(MSG_DONTWAIT | MSG_CMSG_CLOEXEC | MSG_NOSIGNAL)) return -EOPNOTSUPP;
	for (size_t i = 0; i < (size_t)m->msg_iovlen; i++) total += m->msg_iov[i].iov_len;
	if (total > sizeof small && (buffer = malloc(total)) == NULL) return -ENOMEM;
	if (m->msg_control && m->msg_controllen >= CMSG_LEN(sizeof(int)))
		room = (long)((m->msg_controllen - CMSG_LEN(0)) / sizeof(int));
	if (room > FDS_MOST) room = FDS_MOST;
	__riscos_regs(r);
	r[0] = MQ_RECVMSG; r[1] = fd; r[2] = (long)buffer; r[3] = (long)total;
	r[4] = ((flags & MSG_DONTWAIT) ? 1 : 0) | ((flags & MSG_CMSG_CLOEXEC) ? 4 : 0);
	r[5] = (long)m->msg_name; r[6] = m->msg_name ? (long)m->msg_namelen : 0;
	r[7] = room ? (long)fds : 0; r[8] = room;
	if ((e = mq(r)) < 0) {
		if (buffer != small) free(buffer);
		return e;
	}
	got = r[0];
	for (size_t i = 0; i < (size_t)m->msg_iovlen && at < (size_t)got; i++) {
		size_t n = m->msg_iov[i].iov_len;
		if (n > (size_t)got - at) n = (size_t)got - at;
		memcpy(m->msg_iov[i].iov_base, buffer + at, n);
		at += n;
	}
	if (buffer != small) free(buffer);
	if (m->msg_name) m->msg_namelen = (socklen_t)r[6];
	m->msg_flags = ((r[9] & 1) ? MSG_TRUNC : 0) | ((r[9] & 2) ? MSG_CTRUNC : 0);
	if (r[8] > 0) {
		struct cmsghdr *c = CMSG_FIRSTHDR(m);
		c->cmsg_level = SOL_SOCKET;
		c->cmsg_type = SCM_RIGHTS;
		c->cmsg_len = CMSG_LEN((size_t)r[8] * sizeof(int));
		memcpy(CMSG_DATA(c), fds, (size_t)r[8] * sizeof(int));
		m->msg_controllen = CMSG_SPACE((size_t)r[8] * sizeof(int));
	} else
		m->msg_controllen = 0;
	return got;
}

hidden long __riscos_unix_pair(long n, long a, long b, long c, long d, long e, long f)
{
	long r[10], err, type;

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
		if ((err = mq(r)) < 0) return err;
		fds[0] = (int)r[0];
		fds[1] = (int)r[1];
		return 0;
	}
	if ((type = info(a, r)) < 0) return type;
	switch (n) {
	case SYS_bind:
	case SYS_connect:
		__riscos_regs(r);
		r[0] = n == SYS_bind ? MQ_BIND : MQ_CONNECT; r[1] = a; r[2] = b; r[3] = c;
		return (err = mq(r)) < 0 ? err : 0;
	case SYS_listen:
		__riscos_regs(r);
		r[0] = MQ_LISTEN; r[1] = a; r[2] = b;
		return (err = mq(r)) < 0 ? err : 0;
	case SYS_accept:
	case SYS_accept4:
		if (n == SYS_accept4 && (d & ~(SOCK_NONBLOCK | SOCK_CLOEXEC))) return -EINVAL;
		__riscos_regs(r);
		r[0] = MQ_ACCEPT; r[1] = a; r[2] = n == SYS_accept4 ? d : 0;
		r[3] = b; r[4] = b && c ? (long)*(socklen_t *)c : 0;
		if ((err = mq(r)) < 0) return err;
		if (b && c) *(socklen_t *)c = (socklen_t)r[4];
		return r[0];
	case SYS_getsockname:
	case SYS_getpeername:
		__riscos_regs(r);
		r[0] = MQ_NAME; r[1] = a; r[2] = n == SYS_getpeername;
		r[3] = b; r[4] = c ? (long)*(socklen_t *)c : 0;
		if ((err = mq(r)) < 0) return err;
		if (c) *(socklen_t *)c = (socklen_t)r[4];
		return 0;
	case SYS_sendto: {
		struct iovec iov = { (void *)b, (size_t)c };
		struct msghdr m = { .msg_name = (void *)e, .msg_namelen = (socklen_t)f,
		                    .msg_iov = &iov, .msg_iovlen = 1 };
		return send_message(a, &m, d);
	}
	case SYS_recvfrom: {
		struct iovec iov = { (void *)b, (size_t)c };
		struct msghdr m = { .msg_name = (void *)e,
		                    .msg_namelen = e && f ? *(socklen_t *)f : 0,
		                    .msg_iov = &iov, .msg_iovlen = 1 };
		long got = receive_message(a, &m, d);
		if (got >= 0 && e && f) *(socklen_t *)f = m.msg_namelen;
		return got;
	}
	case SYS_sendmsg:
		return send_message(a, (const struct msghdr *)b, c);
	case SYS_recvmsg:
		return receive_message(a, (struct msghdr *)b, c);
	case SYS_shutdown:
		__riscos_regs(r);
		r[0] = MQ_SHUTDOWN; r[1] = a; r[2] = b;
		return (err = mq(r)) < 0 ? err : 0;
	case SYS_setsockopt:
		/* What Linux accepts and this has no use for: kept quiet. */
		if (b == SOL_SOCKET && (c == SO_PASSCRED || c == SO_REUSEADDR || c == SO_SNDBUF ||
		                        c == SO_RCVBUF || c == SO_KEEPALIVE || c == SO_SNDTIMEO ||
		                        c == SO_RCVTIMEO || c == SO_LINGER))
			return 0;
		return -ENOPROTOOPT;
	case SYS_getsockopt: {
		int *value = (int *)d;
		socklen_t *len = (socklen_t *)e;
		if (b != SOL_SOCKET) return -ENOPROTOOPT;
		if (c == SO_PEERCRED) {
			struct ucred *u = (struct ucred *)d;
			if (!u || !len || *len < (socklen_t)sizeof *u) return -EINVAL;
			__riscos_regs(r);
			r[0] = MQ_PEERCRED; r[1] = a;
			if ((err = mq(r)) < 0) return err;
			u->pid = (pid_t)r[0]; u->uid = (uid_t)r[1]; u->gid = (gid_t)r[2];
			*len = sizeof *u;
			return 0;
		}
		if (!value || !len || *len < (socklen_t)sizeof(int)) return -EINVAL;
		switch (c) {
		case SO_TYPE:       *value = (int)type; break;
		case SO_DOMAIN:     *value = AF_UNIX; break;
		case SO_PROTOCOL:   *value = 0; break;
		case SO_SNDBUF:     *value = (int)r[1]; break;
		case SO_RCVBUF:     *value = (int)r[2]; break;
		case SO_ACCEPTCONN: *value = (int)r[3]; break;
		case SO_ERROR:      *value = 0; break;
		case SO_PASSCRED:   *value = 0; break;
		default: return -ENOPROTOOPT;
		}
		*len = sizeof(int);
		return 0;
	}
	default:
		/* sendmmsg, recvmmsg. */
		return -EOPNOTSUPP;
	}
}
