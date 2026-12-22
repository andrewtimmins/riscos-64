/* scmtest: descriptors passed over AF_UNIX sockets (SCM_RIGHTS), as
 * Wayland (every wl_shm buffer, every keymap), GTK, Chromium's Mojo and
 * Ladybird's IPC pass them.  One descriptor and several in one message (a
 * file, a pipe end, a memfd, a socket); the receiver reads and writes
 * through them and shares the sender's open file (offsets); they outlive
 * the sender's copies; MSG_CTRUNC when the control buffer is short;
 * MSG_CMSG_CLOEXEC; message boundaries for descriptors on a stream;
 * stream, datagram and seqpacket pairs; a named and an abstract socket to
 * a forked child, and to a separate program (this one exec'd again, which
 * inherits nothing but the name).  One line per check, "ok" or "FAIL";
 * exit status the number of failures.  Build as the suite's programs
 * (Tools/mk/sdk.mk, riscos64.specs). */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stddef.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static int fails;
#define CHECK(c, what) do { if (c) printf("ok   %s\n", what); \
	else { printf("FAIL %s (errno %d)\n", what, errno); fails++; } } while (0)

/* Where Wayland's sockets are (WaylandServer: /dev/shm/run/<uid>): /tmp
 * is <Wimp$ScrapDir>, which on a FAT card cannot hold a socket (EPERM, as
 * Linux's vfat). */
#define SOCKPATH "/dev/shm/scmtest.sock"

/* Send len bytes and n descriptors in one message. */
static ssize_t send_fds(int s, const void *data, size_t len, const int *fds, int n)
{
	char control[CMSG_SPACE(sizeof(int) * 260)];
	struct iovec iov = { (void *)data, len };
	struct msghdr m = { .msg_iov = &iov, .msg_iovlen = 1 };
	if (n > 0) {
		memset(control, 0, sizeof control);
		m.msg_control = control;
		m.msg_controllen = CMSG_SPACE(sizeof(int) * (size_t)n);
		struct cmsghdr *c = CMSG_FIRSTHDR(&m);
		c->cmsg_level = SOL_SOCKET;
		c->cmsg_type = SCM_RIGHTS;
		c->cmsg_len = CMSG_LEN(sizeof(int) * (size_t)n);
		memcpy(CMSG_DATA(c), fds, sizeof(int) * (size_t)n);
	}
	return sendmsg(s, &m, 0);
}

/* Receive into buf; descriptors into fds (up to room, with a control
 * buffer of exactly that size: room 0 means none), their count in *n,
 * the message's flags in *flags. */
static ssize_t recv_fds(int s, void *buf, size_t len, int *fds, int room, int *n,
                        int *flags, int rflags)
{
	union { char b[CMSG_SPACE(sizeof(int) * 260)]; struct cmsghdr align; } control;
	struct iovec iov = { buf, len };
	struct msghdr m = { .msg_iov = &iov, .msg_iovlen = 1 };
	ssize_t got;
	*n = 0;
	if (room > 0) {
		m.msg_control = control.b;
		m.msg_controllen = CMSG_SPACE(sizeof(int) * (size_t)room);
	}
	got = recvmsg(s, &m, rflags);
	if (flags) *flags = m.msg_flags;
	if (got < 0) return got;
	for (struct cmsghdr *c = CMSG_FIRSTHDR(&m); c; c = CMSG_NXTHDR(&m, c)) {
		if (c->cmsg_level == SOL_SOCKET && c->cmsg_type == SCM_RIGHTS) {
			int k = (int)((c->cmsg_len - CMSG_LEN(0)) / sizeof(int));
			memcpy(fds + *n, CMSG_DATA(c), sizeof(int) * (size_t)k);
			*n += k;
		}
	}
	return got;
}

static int is_open(int fd) { return fcntl(fd, F_GETFD) != -1; }

/* The peer's half of the named-socket checks: connect to name (a path,
 * or an abstract name after '@'), send a memfd holding "from-peer" and a
 * pipe's write end, then wait for the other side to write "reply" down
 * that pipe... which it cannot: so read the reply from the socket.
 * Exit 0 if all went well, else the step that failed. */
static int peer(const char *name)
{
	struct sockaddr_un a = { .sun_family = AF_UNIX };
	socklen_t alen;
	int s, mfd, p[2], fds[2], n;
	char buf[32];

	if (name[0] == '@') {
		a.sun_path[0] = 0;
		strcpy(a.sun_path + 1, name + 1);
		alen = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + strlen(name + 1));
	} else {
		strcpy(a.sun_path, name);
		alen = sizeof a;
	}
	if ((s = socket(AF_UNIX, SOCK_STREAM, 0)) < 0) return 10;
	for (int i = 0; connect(s, (struct sockaddr *)&a, alen) != 0; i++) {
		if (i > 200) return 11;
		usleep(10000);
	}
	if ((mfd = memfd_create("scmpeer", 0)) < 0) return 12;
	if (write(mfd, "from-peer", 9) != 9) return 13;
	if (pipe(p) != 0) return 14;
	fds[0] = mfd; fds[1] = p[1];
	if (send_fds(s, "P", 1, fds, 2) != 1) return 15;
	close(mfd); close(p[1]);
	/* The other side writes "piped" into our pipe through the passed end. */
	if (read(p[0], buf, 5) != 5 || memcmp(buf, "piped", 5) != 0) return 16;
	/* And sends a descriptor back: a memfd holding "from-main". */
	if (recv_fds(s, buf, sizeof buf, fds, 2, &n, NULL, 0) != 1 || n != 1) return 17;
	if (pread(fds[0], buf, 9, 0) != 9 || memcmp(buf, "from-main", 9) != 0) return 18;
	close(fds[0]);
	close(s);
	return 0;
}

/* The listening side for peer(): accept, take the two descriptors, check
 * them, answer.  Returns 0 or the step that failed. */
static int serve(int ls)
{
	int c, fds[4], n, mfd;
	char buf[32];
	if ((c = accept(ls, NULL, NULL)) < 0) return 20;
	if (recv_fds(c, buf, sizeof buf, fds, 4, &n, NULL, 0) != 1 || n != 2) return 21;
	if (pread(fds[0], buf, 9, 0) != 9 || memcmp(buf, "from-peer", 9) != 0) return 22;
	if (write(fds[1], "piped", 5) != 5) return 23;
	close(fds[0]); close(fds[1]);
	if ((mfd = memfd_create("scmmain", 0)) < 0) return 24;
	if (write(mfd, "from-main", 9) != 9) return 25;
	if (send_fds(c, "M", 1, &mfd, 1) != 1) return 26;
	close(mfd);
	/* Wait for the peer to finish with it. */
	(void)read(c, buf, 1);
	close(c);
	return 0;
}

int main(int argc, char **argv)
{
	int sv[2], p[2], fds[300], n, flags, status, r;
	char buf[64];
	pid_t pid;
	struct rlimit rl;

	if (argc == 3 && strcmp(argv[1], "--peer") == 0) return peer(argv[2]);
	setvbuf(stdout, NULL, _IOLBF, 0);
	if (getrlimit(RLIMIT_NOFILE, &rl) == 0 && rl.rlim_cur < 1024) {
		rl.rlim_cur = rl.rlim_max < 1024 ? rl.rlim_max : 1024;
		setrlimit(RLIMIT_NOFILE, &rl);
	}

	/* 1. One descriptor: a pipe's write end, over a stream pair. */
	CHECK(socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0, "socketpair(AF_UNIX, SOCK_STREAM)");
	CHECK(pipe(p) == 0, "pipe");
	CHECK(send_fds(sv[0], "1", 1, &p[1], 1) == 1, "sendmsg one descriptor");
	r = (int)recv_fds(sv[1], buf, sizeof buf, fds, 1, &n, &flags, 0);
	CHECK(r == 1 && buf[0] == '1' && n == 1, "recvmsg gives the byte and one descriptor");
	CHECK(n == 1 && fds[0] != p[1] && is_open(fds[0]), "the received descriptor is a new, open one");
	CHECK(!(flags & MSG_CTRUNC), "no MSG_CTRUNC when it fits");
	CHECK(n == 1 && write(fds[0], "via", 3) == 3 && read(p[0], buf, 3) == 3 &&
	      memcmp(buf, "via", 3) == 0, "writing through it reaches the sender's pipe");
	if (n == 1) close(fds[0]);
	close(p[0]); close(p[1]);

	/* 2. Several in one message: a file, a pipe's read end, a memfd, a socket. */
	{
		int f, mfd, q[2], s2[2], set[4], off;
		f = open("/tmp/scmtest.file", O_RDWR | O_CREAT | O_TRUNC, 0600);
		CHECK(f >= 0 && write(f, "file-data", 9) == 9 && lseek(f, 0, SEEK_SET) == 0,
		      "a file to send");
		mfd = memfd_create("scmtest", 0);
		CHECK(mfd >= 0 && ftruncate(mfd, 4096) == 0, "a memfd to send");
		CHECK(pipe(q) == 0 && socketpair(AF_UNIX, SOCK_STREAM, 0, s2) == 0,
		      "a pipe and a socket pair to send");
		set[0] = f; set[1] = q[0]; set[2] = mfd; set[3] = s2[1];
		CHECK(send_fds(sv[0], "4", 1, set, 4) == 1, "sendmsg four descriptors in one message");
		r = (int)recv_fds(sv[1], buf, sizeof buf, fds, 4, &n, &flags, 0);
		CHECK(r == 1 && n == 4, "recvmsg gives all four");
		if (n == 4) {
			CHECK(read(fds[0], buf, 4) == 4 && memcmp(buf, "file", 4) == 0,
			      "the file reads through the received descriptor");
			off = (int)lseek(f, 0, SEEK_CUR);
			CHECK(off == 4, "the file's offset is shared with the sender (one open file)");
			CHECK(write(q[1], "pipe", 4) == 4 && read(fds[1], buf, 4) == 4 &&
			      memcmp(buf, "pipe", 4) == 0, "the pipe's read end reads what the sender wrote");
			CHECK(pwrite(fds[2], "memfd", 5, 100) == 5 && pread(mfd, buf, 5, 100) == 5 &&
			      memcmp(buf, "memfd", 5) == 0, "a write to the received memfd is the sender's");
			CHECK(write(fds[3], "sock", 4) == 4 && read(s2[0], buf, 4) == 4 &&
			      memcmp(buf, "sock", 4) == 0, "the received socket end talks to its peer");
			for (int i = 0; i < 4; i++) close(fds[i]);
		} else {
			for (int i = 0; i < 6; i++) CHECK(0, "(four descriptors not received)");
		}
		close(f); close(mfd); close(q[0]); close(q[1]); close(s2[0]); close(s2[1]);
	}

	/* 3. They outlive the sender's copies: closed (and the file unlinked)
	 * after sending, before the receiver has them. */
	{
		int f, q[2];
		f = open("/tmp/scmtest.file", O_RDONLY);
		CHECK(pipe(q) == 0 && f >= 0, "a file and a pipe");
		int set[2] = { f, q[1] };
		CHECK(send_fds(sv[0], "c", 1, set, 2) == 1, "sendmsg, then the sender closes both");
		close(f); close(q[1]);
		unlink("/tmp/scmtest.file");
		r = (int)recv_fds(sv[1], buf, sizeof buf, fds, 2, &n, NULL, 0);
		CHECK(r == 1 && n == 2, "both still arrive");
		if (n == 2) {
			CHECK(pread(fds[0], buf, 9, 0) == 9 && memcmp(buf, "file-data", 9) == 0,
			      "the unlinked file still reads");
			struct pollfd pf = { q[0], POLLIN, 0 };
			CHECK(poll(&pf, 1, 0) == 0, "the pipe is not at end of file while in flight and held");
			CHECK(write(fds[1], "w", 1) == 1 && read(q[0], buf, 1) == 1 && buf[0] == 'w',
			      "the pipe's write end still writes");
			close(fds[0]); close(fds[1]);
			CHECK(read(q[0], buf, 1) == 0, "end of file once the received copy closes");
		} else {
			for (int i = 0; i < 4; i++) CHECK(0, "(descriptors not received)");
		}
		close(q[0]);
	}

	/* 4. MSG_CTRUNC: room for one of three; none at all. */
	{
		int q[2], set[3];
		CHECK(pipe(q) == 0, "pipe for MSG_CTRUNC");
		set[0] = q[0]; set[1] = q[1]; set[2] = q[1];
		CHECK(send_fds(sv[0], "t", 1, set, 3) == 1, "sendmsg three descriptors");
		/* CMSG_SPACE(one int) is 24 bytes, room for two by Linux's count
		 * ((msg_controllen - sizeof(struct cmsghdr)) / sizeof(int)). */
		r = (int)recv_fds(sv[1], buf, sizeof buf, fds, 1, &n, &flags, 0);
		CHECK(r == 1 && buf[0] == 't', "the byte arrives with a short control buffer");
		CHECK(flags & MSG_CTRUNC, "MSG_CTRUNC set");
		CHECK(n == 2, "as many as fit are given (two in CMSG_SPACE(sizeof(int)))");
		for (int i = 0; i < n; i++) close(fds[i]);
		CHECK(send_fds(sv[0], "u", 1, set, 2) == 1, "sendmsg two descriptors");
		r = (int)recv_fds(sv[1], buf, sizeof buf, fds, 0, &n, &flags, 0);
		CHECK(r == 1 && buf[0] == 'u' && (flags & MSG_CTRUNC) && n == 0,
		      "no control buffer: the byte, MSG_CTRUNC, no descriptors");
		/* The dropped ones are closed: only ours hold the pipe's write end. */
		close(q[1]);
		struct pollfd pf = { q[0], POLLIN, 0 };
		CHECK(poll(&pf, 1, 100) == 1 && read(q[0], buf, 1) == 0,
		      "descriptors that did not fit were closed (pipe at end of file)");
		close(q[0]);
	}

	/* 5. MSG_CMSG_CLOEXEC. */
	{
		int fd0 = dup(1);
		CHECK(send_fds(sv[0], "x", 1, &fd0, 1) == 1, "sendmsg for close-on-exec");
		r = (int)recv_fds(sv[1], buf, sizeof buf, fds, 1, &n, NULL, 0);
		CHECK(r == 1 && n == 1 && !(fcntl(fds[0], F_GETFD) & FD_CLOEXEC),
		      "without MSG_CMSG_CLOEXEC: not close-on-exec");
		if (n == 1) close(fds[0]);
		CHECK(send_fds(sv[0], "y", 1, &fd0, 1) == 1, "sendmsg again");
		r = (int)recv_fds(sv[1], buf, sizeof buf, fds, 1, &n, NULL, MSG_CMSG_CLOEXEC);
		CHECK(r == 1 && n == 1 && (fcntl(fds[0], F_GETFD) & FD_CLOEXEC),
		      "MSG_CMSG_CLOEXEC: close-on-exec");
		if (n == 1) close(fds[0]);
		close(fd0);
	}

	/* 6. On a stream, one read never takes two messages' descriptors
	 * together and none are lost (Linux stops at a message that has
	 * them); data after them still reads. */
	{
		int a = dup(1), b = dup(2), got = 0, bytes = 0;
		CHECK(send_fds(sv[0], "A", 1, &a, 1) == 1 && send_fds(sv[0], "B", 1, &b, 1) == 1 &&
		      write(sv[0], "C", 1) == 1, "three sends: A with one, B with one, C with none");
		r = (int)recv_fds(sv[1], buf, sizeof buf, fds, 4, &n, NULL, 0);
		CHECK(r == 1 && buf[0] == 'A' && n == 1, "the first read is A and its descriptor alone");
		got += n; bytes += r > 0 ? r : 0;
		for (int i = 0; i < n; i++) close(fds[i]);
		while (bytes < 3) {
			struct pollfd pf = { sv[1], POLLIN, 0 };
			if (poll(&pf, 1, 500) != 1) break;
			r = (int)recv_fds(sv[1], buf, sizeof buf, fds, 4, &n, NULL, 0);
			if (r <= 0) break;
			got += n; bytes += r;
			for (int i = 0; i < n; i++) close(fds[i]);
		}
		CHECK(bytes == 3 && got == 2, "all three bytes and both descriptors arrive");
		close(a); close(b);
	}

	/* 7. A message with no room for its bytes still carries descriptors
	 * (Wayland reads into a ring and may ask for fewer bytes than were sent). */
	{
		int a = dup(1);
		CHECK(send_fds(sv[0], "0123456789", 10, &a, 1) == 10, "ten bytes and one descriptor");
		r = (int)recv_fds(sv[1], buf, 4, fds, 2, &n, NULL, 0);
		CHECK(r == 4 && n == 1, "a four-byte read takes the descriptor");
		if (n == 1) close(fds[0]);
		r = (int)recv_fds(sv[1], buf, sizeof buf, fds, 2, &n, NULL, 0);
		CHECK(r == 6 && n == 0 && memcmp(buf, "456789", 6) == 0,
		      "the rest reads after, with no descriptor again");
		close(a);
	}

	/* 8. SCM_MAX_FD (253) in one message; 254 refused. */
	{
		int base = dup(1), ok = 1;
		for (int i = 0; i < 254; i++) if ((fds[i] = dup(base)) < 0) ok = 0;
		CHECK(ok, "254 descriptors to send");
		errno = 0;
		CHECK(send_fds(sv[0], "M", 1, fds, 254) == -1 && errno == EINVAL,
		      "254 in one message is EINVAL");
		CHECK(send_fds(sv[0], "m", 1, fds, 253) == 1, "253 in one message");
		for (int i = 0; i < 254; i++) close(fds[i]);
		r = (int)recv_fds(sv[1], buf, sizeof buf, fds, 253, &n, &flags, 0);
		CHECK(r == 1 && n == 253 && !(flags & MSG_CTRUNC), "253 received");
		ok = 1;
		for (int i = 0; i < n; i++) { if (!is_open(fds[i])) ok = 0; close(fds[i]); }
		CHECK(ok, "all 253 are open");
		close(base);
	}
	close(sv[0]); close(sv[1]);

	/* 9. Datagram and seqpacket pairs. */
	{
		int types[2] = { SOCK_DGRAM, SOCK_SEQPACKET };
		const char *names[2] = { "SOCK_DGRAM pair passes a descriptor",
		                         "SOCK_SEQPACKET pair passes a descriptor" };
		for (int t = 0; t < 2; t++) {
			int a = dup(1), q[2] = { -1, -1 };
			int okp = socketpair(AF_UNIX, types[t], 0, q) == 0 &&
			          send_fds(q[0], "dg", 2, &a, 1) == 2 &&
			          recv_fds(q[1], buf, sizeof buf, fds, 1, &n, NULL, 0) == 2 && n == 1 &&
			          is_open(fds[0]);
			CHECK(okp, names[t]);
			if (okp) close(fds[0]);
			close(a); close(q[0]); close(q[1]);
		}
	}

	/* 10. SCM_CREDENTIALS is not claimed (CLib ReadMe); sending one must
	 * not fail, and SO_PEERCRED gives the peer. */
	{
		int q[2];
		struct ucred u; socklen_t ul = sizeof u;
		CHECK(socketpair(AF_UNIX, SOCK_STREAM, 0, q) == 0 &&
		      getsockopt(q[1], SOL_SOCKET, SO_PEERCRED, &u, &ul) == 0 && u.pid == getpid() &&
		      u.uid == getuid(), "SO_PEERCRED is the peer's pid and uid");
		char control[CMSG_SPACE(sizeof(struct ucred))];
		struct iovec iov = { "c", 1 };
		struct msghdr m = { .msg_iov = &iov, .msg_iovlen = 1, .msg_control = control,
		                    .msg_controllen = sizeof control };
		struct cmsghdr *c = CMSG_FIRSTHDR(&m);
		c->cmsg_level = SOL_SOCKET; c->cmsg_type = SCM_CREDENTIALS;
		c->cmsg_len = CMSG_LEN(sizeof(struct ucred));
		struct ucred me = { getpid(), getuid(), getgid() };
		memcpy(CMSG_DATA(c), &me, sizeof me);
		CHECK(sendmsg(q[0], &m, 0) == 1, "sendmsg with SCM_CREDENTIALS is accepted");
		printf("skip SCM_CREDENTIALS reception (not claimed)\n");
		close(q[0]); close(q[1]);
	}

	/* 11. A named socket to a forked child, and an abstract one. */
	{
		const char *names[2] = { SOCKPATH, "@scmtest-abstract" };
		const char *what[2] = { "named socket: descriptors both ways with a forked child",
		                        "abstract socket: descriptors both ways with a forked child" };
		for (int k = 0; k < 2; k++) {
			struct sockaddr_un a = { .sun_family = AF_UNIX };
			socklen_t alen;
			int ls = socket(AF_UNIX, SOCK_STREAM, 0), sr;
			if (k == 0) {
				unlink(SOCKPATH);
				strcpy(a.sun_path, SOCKPATH);
				alen = sizeof a;
			} else {
				strcpy(a.sun_path + 1, names[1] + 1);
				alen = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + strlen(names[1] + 1));
			}
			r = ls >= 0 && bind(ls, (struct sockaddr *)&a, alen) == 0 && listen(ls, 4) == 0;
			CHECK(r, k == 0 ? "bind and listen on " SOCKPATH : "bind and listen on an abstract name");
			fflush(stdout);
			pid = fork();
			if (pid == 0) { close(ls); _exit(peer(names[k])); }
			sr = serve(ls);
			status = -1;
			waitpid(pid, &status, 0);
			if (sr || !WIFEXITED(status) || WEXITSTATUS(status))
				printf("     (server step %d, peer status %#x)\n", sr, status);
			CHECK(sr == 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0, what[k]);
			close(ls);
		}
	}

	/* 12. A separate program (this one, exec'd: it inherits nothing but the name). */
	{
		struct sockaddr_un a = { .sun_family = AF_UNIX };
		int ls = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0), sr = -1;
		char *av[] = { argv[0], "--peer", SOCKPATH, NULL };
		unlink(SOCKPATH);
		strcpy(a.sun_path, SOCKPATH);
		r = ls >= 0 && bind(ls, (struct sockaddr *)&a, sizeof a) == 0 && listen(ls, 4) == 0;
		CHECK(r, "listen again for a separate program");
		r = posix_spawn(&pid, argv[0], NULL, NULL, av, environ);
		CHECK(r == 0, "posix_spawn of itself as the peer");
		if (r == 0) {
			sr = serve(ls);
			status = -1;
			waitpid(pid, &status, 0);
			if (sr || !WIFEXITED(status) || WEXITSTATUS(status))
				printf("     (server step %d, peer status %#x)\n", sr, status);
		}
		CHECK(r == 0 && sr == 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0,
		      "descriptors both ways with a separate program");
		close(ls);
		unlink(SOCKPATH);
	}

	printf("scmtest: %d failed\n", fails);
	return fails;
}
