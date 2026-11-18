/* users: the Users module through a CLib program (Doc.Plans.Users2,
 * step 8): the console's user read, which is the user getpwuid names when
 * someone is logged in; a program cannot log the console in (&46D); one
 * that is not root cannot change root's password or make an account
 * (&46D); a wrong password is FSLock's &806508; passwd and su are in /bin
 * where !Unix has them.  Nothing of the machine's is changed. */
#define _GNU_SOURCE
#include "common.h"
#include <errno.h>
#include <pwd.h>
#include <sys/stat.h>
#include <sys/wait.h>

#include "kernel.h"
#include "swis.h"

#define Users_Authenticate 0x81E00
#define Users_LogOn        0x81E01
#define Users_SetPassword  0x81E04
#define Users_Create       0x81E05
#define Users_ReadConsole  0x81E09

static unsigned long errnum(const _kernel_oserror *e)
{
	return e == NULL ? 0 : (unsigned long)e->errnum;
}

/* As nobody, in a child of its own: 0, or the step that failed. */
static int nobody_steps(void)
{
	if (setgid(65534) != 0 || setuid(65534) != 0) return 1;
	if (errnum(_swix(Users_LogOn, _INR(0, 1), "root", "x")) != 0x46D) return 2;
	if (errnum(_swix(Users_SetPassword, _INR(0, 2), "root", "", "x")) != 0x46D) return 3;
	if (errnum(_swix(Users_Create, _INR(0, 3), "tusersx", "", 0L, 0L)) != 0x46D) return 4;
	return 0;
}

int main(int argc, char **argv)
{
	char name[40];
	long uid = -1, flags = -1;
	int status;
	pid_t pid;
	struct stat st;

	test_start(argc, argv);
	CHECK(_swix(Users_ReadConsole, _INR(1, 2) | _OUT(0) | _OUT(3), name, (long)sizeof name,
	            &uid, &flags) == NULL);
	printf("the console's user read: %s\n", uid >= 0 ? "yes" : "no");
	if (flags & 1) {
		struct passwd *pw = getpwuid((uid_t)uid);
		CHECK(pw != NULL && strcmp(pw->pw_name, name) == 0);
	}
	CHECK(errnum(_swix(Users_Authenticate, _INR(0, 1), "nosuchuser", "x")) == 0x806508);
	printf("a wrong password: &806508\n");
	fflush(stdout);
	pid = fork();
	if (pid == 0) _exit(nobody_steps());
	CHECK(pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) &&
	      WEXITSTATUS(status) == 0);
	printf("as nobody, LogOn, SetPassword and Create refused: %d\n",
	       pid > 0 && WIFEXITED(status) ? WEXITSTATUS(status) : -1);
	if (stat("/usr/bin/sh", &st) == 0) {
		CHECK(stat("/usr/bin/passwd", &st) == 0 && stat("/usr/bin/su", &st) == 0);
		printf("passwd and su in /usr/bin: %s\n", failures ? "no" : "yes");
	}
	return test_end("users");
}
