/* W1's system calls (Doc.Plans.WSLStyle, stage W1): the everyday Linux
 * calls a ported or Linux program makes that CLib did not answer before.
 * Each line of output is one group; a failure prints FAIL with the line.
 * Root and other users print the same lines: what only root may do is
 * checked as EPERM otherwise. */
#define _GNU_SOURCE
#include "common.h"
#include <errno.h>
#include <poll.h>
#include <sched.h>
#include <signal.h>
#include <stdint.h>
#include <sys/epoll.h>
#include <sys/ipc.h>
#include <sys/membarrier.h>
#include <sys/mman.h>
#include <sys/msg.h>
#include <sys/personality.h>
#include <sys/resource.h>
#include <sys/sem.h>
#include <sys/sendfile.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/timerfd.h>
#include <sys/uio.h>
#include <sys/utsname.h>
#include <sys/eventfd.h>
#include <sys/wait.h>
#include <time.h>

struct open_how_ { uint64_t flags, mode, resolve; };
struct sched_attr_ {
	uint32_t size, policy;
	uint64_t flags;
	int32_t nice;
	uint32_t priority;
	uint64_t runtime, deadline, period;
};
struct cap_header { uint32_t version; int pid; };
struct cap_data { uint32_t effective, permitted, inheritable; };
struct robust_head_ { void *list; long offset; void *pending; };

#define RESOLVE_NO_SYMLINKS 0x04
#define RESOLVE_BENEATH     0x08
#define P_PIDFD_            3

static char name_in[700], name_out[700], name_link[700], name_jail[700];

static int write_file(const char *name, const char *text)
{
	int fd = open(name, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if (fd < 0) return -1;
	if (write(fd, text, strlen(text)) != (ssize_t)strlen(text)) { close(fd); return -1; }
	return close(fd);
}

static void memory(void)
{
	long page = sysconf(_SC_PAGESIZE);
	char *m = mmap(NULL, page * 2, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	char *g;
	unsigned char vec[4] = { 9, 9, 9, 9 };

	CHECK(m != MAP_FAILED);
	m[0] = 'a';
	m[page] = 'b';
	CHECK(mincore(m, page * 2, vec) == 0 && (vec[0] & 1) == 1);
	g = mremap(m, page * 2, page * 8, MREMAP_MAYMOVE);
	CHECK(g != MAP_FAILED && g[0] == 'a' && g[page] == 'b');
	if (g != MAP_FAILED) {
		g[page * 7] = 'c';
		m = mremap(g, page * 8, page, 0);
		CHECK(m == g && m[0] == 'a');
		CHECK(munmap(m, page) == 0);
	}
	CHECK(mremap(NULL, 0, page, 0) == MAP_FAILED);
	printf("mremap, mincore\n");
}

static void copying(void)
{
	int in, out;
	off_t off = 2, oin = 0, oout = 0;
	char buf[32] = { 0 };

	CHECK(write_file(name_in, "0123456789") == 0);
	in = open(name_in, O_RDONLY);
	out = open(name_out, O_RDWR | O_CREAT | O_TRUNC, 0644);
	CHECK(in >= 0 && out >= 0);
	CHECK(sendfile(out, in, &off, 5) == 5 && off == 7);
	CHECK(lseek(in, 0, SEEK_CUR) == 0);
	CHECK(sendfile(out, in, NULL, 3) == 3 && lseek(in, 0, SEEK_CUR) == 3);
	CHECK(pread(out, buf, sizeof buf, 0) == 8 && memcmp(buf, "23456012", 8) == 0);
	oin = 8;
	oout = 8;
	CHECK(copy_file_range(in, &oin, out, &oout, 10, 0) == 2 && oin == 10 && oout == 10);
	CHECK(copy_file_range(in, NULL, out, NULL, 1, 1) == -1 && errno == EINVAL);
	CHECK(pread(out, buf, sizeof buf, 0) == 10 && memcmp(buf, "2345601289", 10) == 0);
	close(in);
	close(out);
	printf("sendfile, copy_file_range\n");
}

static void descriptors(void)
{
	int a = open("/dev/null", O_RDONLY), b = dup(a), c = dup(a), fd, dirfd;
	struct open_how_ how = { O_RDONLY, 0, 0 };
	char leaf[700];

	CHECK(a >= 0 && b == a + 1 && c == b + 1);
	CHECK(syscall(SYS_close_range, b, c, 4 /* CLOSE_RANGE_CLOEXEC */) == 0);
	CHECK((fcntl(b, F_GETFD) & FD_CLOEXEC) != 0);
	CHECK(syscall(SYS_close_range, b, ~0u, 0) == 0);
	CHECK(fcntl(b, F_GETFD) == -1 && errno == EBADF && fcntl(c, F_GETFD) == -1);
	CHECK(fcntl(a, F_GETFD) >= 0);
	close(a);

	fd = syscall(SYS_openat2, AT_FDCWD, name_in, &how, sizeof how);
	CHECK(fd >= 0);
	if (fd >= 0) close(fd);
	how.flags = 0x80000000u;               /* not a flag */
	CHECK(syscall(SYS_openat2, AT_FDCWD, name_in, &how, sizeof how) == -1 && errno == EINVAL);
	how.flags = O_RDONLY;
	CHECK(symlink(name_in, name_link) == 0);
	how.resolve = RESOLVE_NO_SYMLINKS;
	CHECK(syscall(SYS_openat2, AT_FDCWD, name_link, &how, sizeof how) == -1 && errno == ELOOP);
	dirfd = open(test_dir, O_RDONLY | O_DIRECTORY);
	CHECK(dirfd >= 0);
	how.resolve = RESOLVE_BENEATH;
	CHECK(syscall(SYS_openat2, dirfd, "../x", &how, sizeof how) == -1 && errno == EXDEV);
	snprintf(leaf, sizeof leaf, "%s", strrchr(name_in, '/') + 1);
	fd = syscall(SYS_openat2, dirfd, leaf, &how, sizeof how);
	CHECK(fd >= 0);
	if (fd >= 0) close(fd);
	/* execveat: a descriptor not open is EBADF; an empty name without
	 * AT_EMPTY_PATH is ENOENT. */
	{
		char *argv[] = { "x", NULL }, *envp[] = { NULL };
		CHECK(syscall(SYS_execveat, 999, "", argv, envp, 0x1000) == -1 && errno == EBADF);
		CHECK(syscall(SYS_execveat, dirfd, "", argv, envp, 0) == -1 && errno == ENOENT);
	}
	close(dirfd);
	printf("close_range, openat2, execveat\n");
}

static void links_and_root(void)
{
	char linked[720], buf[16] = { 0 };
	struct stat a, b;
	int fd;

	snprintf(linked, sizeof linked, "%s.hard", name_in);
	unlink(linked);
	CHECK(linkat(AT_FDCWD, name_link, AT_FDCWD, linked, AT_SYMLINK_FOLLOW) == 0);
	CHECK(lstat(linked, &a) == 0 && S_ISREG(a.st_mode) && stat(name_in, &b) == 0 &&
	      a.st_ino == b.st_ino);
	unlink(linked);

	/* chroot: root may, and names are then under it; others EPERM. */
	mkdir(name_jail, 0755);
	{
		char inner[720];
		snprintf(inner, sizeof inner, "%s/inside", name_jail);
		CHECK(write_file(inner, "jail") == 0);
	}
	if (geteuid() != 0) {
		CHECK(chroot(name_jail) == -1 && errno == EPERM);
	} else {
		pid_t child = fork();
		int status = -1;
		if (child == 0) {
			char cwd[64];
			if (chroot(name_jail) != 0 || chdir("/") != 0) _exit(1);
			fd = open("/inside", O_RDONLY);
			if (fd < 0 || read(fd, buf, 4) != 4 || memcmp(buf, "jail", 4) != 0) _exit(2);
			close(fd);
			if (open("/../../inside", O_RDONLY) < 0) _exit(3);
			if (getcwd(cwd, sizeof cwd) == NULL || strcmp(cwd, "/") != 0) _exit(4);
			if (open("/dev/null", O_RDONLY) < 0) _exit(5);
			_exit(0);
		}
		CHECK(child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) &&
		      WEXITSTATUS(status) == 0);
	}
	{
		char inner[720];
		snprintf(inner, sizeof inner, "%s/inside", name_jail);
		unlink(inner);
	}
	rmdir(name_jail);
	printf("linkat AT_SYMLINK_FOLLOW, chroot\n");
}

static volatile sig_atomic_t got_usr1;
static void on_usr1(int sig) { (void)sig; got_usr1++; }

static void pidfds(void)
{
	pid_t child;
	int pidfd, got, p[2], status;
	struct pollfd pf;
	siginfo_t info;
	static char shared_word[16] = "parent-memory";

	CHECK(pipe(p) == 0);
	child = fork();
	if (child == 0) {
		char c, mine[16] = { 0 };
		struct iovec local = { mine, 13 }, remote = { shared_word, 13 };
		close(p[1]);
		/* process_vm_readv from the parent: the same user may. */
		if (syscall(SYS_process_vm_readv, getppid(), &local, 1, &remote, 1, 0) != 13 ||
		    memcmp(mine, "parent-memory", 13) != 0)
			_exit(7);
		(void)read(p[0], &c, 1);
		_exit(5);
	}
	close(p[0]);
	pidfd = syscall(SYS_pidfd_open, child, 0);
	CHECK(pidfd >= 0);
	CHECK((fcntl(pidfd, F_GETFD) & FD_CLOEXEC) != 0);
	pf.fd = pidfd;
	pf.events = POLLIN;
	CHECK(poll(&pf, 1, 0) == 0);
	got = syscall(SYS_pidfd_getfd, pidfd, 1, 0);
	CHECK(got >= 0);
	if (got >= 0) close(got);
	CHECK(write(p[1], "x", 1) == 1);
	CHECK(poll(&pf, 1, 5000) == 1 && (pf.revents & POLLIN) != 0);
	memset(&info, 0, sizeof info);
	CHECK(waitid(P_PIDFD_, pidfd, &info, WEXITED) == 0 && info.si_pid == child &&
	      info.si_status == 5);
	close(pidfd);
	close(p[1]);
	CHECK(syscall(SYS_pidfd_open, child, 0) == -1 && errno == ESRCH);

	/* pidfd_send_signal and rt_tgsigqueueinfo to this task. */
	signal(SIGUSR1, on_usr1);
	pidfd = syscall(SYS_pidfd_open, getpid(), 0);
	CHECK(pidfd >= 0 && syscall(SYS_pidfd_send_signal, pidfd, SIGUSR1, NULL, 0) == 0);
	close(pidfd);
	memset(&info, 0, sizeof info);
	info.si_signo = SIGUSR1;
	info.si_code = SI_QUEUE;
	info.si_pid = getpid();
	CHECK(syscall(SYS_rt_tgsigqueueinfo, getpid(), gettid(), SIGUSR1, &info) == 0);
	CHECK(got_usr1 == 2);
	signal(SIGUSR1, SIG_DFL);
	(void)status;
	printf("pidfd_open, pidfd_getfd, pidfd_send_signal, waitid P_PIDFD, process_vm_readv, "
	       "rt_tgsigqueueinfo\n");
}

static void scheduling(void)
{
	struct sched_attr_ attr;
	struct timespec ts;
	int before;

	errno = 0;
	before = getpriority(PRIO_PROCESS, 0);
	CHECK(errno == 0 && before >= -20 && before <= 19);
	CHECK(setpriority(PRIO_PROCESS, 0, 5) == 0 && getpriority(PRIO_PROCESS, 0) == 5);
	if (geteuid() != 0)
		CHECK(setpriority(PRIO_PROCESS, 0, 0) == -1 && errno == EACCES);
	else
		CHECK(setpriority(PRIO_PROCESS, 0, 0) == 0);
	CHECK(setpriority(PRIO_PROCESS, 999999, 1) == -1 && errno == ESRCH);
	memset(&attr, 0, sizeof attr);
	CHECK(syscall(SYS_sched_getattr, 0, &attr, sizeof attr, 0) == 0 &&
	      attr.policy == SCHED_OTHER && attr.size == sizeof attr);
	attr.size = sizeof attr;
	attr.policy = SCHED_OTHER;
	attr.nice = 7;
	CHECK(syscall(SYS_sched_setattr, 0, &attr, 0) == 0);
	CHECK(syscall(SYS_sched_getattr, 0, &attr, sizeof attr, 0) == 0 && attr.nice == 7);
	CHECK(sched_rr_get_interval(0, &ts) == 0);
	printf("getpriority, setpriority, sched_setattr, sched_getattr, sched_rr_get_interval\n");
}

static void sockets_and_polls(void)
{
	int sv[2], ep;
	struct mmsghdr msgs[3];
	struct iovec iov[3];
	char out[3][4] = { "one", "two", "six" }, in[3][4];
	struct epoll_event ev = { .events = EPOLLIN }, evs[2];
	struct timespec zero = { 0, 1000000 };

	CHECK(socketpair(AF_UNIX, SOCK_DGRAM, 0, sv) == 0);
	memset(msgs, 0, sizeof msgs);
	for (int i = 0; i < 3; i++) {
		iov[i].iov_base = out[i];
		iov[i].iov_len = 3;
		msgs[i].msg_hdr.msg_iov = &iov[i];
		msgs[i].msg_hdr.msg_iovlen = 1;
	}
	CHECK(sendmmsg(sv[0], msgs, 3, 0) == 3 && msgs[2].msg_len == 3);
	memset(in, 0, sizeof in);
	for (int i = 0; i < 3; i++) {
		iov[i].iov_base = in[i];
		iov[i].iov_len = 4;
	}
	CHECK(recvmmsg(sv[1], msgs, 3, MSG_DONTWAIT, NULL) == 3 && strcmp(in[1], "two") == 0 &&
	      msgs[2].msg_len == 3);
	CHECK(recvmmsg(sv[1], msgs, 3, MSG_DONTWAIT, NULL) == -1 && errno == EAGAIN);

	ep = epoll_create1(EPOLL_CLOEXEC);
	CHECK(ep >= 0 && epoll_ctl(ep, EPOLL_CTL_ADD, sv[1], &ev) == 0);
	CHECK(syscall(SYS_epoll_pwait2, ep, evs, 2, &zero, NULL, 8) == 0);
	CHECK(write(sv[0], "x", 1) == 1);
	CHECK(syscall(SYS_epoll_pwait2, ep, evs, 2, NULL, NULL, 8) == 1);
	close(ep);
	close(sv[0]);
	close(sv[1]);
	printf("sendmmsg, recvmmsg, epoll_pwait2\n");
}

static void system_calls(void)
{
	struct cap_header h = { 0x20080522, 0 };
	struct cap_data d[2];
	struct robust_head_ head = { &head, 0, NULL }, *got = NULL;
	size_t len = 0;
	int q;

	CHECK(syscall(SYS_capget, &h, d) == 0);
	CHECK(geteuid() == 0 ? d[0].effective != 0 : d[0].effective == 0);
	h.version = 1;
	CHECK(syscall(SYS_capget, &h, NULL) == 0 && h.version == 0x20080522);
	CHECK(personality(0xffffffff) == PER_LINUX);
	CHECK(personality(PER_LINUX | ADDR_NO_RANDOMIZE) == PER_LINUX);
	CHECK(personality(0xffffffff) == (PER_LINUX | ADDR_NO_RANDOMIZE));
	CHECK(personality(PER_LINUX) == (PER_LINUX | ADDR_NO_RANDOMIZE));
	if (geteuid() != 0)
		CHECK(sethostname("x", 1) == -1 && errno == EPERM);
	q = syscall(SYS_membarrier, MEMBARRIER_CMD_QUERY, 0, 0);
	CHECK(q > 0 && (q & MEMBARRIER_CMD_GLOBAL) != 0);
	CHECK(syscall(SYS_membarrier, MEMBARRIER_CMD_PRIVATE_EXPEDITED, 0, 0) == -1 &&
	      errno == EPERM);
	CHECK(syscall(SYS_membarrier, MEMBARRIER_CMD_REGISTER_PRIVATE_EXPEDITED, 0, 0) == 0);
	CHECK(syscall(SYS_membarrier, MEMBARRIER_CMD_PRIVATE_EXPEDITED, 0, 0) == 0);
	CHECK(syscall(SYS_membarrier, MEMBARRIER_CMD_GLOBAL, 0, 0) == 0);
	CHECK(syscall(SYS_set_robust_list, &head, 23) == -1 && errno == EINVAL);
	CHECK(syscall(SYS_get_robust_list, 0, &got, &len) == 0 && len == 24);
	printf("capget, personality, sethostname, membarrier, get_robust_list\n");
	/* Probing by asking with every flag bit (Chromium's mojo, memfd and
	 * eventfd): Linux refuses unknown bits with EINVAL (tchrome). */
	CHECK(syscall(SYS_eventfd2, 0, ~0) == -1 && errno == EINVAL);
	CHECK(syscall(SYS_memfd_create, "", ~0) == -1 && errno == EINVAL);
	{
		int fd = syscall(SYS_eventfd2, 0, EFD_CLOEXEC | EFD_NONBLOCK | EFD_SEMAPHORE);
		CHECK(fd >= 0 && close(fd) == 0);
	}
	{
		struct utsname u;
		CHECK(uname(&u) == 0 && strcmp(u.sysname, "RISC OS") == 0);   /* ours, not glibc mode */
	}
	printf("eventfd2 and memfd_create refuse unknown flags; uname is ours\n");
}

static void timers_and_signals(void)
{
	int t = timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC), s;
	struct itimerspec set = { { 1, 0 }, { 10, 0 } }, cur, old;
	sigset_t mask;
	struct signalfd_siginfo si;

	CHECK(t >= 0 && timerfd_gettime(t, &cur) == 0 && cur.it_value.tv_sec == 0 &&
	      cur.it_value.tv_nsec == 0);
	CHECK(timerfd_settime(t, 0, &set, NULL) == 0);
	CHECK(timerfd_gettime(t, &cur) == 0 && cur.it_value.tv_sec >= 8 &&
	      cur.it_value.tv_sec <= 10 && cur.it_interval.tv_sec == 1);
	memset(&set, 0, sizeof set);
	CHECK(timerfd_settime(t, 0, &set, &old) == 0 && old.it_interval.tv_sec == 1);
	CHECK(timerfd_gettime(t, &cur) == 0 && cur.it_value.tv_sec == 0);
	close(t);

	sigemptyset(&mask);
	sigaddset(&mask, SIGUSR1);
	sigaddset(&mask, SIGUSR2);
	sigprocmask(SIG_BLOCK, &mask, NULL);
	sigemptyset(&mask);
	sigaddset(&mask, SIGUSR1);
	s = signalfd(-1, &mask, SFD_NONBLOCK | SFD_CLOEXEC);
	CHECK(s >= 0);
	raise(SIGUSR2);
	CHECK(read(s, &si, sizeof si) == -1 && errno == EAGAIN);
	sigaddset(&mask, SIGUSR2);
	CHECK(signalfd(s, &mask, 0) == s);
	CHECK(read(s, &si, sizeof si) == sizeof si && si.ssi_signo == SIGUSR2);
	CHECK(signalfd(0, &mask, 0) == -1 && errno == EINVAL);
	close(s);
	sigemptyset(&mask);
	sigaddset(&mask, SIGUSR1);
	sigaddset(&mask, SIGUSR2);
	sigprocmask(SIG_UNBLOCK, &mask, NULL);
	printf("timerfd_gettime, signalfd on one\n");
}

static void sysv(void)
{
	int sem = semget(IPC_PRIVATE, 2, IPC_CREAT | 0600), mq;
	struct sembuf op = { 0, 1, 0 }, down = { 1, -1, 0 };
	struct { long type; char text[8]; } m = { 3, "hello" }, r;
	struct timespec short_time = { 0, 20000000 };
	pid_t child;
	int status = -1;

	CHECK(sem >= 0);
	CHECK(semctl(sem, 0, SETVAL, 4) == 0 && semop(sem, &op, 1) == 0 &&
	      semctl(sem, 0, GETVAL) == 5);
	CHECK(semtimedop(sem, &down, 1, &short_time) == -1 && errno == EAGAIN);
	child = fork();
	if (child == 0) {
		struct sembuf up = { 1, 1, 0 };
		_exit(semop(sem, &up, 1) == 0 ? 0 : 1);
	}
	CHECK(semop(sem, &down, 1) == 0);
	CHECK(child > 0 && waitpid(child, &status, 0) == child && WEXITSTATUS(status) == 0);
	CHECK(semctl(sem, 0, IPC_RMID) == 0 && semop(sem, &op, 1) == -1);

	mq = msgget(IPC_PRIVATE, IPC_CREAT | 0600);
	CHECK(mq >= 0);
	child = fork();
	if (child == 0)
		_exit(msgsnd(mq, &m, 6, 0) == 0 ? 0 : 1);
	CHECK(msgrcv(mq, &r, sizeof r.text, 3, 0) == 6 && strcmp(r.text, "hello") == 0);
	CHECK(child > 0 && waitpid(child, &status, 0) == child && WEXITSTATUS(status) == 0);
	CHECK(msgrcv(mq, &r, sizeof r.text, 0, IPC_NOWAIT) == -1 && errno == ENOMSG);
	CHECK(msgctl(mq, IPC_RMID, NULL) == 0);
	printf("System V semaphores and message queues\n");
}

int main(int argc, char **argv)
{
	test_start(argc, argv);
	snprintf(name_in, sizeof name_in, "%s/wsl1_in.tmp", test_dir);
	snprintf(name_out, sizeof name_out, "%s/wsl1_out.tmp", test_dir);
	snprintf(name_link, sizeof name_link, "%s/wsl1_link.tmp", test_dir);
	snprintf(name_jail, sizeof name_jail, "%s/wsl1_jail", test_dir);
	unlink(name_link);
	memory();
	copying();
	descriptors();
	links_and_root();
	pidfds();
	scheduling();
	sockets_and_polls();
	system_calls();
	timers_and_signals();
	sysv();
	unlink(name_in);
	unlink(name_out);
	unlink(name_link);
	return test_end("t_wsl1");
}
