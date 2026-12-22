/* edgetest: epoll's EPOLLET as mio (tokio) and libuv use it.  A source is
 * registered once with EPOLLET | EPOLLIN | EPOLLRDHUP | EPOLLOUT; what it
 * is ready for is reported once, and again only on a new edge: data
 * arriving (each time, even if some was left unread), room freed after a
 * write said EAGAIN, the peer hanging up.  An idle connected socket, always
 * writable, must then let a wait sleep (22/12/2026: epoll took EPOLLET as
 * level-triggered, every epoll_wait came back at once with EPOLLOUT, and
 * each of ladybird-net's RequestServers used a whole core while idle).
 * For a TCP loopback pair and an AF_UNIX socket pair:
 *   - the first wait gives EPOLLOUT; the next, 300 ms, gives 0 at its time
 *     having used almost no processor;
 *   - the peer writes: EPOLLIN; not again without new data; again after
 *     more arrives, read or not;
 *   - filled until EAGAIN and drained by the peer: EPOLLOUT again;
 *   - the peer closes: EPOLLIN|EPOLLRDHUP (and HUP for the pair);
 *   - EPOLLONESHOT: reported once, nothing more until EPOLL_CTL_MOD.
 * One line per check, "ok" or "FAIL", to standard output or the file
 * named; exit status the number of failures.  Build as the suite's
 * programs (Tools/mk/sdk.mk, riscos64.specs). */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

static int fails;
#define CHECK(c, ...) do { char what_[220]; snprintf(what_, sizeof what_, __VA_ARGS__); \
	if (c) printf("ok   %s\n", what_); \
	else { printf("FAIL %s (errno %d)\n", what_, errno); fails++; } } while (0)

static double clock_s(clockid_t c)
{
	struct timespec ts;
	clock_gettime(c, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

/* Waits of 100 ms until one gives nothing: how many reported first, or -1
 * if it never went quiet in 5.  An edge-triggered watch may be reported
 * again after a change to what it is on that leaves it no more ready
 * (epoll(7) allows it: Linux's for a change on the same wait queue); what
 * it must not do is go on being reported with nothing changing. */
static int quiet(int ep)
{
	struct epoll_event e[4];
	for (int i = 0; i < 5; i++)
		if (epoll_wait(ep, e, 4, 100) == 0)
			return i;
	return -1;
}

/* One wait: the count, the events of the first in *ev. */
static int wait1(int ep, int ms, uint32_t *ev)
{
	struct epoll_event e[4];
	int n = epoll_wait(ep, e, 4, ms);
	*ev = n > 0 ? e[0].events : 0;
	return n;
}

static int tcp_pair(int *a, int *b)
{
	struct sockaddr_in sa = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
	socklen_t len = sizeof sa;
	int l = socket(AF_INET, SOCK_STREAM, 0);

	if (l < 0 || bind(l, (struct sockaddr *)&sa, sizeof sa) != 0 || listen(l, 4) != 0 ||
	    getsockname(l, (struct sockaddr *)&sa, &len) != 0)
		return -1;
	*a = socket(AF_INET, SOCK_STREAM, 0);
	if (*a < 0 || connect(*a, (struct sockaddr *)&sa, sizeof sa) != 0)
		return -1;
	*b = accept(l, NULL, NULL);
	close(l);
	return *b < 0 ? -1 : 0;
}

static void run(const char *kind, int a, int b)
{
	static char buf[65536];
	struct epoll_event reg = { .events = EPOLLET | EPOLLIN | EPOLLRDHUP | EPOLLOUT, .data.u64 = 7 };
	int ep = epoll_create1(EPOLL_CLOEXEC), n;
	uint32_t ev;
	double t0, c0, took, cpu;
	long total = 0, w;

	fcntl(a, F_SETFL, O_NONBLOCK);
	fcntl(b, F_SETFL, O_NONBLOCK);
	CHECK(epoll_ctl(ep, EPOLL_CTL_ADD, a, &reg) == 0, "%s: ADD with EPOLLET|IN|RDHUP|OUT", kind);

	n = wait1(ep, 1000, &ev);
	CHECK(n == 1 && ev == EPOLLOUT, "%s: first wait: EPOLLOUT alone (%d, &%X)", kind, n, ev);
	t0 = clock_s(CLOCK_MONOTONIC);
	c0 = clock_s(CLOCK_THREAD_CPUTIME_ID);
	n = wait1(ep, 300, &ev);
	took = clock_s(CLOCK_MONOTONIC) - t0;
	cpu = clock_s(CLOCK_THREAD_CPUTIME_ID) - c0;
	CHECK(n == 0 && took >= 0.29 && cpu < 0.03,
	      "%s: idle and writable: the next wait sleeps its 300 ms (%d after %.3f s, %.3f s of processor)",
	      kind, n, took, cpu);

	CHECK(write(b, "hello", 5) == 5, "%s: the peer writes 5 bytes", kind);
	n = wait1(ep, 1000, &ev);
	CHECK(n == 1 && (ev & EPOLLIN), "%s: EPOLLIN for the new data (%d, &%X)", kind, n, ev);
	n = quiet(ep);
	CHECK(n >= 0 && n <= 2, "%s: then quiet, the data still unread (%d more reports first: "
	      "the connection's own acknowledgements)", kind, n);
	CHECK(write(b, "more", 4) == 4, "%s: the peer writes again", kind);
	n = wait1(ep, 1000, &ev);
	CHECK(n == 1 && (ev & EPOLLIN), "%s: EPOLLIN again for more data, read or not (%d, &%X)", kind, n, ev);
	while (read(a, buf, sizeof buf) > 0)
		;
	n = quiet(ep);
	CHECK(n >= 0 && n <= 2, "%s: drained to EAGAIN: then quiet (%d more reports first: "
	      "the reads themselves are changes)", kind, n);

	/* Full, then drained by the peer: writable again. */
	memset(buf, 'x', sizeof buf);
	while ((w = write(a, buf, 4096)) > 0)
		total += w;
	n = quiet(ep);
	CHECK(n >= 0 && n <= 2, "%s: full after %ld bytes: quiet while full (%d reports first)", kind, total, n);
	for (long got = 0; got < total;) {
		long r = read(b, buf, sizeof buf);
		if (r <= 0) {
			struct timespec ms = { 0, 1000000 };
			nanosleep(&ms, NULL);
			if (clock_s(CLOCK_MONOTONIC) - t0 > 20)
				break;
			continue;
		}
		got += r;
	}
	n = wait1(ep, 1000, &ev);
	CHECK(n == 1 && (ev & EPOLLOUT), "%s: drained by the peer: EPOLLOUT again (%d, &%X)", kind, n, ev);

	/* The peer goes. */
	close(b);
	n = wait1(ep, 1000, &ev);
	CHECK(n == 1 && (ev & EPOLLIN) && (ev & EPOLLRDHUP),
	      "%s: the peer closes: EPOLLIN|EPOLLRDHUP (%d, &%X)", kind, n, ev);
	close(ep);
}

static void oneshot(void)
{
	int sv[2], ep = epoll_create1(0), n;
	uint32_t ev;
	struct epoll_event reg = { .events = EPOLLONESHOT | EPOLLIN, .data.u64 = 1 };

	socketpair(AF_UNIX, SOCK_STREAM, 0, sv);
	epoll_ctl(ep, EPOLL_CTL_ADD, sv[0], &reg);
	write(sv[1], "a", 1);
	n = wait1(ep, 1000, &ev);
	CHECK(n == 1 && (ev & EPOLLIN), "EPOLLONESHOT: reported once (%d, &%X)", n, ev);
	write(sv[1], "b", 1);
	n = wait1(ep, 100, &ev);
	CHECK(n == 0, "EPOLLONESHOT: nothing more, data waiting (%d)", n);
	CHECK(epoll_ctl(ep, EPOLL_CTL_MOD, sv[0], &reg) == 0, "EPOLLONESHOT: MOD re-arms");
	n = wait1(ep, 1000, &ev);
	CHECK(n == 1 && (ev & EPOLLIN), "EPOLLONESHOT: reported again after MOD (%d, &%X)", n, ev);
	close(sv[0]);
	close(sv[1]);
	close(ep);
}

int main(int argc, char **argv)
{
	int a, b, sv[2];

	if (argc > 1 && freopen(argv[1], "w", stdout) == NULL)
		return 1;
	setvbuf(stdout, NULL, _IOLBF, 0);
	if (tcp_pair(&a, &b) == 0)
		run("TCP loopback", a, b);
	else
		printf("FAIL TCP loopback pair (errno %d)\n", errno), fails++;
	if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0)
		run("AF_UNIX pair", sv[0], sv[1]);
	else
		printf("FAIL socketpair (errno %d)\n", errno), fails++;
	oneshot();
	printf("%d failures\n", fails);
	return fails;
}
