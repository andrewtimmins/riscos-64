/* Tasks: ids, fork, exec, waiting, groups and sessions, and the end of
 * a program, on OS_Process and OS_Exit (Doc.Interface.Programs,
 * "Tasks"). */

#define _GNU_SOURCE
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include "syscall.h"
#include "riscos.h"

enum { PR_START = 1, PR_WAIT = 2, PR_IDENTIFY = 5, PR_SETGROUP = 7, PR_READGROUP = 8,
       PR_NEWSESSION = 9, PR_FORK = 11 };

#define ABEX 0x58454241L      /* OS_Exit's R1: R2 is the return code */

static long process(long reason, long r1, long r2, long r3, long r4, long out[10])
{
	long r[10], e;
	__riscos_regs(r);
	r[0] = reason; r[1] = r1; r[2] = r2; r[3] = r3; r[4] = r4;
	if ((e = __riscos_call(OS_Process, r)) < 0) return e;
	if (out) for (int i = 0; i < 10; i++) out[i] = r[i];
	return 0;
}

hidden long __riscos_children_cpu_ns(void)
{
	long out[10];
	if (process(PR_IDENTIFY, 0, 0, 0, 0, out) < 0) return 0;
	return out[5];
}

static long wait_(long pid, int *status, long options, struct rusage *usage)
{
	long out[10], e, task, how = 1 << 4;   /* bit 4: the status, not the error */

	if (options & ~(WNOHANG | WUNTRACED | WCONTINUED | WNOWAIT | __WALL | __WCLONE))
		return -EINVAL;
	if (pid > 0) task = pid;
	else if (pid == -1) task = 0;
	else if (pid == 0) {
		if ((e = process(PR_IDENTIFY, 0, 0, 0, 0, out)) < 0) return e;
		task = -out[3];                    /* any in the caller's group */
	} else task = pid;                      /* any in group -pid */
	if (options & WNOHANG) how |= 1;
	if (options & WUNTRACED) how |= 2;
	if (options & WCONTINUED) how |= 4;
	if (options & WNOWAIT) how |= 8;
	if ((e = process(PR_WAIT, task, how, 0, 0, out)) < 0) return e;
	if (status && out[0] != 0) *status = (int)out[2];
	if (usage) {
		memset(usage, 0, sizeof *usage);
		usage->ru_utime.tv_sec = out[3] / 1000000000;
		usage->ru_utime.tv_usec = out[3] % 1000000000 / 1000;
	}
	return out[0];
}

/* waitid: the same Wait, with bit 5 for "not one that has ended" when
 * WEXITED is not asked for, and the answer as a siginfo_t made from the
 * status (Doc.Interface.Programs, OS_Process 2). */
static long waitid_(long type, long id, siginfo_t *info, long options)
{
	long out[10], e, task, how = 1 << 4;
	int status;

	if (options & ~(WNOHANG | WSTOPPED | WEXITED | WCONTINUED | WNOWAIT | __WALL | __WCLONE))
		return -EINVAL;
	if ((options & (WEXITED | WSTOPPED | WCONTINUED)) == 0) return -EINVAL;
	switch (type) {
	case P_ALL: task = 0; break;
	case P_PID: if (id <= 0) return -EINVAL; task = id; break;
	case P_PGID:
		if (id < 0) return -EINVAL;
		if (id == 0) {
			if ((e = process(PR_IDENTIFY, 0, 0, 0, 0, out)) < 0) return e;
			id = out[3];
		}
		task = -id;
		break;
	default: return -EINVAL;
	}
	if (options & WNOHANG) how |= 1;
	if (options & WSTOPPED) how |= 2;
	if (options & WCONTINUED) how |= 4;
	if (options & WNOWAIT) how |= 8;
	if (!(options & WEXITED)) how |= 1 << 5;
	if ((e = process(PR_WAIT, task, how, 0, 0, out)) < 0) return e;
	if (!info) return 0;
	memset(info, 0, sizeof *info);
	if (out[0] == 0) return 0;             /* WNOHANG, and none has news: si_pid 0 */
	status = (int)out[2];
	info->si_signo = SIGCHLD;
	info->si_pid = out[0];
	info->si_uid = 0;
	if (WIFEXITED(status)) { info->si_code = CLD_EXITED; info->si_status = WEXITSTATUS(status); }
	else if (WIFSIGNALED(status)) {
		info->si_code = WCOREDUMP(status) ? CLD_DUMPED : CLD_KILLED;
		info->si_status = WTERMSIG(status);
	} else if (WIFSTOPPED(status)) { info->si_code = CLD_STOPPED; info->si_status = WSTOPSIG(status); }
	else { info->si_code = CLD_CONTINUED; info->si_status = SIGCONT; }
	return 0;
}

/* A POSIX name as FileSwitch's, for OS_Process 1, which runs a program
 * the way *Run does: /FSNAME/DiscName/a/b.c is FSNAME::DiscName.$.a.b/c,
 * or FSNAME:$.a.b/c for a filing system whose one disc has no name
 * (Doc.Interface.Programs, "Decided"), whichever is there.  A name that
 * does not start with "/" is taken from the task's current directory. */
static int riscos_name(const char *posix, char *out, size_t size)
{
	char absolute[1024], *p, *fs, *disc, *rest;
	long r[10];

	if (posix[0] != '/') {
		size_t at;
		__riscos_regs(r);
		r[0] = 5; r[1] = 0; r[2] = (long)absolute; r[3] = sizeof absolute;
		if (__riscos_call(OS_Path, r) < 0) return -1;
		at = strnlen(absolute, sizeof absolute);
		if (at + strlen(posix) + 2 > sizeof absolute) return -1;
		if (at == 0 || absolute[at - 1] != '/') absolute[at++] = '/';
		strcpy(absolute + at, posix);
	} else {
		if (strlen(posix) + 1 > sizeof absolute) return -1;
		strcpy(absolute, posix);
	}
	p = absolute + 1;
	fs = p;
	if ((p = strchr(p, '/')) == NULL) return -1;
	*p++ = 0;
	disc = p;
	rest = strchr(p, '/');
	if (rest) *rest++ = 0;
	for (int with_disc = 1; with_disc >= 0; with_disc--) {
		size_t at;
		const char *from = with_disc ? (rest ? rest : "") : disc;
		const char *after = with_disc ? NULL : rest;
		int n = with_disc ? snprintf(out, size, "%s::%s.$", fs, disc)
		                  : snprintf(out, size, "%s:$", fs);
		if (n < 0 || (size_t)n >= size) return -1;
		at = (size_t)n;
		for (int part = 0; part < 2; part++) {
			const char *s = part == 0 ? from : after;
			if (s == NULL || *s == 0) continue;
			if (at + 1 >= size) return -1;
			out[at++] = '.';
			for (; *s; s++) {
				if (at + 1 >= size) return -1;
				out[at++] = *s == '/' ? '.' : *s == '.' ? '/' : *s;
			}
		}
		out[at] = 0;
		/* OS_File 17 reads an object's catalogue information: R0 0 is
		 * "not found". */
		__riscos_regs(r);
		r[0] = 17; r[1] = (long)out;
		if (__riscos_call(OS_File, r) == 0 && r[0] != 0) return 0;
	}
	return -1;
}

/* exec: OS_Process 1 "as the caller", which takes the caller's place and
 * keeps its id (Doc.Interface.Programs, "Tasks"), with the command line
 * made of argv and the environment of envp. */
static long exec(const char *path, char *const argv[], char *const envp[])
{
	static char line[4096], env[8192];
	size_t at, envat = 0;
	long out[10], e;

	if (riscos_name(path, line, sizeof line) < 0) return -ENOENT;
	at = strlen(line);
	for (int i = 1; argv && argv[i]; i++) {
		size_t length = strlen(argv[i]);
		int quote = length == 0 || strpbrk(argv[i], " \t") != NULL;
		if (at + length + 4 >= sizeof line) return -E2BIG;
		line[at++] = ' ';
		if (quote) line[at++] = '"';
		memcpy(line + at, argv[i], length);
		at += length;
		if (quote) line[at++] = '"';
	}
	line[at] = 0;
	for (int i = 0; envp && envp[i]; i++) {
		size_t length = strlen(envp[i]) + 1;
		if (envat + length + 1 >= sizeof env) return -E2BIG;
		memcpy(env + envat, envp[i], length);
		envat += length;
	}
	env[envat] = 0;
	__riscos_socket_exec();
	{
		/* Start's attributes, for argv[0] alone (bit 5, at +24): the
		 * line's first word is the file's RISC OS name. */
		struct { unsigned flags, group; unsigned long mask, defaults; const char *argv0; } attr = {
			32, 0, 0, 0, argv && argv[0] ? argv[0] : NULL
		};
		if ((e = process(PR_START, (long)line, 0, (long)env, attr.argv0 ? (long)&attr : 0, out)) < 0)
			return e;
	}
	/* It came back: the program it started ended, and with it the
	 * caller's place, so this task ends with its return code. */
	{
		long r[10];
		__riscos_regs(r);
		r[1] = ABEX; r[2] = out[0];
		__riscos_swi(OS_Exit, r);
	}
	return 0;
}

hidden long __riscos_sys_process(long n, long a, long b, long c, long d, long e, long f)
{
	long out[10], err;

	(void)e; (void)f;
	switch (n) {
	case SYS_exit_group: {
		long r[10];
		__riscos_regs(r);
		r[1] = ABEX; r[2] = a & 255;
		for (;;) __riscos_swi(OS_Exit, r);
	}
	case SYS_getpid:
		if ((err = process(PR_IDENTIFY, 0, 0, 0, 0, out)) < 0) return err;
		return out[0];
	case SYS_getppid:
		if ((err = process(PR_IDENTIFY, 0, 0, 0, 0, out)) < 0) return err;
		return out[2];
	case SYS_clone:
		/* fork: a raw clone with SIGCHLD and nothing else (musl's _Fork).
		 * Threads come through __clone. */
		if ((a & ~0xffL) != 0 || b != 0) return -ENOSYS;
		if ((err = process(PR_FORK, 0, 0, 0, 0, out)) < 0) return err;
		return out[0];
	case SYS_execve:
		return exec((const char *)a, (char *const *)b, (char *const *)c);
	case SYS_wait4:
		return wait_(a, (int *)b, c, (struct rusage *)d);
	case SYS_waitid:
		return waitid_(a, b, (siginfo_t *)c, d);
	case SYS_setpgid:
		return process(PR_SETGROUP, a, b, 0, 0, NULL);
	case SYS_getpgid:
		if ((err = process(PR_READGROUP, a, 0, 0, 0, out)) < 0) return err;
		return out[0];
	case SYS_getsid:
		if ((err = process(PR_READGROUP, a, 0, 0, 0, out)) < 0) return err;
		return out[1];
	case SYS_setsid:
		if ((err = process(PR_NEWSESSION, 0, 0, 0, 0, out)) < 0) return err;
		return out[0];
	default:
		/* execveat, ptrace, pidfd_* and the rest. */
		return -ENOSYS;
	}
}
