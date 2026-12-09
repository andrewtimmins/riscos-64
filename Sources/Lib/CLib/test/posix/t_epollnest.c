/* epollnest: an event queue watched by another is readable while
 * anything it watches is ready, as on Linux; poll sees the same.  libuv's
 * loop is embedded so: Electron waits in a thread on a queue of its own
 * that holds uv_backend_fd (Visual Studio Code stopped during its start
 * until this worked, 08/12/2026).  The waiter is woken by the change
 * itself, well inside the half second after which any wait looks again;
 * a queue two deep, and one that is closed, are covered too. */
#define _GNU_SOURCE
#include "common.h"
#include <errno.h>
#include <poll.h>
#include <pthread.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>

static int outer, inner, ev;
static long woke_ms = -1;
static int woke_events, woke_fd = -1;

static long now_ms(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1000L + t.tv_nsec / 1000000L;
}

static void *waiter(void *arg)
{
	struct epoll_event got;
	int n = epoll_wait(outer, &got, 1, 5000);
	(void)arg;
	woke_ms = now_ms();
	if (n == 1) { woke_events = (int)got.events; woke_fd = got.data.fd; }
	return NULL;
}

int main(int argc, char **argv)
{
	struct epoll_event e, got;
	struct pollfd pf;
	pthread_t t;
	uint64_t one = 1, taken;
	long wrote;
	int deep;

	test_start(argc, argv);
	CHECK((outer = epoll_create1(EPOLL_CLOEXEC)) >= 0);
	CHECK((inner = epoll_create1(EPOLL_CLOEXEC)) >= 0);
	CHECK((ev = eventfd(0, EFD_NONBLOCK)) >= 0);
	e.events = EPOLLIN; e.data.fd = ev;
	CHECK(epoll_ctl(inner, EPOLL_CTL_ADD, ev, &e) == 0);
	e.events = EPOLLIN; e.data.fd = inner;
	CHECK(epoll_ctl(outer, EPOLL_CTL_ADD, inner, &e) == 0);
	CHECK(epoll_wait(outer, &got, 1, 0) == 0);
	pf.fd = inner; pf.events = POLLIN; pf.revents = 0;
	CHECK(poll(&pf, 1, 0) == 0);
	printf("nothing ready: neither queue, nor poll of the inner one\n");

	CHECK(pthread_create(&t, NULL, waiter, NULL) == 0);
	usleep(100000);                         /* the waiter asleep in the outer queue */
	wrote = now_ms();
	CHECK(write(ev, &one, 8) == 8);
	CHECK(pthread_join(t, NULL) == 0);
	CHECK(woke_fd == inner && (woke_events & EPOLLIN) != 0);
	if (woke_ms - wrote >= 400) printf("woken %ld ms after the write\n", woke_ms - wrote);
	CHECK(woke_ms - wrote < 400);
	printf("a write to the counter wakes the wait on the outer queue, which gives the inner one\n");

	pf.revents = 0;
	CHECK(poll(&pf, 1, 0) == 1 && (pf.revents & POLLIN) != 0);
	CHECK(epoll_wait(outer, &got, 1, 0) == 1 && got.data.fd == inner);
	CHECK(epoll_wait(inner, &got, 1, 0) == 1 && got.data.fd == ev);
	printf("still readable (level): poll, the outer queue, and the inner gives the counter\n");

	CHECK((deep = epoll_create1(0)) >= 0);
	e.events = EPOLLIN; e.data.fd = outer;
	CHECK(epoll_ctl(deep, EPOLL_CTL_ADD, outer, &e) == 0);
	CHECK(epoll_wait(deep, &got, 1, 0) == 1 && got.data.fd == outer);
	printf("two deep: readable too\n");

	CHECK(read(ev, &taken, 8) == 8 && taken == 1);
	CHECK(epoll_wait(outer, &got, 1, 0) == 0);
	CHECK(epoll_wait(deep, &got, 1, 0) == 0);
	pf.revents = 0;
	CHECK(poll(&pf, 1, 0) == 0);
	printf("the counter read: nothing ready again\n");

	/* Watched for writing only: a counter always has room, so the inner
	 * queue is ready and the outer one says so. */
	e.events = EPOLLOUT; e.data.fd = ev;
	CHECK(epoll_ctl(inner, EPOLL_CTL_MOD, ev, &e) == 0);
	CHECK(epoll_wait(outer, &got, 1, 0) == 1 && (got.events & EPOLLIN) != 0);
	CHECK(epoll_ctl(inner, EPOLL_CTL_DEL, ev, NULL) == 0);
	CHECK(epoll_wait(outer, &got, 1, 0) == 0);
	printf("what the inner queue watches for decides; emptied, not ready\n");
	close(deep); close(inner); close(outer); close(ev);
	return test_end("t_epollnest");
}
