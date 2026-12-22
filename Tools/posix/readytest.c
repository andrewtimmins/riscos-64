/* readytest: what poll and epoll say a descriptor is ready for must be
 * what a call on it would then do, and a wait with a time limit must
 * last until its time unless something it waits for is ready.
 *   - An AF_UNIX stream socket pair with nothing to read and its peer
 *     open: not readable, and no EPOLLHUP, EPOLLRDHUP or EPOLLERR.
 *   - The same pair, filled until a write says EAGAIN and then drained a
 *     little at a time: whenever it says writable, a non-blocking write
 *     takes something (22/12/2026: one byte free said writable, the write
 *     wanted room for a quarter of the buffer and said EAGAIN, and
 *     Ladybird's IPC went round poll, write and EAGAIN at full speed on
 *     the Pinebook's fast cores).
 *   - A pipe's write end while its reader lives: EPOLLOUT alone.
 *   - An eventfd at 0: writable, not readable; a timerfd never armed:
 *     nothing.
 *   - epoll_wait and poll with a time limit on a pair's reading end, while
 *     another thread keeps sending the other way (a change to the same
 *     pair that leaves the waiter nothing to read): 0 only once the time
 *     is up, never early.
 * One line per check, "ok" or "FAIL", to standard output or the file
 * named; exit status the number of failures.  Build as the suite's
 * programs (Tools/mk/sdk.mk, riscos64.specs). */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/socket.h>
#include <sys/timerfd.h>
#include <time.h>
#include <unistd.h>

static int fails;
#define CHECK(c, ...) do { char what_[200]; snprintf(what_, sizeof what_, __VA_ARGS__); \
	if (c) printf("ok   %s\n", what_); \
	else { printf("FAIL %s (errno %d)\n", what_, errno); fails++; } } while (0)

static short polled(int fd, short events)
{
	struct pollfd p = { .fd = fd, .events = events };
	return poll(&p, 1, 0) == 1 ? p.revents : 0;
}

static uint32_t epolled(int fd, uint32_t events)
{
	struct epoll_event e = { .events = events }, got;
	int ep = epoll_create1(0), n;
	epoll_ctl(ep, EPOLL_CTL_ADD, fd, &e);
	n = epoll_wait(ep, &got, 1, 0);
	close(ep);
	return n == 1 ? got.events : 0;
}

static double now(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

/* Sends to the far end and reads it back there, as fast as it goes: every
 * time a change to the pair the waiter's end does not see as readable. */
static volatile int stop;
static int near_end, far_end;
static unsigned long bounced;
static void *bounce(void *arg)
{
	char c = 'b';
	(void)arg;
	while (!stop)
		if (write(near_end, &c, 1) == 1 && read(far_end, &c, 1) == 1)
			bounced++;
	return NULL;
}

int main(int argc, char **argv)
{
	int sv[2], p[2], efd, tfd;
	static char buf[65536];

	if (argc > 1 && freopen(argv[1], "w", stdout) == NULL)
		return 1;
	setvbuf(stdout, NULL, _IOLBF, 0);

	/* 1. An idle pair. */
	CHECK(socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0, "socketpair(AF_UNIX, SOCK_STREAM)");
	{
		short r = polled(sv[0], POLLIN);
		uint32_t e = epolled(sv[0], EPOLLIN | EPOLLRDHUP);
		CHECK(r == 0, "idle pair, peer open: poll POLLIN gives nothing (revents &%X)", r);
		CHECK(e == 0, "idle pair, peer open: epoll EPOLLIN|EPOLLRDHUP gives nothing (&%X)", e);
		e = epolled(sv[0], EPOLLIN | EPOLLOUT | EPOLLRDHUP);
		CHECK(e == EPOLLOUT, "idle pair: EPOLLOUT alone when asked for writing too (&%X)", e);
	}

	/* 2. Full, then drained: writable means a write takes something. */
	fcntl(sv[0], F_SETFL, O_NONBLOCK);
	fcntl(sv[1], F_SETFL, O_NONBLOCK);
	{
		long total = 0, n, bad = 0, steps = 0, said = 0;
		memset(buf, 'x', sizeof buf);
		while ((n = write(sv[0], buf, 4096)) > 0)
			total += n;
		CHECK(n < 0 && errno == EAGAIN, "filled the pair with %ld bytes until EAGAIN", total);
		CHECK((polled(sv[0], POLLOUT) & POLLOUT) == 0, "full pair: poll does not say POLLOUT");
		CHECK((epolled(sv[0], EPOLLOUT) & EPOLLOUT) == 0, "full pair: epoll does not say EPOLLOUT");
		/* Drain 1000 bytes at a time; at every step, writable must mean a
		 * write takes something (and then it is put back as it was). */
		for (long left = total; left > 0; steps++) {
			long got = read(sv[1], buf, left < 1000 ? left : 1000);
			if (got <= 0)
				break;
			left -= got;
			if (polled(sv[0], POLLOUT) & POLLOUT) {
				said++;
				n = write(sv[0], buf, 4096);
				if (n <= 0)
					bad++;
				else
					left += n;
				if (said > 200)
					break;
			}
		}
		CHECK(bad == 0, "draining in %ld steps: %ld times writable, a write took nothing %ld times",
		      steps, said, bad);
		while (read(sv[1], buf, sizeof buf) > 0)
			;
	}

	/* 3. A pipe's write end, its reader alive. */
	CHECK(pipe(p) == 0, "pipe");
	{
		uint32_t e = epolled(p[1], EPOLLOUT);
		CHECK(e == EPOLLOUT, "pipe's write end, reader open: EPOLLOUT alone (&%X)", e);
		e = epolled(p[0], EPOLLIN);
		CHECK(e == 0, "pipe's read end, nothing written: nothing (&%X)", e);
	}

	/* 4. eventfd at 0, timerfd never armed. */
	efd = eventfd(0, EFD_NONBLOCK);
	CHECK(efd >= 0, "eventfd(0)");
	{
		short r = polled(efd, POLLIN | POLLOUT);
		CHECK(r == POLLOUT, "eventfd at 0: POLLOUT alone (&%X)", r);
	}
	tfd = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK);
	CHECK(tfd >= 0, "timerfd_create");
	{
		short r = polled(tfd, POLLIN);
		CHECK(r == 0, "timerfd never armed: nothing (&%X)", r);
	}

	/* 5. Waits that changes to the same pair wake for nothing: 0 only once
	 * the time is up. */
	{
		int pr[2];
		pthread_t t;
		socketpair(AF_UNIX, SOCK_STREAM, 0, pr);
		/* The waiter watches pr[0] for reading; the other thread writes
		 * from pr[0] to pr[1] and reads it there. */
		near_end = pr[0];
		far_end = pr[1];
		stop = 0;
		pthread_create(&t, NULL, bounce, NULL);
		for (int how = 0; how < 2; how++) {
			double t0 = now(), took;
			int n;
			if (how == 0) {
				struct epoll_event e = { .events = EPOLLIN }, got;
				int ep = epoll_create1(0);
				epoll_ctl(ep, EPOLL_CTL_ADD, pr[0], &e);
				n = epoll_wait(ep, &got, 1, 500);
				close(ep);
			} else {
				struct pollfd q = { .fd = pr[0], .events = POLLIN };
				n = poll(&q, 1, 500);
			}
			took = now() - t0;
			CHECK(n == 0 && took >= 0.49, "%s 500 ms on a pair the other way is busy: %d after %.3f s",
			      how == 0 ? "epoll_wait" : "poll", n, took);
		}
		stop = 1;
		pthread_join(t, NULL);
		printf("     (the other thread sent %lu bytes the other way)\n", bounced);
	}

	printf("%d failures\n", fails);
	return fails;
}
