/* ptyout: a pseudo-terminal's output processing (c_oflag), as Linux does
 * it for a new pty: OPOST and ONLCR on, so a newline the program writes
 * reaches the master as CR LF; without OPOST, as written; OCRNL makes a
 * CR a newline; a /dev/ptmx pty's VINTR is ^C.  A task window's pty
 * (OS_Descriptor 18, PtyCreate) has no output processing in the kernel,
 * whatever its c_oflag says: the window does it.  And reopening the terminal end after its last close
 * while the master stays open, as Linux allows. */
#define _GNU_SOURCE
#include "common.h"
#include <errno.h>
#include <poll.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <termios.h>

#include "kernel.h"
#include "swis.h"

/* What the master has to read within a second, up to want bytes. */
static int drain(int m, char *buf, int want)
{
	int got = 0;
	while (got < want) {
		struct pollfd p = { .fd = m, .events = POLLIN };
		int n;
		if (poll(&p, 1, 1000) <= 0 || !(p.revents & POLLIN)) break;
		n = read(m, buf + got, want - got);
		if (n <= 0) break;
		got += n;
	}
	return got;
}

static void show(const char *what, const char *buf, int n)
{
	printf("%s:", what);
	for (int i = 0; i < n; i++) printf(" %02x", (unsigned char)buf[i]);
	printf("\n");
}

int main(int argc, char **argv)
{
	char buf[64], name[700];
	struct termios t;
	int m, s, n;

	test_start(argc, argv);
	m = posix_openpt(O_RDWR | O_NOCTTY);
	CHECK(m >= 0);
	CHECK(grantpt(m) == 0 && unlockpt(m) == 0);
	snprintf(name, sizeof name, "%s", ptsname(m));
	s = open(name, O_RDWR | O_NOCTTY);
	CHECK(s >= 0);
	CHECK(tcgetattr(s, &t) == 0);
	printf("new pty: OPOST %d ONLCR %d VINTR %d\n", !!(t.c_oflag & OPOST),
	       !!(t.c_oflag & ONLCR), t.c_cc[VINTR]);

	CHECK(write(s, "a\nb\n", 4) == 4);
	n = drain(m, buf, 6);
	show("a\\nb\\n with ONLCR", buf, n);

	t.c_oflag &= ~OPOST;
	CHECK(tcsetattr(s, TCSANOW, &t) == 0);
	CHECK(write(s, "c\n", 2) == 2);
	n = drain(m, buf, 2);
	show("c\\n without OPOST", buf, n);

	t.c_oflag = OPOST | OCRNL;
	CHECK(tcsetattr(s, TCSANOW, &t) == 0);
	CHECK(write(s, "d\r", 2) == 2);
	n = drain(m, buf, 2);
	show("d\\r with OCRNL", buf, n);

	/* No echo from here, so the master reads only what is written. */
	t.c_oflag = OPOST | ONLCR;
	t.c_lflag &= ~ECHO;
	CHECK(tcsetattr(s, TCSANOW, &t) == 0);

	/* The terminal end closed, then opened again: the pair stays while
	 * the master does, and works as before. */
	close(s);
	s = open(name, O_RDWR | O_NOCTTY);
	CHECK(s >= 0);
	if (s >= 0) {
		CHECK(isatty(s));
		CHECK(write(s, "e\n", 2) == 2);
		n = drain(m, buf, 3);
		show("reopened, e\\n", buf, n);
		CHECK(write(m, "f\n", 2) == 2);
		n = read(s, buf, sizeof buf);
		show("reopened, typed f", buf, n > 0 ? n : 0);
		close(s);
	}
	/* And once more, from a child, as a terminal emulator's shell is. */
	{
		pid_t c = fork();
		int st = -1;
		if (c == 0) {
			int fd = open(name, O_RDWR | O_NOCTTY);
			_exit(fd >= 0 && write(fd, "g", 1) == 1 ? 0 : 1);
		}
		CHECK(c > 0 && waitpid(c, &st, 0) == c && WIFEXITED(st) && WEXITSTATUS(st) == 0);
		n = drain(m, buf, 1);
		show("reopened by a child, g", buf, n);
	}
	close(m);

	/* A task window's pty: bytes reach the master as written. */
	{
		int pair[2] = { -1, -1 };
		if (_swix(OS_Descriptor, _INR(0, 2), 18L, pair, 0L) == NULL) {
			CHECK(write(pair[1], "h\n", 2) == 2);
			n = drain(pair[0], buf, 3);
			show("PtyCreate, h\\n", buf, n);
			close(pair[1]);
			close(pair[0]);
		} else {
			CHECK(0);
		}
	}
	/* Its master gone too: the terminal end is not there any more. */
	errno = 0;
	s = open(name, O_RDWR | O_NOCTTY);
	printf("after the master closed: %s\n", s < 0 ? "gone" : "still there");
	if (s >= 0) close(s);
	return test_end("t_ptyout");
}
