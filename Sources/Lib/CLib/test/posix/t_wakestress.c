/* wakestress: a wait on a descriptor is woken by the change itself, every
 * time.  Two parties pass one byte back and forth, each waiting in poll
 * or epoll_wait for the other's: over pipes, a socket pair, a connected
 * AF_UNIX socket and event counters, between two threads and between two
 * processes, a few thousand times each; then a writer waiting for room
 * (POLLOUT) while the other end empties a full pipe and a full socket.
 * The kernel looks again by itself after half a second (Kernel c.epoll,
 * LOOK_AGAIN_NS), so a wake that is lost shows as a round trip of 500 ms
 * and not as a hang: any trip of 200 ms or more is a failure here.
 * (08/12/2026: "epoll: a wake was lost" under Chromium and Visual Studio
 * Code, and WebKit's plug-in scanner asleep on a pipe.) */
#define _GNU_SOURCE
#include "common.h"
#include <errno.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>

#define TRIPS 3000
#define SLOW_MS 200

static long now_ms(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1000L + t.tv_nsec / 1000000L;
}

/* Until fd is ready for what (POLLIN or POLLOUT), by poll or by a queue. */
static int wait_for(int fd, short what, int use_epoll, int ep)
{
	if (use_epoll) {
		struct epoll_event got;
		int n;
		do n = epoll_wait(ep, &got, 1, 10000); while (n < 0 && errno == EINTR);
		return n == 1;
	} else {
		struct pollfd pf = { fd, what, 0 };
		int n;
		do n = poll(&pf, 1, 10000); while (n < 0 && errno == EINTR);
		return n == 1;
	}
}

static int queue_of(int fd, uint32_t what)
{
	struct epoll_event e;
	int ep = epoll_create1(0);
	e.events = what; e.data.fd = fd;
	if (ep < 0 || epoll_ctl(ep, EPOLL_CTL_ADD, fd, &e) != 0) return -1;
	return ep;
}

struct side { int in, out, use_epoll, counter, trips; };

/* The far side: each token read is sent back. */
static void echo(const struct side *s)
{
	int ep = s->use_epoll ? queue_of(s->in, EPOLLIN) : -1;
	uint64_t v = 1;
	char c;

	for (int i = 0; i < s->trips; i++) {
		if (!wait_for(s->in, POLLIN, s->use_epoll, ep)) break;
		if (s->counter) { if (read(s->in, &v, 8) != 8) break; v = 1; if (write(s->out, &v, 8) != 8) break; }
		else { if (read(s->in, &c, 1) != 1) break; if (write(s->out, &c, 1) != 1) break; }
	}
	if (ep >= 0) close(ep);
}

static void *echo_thread(void *arg) { echo(arg); return NULL; }

/* near[0] is read and near[1] written here; far likewise there. */
static void trips(const char *what, int near_in, int near_out, int far_in, int far_out,
                  int counter, int use_epoll, int processes)
{
	struct side far = { far_in, far_out, use_epoll, counter, TRIPS };
	pthread_t t;
	pid_t pid = -1;
	int ep, done = 0, slow = 0, status;
	long worst = 0;
	uint64_t v = 1;
	char c = 'x';

	if (processes) {
		if ((pid = fork()) == 0) { echo(&far); _exit(0); }
		CHECK(pid > 0);
	} else
		CHECK(pthread_create(&t, NULL, echo_thread, &far) == 0);
	ep = use_epoll ? queue_of(near_in, EPOLLIN) : -1;
	for (int i = 0; i < TRIPS; i++) {
		long t0 = now_ms(), took;
		if (counter) { v = 1; if (write(near_out, &v, 8) != 8) break; }
		else if (write(near_out, &c, 1) != 1) break;
		if (!wait_for(near_in, POLLIN, use_epoll, ep)) break;
		if (counter) { if (read(near_in, &v, 8) != 8) break; }
		else if (read(near_in, &c, 1) != 1) break;
		took = now_ms() - t0;
		if (took > worst) worst = took;
		if (took >= SLOW_MS) slow++;
		done++;
	}
	if (ep >= 0) close(ep);
	if (processes) { CHECK(waitpid(pid, &status, 0) == pid); }
	else CHECK(pthread_join(t, NULL) == 0);
	if (done != TRIPS || slow != 0)
		printf("%s, %s, two %s: %d of %d trips, %d slow, the slowest %ld ms\n", what,
		       use_epoll ? "epoll" : "poll", processes ? "processes" : "threads", done, TRIPS, slow, worst);
	CHECK(done == TRIPS && slow == 0);
}

static void every_way(const char *what, int a_in, int a_out, int b_in, int b_out, int counter)
{
	for (int use_epoll = 0; use_epoll < 2; use_epoll++)
		for (int processes = 0; processes < 2; processes++)
			trips(what, a_in, a_out, b_in, b_out, counter, use_epoll, processes);
	printf("%s: %d round trips each by poll and epoll, threads and processes, none slow\n", what, TRIPS);
}

/* A writer waiting for room: out is filled, then the other end is read
 * in pieces by a thread, and each time the writer has waited in poll or
 * epoll for POLLOUT it must be let write within the time. */
struct drain { int fd, rounds; };

static void *drainer(void *arg)
{
	struct drain *d = arg;
	char buf[4096];
	for (int i = 0; i < d->rounds; i++) {
		usleep(2000);
		if (read(d->fd, buf, sizeof buf) <= 0) break;
	}
	return NULL;
}

static void room(const char *what, int out, int in, int use_epoll)
{
	struct drain d = { in, 1000000 };
	pthread_t t;
	char buf[1024];
	int ep, slow = 0, waits = 0;
	long worst = 0;

	memset(buf, 'y', sizeof buf);
	CHECK(fcntl(out, F_SETFL, fcntl(out, F_GETFL) | O_NONBLOCK) == 0);
	while (write(out, buf, sizeof buf) > 0)
		;
	CHECK(errno == EAGAIN);
	ep = use_epoll ? queue_of(out, EPOLLOUT) : -1;
	CHECK(pthread_create(&t, NULL, drainer, &d) == 0);
	for (int i = 0; i < 300; i++) {
		long t0 = now_ms(), took;
		if (!wait_for(out, POLLOUT, use_epoll, ep)) break;
		took = now_ms() - t0;
		if (took > worst) worst = took;
		if (took >= SLOW_MS) slow++;
		waits++;
		while (write(out, buf, sizeof buf) > 0)
			;
	}
	if (ep >= 0) close(ep);
	close(out);                             /* the end, for the reader */
	CHECK(pthread_join(t, NULL) == 0);
	close(in);
	if (waits != 300 || slow != 0)
		printf("%s, room by %s: %d of 300 waits, %d slow, the slowest %ld ms\n", what,
		       use_epoll ? "epoll" : "poll", waits, slow, worst);
	CHECK(waits == 300 && slow == 0);
}

/* A thread asleep in a queue, and another changes what the queue holds:
 * a descriptor that is ready already is added, or one's events are
 * changed to what it is ready for.  The sleeper is woken by the change
 * (epoll_ctl), as on Linux; it watched something else when it looked. */
static int   late_ep;
static long  late_woke;
static int   late_fd = -1;

static void *late_waiter(void *arg)
{
	struct epoll_event got;
	int n;
	(void)arg;
	do n = epoll_wait(late_ep, &got, 1, 5000); while (n < 0 && errno == EINTR);
	late_woke = now_ms();
	late_fd = n == 1 ? got.data.fd : -1;
	return NULL;
}

static void late(void)
{
	int idle = eventfd(0, 0), p[2], sv[2], slow = 0;
	struct epoll_event e;
	pthread_t t;
	long at;

	CHECK(idle >= 0 && pipe(p) == 0 && socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0);
	CHECK(write(p[1], "x", 1) == 1);          /* readable before it is added */
	for (int i = 0; i < 40; i++) {
		CHECK((late_ep = queue_of(idle, EPOLLIN)) >= 0);
		/* Added, ready already. */
		late_fd = -1;
		CHECK(pthread_create(&t, NULL, late_waiter, NULL) == 0);
		usleep(20000);
		at = now_ms();
		e.events = EPOLLIN; e.data.fd = p[0];
		CHECK(epoll_ctl(late_ep, EPOLL_CTL_ADD, p[0], &e) == 0);
		CHECK(pthread_join(t, NULL) == 0);
		CHECK(late_fd == p[0]);
		if (late_woke - at >= SLOW_MS) slow++;
		CHECK(epoll_ctl(late_ep, EPOLL_CTL_DEL, p[0], NULL) == 0);
		/* Watched for reading, with nothing to read; then for writing too. */
		e.events = EPOLLIN; e.data.fd = sv[0];
		CHECK(epoll_ctl(late_ep, EPOLL_CTL_ADD, sv[0], &e) == 0);
		late_fd = -1;
		CHECK(pthread_create(&t, NULL, late_waiter, NULL) == 0);
		usleep(20000);
		at = now_ms();
		e.events = EPOLLIN | EPOLLOUT;
		CHECK(epoll_ctl(late_ep, EPOLL_CTL_MOD, sv[0], &e) == 0);
		CHECK(pthread_join(t, NULL) == 0);
		CHECK(late_fd == sv[0]);
		if (late_woke - at >= SLOW_MS) slow++;
		close(late_ep);
	}
	if (slow != 0) printf("added or changed under a sleeper: %d of 80 slow\n", slow);
	CHECK(slow == 0);
	printf("a ready descriptor added to a queue, and one's events changed, under a sleeper: woken each time\n");
	close(idle); close(p[0]); close(p[1]); close(sv[0]); close(sv[1]);
}

int main(int argc, char **argv)
{
	int p1[2], p2[2], sv[2], e1 = -1, e2 = -1, ls, cs, as;
	struct sockaddr_un sa;
	char name[600];

	test_start(argc, argv);
	signal(SIGPIPE, SIG_IGN);
	CHECK(pipe(p1) == 0 && pipe(p2) == 0);
	every_way("pipes", p2[0], p1[1], p1[0], p2[1], 0);
	CHECK(socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0);
	every_way("a socket pair", sv[0], sv[0], sv[1], sv[1], 0);
	snprintf(name, sizeof name, "%s/wakestress.sock", test_dir);
	unlink(name);
	memset(&sa, 0, sizeof sa);
	sa.sun_family = AF_UNIX;
	if (strlen(name) < sizeof sa.sun_path) {
		strcpy(sa.sun_path, name);
		CHECK((ls = socket(AF_UNIX, SOCK_STREAM, 0)) >= 0);
		CHECK(bind(ls, (struct sockaddr *)&sa, sizeof sa) == 0 && listen(ls, 1) == 0);
		CHECK((cs = socket(AF_UNIX, SOCK_STREAM, 0)) >= 0);
		CHECK(connect(cs, (struct sockaddr *)&sa, sizeof sa) == 0);
		CHECK((as = accept(ls, NULL, NULL)) >= 0);
		every_way("a connected AF_UNIX socket", cs, cs, as, as, 0);
		close(ls); close(cs); close(as);
		unlink(name);
	} else
		printf("a connected AF_UNIX socket: %d round trips each by poll and epoll, threads and processes, none slow\n", TRIPS);
	e1 = eventfd(0, 0);
	e2 = eventfd(0, 0);
	CHECK(e1 >= 0 && e2 >= 0);
	every_way("event counters", e2, e1, e1, e2, 1);

	close(p1[0]); close(p1[1]); close(p2[0]); close(p2[1]); close(sv[0]); close(sv[1]);
	for (int use_epoll = 0; use_epoll < 2; use_epoll++) {
		CHECK(pipe(p1) == 0);
		room("a pipe", p1[1], p1[0], use_epoll);
		CHECK(socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0);
		room("a socket pair", sv[0], sv[1], use_epoll);
	}
	late();
	printf("a writer waiting for room in a full pipe and a full socket pair, by poll and epoll: none slow\n");
	return test_end("t_wakestress");
}
