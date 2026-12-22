/* idlewaittest: a wait with a timeout on descriptors that stay idle must
 * sleep, not spin.  Each case runs its waits in threads, as Ladybird's
 * RequestServer runs one event loop per ladybird-net thread, and times
 * each waiting thread's own processor time (CLOCK_THREAD_CPUTIME_ID)
 * against the time it waited: an idle wait should use well under 5% of
 * one core (22/12/2026: both ladybird-net threads took 100% of the
 * Pinebook's two A72 cores while idle, each inside one epoll_wait).
 * The cases: epoll_wait and poll on an idle pipe; epoll_wait on idle
 * TCP loopback sockets (the Internet module's, a source of descriptors,
 * in two threads at once); and each of those again while another thread
 * keeps changing descriptors the waiters do not watch.  One line per
 * check, "ok" or "FAIL", to standard output or the file named; exit
 * status the number of failures.  Build as the suite's programs (Tools/mk/sdk.mk, riscos64.specs). */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define WAIT_MS   2000
#define MOST_PCT  5.0

static int fails;

static double clock_s(clockid_t c)
{
	struct timespec ts;
	clock_gettime(c, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

enum how { BY_EPOLL, BY_POLL };

struct waiter {
	enum how how;
	int      fd;            /* what it watches */
	int      n;             /* what the wait gave */
	double   wall, cpu;
};

static void *wait_thread(void *arg)
{
	struct waiter *w = arg;
	double t0 = clock_s(CLOCK_MONOTONIC), c0 = clock_s(CLOCK_THREAD_CPUTIME_ID);

	if (w->how == BY_EPOLL) {
		struct epoll_event e = { .events = EPOLLIN, .data.u64 = 1 }, got[4];
		int ep = epoll_create1(0);
		epoll_ctl(ep, EPOLL_CTL_ADD, w->fd, &e);
		w->n = epoll_wait(ep, got, 4, WAIT_MS);
		close(ep);
	} else {
		struct pollfd p = { .fd = w->fd, .events = POLLIN };
		w->n = poll(&p, 1, WAIT_MS);
	}
	w->cpu = clock_s(CLOCK_THREAD_CPUTIME_ID) - c0;
	w->wall = clock_s(CLOCK_MONOTONIC) - t0;
	return NULL;
}

/* Changes the waiters do not watch: a pipe of its own written and read
 * back as fast as it goes, until told to stop (each write and read is a
 * change the kernel announces to its event queues). */
static volatile int churn_stop;
static unsigned long churned;
static void *churn_thread(void *arg)
{
	int p[2];
	char c = 'x';

	(void)arg;
	if (pipe(p) != 0)
		return NULL;
	while (!churn_stop) {
		if (write(p[1], &c, 1) == 1 && read(p[0], &c, 1) == 1)
			churned++;
	}
	close(p[0]);
	close(p[1]);
	return NULL;
}

/* Waits in n threads at once, one descriptor each; each must time out
 * (0 events) having used under MOST_PCT of the time it waited. */
static void run(const char *what, enum how how, const int *fds, int n)
{
	struct waiter w[4];
	pthread_t t[4];
	char line[200];

	for (int i = 0; i < n; i++) {
		w[i] = (struct waiter){ .how = how, .fd = fds[i] };
		pthread_create(&t[i], NULL, wait_thread, &w[i]);
	}
	for (int i = 0; i < n; i++)
		pthread_join(t[i], NULL);
	for (int i = 0; i < n; i++) {
		double pct = w[i].wall > 0 ? 100.0 * w[i].cpu / w[i].wall : 100.0;
		snprintf(line, sizeof line, "%s, thread %d of %d: timed out (%d) after %.2f s, "
		         "%.3f s of processor (%.1f%%)", what, i + 1, n, w[i].n, w[i].wall,
		         w[i].cpu, pct);
		if (w[i].n == 0 && w[i].wall >= WAIT_MS / 1000.0 * 0.9 && pct < MOST_PCT)
			printf("ok   %s\n", line);
		else {
			printf("FAIL %s\n", line);
			fails++;
		}
	}
}

/* A connected TCP pair on the loopback, idle: *a the client, *b the
 * server's end. */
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

int main(int argc, char **argv)
{
	int p[2], q[2], s[4];
	bool have_tcp;

	/* A file to write to instead of standard output (a desktop's task
	 * window takes that). */
	if (argc > 1 && freopen(argv[1], "w", stdout) == NULL)
		return 1;
	setvbuf(stdout, NULL, _IOLBF, 0);
	if (pipe(p) != 0 || pipe(q) != 0) {
		printf("FAIL pipe (errno %d)\n", errno);
		return 1;
	}
	have_tcp = tcp_pair(&s[0], &s[1]) == 0 && tcp_pair(&s[2], &s[3]) == 0;
	if (!have_tcp)
		printf("FAIL TCP loopback pairs (errno %d)\n", errno), fails++;

	for (int busy = 0; busy < 2; busy++) {
		pthread_t churn;
		char what[100];
		const char *also = busy ? " while another thread changes other descriptors" : "";
		int pipes[2] = { p[0], q[0] }, socks[2] = { have_tcp ? s[0] : -1, have_tcp ? s[2] : -1 };

		churn_stop = 0;
		churned = 0;
		if (busy)
			pthread_create(&churn, NULL, churn_thread, NULL);
		snprintf(what, sizeof what, "epoll_wait, idle pipe%s", also);
		run(what, BY_EPOLL, pipes, 1);
		snprintf(what, sizeof what, "poll, idle pipe%s", also);
		run(what, BY_POLL, pipes, 1);
		snprintf(what, sizeof what, "epoll_wait, idle pipes in two threads%s", also);
		run(what, BY_EPOLL, pipes, 2);
		if (have_tcp) {
			snprintf(what, sizeof what, "epoll_wait, idle TCP sockets in two threads%s", also);
			run(what, BY_EPOLL, socks, 2);
			snprintf(what, sizeof what, "poll, idle TCP socket%s", also);
			run(what, BY_POLL, socks, 1);
		}
		if (busy) {
			churn_stop = 1;
			pthread_join(churn, NULL);
			printf("     (the other thread made %lu changes)\n", churned);
		}
	}
	printf("%d failures\n", fails);
	return fails;
}
