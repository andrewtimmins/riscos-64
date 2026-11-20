/* jobctl: job control on a pseudo-terminal, as an interactive shell uses
 * it (bash -i under a terminal emulator).  A session's leader takes the
 * terminal end as its controlling terminal by opening it; its foreground
 * group is per terminal (tcgetpgrp, tcsetpgrp, tcgetsid); a background
 * group is stopped by SIGTTOU for a write with TOSTOP and goes ahead when
 * it ignores SIGTTOU; a read from the background with SIGTTIN ignored or
 * blocked is EIO; Ctrl-Z typed at the master stops the foreground group
 * with SIGTSTP, and Ctrl-C ends it with SIGINT, though it is not reading;
 * another session's task is refused the terminal. */
#define _GNU_SOURCE
#include "common.h"
#include <errno.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>

static char name[700];
static int m;
static pid_t top_group;

#define STEP(cond, code) do { if (!(cond)) _exit(code); } while (0)

/* A background group's task: the checks that do not stop it. */
static void background_checks(int s)
{
	struct termios t;
	char c;

	STEP(setpgid(0, 0) == 0, 20);
	STEP(tcgetpgrp(s) != getpgrp(), 21);
	/* SIGTTOU ignored: tcsetattr from the background goes ahead, and so
	 * does a write with TOSTOP set. */
	signal(SIGTTOU, SIG_IGN);
	STEP(tcgetattr(s, &t) == 0, 22);
	t.c_lflag |= TOSTOP;
	STEP(tcsetattr(s, TCSANOW, &t) == 0, 23);
	STEP(write(s, "x", 1) == 1, 24);
	/* SIGTTIN ignored, then blocked: a read is EIO. */
	signal(SIGTTIN, SIG_IGN);
	errno = 0;
	STEP(read(s, &c, 1) == -1 && errno == EIO, 25);
	signal(SIGTTIN, SIG_DFL);
	{
		sigset_t b;
		sigemptyset(&b);
		sigaddset(&b, SIGTTIN);
		sigprocmask(SIG_BLOCK, &b, NULL);
		errno = 0;
		STEP(read(s, &c, 1) == -1 && errno == EIO, 26);
	}
	/* A group of another session (the test's own): refused, EPERM; its
	 * leader's group: taken, from the background, with SIGTTOU ignored. */
	errno = 0;
	STEP(tcsetpgrp(s, top_group) == -1 && errno == EPERM, 27);
	STEP(tcsetpgrp(s, getpgid(getppid())) == 0, 28);
	_exit(0);
}

/* The session's leader: the shell. */
static int leader(void)
{
	int s, st;
	pid_t c, me = getpid();
	sigset_t ttou;

	STEP(setsid() == me, 2);
	s = open(name, O_RDWR);                 /* no O_NOCTTY: it becomes the ctty */
	STEP(s >= 0, 3);
	STEP(tcgetpgrp(s) == me, 4);
	STEP(tcgetsid(s) == me, 5);
	STEP(ioctl(s, TIOCSCTTY, 0) == 0, 6);   /* its own already */

	/* A task in a session of its own is not on this terminal's session. */
	c = fork();
	if (c == 0) {
		STEP(setsid() > 0, 1);
		errno = 0;
		STEP(tcgetpgrp(s) == -1 && errno == ENOTTY, 2);
		errno = 0;
		STEP(ioctl(s, TIOCSCTTY, 0) == -1 && errno == EPERM, 3);
		_exit(0);
	}
	STEP(c > 0 && waitpid(c, &st, 0) == c && WIFEXITED(st), 7);
	if (WEXITSTATUS(st) != 0) _exit(40 + WEXITSTATUS(st));

	c = fork();
	if (c == 0) background_checks(s);
	STEP(c > 0 && waitpid(c, &st, 0) == c && WIFEXITED(st), 8);
	if (WEXITSTATUS(st) != 0) _exit(WEXITSTATUS(st));
	/* That child left TOSTOP set and made the leader's group the
	 * foreground (tcsetpgrp to its parent's group). */
	STEP(tcgetpgrp(s) == me, 9);

	/* A background job writing with TOSTOP and SIGTTOU at its default is
	 * stopped by SIGTTOU; brought to the foreground and continued, its
	 * write goes ahead. */
	c = fork();
	if (c == 0) {
		setpgid(0, 0);
		STEP(write(s, "y", 1) == 1, 1);
		_exit(0);
	}
	setpgid(c, c);
	STEP(waitpid(c, &st, WUNTRACED) == c, 10);
	if (!WIFSTOPPED(st) || WSTOPSIG(st) != SIGTTOU) _exit(11);
	STEP(tcsetpgrp(s, c) == 0, 12);
	STEP(kill(-c, SIGCONT) == 0, 13);
	STEP(waitpid(c, &st, 0) == c && WIFEXITED(st) && WEXITSTATUS(st) == 0, 14);
	/* The shell is in the background now: it takes the terminal back as
	 * bash does, with SIGTTOU blocked. */
	sigemptyset(&ttou);
	sigaddset(&ttou, SIGTTOU);
	sigprocmask(SIG_BLOCK, &ttou, NULL);
	STEP(tcsetpgrp(s, me) == 0, 15);
	STEP(tcgetpgrp(s) == me, 16);

	/* Ctrl-Z typed at the master stops the foreground job, which is not
	 * reading. */
	c = fork();
	if (c == 0) {
		setpgid(0, 0);
		for (;;) pause();
	}
	setpgid(c, c);
	STEP(tcsetpgrp(s, c) == 0, 17);
	STEP(write(m, "\032", 1) == 1, 18);
	STEP(waitpid(c, &st, WUNTRACED) == c, 19);
	if (!WIFSTOPPED(st) || WSTOPSIG(st) != SIGTSTP) _exit(30);
	/* fg: continued in the foreground; then Ctrl-C ends it. */
	STEP(kill(-c, SIGCONT) == 0, 31);
	STEP(waitpid(c, &st, WCONTINUED) == c && WIFCONTINUED(st), 32);
	STEP(write(m, "\003", 1) == 1, 33);
	STEP(waitpid(c, &st, 0) == c, 34);
	if (!WIFSIGNALED(st) || WTERMSIG(st) != SIGINT) _exit(35);
	STEP(tcsetpgrp(s, me) == 0, 36);
	_exit(0);
}

int main(int argc, char **argv)
{
	int st = -1, s0;
	pid_t c;

	test_start(argc, argv);
	top_group = getpgrp();
	m = posix_openpt(O_RDWR | O_NOCTTY);
	CHECK(m >= 0);
	CHECK(grantpt(m) == 0 && unlockpt(m) == 0);
	snprintf(name, sizeof name, "%s", ptsname(m));
	/* Opened with O_NOCTTY: no controlling terminal taken. */
	s0 = open(name, O_RDWR | O_NOCTTY);
	CHECK(s0 >= 0);
	errno = 0;
	CHECK(tcgetsid(s0) == -1 && errno == ENOTTY);
	printf("an open with O_NOCTTY: no controlling terminal\n");
	fflush(stdout);
	c = fork();
	if (c == 0) {
		close(s0);
		leader();
	}
	CHECK(c > 0 && waitpid(c, &st, 0) == c);
	if (!WIFEXITED(st) || WEXITSTATUS(st) != 0)
		printf("the leader: %s %d\n", WIFEXITED(st) ? "exit" : "signal",
		       WIFEXITED(st) ? WEXITSTATUS(st) : WTERMSIG(st));
	CHECK(WIFEXITED(st) && WEXITSTATUS(st) == 0);
	printf("session, foreground group, TOSTOP, SIGTTIN, SIGTTOU, Ctrl-Z, Ctrl-C: as Linux\n");
	/* The leader has ended: the terminal is no session's again. */
	errno = 0;
	CHECK(tcgetsid(s0) == -1 && errno == ENOTTY);
	printf("the leader ended: the terminal is no session's\n");
	close(s0);
	close(m);
	return test_end("t_jobctl");
}
