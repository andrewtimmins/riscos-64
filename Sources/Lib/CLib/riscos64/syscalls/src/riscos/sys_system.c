/* The system and its one user: uname, ids and limits.  RiscOS-64 has
 * one user, so every id is 0 (Doc.Interface.Programs). */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/sysinfo.h>
#include <sys/utsname.h>
#include "syscall.h"
#include "riscos.h"

/* sys_memory.c */
hidden int __riscos_user_writable(const void *where, unsigned long length);

/* A ROM string (OS_ReadSysInfo 9: 0 the OS's name, 2 its build date). */
static void rom_string(long which, char *out, size_t size)
{
	long r[10];
	__riscos_regs(r);
	r[0] = 9; r[1] = which;
	out[0] = 0;
	if (__riscos_call(OS_ReadSysInfo, r) == 0 && r[0] != 0) {
		strncpy(out, (const char *)r[0], size - 1);
		out[size - 1] = 0;
	}
}

/* getrandom: a read of /dev/urandom (Kernel c.random: ChaCha20 keyed
 * from the hardware generator), which once keyed never blocks, so the
 * flags change nothing.  Read in one go, as Linux gives up to 32 MB. */
static long random_bytes(void *buffer, size_t length)
{
	long fd = __riscos_sys_file(SYS_openat, AT_FDCWD, (long)"/dev/urandom",
	                            O_RDONLY | O_CLOEXEC, 0, 0, 0), n;

	if (fd < 0) return fd;
	if (length > 33554431) length = 33554431;
	n = __riscos_sys_file(SYS_read, fd, (long)buffer, (long)length, 0, 0, 0);
	__riscos_sys_file(SYS_close, fd, 0, 0, 0, 0, 0);
	return n;
}

static long name(struct utsname *u)
{
	long r[10];

	memset(u, 0, sizeof *u);
	strcpy(u->sysname, "RISC OS");
	/* The machine's name, as the Internet stack has it. */
	__riscos_regs(r);
	r[0] = (long)"Inet$HostName"; r[1] = (long)u->nodename; r[2] = sizeof u->nodename - 1;
	r[3] = 0; r[4] = 3;                   /* from the start, as a string */
	if (__riscos_call(OS_ReadVarVal, r) == 0) u->nodename[r[2]] = 0;
	else u->nodename[0] = 0;
	rom_string(0, u->release, sizeof u->release);
	rom_string(2, u->version, sizeof u->version);
	strcpy(u->machine, "aarch64");
	return 0;
}

/* sysinfo: the RAM there is (OS_ReadMemMapInfo: the page size and the
 * pages, OS_Memory 8's DRAM figure) and the RAM nobody has (the free pool,
 * OS_ReadDynamicArea 6), in bytes, and the seconds since boot (OS_Clock,
 * clock 7).  What musl's sysconf(_SC_PHYS_PAGES, _SC_AVPHYS_PAGES) and
 * GCC's physmem_total read.  There is no swap and no high memory, so
 * those are 0; load averages are not kept, and are 0 too. */
static long system_info(struct sysinfo *info)
{
	long r[10], e;
	uint64_t page, pages, free_bytes;

	memset(info, 0, sizeof *info);
	__riscos_regs(r);
	if ((e = __riscos_call(OS_ReadMemMapInfo, r)) < 0) return e;
	page = (uint64_t)r[0];
	pages = (uint64_t)(uint32_t)r[1];
	__riscos_regs(r);
	r[0] = 6;                             /* the free pool */
	if ((e = __riscos_call(OS_ReadDynamicArea, r)) < 0) return e;
	free_bytes = (uint64_t)r[1];
	__riscos_regs(r);
	r[0] = 0; r[1] = 7;                   /* Read, CLOCK_BOOTTIME */
	if ((e = __riscos_call(OS_Clock, r)) < 0) return e;
	info->uptime = r[0] / 1000000000;
	info->totalram = page * pages;
	info->freeram = free_bytes;
	info->mem_unit = 1;
	return 0;
}

/* OS_Process 17 keeps each task's limits, by Linux's numbers, and keeps
 * them across fork and exec; it enforces RLIMIT_NOFILE and RLIMIT_AS (OS_VM's
 * addresses) and keeps the
 * rest for the program to read, as Linux keeps RLIMIT_RSS. */
static long limits(long pid, long resource, const struct rlimit *new, struct rlimit *old)
{
	long r[10], e;

	if (pid != 0) return -EPERM;
	if (resource < 0 || resource >= RLIM_NLIMITS) return -EINVAL;
	__riscos_regs(r);
	r[0] = 17; r[1] = resource;
	if (new) { r[2] = 1; r[3] = (long)new->rlim_cur; r[4] = (long)new->rlim_max; }
	if (old && !__riscos_user_writable(old, sizeof *old)) return -EFAULT;
	if ((e = __riscos_call(OS_Process, r)) < 0) return e;
	if (old) { old->rlim_cur = (rlim_t)r[3]; old->rlim_max = (rlim_t)r[4]; }
	return 0;
}

/* A task's user and group ids (OS_Process 20 to 22; Kernel h.cred,
 * Doc.Plans.Users): real, effective and saved, and up to 32 others, the
 * task's own, every task the kernel starts being root's.  The kernel
 * applies POSIX's rules for each call (Linux's, with the saved ids). */
enum { PR_READIDS = 20, PR_SETIDS = 21, PR_SETGROUPS = 22 };
enum { IDS_RES = 0, IDS_RE = 1, IDS_ONE = 2, IDS_GROUP = 4 };
#define GROUPS_MAX 32

/* The caller's ids into w (6 words, then the groups); the number of
 * groups, or an error. */
static long read_ids(unsigned w[6 + GROUPS_MAX])
{
	long r[10], e;
	__riscos_regs(r);
	r[0] = PR_READIDS; r[1] = 0; r[2] = (long)w; r[3] = (6 + GROUPS_MAX) * sizeof w[0];
	if ((e = __riscos_call(OS_Process, r)) < 0) return e;
	return r[0];
}

static long set_ids(long call, long real, long effective, long saved)
{
	long r[10];
	__riscos_regs(r);
	r[0] = PR_SETIDS; r[1] = call;
	r[2] = (unsigned)real; r[3] = (unsigned)effective; r[4] = (unsigned)saved;
	return __riscos_call(OS_Process, r);
}

/* getuid and the rest: which word, of the caller's six. */
static long one_id(int which)
{
	unsigned w[6 + GROUPS_MAX];
	long e = read_ids(w);
	return e < 0 ? e : (long)w[which];
}

static long three_ids(int first, unsigned *a, unsigned *b, unsigned *c)
{
	unsigned w[6 + GROUPS_MAX];
	long e = read_ids(w);
	if (e < 0) return e;
	*a = w[first]; *b = w[first + 1]; *c = w[first + 2];
	return 0;
}

static long get_groups(long size, unsigned *list)
{
	unsigned w[6 + GROUPS_MAX];
	long n = read_ids(w);
	if (n < 0 || size == 0) return n;
	if (size < n) return -EINVAL;
	memcpy(list, w + 6, (size_t)n * sizeof w[0]);
	return n;
}

static long set_groups(long count, const unsigned *list)
{
	long r[10];
	if (count < 0 || count > GROUPS_MAX) return -EINVAL;
	__riscos_regs(r);
	r[0] = PR_SETGROUPS; r[1] = count; r[2] = (long)list;
	return __riscos_call(OS_Process, r);
}

hidden long __riscos_sys_system(long n, long a, long b, long c, long d, long e, long f)
{
	(void)e; (void)f;
	switch (n) {
	case SYS_sysinfo:
		return system_info((struct sysinfo *)a);
	case SYS_uname:
		return name((struct utsname *)a);
	case SYS_getuid: return one_id(0);
	case SYS_geteuid: return one_id(1);
	case SYS_getgid: return one_id(3);
	case SYS_getegid: return one_id(4);
	case SYS_getresuid:
		return three_ids(0, (unsigned *)a, (unsigned *)b, (unsigned *)c);
	case SYS_getresgid:
		return three_ids(3, (unsigned *)a, (unsigned *)b, (unsigned *)c);
	case SYS_setuid: return set_ids(IDS_ONE, a, -1, -1);
	case SYS_setgid: return set_ids(IDS_ONE | IDS_GROUP, a, -1, -1);
	case SYS_setreuid: return set_ids(IDS_RE, a, b, -1);
	case SYS_setregid: return set_ids(IDS_RE | IDS_GROUP, a, b, -1);
	case SYS_setresuid: return set_ids(IDS_RES, a, b, c);
	case SYS_setresgid: return set_ids(IDS_RES | IDS_GROUP, a, b, c);
	case SYS_setfsuid:
		/* No filesystem ids: they are the effective ones, and setfsuid
		 * changes nothing and gives them, as Linux does for a caller
		 * that may not change them. */
		return one_id(1);
	case SYS_setfsgid:
		return one_id(4);
	case SYS_getgroups:
		return get_groups(a, (unsigned *)b);
	case SYS_setgroups:
		return set_groups(a, (const unsigned *)b);
	case SYS_prlimit64:
		return limits(a, b, (const struct rlimit *)c, (struct rlimit *)d);
	case SYS_getrlimit:
		return limits(0, a, NULL, (struct rlimit *)b);
	case SYS_setrlimit:
		return limits(0, a, (const struct rlimit *)b, NULL);
	case SYS_getrandom:
		return random_bytes((void *)a, (size_t)b);
	default:
		/* sysinfo,
		 * sethostname, setdomainname, syslog, reboot, mount, umount2,
		 * swapon, swapoff, acct, chroot, pivot_root, capget, capset,
		 * getpriority, setpriority, personality, quotactl, the module
		 * calls, inotify, fanotify, the System V IPC
		 * and message queue calls. */
		return -ENOSYS;
	}
}
