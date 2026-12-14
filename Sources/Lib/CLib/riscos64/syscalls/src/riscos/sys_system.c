/* The system and its one user: uname, ids and limits.  RiscOS-64 has
 * one user, so every id is 0 (Doc.Interface.Programs). */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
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

/* uname as a Linux program sees it: what LinuxSubsystem's helper gives a
 * static Linux program (Linux.LinuxSubsystem helper c.helper, uname_call;
 * Doc.PRM 6 05-LinuxSubsystem), for a program in the loader's glibc mode
 * (a Debian program, through ld-linux-aarch64.so.1: ldso/dynlink.c sets
 * __riscos_linux_uname) and for a system call from Linux code in a
 * native task (linuxcode.c).  Such programs read the release as a Linux
 * version: Chromium 156 sscanfs it with "%d.%d" and CHECKs for two
 * numbers (its MREMAP_DONTUNMAP test, needing 5.13), so "RISC OS 8.00"
 * killed every child it started (tchrome, 14/12/2026).  Our own programs
 * keep "RISC OS". */
hidden int __riscos_linux_uname;

static void copy(char *to, const char *from, size_t size)
{
	strncpy(to, from, size - 1);
	to[size - 1] = 0;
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

hidden long __riscos_uname_linux(struct utsname *u)
{
	long e = name(u);

	if (e < 0) return e;
	copy(u->sysname, "Linux", sizeof u->sysname);
	copy(u->release, "6.6.0-riscos64", sizeof u->release);
	copy(u->version, "#1 SMP RISC OS 8.00 LinuxSubsystem", sizeof u->version);
	if (u->domainname[0] == 0) copy(u->domainname, "(none)", sizeof u->domainname);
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

/* Capabilities.  The kernel decides by user id (h.cred): root may do
 * what any capability allows, anyone else none of it.  capget says so: a
 * task whose effective id is 0 has every capability (CAP_LAST_CAP 40)
 * permitted and effective, any other none.  capset is accepted for sets
 * within what the caller has, and remembered for capget, so a program
 * that drops what it does not need goes on; the kernel still decides by
 * user id, which a program that means to lose root does with setuid. */
#define CAP_V1 0x19980330u
#define CAP_V2 0x20071026u
#define CAP_V3 0x20080522u
#define CAP_ALL 0x1ffffffffffull           /* bits 0 to 40 */
struct cap_header { uint32_t version; int pid; };
struct cap_data { uint32_t effective, permitted, inheritable; };
static struct { int set; uint64_t effective, permitted, inheritable; } cap_own;

static long cap_task_root(long pid)
{
	long r[10], e;
	unsigned w[6];
	__riscos_regs(r);
	r[0] = 20; r[1] = pid; r[2] = (long)w; r[3] = sizeof w;   /* OS_Process 20: ReadIds */
	if ((e = __riscos_call(OS_Process, r)) < 0) return e == -EINVAL ? -ESRCH : e;
	return w[1] == 0;
}

static long cap_get(struct cap_header *h, struct cap_data *d, int set)
{
	unsigned words;
	uint64_t eff, perm, inh = 0;
	long root, self = 0;

	if (h->version != CAP_V1 && h->version != CAP_V2 && h->version != CAP_V3) {
		h->version = CAP_V3;
		return d ? -EINVAL : 0;
	}
	if (h->pid < 0) return -EINVAL;
	words = h->version == CAP_V1 ? 1 : 2;
	{
		long r[10];
		__riscos_regs(r);
		r[0] = 5;                                 /* OS_Process 5: Identify */
		if (__riscos_call(OS_Process, r) == 0) self = r[0];
	}
	if (h->pid != 0 && h->pid != self) {
		if (set) return -EPERM;
		if ((root = cap_task_root(h->pid)) < 0) return root;
	} else if ((root = cap_task_root(0)) < 0)
		return root;
	eff = perm = root ? CAP_ALL : 0;
	if ((h->pid == 0 || h->pid == self) && cap_own.set && root) {
		eff = cap_own.effective; perm = cap_own.permitted; inh = cap_own.inheritable;
	}
	if (set) {
		uint64_t ne = 0, np = 0, ni = 0;
		for (unsigned i = 0; i < words; i++) {
			ne |= (uint64_t)d[i].effective << (32 * i);
			np |= (uint64_t)d[i].permitted << (32 * i);
			ni |= (uint64_t)d[i].inheritable << (32 * i);
		}
		if ((np & ~perm) || (ne & ~np) || (ni & ~(inh | perm))) return -EPERM;
		cap_own.set = 1; cap_own.effective = ne; cap_own.permitted = np; cap_own.inheritable = ni;
		return 0;
	}
	if (!d) return 0;
	for (unsigned i = 0; i < words; i++) {
		d[i].effective = (uint32_t)(eff >> (32 * i));
		d[i].permitted = (uint32_t)(perm >> (32 * i));
		d[i].inheritable = (uint32_t)(inh >> (32 * i));
	}
	return 0;
}

/* personality: Linux's only (PER_LINUX, 0) with any of its flags, which
 * change nothing here (addresses are not randomised in any case); the
 * one before is given back, and 0xffffffff only reads.  Kept for the
 * task, until it runs another program. */
static unsigned persona;

static long personality_(unsigned long want)
{
	unsigned was = persona;

	if (want == 0xffffffffu) return was;
	if ((want & 0xff) != 0 || want > 0xffffffffu) return -EINVAL;
	persona = (unsigned)want;
	return was;
}

/* sethostname: the Internet module's name, Inet$HostName, which uname's
 * nodename reads; root only. */
static long set_host_name(const char *name, long length)
{
	long r[10], e;
	char copy[65];

	if (length < 0 || length > 64) return -EINVAL;
	if (one_id(1) != 0) return -EPERM;
	memcpy(copy, name, (size_t)length);
	copy[length] = 0;
	__riscos_regs(r);
	r[0] = (long)"Inet$HostName"; r[1] = (long)copy; r[2] = length; r[3] = 0; r[4] = 0;  /* string */
	if ((e = __riscos_call(OS_SetVarVal, r)) < 0) return e;
	return 0;
}

hidden long __riscos_sys_system(long n, long a, long b, long c, long d, long e, long f)
{
	(void)e; (void)f;
	switch (n) {
	case SYS_sysinfo:
		return system_info((struct sysinfo *)a);
	case SYS_uname:
		if (__riscos_linux_uname) return __riscos_uname_linux((struct utsname *)a);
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
	case SYS_capget:
		return cap_get((struct cap_header *)a, (struct cap_data *)b, 0);
	case SYS_capset:
		return cap_get((struct cap_header *)a, (struct cap_data *)b, 1);
	case SYS_personality:
		return personality_((unsigned long)a);
	case SYS_sethostname:
		return set_host_name((const char *)a, b);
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
