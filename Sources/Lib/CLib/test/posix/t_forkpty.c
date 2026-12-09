/* forkpty: openpty and forkpty work (they ask the pseudo-terminal's number
 * with ioctl(TIOCGPTN), whose request has its top bit set: until
 * 09/12/2026 that came to CLib sign-extended and was ENOTTY, and Visual
 * Studio Code's terminal, node-pty's forkpty, could not start).  The
 * child's terminal is the new one, with the size and modes asked for, and
 * what it writes is read from the master; with every signal blocked and
 * another thread running, as node-pty calls it. */
#define _GNU_SOURCE
#include "common.h"
#include <errno.h>
#include <pty.h>
#include <pthread.h>
#include <signal.h>
#include <termios.h>
#include <sys/ioctl.h>
#include <sys/wait.h>

static void *idle(void *a) { (void)a; pause(); return NULL; }

int main(int argc, char **argv)
{
	struct termios t;
	struct winsize w = { 31, 97, 0, 0 }, got;
	sigset_t all, old, none;
	int m = -1, s = -1, n = -1, status = 0;
	char name[64] = "", buf[256];
	ssize_t k, total = 0;
	pthread_t th;
	pid_t pid;

	test_start(argc, argv);
	CHECK(openpty(&m, &s, name, NULL, NULL) == 0);
	CHECK(strncmp(name, "/dev/pts/", 9) == 0);
	CHECK(ioctl(m, TIOCGPTN, &n) == 0 && n == atoi(name + 9));
	CHECK(isatty(s) && ptsname(m) != NULL && strcmp(ptsname(m), name) == 0);
	close(m); close(s);
	printf("openpty: a master and its /dev/pts end, ioctl(TIOCGPTN) and ptsname agreeing\n");
	fflush(stdout);                         /* not the child's to say again */

	memset(&t, 0, sizeof t);
	t.c_iflag = ICRNL | IXON; t.c_oflag = OPOST | ONLCR;
	t.c_cflag = CREAD | CS8 | HUPCL; t.c_lflag = ICANON | ISIG | IEXTEN | ECHO | ECHOE | ECHOK;
	cfsetispeed(&t, B38400); cfsetospeed(&t, B38400);
	CHECK(pthread_create(&th, NULL, idle, NULL) == 0);
	sigfillset(&all);
	pthread_sigmask(SIG_SETMASK, &all, &old);
	pid = forkpty(&m, NULL, &t, &w);
	if (pid == 0) {
		sigemptyset(&none);
		sigprocmask(SIG_SETMASK, &none, NULL);
		if (isatty(0) && isatty(1) && ioctl(0, TIOCGWINSZ, &got) == 0)
			printf("child: a terminal of %d by %d\n", got.ws_col, got.ws_row);
		else
			printf("child: no terminal\n");
		fflush(stdout);
		_exit(7);
	}
	pthread_sigmask(SIG_SETMASK, &old, NULL);
	CHECK(pid > 0);
	if (pid < 0) printf("forkpty: errno %d\n", errno);
	while (pid > 0 && total < (ssize_t)sizeof buf - 1 && (k = read(m, buf + total, sizeof buf - 1 - (size_t)total)) > 0) {
		total += k;
		if (memchr(buf, '\n', (size_t)total)) break;
	}
	buf[total] = 0;
	for (char *p = buf; *p; p++) if (*p == '\r' || *p == '\n') *p = 0;
	if (pid > 0) CHECK(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 7);
	printf("forkpty: %s\n", buf);
	return test_end("t_forkpty");
}
