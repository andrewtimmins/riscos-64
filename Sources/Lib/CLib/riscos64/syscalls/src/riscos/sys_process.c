/* Tasks: ids, fork, exec, waiting, groups and sessions, and the end of
 * a program, on OS_Process and OS_Exit (Doc.Interface.Programs,
 * "Tasks"). */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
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
 * the way *Run does.  OS_Path 17 (Canonical) gives the name from the root
 * that it reaches, with "." and ".." gone and the root's links followed
 * (/tmp, /bin as <UnixFS$/bin>); then /FSNAME/DiscName/a/b.c is
 * FSNAME::DiscName.$.a.b/c, or FSNAME:$.a.b/c for a filing system whose
 * one disc has no name (Doc.Interface.Programs, "Decided"), whichever is
 * there.  *load is its load address (OS_File 17's R2), whose top twelve
 * bits are &FFF when the next twelve are its type. */
static long riscos_name(const char *posix, char *out, size_t size, unsigned long *load)
{
	char absolute[1024], *p, *fs, *disc, *rest;
	long r[10], e;

	__riscos_regs(r);
	r[0] = 17; r[1] = (long)posix; r[2] = (long)absolute; r[3] = sizeof absolute;
	if ((e = __riscos_call(OS_Path, r)) < 0) return e;
	p = absolute + 1;
	fs = p;
	if (absolute[0] != '/' || (p = strchr(p, '/')) == NULL) return -EACCES;  /* the root, or a mount's: a directory */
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
		if (n < 0 || (size_t)n >= size) return -ENAMETOOLONG;
		at = (size_t)n;
		for (int part = 0; part < 2; part++) {
			const char *s = part == 0 ? from : after;
			if (s == NULL || *s == 0) continue;
			if (at + 1 >= size) return -ENAMETOOLONG;
			out[at++] = '.';
			for (; *s; s++) {
				if (at + 1 >= size) return -ENAMETOOLONG;
				out[at++] = *s == '/' ? '.' : *s == '.' ? '/' : *s;
			}
		}
		out[at] = 0;
		/* OS_File 17 reads an object's catalogue information: R0 0 is
		 * "not found", 2 a directory. */
		__riscos_regs(r);
		r[0] = 17; r[1] = (long)out;
		if (__riscos_call(OS_File, r) == 0 && r[0] != 0) {
			if (r[0] == 2) return -EACCES;
			*load = (unsigned long)r[2] & 0xFFFFFFFFul;
			return 0;
		}
	}
	return -ENOENT;
}

/* The first line of a file, if it starts "#!": the interpreter it names
 * and the one argument that may follow, as Linux reads it (fs/binfmt_script.c:
 * the first 256 bytes, the name and argument separated by spaces or tabs,
 * the argument everything after the name to the end of the line, without
 * the spaces or tabs at its end).  0 if it is not such a file; 1 if it is;
 * -errno if it cannot be read. */
#define INTERPRETER_LINE 256
static long interpreter(const char *path, char *line, char **name, char **argument)
{
	long fd, n;
	char *p, *end;

	fd = __syscall(SYS_openat, AT_FDCWD, path, O_RDONLY | O_CLOEXEC);
	if (fd < 0) return fd;
	n = __syscall(SYS_read, fd, line, INTERPRETER_LINE - 1);
	__syscall(SYS_close, fd);
	if (n < 0) return n;
	if (n < 2 || line[0] != '#' || line[1] != '!') return 0;
	line[n] = 0;
	if ((end = memchr(line, '\n', n)) == NULL) {
		/* A name that does not fit is not cut short (Linux 5.1 on). */
		for (p = line + 2; *p == ' ' || *p == '\t'; p++) ;
		for (; *p && *p != ' ' && *p != '\t'; p++) ;
		if (*p == 0) return -ENOEXEC;
		end = line + n;
	}
	*end = 0;
	while (end > line + 2 && (end[-1] == ' ' || end[-1] == '\t')) *--end = 0;
	for (p = line + 2; *p == ' ' || *p == '\t'; p++) ;
	if (*p == 0) return -ENOEXEC;
	*name = p;
	for (; *p && *p != ' ' && *p != '\t'; p++) ;
	*argument = NULL;
	if (*p) {
		*p++ = 0;
		while (*p == ' ' || *p == '\t') p++;
		if (*p) *argument = p;
	}
	return 1;
}

/* exec: OS_Process 1 "as the caller", which takes the caller's place and
 * keeps its id (Doc.Interface.Programs, "Tasks"), with argv given whole
 * (attributes bit 6) and the environment of envp.  The command line, which
 * OS_GetEnv gives, is the file's RISC OS name and the arguments, as far as
 * they fit.  A file starting "#!" is run by the interpreter it names, with
 * its name in place of argv[0] (POSIX execve's rationale, Linux's
 * binfmt_script), up to four deep as Linux allows.  A file that is neither
 * that nor an AArch64 ELF program, and whose type is Text (&FFF) or Data
 * (&FFD), what a POSIX program's file is made with, is not a program:
 * ENOEXEC, on which a shell runs it as a script itself (POSIX's sh,
 * "Command Search and Execution").  Any other type is run as *Run runs it:
 * an Obey file, a BASIC program, a 32-bit Absolute through the translator. */
static long exec_depth(const char *path, char *const argv[], char *const envp[], int depth)
{
	static char line[4096], env[65536];
	char first[INTERPRETER_LINE] = { 0 }, *name = NULL, *argument = NULL;
	unsigned long load = 0;
	size_t at, envat = 0;
	long out[10], e;

	if ((e = riscos_name(path, line + 1, sizeof line - 1, &load)) < 0) return e;
	if ((e = interpreter(path, first, &name, &argument)) < 0) return e;
	if (e == 1) {
		/* interpreter [argument] path argv[1]... */
		size_t argc = 0;
		if (depth >= 4) return -ELOOP;
		while (argv && argv[argc]) argc++;
		{
			char *more[argc + 3 + (argc == 0)];
			size_t k = 0;
			more[k++] = name;
			if (argument) more[k++] = argument;
			more[k++] = (char *)path;
			for (size_t i = 1; i < argc; i++) more[k++] = argv[i];
			more[k] = NULL;
			return exec_depth(name, more, envp, depth + 1);
		}
	}
	if ((load >> 20) == 0xFFF && (((load >> 8) & 0xFFF) == 0xFFF || ((load >> 8) & 0xFFF) == 0xFFD) &&
	    !(first[0] == 0x7F && first[1] == 'E' && first[2] == 'L' && first[3] == 'F'))
		return -ENOEXEC;

	/* "/" before the name: it is a file's, never a * command's
	 * (OS_Process 1 takes it off again). */
	line[0] = '/';
	at = strlen(line);
	for (int i = 1; argv && argv[i]; i++) {
		size_t length = strlen(argv[i]);
		int quote = length == 0 || strpbrk(argv[i], " \t") != NULL;
		if (at + length + 4 >= sizeof line) break;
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
		/* Start's attributes: argv whole (bit 6, at +32), and argv[0]
		 * (bit 5, at +24), which the kernel uses for argv[0] itself. */
		static char *const none[] = { NULL };
		struct { unsigned flags, group; unsigned long mask, defaults; const char *argv0;
		         char *const *argv; } attr = {
			64, 0, 0, 0, NULL, argv ? argv : none
		};
		/* Not started, and the caller goes on: why, as execve says it. */
		if ((e = process(PR_START, (long)line, 0, (long)env, (long)&attr, out)) < 0)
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

static long exec(const char *path, char *const argv[], char *const envp[])
{
	return exec_depth(path, argv, envp, 0);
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
