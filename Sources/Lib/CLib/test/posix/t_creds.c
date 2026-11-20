/* creds: POSIX user and group ids through musl (Doc.Plans.Users, step 1;
 * Kernel h.cred): every task starts as root; the user database without
 * /etc; setuid, seteuid, setreuid, setresuid, the gid calls and
 * setgroups in a forked child, so the test itself stays root; signals
 * across users; access and faccessat's AT_EACCESS; shm_unlink and
 * sem_unlink refused by /dev/shm's sticky bit with EACCES; mlock and
 * mlockall by RLIMIT_MEMLOCK; and a set-user-ID copy of this program,
 * whose effective and saved ids are its owner's, with AT_SECURE. */
#define _GNU_SOURCE
#include "common.h"
#include <errno.h>
#include <grp.h>
#include <pwd.h>
#include <semaphore.h>
#include <signal.h>
#include <sys/auxv.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>

#include "kernel.h"
#include "swis.h"

#define NOBODY 65534

static int ids_are(uid_t r, uid_t e, uid_t s, gid_t rg, gid_t eg, gid_t sg)
{
	uid_t a, b, c;
	gid_t x, y, z;
	return getresuid(&a, &b, &c) == 0 && getresgid(&x, &y, &z) == 0 &&
	       a == r && b == e && c == s && x == rg && y == eg && z == sg;
}

/* In a child of its own, so this one stays root: 0, or the step that
 * failed. */
static int in_child(int (*steps)(void))
{
	int status;
	pid_t pid;
	fflush(stdout);                       /* or the child writes it again */
	pid = fork();
	if (pid < 0) return -1;
	if (pid == 0) { fflush(stdout); _exit(steps()); }
	if (waitpid(pid, &status, 0) != pid || !WIFEXITED(status)) return -2;
	return WEXITSTATUS(status);
}

static int uid_steps(void)
{
	if (setuid(NOBODY) != 0 || !ids_are(NOBODY, NOBODY, NOBODY, 0, 0, 0)) return 1;
	if (setuid(0) == 0 || errno != EPERM) return 2;
	if (seteuid(0) == 0 || errno != EPERM) return 3;
	return 0;
}

static int euid_steps(void)
{
	if (seteuid(NOBODY) != 0 || !ids_are(0, NOBODY, 0, 0, 0, 0)) return 1;
	if (geteuid() != NOBODY || getuid() != 0) return 2;
	if (seteuid(0) != 0 || !ids_are(0, 0, 0, 0, 0, 0)) return 3;
	if (setreuid(1000, 2000) != 0 || !ids_are(1000, 2000, 2000, 0, 0, 0)) return 4;
	if (setreuid(-1, 1000) != 0 || !ids_are(1000, 1000, 2000, 0, 0, 0)) return 5;
	if (setreuid(3000, -1) == 0 || errno != EPERM) return 6;
	if (setresuid(2000, 1000, 1000) != 0 || !ids_are(2000, 1000, 1000, 0, 0, 0)) return 7;
	if (setresuid(4000, -1, -1) == 0 || errno != EPERM) return 8;
	return 0;
}

static int gid_steps(void)
{
	gid_t list[2] = { 5, 6 }, got[4];
	if (setresgid(10, 20, 30) != 0 || !ids_are(0, 0, 0, 10, 20, 30)) return 1;
	if (setgroups(2, list) != 0 || getgroups(0, NULL) != 2) return 2;
	if (getgroups(4, got) != 2 || got[0] != 5 || got[1] != 6) return 3;
	if (getgroups(1, got) != -1 || errno != EINVAL) return 4;
	if (setuid(NOBODY) != 0) return 5;
	if (setgid(30) != 0 || getegid() != 30) return 6;
	if (setgid(20) == 0 || errno != EPERM) return 7;
	if (setgroups(0, NULL) == 0 || errno != EPERM) return 8;
	return 0;
}

static pid_t root_child;

static int kill_steps(void)
{
	/* Real and effective ids another user's (a matching real id alone
	 * would let it signal, as Linux), the saved one root's. */
	if (setresuid(NOBODY, NOBODY, 0) != 0) return 1;
	if (kill(root_child, 0) == 0 || errno != EPERM) return 2;
	if (setresuid(0, 0, 0) != 0) return 3;     /* back through the saved id */
	if (kill(root_child, 0) != 0) return 4;
	return 0;
}

static int shm_steps(void)
{
	if (seteuid(NOBODY) != 0) return 1;
	if (shm_unlink("t_creds_shm") == 0 || errno != EACCES) return 2;
	if (sem_unlink("t_creds_sem") == 0 || errno != EACCES) return 3;
	if (shm_open("t_creds_shm", O_RDWR, 0) >= 0 || errno != EACCES) return 4;
	if (faccessat(AT_FDCWD, "/dev/shm/t_creds_shm", R_OK, AT_EACCESS) == 0 || errno != EACCES)
		return 5;
	if (access("/dev/shm/t_creds_shm", R_OK | W_OK) != 0) return 6;   /* real: root */
	return 0;
}

static int mlock_steps(void)
{
	static char page[4096] __attribute__((aligned(4096)));
	struct rlimit rl = { 0, RLIM_INFINITY };
	if (setrlimit(RLIMIT_MEMLOCK, &rl) != 0) return 1;
	if (seteuid(NOBODY) != 0) return 2;
	if (mlock(page, sizeof page) == 0 || errno != EPERM) return 3;
	if (mlockall(MCL_CURRENT) == 0 || errno != EPERM) return 4;
	if (setrlimit(RLIMIT_MEMLOCK, &(struct rlimit){ 4096, RLIM_INFINITY }) != 0) return 5;
	if (mlock(page, sizeof page) != 0) return 6;   /* within it */
	if (mlockall(MCL_CURRENT) == 0 || errno != ENOMEM) return 7;
	return 0;
}

/* The set-user-ID copy, run as "t_creds secure". */
static int secure(void)
{
	uid_t r, e, s;
	if (getresuid(&r, &e, &s) != 0) return 1;
	printf("set-user-ID copy: real %u, effective %u, saved %u, AT_SECURE %lu\n",
	       (unsigned)r, (unsigned)e, (unsigned)s, getauxval(AT_SECURE));
	return 0;
}

#define SUID_RISCOS "RAM::RamDisc0.$.TCredsSUID"
#define SUID_POSIX  "/RAM/RamDisc0/TCredsSUID"

int main(int argc, char **argv)
{
	struct passwd *pw;
	struct group *gr;
	int found = 0, status, fd;
	pid_t pid;
	sem_t *sem;

	if (argc > 1 && strcmp(argv[1], "secure") == 0) return secure();
	test_start(argc, argv);

	CHECK(ids_are(0, 0, 0, 0, 0, 0));
	CHECK(getgroups(0, NULL) == 0);
	printf("starts as root: %s\n", getuid() == 0 && geteuid() == 0 ? "yes" : "no");

	pw = getpwnam("nobody");
	printf("getpwnam(\"nobody\"): %s %u %u\n", pw ? pw->pw_name : "none",
	       pw ? (unsigned)pw->pw_uid : 0, pw ? (unsigned)pw->pw_gid : 0);
	pw = getpwuid(0);
	printf("getpwuid(0): %s\n", pw ? pw->pw_name : "none");
	setpwent();
	while ((pw = getpwent()) != NULL)
		if (strcmp(pw->pw_name, "root") && pw->pw_uid != getuid()) { found = 1; break; }
	endpwent();
	printf("getpwent finds a user other than root: %s\n", found ? "yes" : "no");
	gr = getgrnam("nogroup");
	printf("getgrnam(\"nogroup\"): %u\n", gr ? (unsigned)gr->gr_gid : 0);

	printf("setuid as root, then back: %d\n", in_child(uid_steps));
	printf("seteuid, setreuid, setresuid: %d\n", in_child(euid_steps));
	printf("the gid calls and setgroups: %d\n", in_child(gid_steps));

	fflush(stdout);
	root_child = fork();
	if (root_child == 0) { pause(); _exit(0); }
	printf("kill another user's task: %d\n", in_child(kill_steps));
	kill(root_child, SIGKILL);
	waitpid(root_child, &status, 0);

	shm_unlink("t_creds_shm");
	sem_unlink("t_creds_sem");
	fd = shm_open("t_creds_shm", O_RDWR | O_CREAT, 0600);
	sem = sem_open("t_creds_sem", O_CREAT, 0600, 1);
	CHECK(fd >= 0 && sem != SEM_FAILED);
	printf("shm_unlink, sem_unlink, shm_open and access as another user: %d\n",
	       in_child(shm_steps));
	if (fd >= 0) close(fd);
	if (sem != SEM_FAILED) sem_close(sem);
	CHECK(shm_unlink("t_creds_shm") == 0 && sem_unlink("t_creds_sem") == 0);

	printf("mlock and mlockall by RLIMIT_MEMLOCK: %d\n", in_child(mlock_steps));

	unlink(SUID_POSIX);
	CHECK(_swix(OS_FSControl, _INR(0, 3), 26, argv[0], SUID_RISCOS, 2) == NULL);
	CHECK(chown(SUID_POSIX, NOBODY, -1) == 0 && chmod(SUID_POSIX, 04755) == 0);
	fflush(stdout);
	if ((pid = fork()) == 0) {
		execl(SUID_POSIX, SUID_POSIX, "secure", (char *)NULL);
		_exit(127);
	}
	CHECK(pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) &&
	      WEXITSTATUS(status) == 0);
	CHECK(unlink(SUID_POSIX) == 0);
	return test_end("creds");
}
