/* A socket fetch: HTTP/1.0 GETs from a server on the build machine
 * (argv[2], a dotted address, and argv[3], a port), through the
 * Internet module; the status line, and each body's length and CRC-32. */
#include "common.h"
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <stdint.h>
#include <sys/socket.h>

static uint32_t crc32_of(const unsigned char *p, size_t n)
{
	uint32_t c = 0xffffffffu;
	for (size_t i = 0; i < n; i++) {
		c ^= p[i];
		for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xedb88320u & -(c & 1));
	}
	return ~c;
}

static void fetch(const char *address, int port, const char *path)
{
	struct sockaddr_in to = { .sin_family = AF_INET, .sin_port = htons((uint16_t)port) };
	static unsigned char reply[4 << 20];
	size_t got = 0;
	char request[256];
	int s, one = 1;
	unsigned char *body;

	CHECK(inet_pton(AF_INET, address, &to.sin_addr) == 1);
	s = socket(AF_INET, SOCK_STREAM, 0);
	CHECK(s >= 0);
	if (s < 0) return;
	CHECK(setsockopt(s, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one) == 0);
	if (connect(s, (struct sockaddr *)&to, sizeof to) != 0) {
		printf("connect: %s\n", strerror(errno));
		CHECK(0);
		close(s);
		return;
	}
	snprintf(request, sizeof request, "GET %s HTTP/1.0\r\nHost: %s\r\n\r\n", path, address);
	CHECK(send(s, request, strlen(request), 0) == (ssize_t)strlen(request));
	for (;;) {
		struct pollfd p = { .fd = s, .events = POLLIN };
		ssize_t n;
		CHECK(poll(&p, 1, 10000) == 1);
		n = recv(s, reply + got, sizeof reply - got, 0);
		if (n <= 0) break;
		got += (size_t)n;
	}
	CHECK(close(s) == 0);
	body = (unsigned char *)strstr((char *)reply, "\r\n\r\n");
	CHECK(body != NULL);
	if (!body) return;
	*strstr((char *)reply, "\r\n") = 0;
	body += 4;
	printf("%s: %s, body %zu bytes, CRC-32 %08x\n", path, (char *)reply,
	       got - (size_t)(body - reply), crc32_of(body, got - (size_t)(body - reply)));
}

int main(int argc, char **argv)
{
	test_start(argc, argv);
	if (argc < 4) {
		printf("usage: t_socket <output> <address> <port>\n");
		return 1;
	}
	{
		struct sockaddr_in to = { .sin_family = AF_INET };
		int s = socket(AF_INET6, SOCK_STREAM, 0);
		CHECK(s < 0 && errno == EAFNOSUPPORT);
		(void)to;
	}
	{
		/* Linux's option numbers and answers (perl's t/io/socket):
		 * IP_TTL reads back what was set; SO_SNDBUF reads back twice
		 * what was set. */
		int s = socket(AF_INET, SOCK_STREAM, 0), v = 0, ttl = 7, size = 32768;
		socklen_t len = sizeof v;
		CHECK(s >= 0);
		CHECK(getsockopt(s, IPPROTO_IP, IP_TTL, &v, &len) == 0 && v == 64);
		CHECK(setsockopt(s, IPPROTO_IP, IP_TTL, &ttl, sizeof ttl) == 0);
		len = sizeof v;
		CHECK(getsockopt(s, IPPROTO_IP, IP_TTL, &v, &len) == 0 && v == 7);
		CHECK(setsockopt(s, SOL_SOCKET, SO_SNDBUF, &size, sizeof size) == 0);
		len = sizeof v;
		CHECK(getsockopt(s, SOL_SOCKET, SO_SNDBUF, &v, &len) == 0 && v == 65536);
		close(s);
	}
	fetch(argv[2], atoi(argv[3]), "/hello.txt");
	fetch(argv[2], atoi(argv[3]), "/random.bin");
	return test_end("t_socket");
}
