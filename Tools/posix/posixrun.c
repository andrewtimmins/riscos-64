/* posixrun: run test programs one at a time, each with a timeout, and
 * record what each did.  *WimpTask posixrun <list> <results> <seconds>
 * <log> <directory>.  <list> has "name path" lines (path a POSIX name);
 * a test whose name is already in <results> is skipped, so a run that was
 * cut short is resumed by starting it again.  Each test is a child in its
 * own process group with standard input /dev/null, standard output and
 * error appended to <log> (after a "== name" line), run in <directory>.
 * A test that SIGKILL does not end within 15 s is recorded HUNG with code 9
 * and the runner stops (marker line posixrun-stopped WEDGED), leaving it.  A result line is "name RESULT code seconds", written and flushed before
 * the next test starts: RESULT is by the suite's own codes PASS (0), FAIL
 * (1), UNRESOLVED (2), UNSUPPORTED (4), UNTESTED (5); HUNG (killed at the
 * timeout), CRASHED (ended by signal <code>), EXECFAIL (127) and EXITED
 * (any other code).  The runner takes the signals a test may send its
 * group, so one that kills "everyone" does not end the run.  If the file
 * <results>.stop exists the runner ends before the next test. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static void ignore(int sig) { (void)sig; }

static double now(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

static int done_before(const char *results, const char *name)
{
	FILE *f = fopen(results, "r");
	char line[512];
	size_t n = strlen(name);
	int found = 0;

	if (!f) return 0;
	while (fgets(line, sizeof line, f))
		if (strncmp(line, name, n) == 0 && line[n] == ' ') { found = 1; break; }
	fclose(f);
	return found;
}

static void record(const char *results, const char *name, const char *what, int code, double secs)
{
	char line[600];
	int fd = open(results, O_WRONLY | O_CREAT | O_APPEND, 0644);
	int n = snprintf(line, sizeof line, "%s %s %d %.2f\n", name, what, code, secs);

	if (fd >= 0) {
		if (write(fd, line, n) < 0) { /* nothing to be done */ }
		fsync(fd);
		close(fd);
	}
}

int main(int argc, char **argv)
{
	FILE *list;
	char line[1024];
	int timeout, total = 0, ran = 0;
	static const int sigs[] = { SIGTERM, SIGHUP, SIGINT, SIGUSR1, SIGUSR2, SIGALRM, SIGPIPE, SIGQUIT };

	if (argc != 6) return 2;
	timeout = atoi(argv[3]);
	for (unsigned i = 0; i < sizeof sigs / sizeof sigs[0]; i++) signal(sigs[i], ignore);
	list = fopen(argv[1], "r");
	if (!list) { record(argv[2], "posixrun", "NOLIST", errno, 0); return 1; }
	while (fgets(line, sizeof line, list)) {
		char *name = line, *path, *e;
		pid_t child;
		double t0, secs;
		int status = 0, hung = 0, wedged = 0, logfd;

		total++;
		{
			char stop[600];
			snprintf(stop, sizeof stop, "%s.stop", argv[2]);
			if (access(stop, F_OK) == 0) { record(argv[2], "posixrun-stopped", "STOP", 0, 0); return 0; }
		}
		path = strchr(line, ' ');
		if (!path) continue;
		*path++ = 0;
		if ((e = strchr(path, '\n')) != NULL) *e = 0;
		if (done_before(argv[2], name)) continue;
		logfd = open(argv[4], O_WRONLY | O_CREAT | O_APPEND, 0644);
		if (logfd >= 0) {
			char hdr[300];
			int n = snprintf(hdr, sizeof hdr, "== %s\n", name);
			if (write(logfd, hdr, n) < 0) { /* nothing */ }
		}
		t0 = now();
		child = fork();
		if (child == 0) {
			int nul = open("/dev/null", O_RDONLY);
			setpgid(0, 0);
			if (nul >= 0) dup2(nul, 0);
			if (logfd >= 0) { dup2(logfd, 1); dup2(logfd, 2); }
			if (chdir(argv[5]) != 0) { /* run where we are */ }
			execl(path, path, (char *)NULL);
			_exit(127);
		}
		if (logfd >= 0) close(logfd);
		if (child < 0) { record(argv[2], name, "EXECFAIL", -errno, 0); continue; }
		for (;;) {
			pid_t got = waitpid(child, &status, WNOHANG);
			if (got == child) break;
			if (got < 0 && errno != EINTR) { status = 0; break; }
			if (now() - t0 > timeout) {
				hung = 1;
				kill(-child, SIGKILL);
				kill(child, SIGKILL);
				for (int i = 0; i < 1500; i++) {	/* up to 15 s for it to go */
					struct timespec ts = { 0, 10000000 };
					pid_t got = waitpid(child, &status, WNOHANG);
					if (got == child) break;
					if (got < 0 && errno != EINTR) break;
					nanosleep(&ts, NULL);
					if (i == 1499) wedged = 1;
				}
				break;
			}
			{
				struct timespec ts = { 0, 10000000 };
				nanosleep(&ts, NULL);
			}
		}
		secs = now() - t0;
		kill(-child, SIGKILL);	/* anything it left behind in its group */
		ran++;
		if (wedged) {
			/* SIGKILL did not end it: leave it, and stop, for a reboot */
			record(argv[2], name, "HUNG", 9, secs);
			record(argv[2], "posixrun-stopped", "WEDGED", 0, 0);
			return 1;
		}
		if (hung) record(argv[2], name, "HUNG", 0, secs);
		else if (WIFSIGNALED(status)) record(argv[2], name, "CRASHED", WTERMSIG(status), secs);
		else {
			int c = WEXITSTATUS(status);
			const char *w = c == 0 ? "PASS" : c == 1 ? "FAIL" : c == 2 ? "UNRESOLVED" :
			    c == 4 ? "UNSUPPORTED" : c == 5 ? "UNTESTED" : c == 127 ? "EXECFAIL" : "EXITED";
			record(argv[2], name, w, c, secs);
		}
	}
	fclose(list);
	{
		char msg[64];
		snprintf(msg, sizeof msg, "%d listed, %d run", total, ran);
		record(argv[2], "posixrun-finished", msg, 0, 0);
	}
	return 0;
}
