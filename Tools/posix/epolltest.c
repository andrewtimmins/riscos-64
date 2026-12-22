/* epolltest: epoll as Wayland's event loop, GLib (through poll), Chromium's
 * libevent and Ladybird's event loop use it.  epoll_create1 and
 * EPOLL_CLOEXEC; ADD, MOD, DEL and their errors; level and edge triggered;
 * EPOLLONESHOT; EPOLLHUP, EPOLLERR, EPOLLRDHUP; pipes, AF_UNIX and TCP
 * sockets, eventfd, timerfd and signalfd; 1000 descriptors; epoll_pwait's
 * signal mask; a descriptor closed while registered (and one kept open by
 * a dup); nested epoll; a wait in one thread woken by another (by a write
 * and by an ADD of a ready descriptor); an epoll shared with a forked
 * child.  One line per check, "ok" or "FAIL"; exit status the number of
 * failures.  Build as the suite's programs (Tools/mk/sdk.mk,
 * riscos64.specs). */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/resource.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <sys/timerfd.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static int fails;
#define CHECK(c, what) do { if (c) printf("ok   %s\n", what); \
	else { printf("FAIL %s (errno %d)\n", what, errno); fails++; } } while (0)

static int add(int ep, int fd, uint32_t ev, uint64_t data)
{
	struct epoll_event e = { .events = ev, .data.u64 = data };
	return epoll_ctl(ep, EPOLL_CTL_ADD, fd, &e);
}

static int mod(int ep, int fd, uint32_t ev, uint64_t data)
{
	struct epoll_event e = { .events = ev, .data.u64 = data };
	return epoll_ctl(ep, EPOLL_CTL_MOD, fd, &e);
}

/* One wait: the count, the first event in *out. */
static int wait1(int ep, int ms, struct epoll_event *out)
{
	struct epoll_event e[8];
	int n = epoll_wait(ep, e, 8, ms);
	if (n > 0 && out) *out = e[0];
	return n;
}

static double now(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

static volatile sig_atomic_t usr1;
static void on_usr1(int s) { (void)s; usr1++; }

struct waiter { int ep; int n; struct epoll_event e; double took; };
static void *wait_thread(void *arg)
{
	struct waiter *w = arg;
	double t0 = now();
	w->n = wait1(w->ep, 5000, &w->e);
	w->took = now() - t0;
	return NULL;
}

int main(void)
{
	int ep, p[2], n, fl;
	struct epoll_event e;
	char buf[256];
	struct rlimit rl;

	setvbuf(stdout, NULL, _IOLBF, 0);
	if (getrlimit(RLIMIT_NOFILE, &rl) == 0 && rl.rlim_cur < 1100) {
		rl.rlim_cur = rl.rlim_max < 1100 ? rl.rlim_max : 1100;
		setrlimit(RLIMIT_NOFILE, &rl);
	}

	/* 1. Creating. */
	ep = epoll_create1(EPOLL_CLOEXEC);
	CHECK(ep >= 0 && (fcntl(ep, F_GETFD) & FD_CLOEXEC), "epoll_create1(EPOLL_CLOEXEC) is close-on-exec");
	{
		int e0 = epoll_create1(0);
		CHECK(e0 >= 0 && !(fcntl(e0, F_GETFD) & FD_CLOEXEC), "epoll_create1(0) is not");
		close(e0);
		e0 = epoll_create(1);
		CHECK(e0 >= 0, "epoll_create(1)");
		close(e0);
		errno = 0;
		CHECK(epoll_create1(0x40) == -1 && errno == EINVAL, "epoll_create1 with an unknown flag: EINVAL");
		errno = 0;
		CHECK(epoll_create(0) == -1 && errno == EINVAL, "epoll_create(0): EINVAL");
	}

	/* 2. ADD, a wait, the data back. */
	CHECK(pipe(p) == 0, "pipe");
	CHECK(add(ep, p[0], EPOLLIN, 0x1122334455667788ull) == 0, "ADD the read end for EPOLLIN");
	CHECK(wait1(ep, 0, NULL) == 0, "nothing ready: 0");
	CHECK(write(p[1], "ab", 2) == 2, "write two bytes");
	n = wait1(ep, 1000, &e);
	CHECK(n == 1 && (e.events & EPOLLIN) && e.data.u64 == 0x1122334455667788ull,
	      "ready: EPOLLIN and the 64-bit data");

	/* 3. Errors. */
	errno = 0;
	CHECK(add(ep, p[0], EPOLLIN, 0) == -1 && errno == EEXIST, "ADD again: EEXIST");
	errno = 0;
	CHECK(mod(ep, p[1], EPOLLOUT, 0) == -1 && errno == ENOENT, "MOD of one not added: ENOENT");
	errno = 0;
	CHECK(epoll_ctl(ep, EPOLL_CTL_DEL, p[1], NULL) == -1 && errno == ENOENT, "DEL of one not added: ENOENT");
	errno = 0;
	CHECK(add(ep, ep, EPOLLIN, 0) == -1 && errno == EINVAL, "ADD itself: EINVAL");
	errno = 0;
	CHECK(add(ep, 999, EPOLLIN, 0) == -1 && errno == EBADF, "ADD a closed descriptor: EBADF");
	errno = 0;
	CHECK(add(p[0], p[1], EPOLLIN, 0) == -1 && errno == EINVAL, "ctl on a descriptor that is not an epoll: EINVAL");
	{
		int f = open("/tmp/epolltest.file", O_RDWR | O_CREAT | O_TRUNC, 0600);
		errno = 0;
		CHECK(f >= 0 && add(ep, f, EPOLLIN, 0) == -1 && errno == EPERM, "ADD an ordinary file: EPERM");
		if (f >= 0) close(f);
		unlink("/tmp/epolltest.file");
	}
	errno = 0;
	CHECK(epoll_wait(ep, &e, 0, 0) == -1 && errno == EINVAL, "maxevents 0: EINVAL");

	/* 4. Level triggered: reported until read. */
	CHECK(wait1(ep, 0, NULL) == 1, "level: still ready without a read");
	CHECK(read(p[0], buf, sizeof buf) == 2 && wait1(ep, 0, NULL) == 0, "level: not ready once read");

	/* 5. Edge triggered. */
	CHECK(mod(ep, p[0], EPOLLIN | EPOLLET, 5) == 0, "MOD to EPOLLIN | EPOLLET");
	CHECK(write(p[1], "x", 1) == 1 && wait1(ep, 1000, &e) == 1 && e.data.u64 == 5,
	      "edge: reported after a write, with MOD's data");
	CHECK(wait1(ep, 0, NULL) == 0, "edge: not again without a new write");
	CHECK(write(p[1], "y", 1) == 1 && wait1(ep, 1000, NULL) == 1, "edge: reported after another write");
	CHECK(read(p[0], buf, sizeof buf) == 2, "read both");

	/* 6. EPOLLONESHOT. */
	CHECK(mod(ep, p[0], EPOLLIN | EPOLLONESHOT, 6) == 0, "MOD to EPOLLIN | EPOLLONESHOT");
	CHECK(write(p[1], "z", 1) == 1 && wait1(ep, 1000, NULL) == 1, "one-shot: reported once");
	CHECK(wait1(ep, 0, NULL) == 0, "one-shot: then disabled, though still readable");
	CHECK(mod(ep, p[0], EPOLLIN | EPOLLONESHOT, 7) == 0 && wait1(ep, 1000, &e) == 1 && e.data.u64 == 7,
	      "one-shot: MOD re-arms it");
	CHECK(read(p[0], buf, sizeof buf) == 1, "read it");

	/* 7. DEL. */
	CHECK(epoll_ctl(ep, EPOLL_CTL_DEL, p[0], NULL) == 0, "DEL");
	CHECK(write(p[1], "d", 1) == 1 && wait1(ep, 0, NULL) == 0, "after DEL: not reported");
	CHECK(read(p[0], buf, sizeof buf) == 1, "read it");

	/* 8. EPOLLOUT, a full pipe, EPOLLHUP and EPOLLERR. */
	fl = fcntl(p[1], F_GETFL);
	fcntl(p[1], F_SETFL, fl | O_NONBLOCK);
	CHECK(add(ep, p[1], EPOLLOUT, 8) == 0 && wait1(ep, 0, &e) == 1 && (e.events & EPOLLOUT),
	      "the write end: EPOLLOUT");
	{
		static char big[4096];
		long total = 0;
		while (write(p[1], big, sizeof big) > 0 && total < (1 << 24)) total += sizeof big;
		while (write(p[1], big, 1) > 0) total++;
		CHECK(errno == EAGAIN && wait1(ep, 0, NULL) == 0, "a full pipe: no EPOLLOUT");
		while (read(p[0], big, sizeof big) == sizeof big && (total -= sizeof big) > 0) ;
		CHECK(wait1(ep, 1000, &e) == 1 && (e.events & EPOLLOUT), "drained: EPOLLOUT again");
		fcntl(p[0], F_SETFL, fcntl(p[0], F_GETFL) | O_NONBLOCK);
		while (read(p[0], big, sizeof big) > 0) ;
		fcntl(p[0], F_SETFL, fcntl(p[0], F_GETFL) & ~O_NONBLOCK);
	}
	CHECK(epoll_ctl(ep, EPOLL_CTL_DEL, p[1], NULL) == 0, "DEL the write end");
	CHECK(add(ep, p[0], EPOLLIN, 9) == 0, "ADD the read end again");
	CHECK(write(p[1], "h", 1) == 1, "a byte then close the write end");
	close(p[1]);
	n = wait1(ep, 1000, &e);
	CHECK(n == 1 && (e.events & EPOLLHUP) && (e.events & EPOLLIN), "the read end: EPOLLIN | EPOLLHUP");
	CHECK(read(p[0], buf, sizeof buf) == 1 && wait1(ep, 0, &e) == 1 && e.events == EPOLLHUP,
	      "read: EPOLLHUP alone (reported though not asked)");
	close(p[0]);
	CHECK(wait1(ep, 0, NULL) == 0, "closed while registered: no longer reported");
	CHECK(pipe(p) == 0, "another pipe");
	CHECK(add(ep, p[1], EPOLLOUT, 10) == 0, "ADD its write end for EPOLLOUT");
	close(p[0]);
	n = wait1(ep, 1000, &e);
	CHECK(n == 1 && (e.events & EPOLLERR), "the read end closed: EPOLLERR on the write end");
	errno = 0;
	CHECK(epoll_ctl(ep, EPOLL_CTL_DEL, p[1], NULL) == 0, "DEL it");
	close(p[1]);

	/* 9. A dup keeps a closed descriptor's registration (Linux registers the open file). */
	CHECK(pipe(p) == 0, "a pipe for the dup case");
	{
		int d;
		CHECK(add(ep, p[0], EPOLLIN, 11) == 0, "ADD the read end");
		d = dup(p[0]);
		close(p[0]);
		CHECK(write(p[1], "k", 1) == 1 && wait1(ep, 1000, &e) == 1 && e.data.u64 == 11,
		      "closed with a dup open: still reported, with its data");
		errno = 0;
		CHECK(epoll_ctl(ep, EPOLL_CTL_DEL, p[0], NULL) == -1 && errno == EBADF,
		      "DEL by the closed number: EBADF");
		close(d);
		CHECK(wait1(ep, 0, NULL) == 0, "the last close ends it");
		close(p[1]);
	}

	/* 10. Sockets: an AF_UNIX pair (EPOLLRDHUP), TCP on the loopback. */
	{
		int sv[2];
		CHECK(socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0, "socketpair");
		CHECK(add(ep, sv[0], EPOLLIN | EPOLLRDHUP, 12) == 0, "ADD one end for EPOLLIN | EPOLLRDHUP");
		CHECK(wait1(ep, 0, NULL) == 0, "nothing yet");
		CHECK(write(sv[1], "s", 1) == 1 && wait1(ep, 1000, &e) == 1 && (e.events & EPOLLIN) &&
		      !(e.events & EPOLLRDHUP), "the other end writes: EPOLLIN");
		CHECK(read(sv[0], buf, 1) == 1, "read");
		CHECK(shutdown(sv[1], SHUT_WR) == 0 && wait1(ep, 1000, &e) == 1 && (e.events & EPOLLRDHUP),
		      "the other end shuts down writing: EPOLLRDHUP");
		close(sv[0]); close(sv[1]);
	}
	{
		int ls = socket(AF_INET, SOCK_STREAM, 0), c = -1, a = -1;
		struct sockaddr_in in = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
		socklen_t len = sizeof in;
		int okl = ls >= 0 && bind(ls, (struct sockaddr *)&in, sizeof in) == 0 && listen(ls, 4) == 0 &&
		          getsockname(ls, (struct sockaddr *)&in, &len) == 0;
		CHECK(okl, "TCP: listen on the loopback");
		if (okl) {
			CHECK(add(ep, ls, EPOLLIN, 13) == 0 && wait1(ep, 0, NULL) == 0, "TCP: listener added, nothing yet");
			c = socket(AF_INET, SOCK_STREAM, 0);
			CHECK(c >= 0 && connect(c, (struct sockaddr *)&in, sizeof in) == 0, "TCP: connect");
			CHECK(wait1(ep, 2000, &e) == 1 && e.data.u64 == 13 && (e.events & EPOLLIN),
			      "TCP: a connection waiting is EPOLLIN on the listener");
			a = accept(ls, NULL, NULL);
			CHECK(a >= 0 && add(ep, a, EPOLLIN, 14) == 0 && epoll_ctl(ep, EPOLL_CTL_DEL, ls, NULL) == 0,
			      "TCP: accept, add the connection");
			CHECK(write(c, "t", 1) == 1 && wait1(ep, 2000, &e) == 1 && e.data.u64 == 14,
			      "TCP: data is EPOLLIN on the connection");
			CHECK(read(a, buf, 1) == 1 && wait1(ep, 0, NULL) == 0, "TCP: read, nothing more");
			close(c);
			CHECK(wait1(ep, 2000, &e) == 1 && (e.events & (EPOLLIN | EPOLLRDHUP | EPOLLHUP)),
			      "TCP: the peer closes: readable (end of file)");
			epoll_ctl(ep, EPOLL_CTL_DEL, a, NULL);
			close(a);
		}
		if (ls >= 0) close(ls);
	}

	/* 11. eventfd, timerfd, signalfd. */
	{
		int ev = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
		uint64_t v = 1;
		CHECK(ev >= 0 && add(ep, ev, EPOLLIN, 15) == 0 && wait1(ep, 0, NULL) == 0, "eventfd: added, not ready");
		CHECK(write(ev, &v, 8) == 8 && wait1(ep, 1000, &e) == 1 && e.data.u64 == 15, "eventfd: a write is EPOLLIN");
		CHECK(read(ev, &v, 8) == 8 && v == 1 && wait1(ep, 0, NULL) == 0, "eventfd: read clears it");
		close(ev);
	}
	{
		int tf = timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC | TFD_NONBLOCK);
		struct itimerspec it = { .it_value = { 0, 20 * 1000000 } };
		uint64_t v = 0;
		double t0 = now(), took;
		CHECK(tf >= 0 && add(ep, tf, EPOLLIN, 16) == 0 && timerfd_settime(tf, 0, &it, NULL) == 0,
		      "timerfd: 20 ms, added");
		n = wait1(ep, 2000, &e);
		took = now() - t0;
		CHECK(n == 1 && e.data.u64 == 16 && took >= 0.015 && took < 1.0, "timerfd: EPOLLIN after about 20 ms");
		CHECK(read(tf, &v, 8) == 8 && v == 1, "timerfd: one expiry read");
		close(tf);
	}
	{
		sigset_t m;
		int sf;
		struct signalfd_siginfo si;
		sigemptyset(&m); sigaddset(&m, SIGUSR2);
		sigprocmask(SIG_BLOCK, &m, NULL);
		sf = signalfd(-1, &m, SFD_CLOEXEC | SFD_NONBLOCK);
		CHECK(sf >= 0 && add(ep, sf, EPOLLIN, 17) == 0 && wait1(ep, 0, NULL) == 0, "signalfd: added, not ready");
		kill(getpid(), SIGUSR2);
		CHECK(wait1(ep, 1000, &e) == 1 && e.data.u64 == 17, "signalfd: a signal is EPOLLIN");
		CHECK(read(sf, &si, sizeof si) == sizeof si && si.ssi_signo == SIGUSR2, "signalfd: read gives the signal");
		CHECK(wait1(ep, 0, NULL) == 0, "signalfd: then not ready");
		close(sf);
		sigprocmask(SIG_UNBLOCK, &m, NULL);
	}

	/* 12. A thousand descriptors. */
	{
		enum { MANY = 1000 };
		static int evs[MANY];
		static unsigned char seen[MANY];
		static struct epoll_event got[MANY];
		int ok = 1, want = 0, total = 0, rounds = 0, dup_seen = 0, ep2 = epoll_create1(EPOLL_CLOEXEC);
		uint64_t one = 1;
		for (int i = 0; i < MANY; i++) {
			if ((evs[i] = eventfd(0, EFD_NONBLOCK)) < 0 || add(ep2, evs[i], EPOLLIN, (uint64_t)i) != 0) {
				ok = 0; printf("     (descriptor %d: errno %d)\n", i, errno);
				for (int j = i; j < MANY; j++) evs[j] = -1;
				break;
			}
		}
		CHECK(ok, "1000 eventfds added to one epoll");
		for (int i = 0; i < MANY; i += 7) if (evs[i] >= 0 && write(evs[i], &one, 8) == 8) want++;
		n = epoll_wait(ep2, got, MANY, 1000);
		CHECK(n == want, "every seventh written: all reported in one wait");
		ok = 1;
		for (int i = 0; i < n; i++) if (got[i].data.u64 % 7 != 0) ok = 0;
		CHECK(ok, "and only those");
		/* 100 at a time: each read clears its own, so the rest follow. */
		while ((n = epoll_wait(ep2, got, 100, 0)) > 0 && rounds++ < 20) {
			for (int i = 0; i < n; i++) {
				int k = (int)got[i].data.u64;
				uint64_t v;
				if (seen[k]) dup_seen = 1;
				seen[k] = 1; total++;
				(void)read(evs[k], &v, 8);
			}
		}
		CHECK(total == want && !dup_seen, "100 at a time: each once, all of them");
		for (int i = 0; i < MANY; i++) if (evs[i] >= 0) close(evs[i]);
		close(ep2);
	}

	/* 13. epoll_pwait's mask: a blocked signal delivered during the wait. */
	{
		struct sigaction sa = { .sa_handler = on_usr1 };
		sigset_t block, during, after;
		double t0;
		sigaction(SIGUSR1, &sa, NULL);
		sigemptyset(&block); sigaddset(&block, SIGUSR1);
		sigprocmask(SIG_BLOCK, &block, NULL);
		kill(getpid(), SIGUSR1);
		CHECK(usr1 == 0, "SIGUSR1 pending while blocked");
		sigemptyset(&during);
		errno = 0;
		n = epoll_pwait(ep, &e, 1, 2000, &during);
		CHECK(n == -1 && errno == EINTR && usr1 == 1, "epoll_pwait with it unblocked: EINTR, handler ran");
		sigprocmask(SIG_BLOCK, NULL, &after);
		CHECK(sigismember(&after, SIGUSR1), "the mask is put back after");
		t0 = now();
		n = epoll_pwait(ep, &e, 1, 100, &block);
		CHECK(n == 0 && now() - t0 >= 0.09 && now() - t0 < 1.5, "a 100 ms timeout: 0 after about 100 ms");
		sigprocmask(SIG_UNBLOCK, &block, NULL);
	}

	/* 14. Nested: an epoll in an epoll. */
	{
		int inner = epoll_create1(EPOLL_CLOEXEC);
		CHECK(pipe(p) == 0 && inner >= 0 && add(inner, p[0], EPOLLIN, 18) == 0, "an inner epoll with a pipe");
		CHECK(add(ep, inner, EPOLLIN, 19) == 0 && wait1(ep, 0, NULL) == 0, "the inner one in the outer one");
		CHECK(write(p[1], "n", 1) == 1 && wait1(ep, 1000, &e) == 1 && e.data.u64 == 19 && (e.events & EPOLLIN),
		      "a write: the outer reports the inner");
		CHECK(wait1(inner, 0, &e) == 1 && e.data.u64 == 18, "and the inner the pipe");
		CHECK(read(p[0], buf, 1) == 1 && wait1(ep, 0, NULL) == 0, "read: neither");
		errno = 0;
		CHECK(add(inner, ep, EPOLLIN, 0) == -1 && errno == ELOOP, "a loop (outer in inner): ELOOP");
		epoll_ctl(ep, EPOLL_CTL_DEL, inner, NULL);
		close(inner); close(p[0]); close(p[1]);
	}

	/* 15. Across threads. */
	{
		pthread_t t;
		struct waiter w = { .ep = ep };
		CHECK(pipe(p) == 0 && add(ep, p[0], EPOLLIN, 20) == 0, "a pipe for the thread");
		pthread_create(&t, NULL, wait_thread, &w);
		usleep(100000);
		CHECK(write(p[1], "w", 1) == 1, "main writes while the thread waits");
		pthread_join(t, NULL);
		CHECK(w.n == 1 && w.e.data.u64 == 20 && w.took < 2.0, "the waiting thread is woken by it");
		CHECK(read(p[0], buf, 1) == 1 && epoll_ctl(ep, EPOLL_CTL_DEL, p[0], NULL) == 0, "read, DEL");
		close(p[0]); close(p[1]);

		/* An ADD of a ready descriptor wakes a waiter. */
		int ev = eventfd(1, EFD_NONBLOCK);
		memset(&w, 0, sizeof w); w.ep = ep;
		pthread_create(&t, NULL, wait_thread, &w);
		usleep(100000);
		CHECK(ev >= 0 && add(ep, ev, EPOLLIN, 21) == 0, "main ADDs a ready eventfd while the thread waits");
		pthread_join(t, NULL);
		CHECK(w.n == 1 && w.e.data.u64 == 21 && w.took < 2.0, "the waiting thread is woken by the ADD");
		epoll_ctl(ep, EPOLL_CTL_DEL, ev, NULL);
		close(ev);
	}

	/* 16. An epoll shared with a forked child. */
	{
		pid_t pid;
		int status = -1;
		CHECK(pipe(p) == 0 && add(ep, p[0], EPOLLIN, 22) == 0, "a pipe for the child");
		fflush(stdout);
		pid = fork();
		if (pid == 0) {
			struct epoll_event ce;
			int cn = wait1(ep, 3000, &ce);
			_exit(cn == 1 && ce.data.u64 == 22 ? 0 : 1);
		}
		usleep(100000);
		CHECK(write(p[1], "f", 1) == 1 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) &&
		      WEXITSTATUS(status) == 0, "the forked child's wait on the same epoll sees the write");
		close(p[0]); close(p[1]);
	}

	/* 17. EPOLLEXCLUSIVE is accepted on ADD (libuv, nginx), refused by MOD. */
	{
		int ev = eventfd(0, 0);
		CHECK(add(ep, ev, EPOLLIN | EPOLLEXCLUSIVE, 23) == 0, "ADD with EPOLLEXCLUSIVE");
		errno = 0;
		CHECK(mod(ep, ev, EPOLLIN | EPOLLEXCLUSIVE, 23) == -1 && errno == EINVAL, "MOD with EPOLLEXCLUSIVE: EINVAL");
		close(ev);
	}

	close(ep);
	printf("epolltest: %d failed\n", fails);
	return fails;
}
