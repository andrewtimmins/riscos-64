/* ctty: TIOCSCTTY and TIOCNOTTY succeed on a pseudo-terminal's terminal
 * end (in a new session, as a terminal emulator's child takes it) and are
 * ENOTTY on a file; login_tty works.  TIOCNOTTY by a session's leader
 * sends its terminal's foreground group SIGHUP, as Linux's does, so the
 * child ignores it. */
#define _GNU_SOURCE
#include "common.h"
#include <errno.h>
#include <pty.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <utmp.h>

int main(int argc, char **argv)
{
	char name[700];
	int m, s, s0, fd, st;
	pid_t c;

	test_start(argc, argv);
	m = posix_openpt(O_RDWR | O_NOCTTY);
	CHECK(m >= 0);
	CHECK(grantpt(m) == 0 && unlockpt(m) == 0);
	/* The terminal end kept open here, as a terminal emulator keeps it
	 * (since 20/11/2026 it may also be closed and opened again). */
	s0 = open(ptsname(m), O_RDWR | O_NOCTTY);
	CHECK(s0 >= 0);
	c = fork();
	if (c == 0) {
		int ok = setsid() > 0;
		signal(SIGHUP, SIG_IGN);
		s = open(ptsname(m), O_RDWR);
		ok = ok && s >= 0 && ioctl(s, TIOCSCTTY, 0) == 0 && ioctl(s, TIOCNOTTY) == 0;
		_exit(ok ? 0 : 1);
	}
	CHECK(c > 0 && waitpid(c, &st, 0) == c && WIFEXITED(st) && WEXITSTATUS(st) == 0);
	printf("TIOCSCTTY, TIOCNOTTY on the terminal end in a new session: 0\n");
	c = fork();
	if (c == 0) {
		s = open(ptsname(m), O_RDWR);
		if (s < 0) _exit(2);
		if (login_tty(s) != 0) _exit(3);
		_exit(isatty(0) && isatty(1) && isatty(2) ? 0 : 4);
	}
	CHECK(c > 0 && waitpid(c, &st, 0) == c && WIFEXITED(st));
	if (WEXITSTATUS(st) != 0) printf("login_tty child: %d (2 reopen, 3 login_tty, 4 isatty)\n", WEXITSTATUS(st));
	CHECK(WEXITSTATUS(st) == 0);
	printf("login_tty: works\n");
	snprintf(name, sizeof name, "%s/ctty.tmp", test_dir);
	fd = open(name, O_RDWR | O_CREAT | O_TRUNC, 0644);
	CHECK(fd >= 0 && ioctl(fd, TIOCSCTTY, 0) == -1 && errno == ENOTTY);
	close(fd); unlink(name); close(s0); close(m);
	printf("a file: ENOTTY\n");
	return test_end("t_ctty");
}
