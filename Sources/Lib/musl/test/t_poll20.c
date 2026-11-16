/* Twenty loopback TCP connections polled at once: each client writes
 * its number, one poll over the twenty server ends finds them as they
 * come, each is echoed, one poll over the twenty clients collects the
 * echoes; then a poll over all forty-one with nothing to do waits its
 * whole timeout.  What a server with many connections does. */
#include "common.h"
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdint.h>
#include <sys/socket.h>
#include <time.h>

#define N 20

static int64_t now_ms(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

int main(int argc, char **argv)
{
	struct sockaddr_in at = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
	socklen_t len = sizeof at;
	int ls, client[N], server[N], heard[N], echoed[N], rounds = 0;
	struct pollfd set[2 * N + 1];
	int64_t t0;

	test_start(argc, argv);
	CHECK((ls = socket(AF_INET, SOCK_STREAM, 0)) >= 0);
	CHECK(bind(ls, (struct sockaddr *)&at, sizeof at) == 0);
	CHECK(listen(ls, N) == 0);
	CHECK(getsockname(ls, (struct sockaddr *)&at, &len) == 0);

	/* The connections, one at a time, without blocking. */
	for (int i = 0; i < N; i++) {
		struct pollfd p = { .fd = ls, .events = POLLIN };
		int err = -1, r;
		socklen_t elen = sizeof err;
		client[i] = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
		CHECK(client[i] >= 0);
		r = connect(client[i], (struct sockaddr *)&at, sizeof at);
		CHECK(r == 0 || errno == EINPROGRESS);
		CHECK(poll(&p, 1, 3000) == 1);
		server[i] = accept(ls, NULL, NULL);
		CHECK(server[i] >= 0);
		p = (struct pollfd){ .fd = client[i], .events = POLLOUT };
		CHECK(poll(&p, 1, 3000) == 1);
		CHECK(getsockopt(client[i], SOL_SOCKET, SO_ERROR, &err, &elen) == 0 && err == 0);
		heard[i] = echoed[i] = 0;
	}
	printf("%d loopback connections made\n", N);

	/* Every client writes its number; the servers are polled as one set. */
	for (int i = 0; i < N; i++) {
		char line[16];
		int n = snprintf(line, sizeof line, "client %02d\n", i);
		CHECK(write(client[i], line, (size_t)n) == n);
	}
	for (int done = 0; done < N && rounds < 200; rounds++) {
		int ready;
		for (int i = 0; i < N; i++)
			set[i] = (struct pollfd){ .fd = heard[i] ? -1 : server[i], .events = POLLIN };
		CHECK((ready = poll(set, N, 3000)) >= 1);
		if (ready < 1) break;
		for (int i = 0; i < N; i++)
			if (set[i].revents & POLLIN) {
				char line[16];
				int n = (int)read(server[i], line, sizeof line - 1), want;
				char expect[16];
				CHECK(n == 10);
				if (n < 0) continue;
				line[n] = 0;
				want = snprintf(expect, sizeof expect, "client %02d\n", i);
				CHECK(strcmp(line, expect) == 0);
				CHECK(write(server[i], line, (size_t)n) == n);
				(void)want;
				heard[i] = 1;
				done++;
			}
	}
	for (int i = 0; i < N; i++) CHECK(heard[i]);
	printf("every server end heard its client and echoed\n");

	/* The echoes, the clients polled as one set. */
	for (int done = 0, r = 0; done < N && r < 200; r++) {
		int ready;
		for (int i = 0; i < N; i++)
			set[i] = (struct pollfd){ .fd = echoed[i] ? -1 : client[i], .events = POLLIN };
		CHECK((ready = poll(set, N, 3000)) >= 1);
		if (ready < 1) break;
		for (int i = 0; i < N; i++)
			if (set[i].revents & POLLIN) {
				char line[16], expect[16];
				int n = (int)read(client[i], line, sizeof line - 1);
				CHECK(n == 10);
				if (n < 0) continue;
				line[n] = 0;
				snprintf(expect, sizeof expect, "client %02d\n", i);
				CHECK(strcmp(line, expect) == 0);
				echoed[i] = 1;
				done++;
			}
	}
	for (int i = 0; i < N; i++) CHECK(echoed[i]);
	printf("every client heard its echo\n");

	/* All forty-one, nothing to do: the whole timeout, no spinning. */
	for (int i = 0; i < N; i++) {
		set[i] = (struct pollfd){ .fd = client[i], .events = POLLIN };
		set[N + i] = (struct pollfd){ .fd = server[i], .events = POLLIN };
	}
	set[2 * N] = (struct pollfd){ .fd = ls, .events = POLLIN };
	t0 = now_ms();
	CHECK(poll(set, 2 * N + 1, 200) == 0);
	CHECK(now_ms() - t0 >= 200 && now_ms() - t0 < 3000);
	printf("a poll over all %d with nothing to do waited its whole timeout\n", 2 * N + 1);

	for (int i = 0; i < N; i++) {
		CHECK(close(client[i]) == 0);
		CHECK(close(server[i]) == 0);
	}
	CHECK(close(ls) == 0);
	return test_end("t_poll20");
}
