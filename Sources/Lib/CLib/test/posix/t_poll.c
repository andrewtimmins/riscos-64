/* poll, select and epoll over a pipe, a file, the console and loopback
 * TCP sockets together, in one wait: nothing ready waits the whole
 * timeout, a socket written by another thread wakes the wait, as a
 * pipe does beside it; a blocking read, accept and connect wake the
 * same way; SIGINT and pthread_cancel end a wait.  Every "it waited"
 * check is the time the wait took against the time the other thread
 * slept before acting, as Kernel test c.testprog's poll mode makes it. */
#include "common.h"
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <sys/epoll.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <time.h>

static int64_t now_ms(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void sleep_ms(long ms)
{
	struct timespec ts = { ms / 1000, ms % 1000 * 1000000 };
	nanosleep(&ts, NULL);
}

static int listener(uint16_t *port)
{
	struct sockaddr_in at = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
	socklen_t len = sizeof at;
	int ls = socket(AF_INET, SOCK_STREAM, 0);
	CHECK(ls >= 0);
	CHECK(bind(ls, (struct sockaddr *)&at, sizeof at) == 0);
	CHECK(listen(ls, 8) == 0);
	CHECK(getsockname(ls, (struct sockaddr *)&at, &len) == 0);
	*port = ntohs(at.sin_port);
	return ls;
}

/* A connection to the listener, made without blocking: the listener is
 * polled for the connection to accept, the client for the connect to
 * finish, as a program that connects in the background does. */
static void connect_pair(int ls, uint16_t port, int *client, int *server)
{
	struct sockaddr_in to = { .sin_family = AF_INET, .sin_port = htons(port),
	                          .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
	struct pollfd p;
	int err = -1, r;
	socklen_t len = sizeof err;

	*client = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
	CHECK(*client >= 0);
	r = connect(*client, (struct sockaddr *)&to, sizeof to);
	CHECK(r == 0 || errno == EINPROGRESS);
	p = (struct pollfd){ .fd = ls, .events = POLLIN };
	CHECK(poll(&p, 1, 3000) == 1 && (p.revents & POLLIN));
	*server = accept(ls, NULL, NULL);
	CHECK(*server >= 0);
	p = (struct pollfd){ .fd = *client, .events = POLLOUT };
	CHECK(poll(&p, 1, 3000) == 1 && (p.revents & POLLOUT));
	CHECK(getsockopt(*client, SOL_SOCKET, SO_ERROR, &err, &len) == 0 && err == 0);
	CHECK(fcntl(*client, F_SETFL, fcntl(*client, F_GETFL) & ~O_NONBLOCK) == 0);
}

/* The other thread: after a tenth of a second, writes four bytes to a
 * descriptor, or connects to the listener, or sends SIGINT. */
#define DELAY_MS 100
#define SLACK_MS 80

struct later { int fd; uint16_t port; pthread_t to; };

static void *write_later(void *arg)
{
	struct later *l = arg;
	sleep_ms(DELAY_MS);
	if (write(l->fd, "ping", 4) != 4) return (void *)1;
	return NULL;
}

static void *connect_later(void *arg)
{
	struct later *l = arg;
	struct sockaddr_in to = { .sin_family = AF_INET, .sin_port = htons(l->port),
	                          .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
	sleep_ms(DELAY_MS);
	l->fd = socket(AF_INET, SOCK_STREAM, 0);
	if (l->fd < 0 || connect(l->fd, (struct sockaddr *)&to, sizeof to) != 0) return (void *)1;
	return NULL;
}

static volatile sig_atomic_t interrupted;
static void on_sigint(int sig) { (void)sig; interrupted++; }

static void *sigint_later(void *arg)
{
	struct later *l = arg;
	sleep_ms(DELAY_MS);
	pthread_kill(l->to, SIGINT);
	return NULL;
}

static void *poll_for_ever(void *arg)
{
	struct pollfd p = { .fd = *(int *)arg, .events = POLLIN };
	poll(&p, 1, -1);
	return (void *)2;                      /* not cancelled: wrong */
}

static int drain(int fd)
{
	char b[8];
	return (int)read(fd, b, sizeof b);
}

int main(int argc, char **argv)
{
	int pipe_fds[2], file, ls, client, server, epfd;
	uint16_t port;
	struct pollfd set[4];
	struct later later;
	pthread_t t;
	void *result;
	int64_t t0;
	char name[600];

	test_start(argc, argv);
	CHECK(pipe(pipe_fds) == 0);
	snprintf(name, sizeof name, "%s/t_poll.tmp", test_dir);
	file = open(name, O_RDWR | O_CREAT | O_TRUNC, 0644);
	CHECK(file >= 0);
	ls = listener(&port);
	connect_pair(ls, port, &client, &server);
	printf("a pipe, a file, a listener and a loopback connection\n");

	/* 1. Something ready: the file, and only it, at once. */
	set[0] = (struct pollfd){ .fd = pipe_fds[0], .events = POLLIN };
	set[1] = (struct pollfd){ .fd = file, .events = POLLIN | POLLOUT };
	set[2] = (struct pollfd){ .fd = server, .events = POLLIN };
	set[3] = (struct pollfd){ .fd = 0, .events = POLLIN };
	t0 = now_ms();
	CHECK(poll(set, 4, 1000) == 1);
	CHECK(now_ms() - t0 < 500);
	CHECK(set[0].revents == 0 && set[1].revents == (POLLIN | POLLOUT) &&
	      set[2].revents == 0 && set[3].revents == 0);

	/* 2. Nothing ready: the whole timeout is waited, on the mix. */
	t0 = now_ms();
	CHECK(poll(&set[2], 1, 150) == 0);
	set[1] = set[3];
	CHECK(poll(set, 3, 150) == 0);
	CHECK(now_ms() - t0 >= 300 && now_ms() - t0 < 3000);
	printf("poll: the file was ready at once; the pipe, a socket and the console waited the whole time\n");

	/* 3. The socket wakes a wait that also holds the pipe and the console. */
	later.fd = client;
	CHECK(pthread_create(&t, NULL, write_later, &later) == 0);
	t0 = now_ms();
	CHECK(poll(set, 3, 5000) == 1);
	CHECK(now_ms() - t0 >= SLACK_MS);
	CHECK(set[2].revents & POLLIN);
	CHECK(set[0].revents == 0 && set[1].revents == 0);
	CHECK(pthread_join(t, &result) == 0 && result == NULL);
	CHECK(drain(server) == 4);

	/* 4. And the pipe wakes one that also holds the socket. */
	later.fd = pipe_fds[1];
	CHECK(pthread_create(&t, NULL, write_later, &later) == 0);
	t0 = now_ms();
	CHECK(poll(set, 3, 5000) == 1);
	CHECK(now_ms() - t0 >= SLACK_MS);
	CHECK(set[0].revents & POLLIN);
	CHECK(set[2].revents == 0);
	CHECK(pthread_join(t, &result) == 0 && result == NULL);
	CHECK(drain(pipe_fds[0]) == 4);
	printf("poll: a socket woke the wait beside the pipe, and the pipe beside the socket\n");

	/* 5. select, the same mix. */
	{
		fd_set rd;
		int most = server > pipe_fds[0] ? server : pipe_fds[0];
		FD_ZERO(&rd);
		FD_SET(pipe_fds[0], &rd);
		FD_SET(server, &rd);
		FD_SET(0, &rd);
		later.fd = client;
		CHECK(pthread_create(&t, NULL, write_later, &later) == 0);
		t0 = now_ms();
		CHECK(select(most + 1, &rd, NULL, NULL, NULL) == 1);
		CHECK(now_ms() - t0 >= SLACK_MS);
		CHECK(FD_ISSET(server, &rd) && !FD_ISSET(pipe_fds[0], &rd) && !FD_ISSET(0, &rd));
		CHECK(pthread_join(t, &result) == 0 && result == NULL);
		CHECK(drain(server) == 4);
		{
			struct timeval tv = { 0, 150000 };
			FD_ZERO(&rd);
			FD_SET(server, &rd);
			t0 = now_ms();
			CHECK(select(server + 1, &rd, NULL, NULL, &tv) == 0);
			CHECK(now_ms() - t0 >= 140);
		}
	}
	printf("select: the socket woke it beside the pipe and the console, and nothing waited the whole time\n");

	/* 6. epoll with a socket in the queue. */
	{
		struct epoll_event ev = { .events = EPOLLIN, .data.fd = server }, got[2];
		CHECK((epfd = epoll_create1(0)) >= 0);
		CHECK(epoll_ctl(epfd, EPOLL_CTL_ADD, server, &ev) == 0);
		ev.data.fd = pipe_fds[0];
		CHECK(epoll_ctl(epfd, EPOLL_CTL_ADD, pipe_fds[0], &ev) == 0);
		CHECK(epoll_wait(epfd, got, 2, 0) == 0);
		later.fd = client;
		CHECK(pthread_create(&t, NULL, write_later, &later) == 0);
		t0 = now_ms();
		CHECK(epoll_wait(epfd, got, 2, 5000) == 1);
		CHECK(now_ms() - t0 >= SLACK_MS);
		CHECK(got[0].data.fd == server && (got[0].events & EPOLLIN));
		CHECK(pthread_join(t, &result) == 0 && result == NULL);
		CHECK(drain(server) == 4);
		CHECK(close(epfd) == 0);
	}
	printf("epoll: a socket in the queue beside a pipe\n");

	/* 7. A blocking read on the socket waits for the other thread. */
	later.fd = client;
	CHECK(pthread_create(&t, NULL, write_later, &later) == 0);
	t0 = now_ms();
	CHECK(drain(server) == 4);
	CHECK(now_ms() - t0 >= SLACK_MS);
	CHECK(pthread_join(t, &result) == 0 && result == NULL);

	/* 8. A blocking accept waits for a connect from the other thread. */
	later.port = port;
	later.fd = -1;
	CHECK(pthread_create(&t, NULL, connect_later, &later) == 0);
	t0 = now_ms();
	{
		int accepted = accept(ls, NULL, NULL);
		CHECK(accepted >= 0);
		CHECK(now_ms() - t0 >= SLACK_MS);
		CHECK(pthread_join(t, &result) == 0 && result == NULL);
		CHECK(close(accepted) == 0);
		CHECK(close(later.fd) == 0);
	}
	printf("blocking read and accept waited for the other thread\n");

	/* 9. SIGINT ends a poll with EINTR, and a blocking read. */
	{
		struct sigaction sa;
		memset(&sa, 0, sizeof sa);
		sa.sa_handler = on_sigint;
		CHECK(sigaction(SIGINT, &sa, NULL) == 0);
		later.to = pthread_self();
		CHECK(pthread_create(&t, NULL, sigint_later, &later) == 0);
		t0 = now_ms();
		errno = 0;
		CHECK(poll(set, 3, -1) == -1 && errno == EINTR);
		CHECK(now_ms() - t0 >= SLACK_MS);
		CHECK(pthread_join(t, &result) == 0);
		CHECK(interrupted == 1);
		CHECK(pthread_create(&t, NULL, sigint_later, &later) == 0);
		t0 = now_ms();
		errno = 0;
		CHECK(drain(server) == -1 && errno == EINTR);
		CHECK(now_ms() - t0 >= SLACK_MS);
		CHECK(pthread_join(t, &result) == 0);
		CHECK(interrupted == 2);
	}
	printf("SIGINT ended a poll and a blocking read with EINTR\n");

	/* 10. pthread_cancel ends a thread's poll. */
	CHECK(pthread_create(&t, NULL, poll_for_ever, &server) == 0);
	sleep_ms(DELAY_MS);
	CHECK(pthread_cancel(t) == 0);
	CHECK(pthread_join(t, &result) == 0 && result == PTHREAD_CANCELED);
	printf("pthread_cancel ended a thread's poll\n");

	/* 11. The peer closing: readable (and the read gives 0); the closed
	 * descriptor itself is POLLNVAL. */
	CHECK(close(client) == 0);
	set[0] = (struct pollfd){ .fd = server, .events = POLLIN };
	CHECK(poll(set, 1, 3000) == 1 && (set[0].revents & POLLIN));
	CHECK(drain(server) == 0);
	set[0] = (struct pollfd){ .fd = client, .events = POLLIN };
	CHECK(poll(set, 1, 0) == 1 && set[0].revents == POLLNVAL);
	printf("the peer's close was heard; a closed socket is POLLNVAL\n");

	CHECK(close(server) == 0);
	CHECK(close(ls) == 0);
	CHECK(close(file) == 0);
	CHECK(unlink(name) == 0);
	CHECK(close(pipe_fds[0]) == 0 && close(pipe_fds[1]) == 0);
	return test_end("t_poll");
}
