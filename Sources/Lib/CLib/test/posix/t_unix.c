/* unix: AF_UNIX sockets with names (Kernel c.mqueue; Doc.Plans.UnixEnv
 * 5.6): a stream server bound to a path in the test's directory, a child
 * connecting to it after a fork, accept, both ways, the names
 * (getsockname, getpeername), SO_PEERCRED, SO_ACCEPTCONN, a descriptor
 * passed (SCM_RIGHTS: a pipe's reading end) and read through, shutdown;
 * the socket node (S_ISSOCK, EADDRINUSE, open is ENXIO, ECONNREFUSED once
 * closed); datagrams between two bound sockets with the sender's address;
 * Linux's abstract names; poll on a listener. */
#define _GNU_SOURCE
#include "common.h"
#include <errno.h>
#include <poll.h>
#include <stddef.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>

static socklen_t address(struct sockaddr_un *a, const char *path)
{
	memset(a, 0, sizeof *a);
	a->sun_family = AF_UNIX;
	snprintf(a->sun_path, sizeof a->sun_path, "%s", path);
	return (socklen_t)(offsetof(struct sockaddr_un, sun_path) + strlen(path) + 1);
}

static int send_fd(int s, int fd)
{
	char byte = 'F', control[CMSG_SPACE(sizeof(int))];
	struct iovec iov = { &byte, 1 };
	struct msghdr m = { .msg_iov = &iov, .msg_iovlen = 1, .msg_control = control,
	                    .msg_controllen = sizeof control };
	struct cmsghdr *c = CMSG_FIRSTHDR(&m);
	c->cmsg_level = SOL_SOCKET;
	c->cmsg_type = SCM_RIGHTS;
	c->cmsg_len = CMSG_LEN(sizeof(int));
	memcpy(CMSG_DATA(c), &fd, sizeof fd);
	return sendmsg(s, &m, 0) == 1 ? 0 : -1;
}

static int receive_fd(int s)
{
	char byte = 0, control[CMSG_SPACE(sizeof(int))];
	struct iovec iov = { &byte, 1 };
	struct msghdr m = { .msg_iov = &iov, .msg_iovlen = 1, .msg_control = control,
	                    .msg_controllen = sizeof control };
	struct cmsghdr *c;
	int fd;
	if (recvmsg(s, &m, 0) != 1 || byte != 'F') return -1;
	c = CMSG_FIRSTHDR(&m);
	if (!c || c->cmsg_level != SOL_SOCKET || c->cmsg_type != SCM_RIGHTS) return -2;
	memcpy(&fd, CMSG_DATA(c), sizeof fd);
	return fd;
}

int main(int argc, char **argv)
{
	char path[600], path2[600], buffer[64];
	struct sockaddr_un a, b, got;
	socklen_t alen, blen, glen;
	struct stat st;
	struct ucred cred;
	socklen_t clen = sizeof cred;
	int server, conn, client, value, status, pipefd[2];
	socklen_t vlen = sizeof value;
	pid_t child;
	struct pollfd p;

	test_start(argc, argv);
	snprintf(path, sizeof path, "%s/sock", test_dir);
	snprintf(path2, sizeof path2, "%s/dgram", test_dir);
	unlink(path);
	unlink(path2);

	/* A stream server at a path. */
	server = socket(AF_UNIX, SOCK_STREAM, 0);
	CHECK(server >= 0);
	alen = address(&a, path);
	CHECK(bind(server, (struct sockaddr *)&a, alen) == 0);
	CHECK(stat(path, &st) == 0 && S_ISSOCK(st.st_mode));
	CHECK(open(path, O_RDONLY) < 0 && errno == ENXIO);
	client = socket(AF_UNIX, SOCK_STREAM, 0);
	CHECK(bind(client, (struct sockaddr *)&a, alen) < 0 && errno == EADDRINUSE);
	close(client);
	/* Not listening yet: refused. */
	client = socket(AF_UNIX, SOCK_STREAM, 0);
	CHECK(connect(client, (struct sockaddr *)&a, alen) < 0 && errno == ECONNREFUSED);
	close(client);
	CHECK(listen(server, 4) == 0);
	CHECK(getsockopt(server, SOL_SOCKET, SO_ACCEPTCONN, &value, &vlen) == 0 && value == 1);
	p.fd = server; p.events = POLLIN; p.revents = 0;
	CHECK(poll(&p, 1, 0) == 0);
	printf("bind: done\n");

	/* A child connects, sends, passes a descriptor and reads the reply. */
	CHECK(pipe(pipefd) == 0);
	child = fork();
	if (child == 0) {
		int s = socket(AF_UNIX, SOCK_STREAM, 0), ok = 1;
		char reply[16] = { 0 };
		ok &= connect(s, (struct sockaddr *)&a, alen) == 0;
		ok &= write(s, "hello", 5) == 5;
		ok &= send_fd(s, pipefd[0]) == 0;
		ok &= write(pipefd[1], "piped", 5) == 5;
		ok &= read(s, reply, sizeof reply) == 5 && memcmp(reply, "world", 5) == 0;
		ok &= shutdown(s, SHUT_WR) == 0;
		ok &= read(s, reply, sizeof reply) == 0;
		_exit(ok ? 0 : 1);
	}
	CHECK(child > 0);
	p.fd = server; p.events = POLLIN; p.revents = 0;
	CHECK(poll(&p, 1, 5000) == 1 && (p.revents & POLLIN));
	glen = sizeof got;
	conn = accept(server, (struct sockaddr *)&got, &glen);
	CHECK(conn >= 0);
	CHECK(glen == offsetof(struct sockaddr_un, sun_path));   /* the child is unnamed */
	CHECK(read(conn, buffer, 5) == 5 && memcmp(buffer, "hello", 5) == 0);
	{
		int passed = receive_fd(conn);
		CHECK(passed >= 0);
		if (passed >= 0) {
			CHECK(read(passed, buffer, 5) == 5 && memcmp(buffer, "piped", 5) == 0);
			close(passed);
		}
	}
	CHECK(write(conn, "world", 5) == 5);
	CHECK(read(conn, buffer, sizeof buffer) == 0);       /* the child's SHUT_WR */
	glen = sizeof got;
	CHECK(getsockname(conn, (struct sockaddr *)&got, &glen) == 0 && glen == alen &&
	      strcmp(got.sun_path, path) == 0);
	CHECK(getsockopt(conn, SOL_SOCKET, SO_PEERCRED, &cred, &clen) == 0 && cred.pid == child);
	close(conn);
	CHECK(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
	close(pipefd[0]);
	close(pipefd[1]);
	printf("stream: done\n");

	/* Closed, its name stays, and nothing answers there. */
	close(server);
	CHECK(stat(path, &st) == 0 && S_ISSOCK(st.st_mode));
	client = socket(AF_UNIX, SOCK_STREAM, 0);
	CHECK(connect(client, (struct sockaddr *)&a, alen) < 0 && errno == ECONNREFUSED);
	close(client);
	CHECK(unlink(path) == 0);
	printf("closed: done\n");

	/* Datagrams between two bound sockets, with the sender's address. */
	server = socket(AF_UNIX, SOCK_DGRAM, 0);
	client = socket(AF_UNIX, SOCK_DGRAM, 0);
	alen = address(&a, path);
	blen = address(&b, path2);
	CHECK(bind(server, (struct sockaddr *)&a, alen) == 0);
	CHECK(bind(client, (struct sockaddr *)&b, blen) == 0);
	CHECK(sendto(client, "one", 3, 0, (struct sockaddr *)&a, alen) == 3);
	CHECK(sendto(client, "two!", 4, 0, (struct sockaddr *)&a, alen) == 4);
	glen = sizeof got;
	CHECK(recvfrom(server, buffer, sizeof buffer, 0, (struct sockaddr *)&got, &glen) == 3 &&
	      memcmp(buffer, "one", 3) == 0 && strcmp(got.sun_path, path2) == 0);
	CHECK(recv(server, buffer, 2, 0) == 2);              /* cut short, the rest dropped */
	CHECK(recv(server, buffer, sizeof buffer, MSG_DONTWAIT) < 0 && errno == EAGAIN);
	CHECK(connect(server, (struct sockaddr *)&b, blen) == 0);
	CHECK(write(server, "back", 4) == 4);
	CHECK(read(client, buffer, sizeof buffer) == 4 && memcmp(buffer, "back", 4) == 0);
	close(server);
	close(client);
	CHECK(unlink(path) == 0 && unlink(path2) == 0);
	printf("datagram: done\n");

	/* An abstract name: no file. */
	memset(&a, 0, sizeof a);
	a.sun_family = AF_UNIX;
	memcpy(a.sun_path, "\0t_unix", 7);
	alen = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 7);
	server = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	CHECK(bind(server, (struct sockaddr *)&a, alen) == 0 && listen(server, 1) == 0);
	client = socket(AF_UNIX, SOCK_STREAM, 0);
	CHECK(connect(client, (struct sockaddr *)&a, alen) == 0);
	conn = accept(server, NULL, NULL);
	CHECK(conn >= 0 && write(client, "x", 1) == 1 && read(conn, buffer, 1) == 1);
	glen = sizeof got;
	CHECK(getpeername(client, (struct sockaddr *)&got, &glen) == 0 && glen == alen &&
	      memcmp(got.sun_path, "\0t_unix", 7) == 0);
	close(conn);
	close(client);
	close(server);
	server = socket(AF_UNIX, SOCK_STREAM, 0);
	CHECK(bind(server, (struct sockaddr *)&a, alen) == 0);   /* free again once closed */
	close(server);
	printf("abstract: done\n");

	return test_end("t_unix");
}
