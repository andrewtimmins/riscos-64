/* One wait over a socket and the kernel's own descriptors together, as
 * curl waits on its connection and its wakeup event counter: poll and
 * select over a loopback TCP socket, an eventfd, a pipe and a file.
 * Nothing ready waits the whole timeout; the event counter written by
 * another thread wakes a wait that also holds the socket, and the
 * socket written by another thread wakes one that also holds the event
 * counter.  Until the kernel's queues held sockets beside its own
 * descriptors (OS_Descriptor 20), such a poll gave ENOSYS
 * (reports/sdk3-report.md). */
#include "common.h"
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <stdint.h>
#include <sys/eventfd.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <time.h>

#define DELAY_MS 100
#define SLACK_MS 80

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

struct later { int fd; int event; };

static void *write_later(void *arg)
{
	struct later *l = arg;
	sleep_ms(DELAY_MS);
	if (l->event) {
		uint64_t one = 1;
		if (write(l->fd, &one, 8) != 8) return (void *)1;
	} else if (write(l->fd, "ping", 4) != 4)
		return (void *)1;
	return NULL;
}

int main(int argc, char **argv)
{
	struct sockaddr_in at = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
	socklen_t len = sizeof at;
	int ls, client, server, ev, pp[2], file, r;
	struct pollfd set[4];
	struct later l;
	pthread_t th;
	fd_set rd;
	struct timeval tv;
	int64_t t0, took;
	uint64_t got;
	char path[600], b[8];

	test_start(argc, argv);
	ls = socket(AF_INET, SOCK_STREAM, 0);
	CHECK(ls >= 0);
	CHECK(bind(ls, (struct sockaddr *)&at, sizeof at) == 0);
	CHECK(listen(ls, 4) == 0);
	CHECK(getsockname(ls, (struct sockaddr *)&at, &len) == 0);
	client = socket(AF_INET, SOCK_STREAM, 0);
	CHECK(client >= 0);
	CHECK(connect(client, (struct sockaddr *)&at, sizeof at) == 0);
	server = accept(ls, NULL, NULL);
	CHECK(server >= 0);
	ev = eventfd(0, EFD_CLOEXEC);
	CHECK(ev >= 0);
	CHECK(pipe(pp) == 0);
	snprintf(path, sizeof path, "%s/pollmix.tmp", test_dir);
	file = open(path, O_RDWR | O_CREAT | O_TRUNC, 0644);
	CHECK(file >= 0);

	/* 1. The socket and the event counter, nothing ready: the whole wait. */
	set[0] = (struct pollfd){ .fd = server, .events = POLLIN };
	set[1] = (struct pollfd){ .fd = ev, .events = POLLIN };
	t0 = now_ms();
	r = poll(set, 2, 200);
	took = now_ms() - t0;
	if (r != 0) printf("poll gave %d (%s)\n", r, r < 0 ? strerror(errno) : "ready");
	CHECK(r == 0);
	CHECK(took >= 190);
	printf("poll: a socket and an event counter, nothing ready, waited the whole time\n");

	/* 2. The event counter wakes it. */
	l = (struct later){ .fd = ev, .event = 1 };
	CHECK(pthread_create(&th, NULL, write_later, &l) == 0);
	set[0].revents = set[1].revents = 0;
	t0 = now_ms();
	r = poll(set, 2, 3000);
	took = now_ms() - t0;
	CHECK(r == 1 && set[1].revents == POLLIN && set[0].revents == 0);
	CHECK(took >= DELAY_MS - 10 && took < DELAY_MS + SLACK_MS + 200);
	pthread_join(th, NULL);
	CHECK(read(ev, &got, 8) == 8 && got == 1);
	printf("poll: the event counter woke the wait beside the socket\n");

	/* 3. The socket wakes it. */
	l = (struct later){ .fd = client, .event = 0 };
	CHECK(pthread_create(&th, NULL, write_later, &l) == 0);
	set[0].revents = set[1].revents = 0;
	t0 = now_ms();
	r = poll(set, 2, 3000);
	took = now_ms() - t0;
	CHECK(r == 1 && set[0].revents == POLLIN && set[1].revents == 0);
	CHECK(took >= DELAY_MS - 10 && took < DELAY_MS + SLACK_MS + 200);
	pthread_join(th, NULL);
	CHECK(read(server, b, sizeof b) == 4);
	printf("poll: the socket woke the wait beside the event counter\n");

	/* 4. All four kinds at once: the file is ready, the rest are not. */
	set[0] = (struct pollfd){ .fd = server, .events = POLLIN };
	set[1] = (struct pollfd){ .fd = ev, .events = POLLIN };
	set[2] = (struct pollfd){ .fd = pp[0], .events = POLLIN };
	set[3] = (struct pollfd){ .fd = file, .events = POLLIN };
	r = poll(set, 4, 1000);
	CHECK(r == 1 && set[3].revents == POLLIN && set[0].revents == 0 &&
	      set[1].revents == 0 && set[2].revents == 0);
	printf("poll: a socket, an event counter, a pipe and a file: the file was ready at once\n");

	/* 5. select over the same, woken by the event counter. */
	l = (struct later){ .fd = ev, .event = 1 };
	CHECK(pthread_create(&th, NULL, write_later, &l) == 0);
	FD_ZERO(&rd);
	FD_SET(server, &rd);
	FD_SET(ev, &rd);
	FD_SET(pp[0], &rd);
	tv = (struct timeval){ 3, 0 };
	t0 = now_ms();
	r = select((server > ev ? server : ev) + 1, &rd, NULL, NULL, &tv);
	took = now_ms() - t0;
	if (r < 0) printf("select: %s\n", strerror(errno));
	CHECK(r == 1 && FD_ISSET(ev, &rd) && !FD_ISSET(server, &rd) && !FD_ISSET(pp[0], &rd));
	CHECK(took >= DELAY_MS - 10);
	pthread_join(th, NULL);
	CHECK(read(ev, &got, 8) == 8 && got == 1);
	printf("select: the event counter woke a wait over a socket and a pipe\n");

	close(file);
	unlink(path);
	close(pp[0]);
	close(pp[1]);
	close(ev);
	close(server);
	close(client);
	close(ls);
	return test_end("t_pollmix");
}
