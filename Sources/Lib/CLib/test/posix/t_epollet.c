/* t_epollet: epoll's edge-triggered watches (EPOLLET), as mio (tokio)
 * uses them: an eventfd that is written to and never read is a new edge
 * at every write and at nothing else, however many other descriptors
 * change meanwhile; and a thread asleep on it is woken by the write at
 * once.  Until 23/12/2026 the kernel read edges from a ring of the last
 * 256 changes of the whole machine, and past those said every watch had
 * changed: ladybird-net's idle mio thread found its waker "fresh" after
 * each half-second look of its own (Kernel c.epoll, edge_sum). */

#define _GNU_SOURCE
#include "common.h"
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>

static int ready_now(int ep)
{
	struct epoll_event ev[4];

	return epoll_wait(ep, ev, 4, 0);
}

/* Unrelated changes, more than the old ring held: a pipe written to and
 * read from, each a change of its own. */
static void others_change(int times)
{
	int p[2];
	char c = 'x';

	if (pipe(p) != 0) {
		CHECK(0);
		return;
	}
	for (int i = 0; i < times; i++) {
		if (write(p[1], &c, 1) != 1 || read(p[0], &c, 1) != 1) {
			CHECK(0);
			break;
		}
	}
	close(p[0]);
	close(p[1]);
}

static uint64_t now_ms(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (uint64_t)t.tv_sec * 1000u + (uint64_t)t.tv_nsec / 1000000u;
}

static int waker;

static void *write_later(void *arg)
{
	uint64_t one = 1;
	struct timespec gap = { 0, 100000000 };   /* 100 ms */

	(void)arg;
	nanosleep(&gap, NULL);
	if (write(waker, &one, 8) != 8)
		CHECK(0);
	return NULL;
}

int main(int argc, char **argv)
{
	uint64_t one = 1;
	int ep, sv[2];
	struct epoll_event ev;

	test_start(argc, argv);
	ep = epoll_create1(0);
	waker = eventfd(0, EFD_NONBLOCK);
	CHECK(ep >= 0 && waker >= 0);
	ev.events = EPOLLIN | EPOLLET;
	ev.data.u64 = 1;
	CHECK(epoll_ctl(ep, EPOLL_CTL_ADD, waker, &ev) == 0);

	CHECK(ready_now(ep) == 0);
	CHECK(write(waker, &one, 8) == 8);
	CHECK(ready_now(ep) == 1);
	CHECK(ready_now(ep) == 0);
	printf("a write is one edge, reported once\n");

	CHECK(write(waker, &one, 8) == 8);    /* the count only grows: still an edge */
	CHECK(ready_now(ep) == 1);
	CHECK(ready_now(ep) == 0);
	printf("a second write, never read, is another edge\n");

	others_change(600);
	CHECK(ready_now(ep) == 0);
	printf("600 changes of other descriptors are no edge of its\n");

	/* A socket that stays writable: EPOLLOUT once, not again because
	 * other things changed. */
	CHECK(socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0);
	ev.events = EPOLLOUT | EPOLLET;
	ev.data.u64 = 2;
	CHECK(epoll_ctl(ep, EPOLL_CTL_ADD, sv[0], &ev) == 0);
	CHECK(ready_now(ep) == 1);
	CHECK(ready_now(ep) == 0);
	others_change(600);
	CHECK(ready_now(ep) == 0);
	printf("a writable socket: EPOLLOUT once, and not again for others' changes\n");

	/* Asleep on the waker: the write wakes it, not its own time. */
	{
		pthread_t t;
		struct epoll_event got[4];
		uint64_t start = now_ms(), took;
		int n;

		CHECK(pthread_create(&t, NULL, write_later, NULL) == 0);
		n = epoll_wait(ep, got, 4, 3000);
		took = now_ms() - start;
		CHECK(n == 1 && got[0].data.u64 == 1);
		CHECK(took < 400);
		pthread_join(t, NULL);
		printf("asleep on it, a write 100 ms later wakes it at once\n");
		if (took >= 400)
			printf("  (it took %llu ms)\n", (unsigned long long)took);
	}

	/* Many eventfds, each its own edge: a write to one reports that one
	 * alone.  73e4eef25 counted edges in 1,024 slots hashed by address,
	 * and with more objects than slots some two shared one, so a write
	 * to the one made up an edge of the other. */
	{
		enum { MANY = 1100 };
		static int fds[MANY];
		struct rlimit rl;
		struct epoll_event got[8];
		int ep2 = epoll_create1(0), made = 0, wrong = 0;

		if (getrlimit(RLIMIT_NOFILE, &rl) == 0 && rl.rlim_cur < MANY + 64) {
			rl.rlim_cur = rl.rlim_max < MANY + 64 ? rl.rlim_max : MANY + 64;
			(void)setrlimit(RLIMIT_NOFILE, &rl);
		}
		for (; made < MANY; made++) {
			struct epoll_event e = { EPOLLIN | EPOLLET, { .u64 = (uint64_t)made } };

			if ((fds[made] = eventfd(0, EFD_NONBLOCK)) < 0 ||
			    epoll_ctl(ep2, EPOLL_CTL_ADD, fds[made], &e) != 0)
				break;
		}
		CHECK(made == MANY);
		CHECK(epoll_wait(ep2, got, 8, 0) == 0);
		for (int i = 0; i < made; i++) {
			int n;

			if (write(fds[i], &one, 8) != 8) {
				CHECK(0);
				break;
			}
			n = epoll_wait(ep2, got, 8, 0);
			if (n != 1 || got[0].data.u64 != (uint64_t)i)
				wrong++;
		}
		CHECK(wrong == 0);
		printf("%d eventfds: a write to each reported that one alone\n", MANY);
		if (wrong != 0)
			printf("  (%d writes reported another or more)\n", wrong);
		for (int i = 0; i < made; i++)
			close(fds[i]);
		close(ep2);
	}

	/* A task's end is an edge of pidfds alone: until 23/12/2026 it was
	 * every descriptor's, and each of these was handed again whenever
	 * any task on the machine ended. */
	{
		enum { MANY = 64, ENDS = 20 };
		static int fds[MANY];
		struct epoll_event got[8];
		int ep3 = epoll_create1(0), made = 0, ended = 0;

		for (; made < MANY; made++) {
			struct epoll_event e = { EPOLLIN | EPOLLET, { .u64 = (uint64_t)made } };

			if ((fds[made] = eventfd(1, EFD_NONBLOCK)) < 0 ||
			    epoll_ctl(ep3, EPOLL_CTL_ADD, fds[made], &e) != 0)
				break;
		}
		CHECK(made == MANY);
		while (epoll_wait(ep3, got, 8, 0) > 0)
			;                     /* each reported once */
		for (int i = 0; i < ENDS; i++) {
			int status;
			pid_t c = fork();

			if (c == 0)
				_exit(0);
			if (c > 0 && waitpid(c, &status, 0) == c)
				ended++;
		}
		CHECK(ended == ENDS);
		CHECK(epoll_wait(ep3, got, 8, 0) == 0);
		printf("%d tasks ended: no edge of %d eventfds\n", ENDS, MANY);
		for (int i = 0; i < made; i++)
			close(fds[i]);
		close(ep3);
	}

	close(sv[0]);
	close(sv[1]);
	close(waker);
	close(ep);
	return test_end("t_epollet");
}
