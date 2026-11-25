/* glibc's front door: the remaining small glibc calls the catalogue sweep
 * of 25/11/2026 found Debian's desktop programs import (Doc.Plans.
 * DebianApps-Compat): fstab reading (k3b, 4Pane, Worker), glob_pattern_p
 * (popt), dlmopen (Fcitx 5), gnu_dev_* (device numbers), getutmp(x),
 * sgetspent, ns_msg_getflag and ns_name_ntop, the malloc tracing and
 * profiling hooks (mtrace, _mcount; EFL's eina, parted), and the NIS and
 * BSD r-command calls a desktop has no use for (innetgr, rcmd).  Each
 * is written from glibc's manual and headers: nothing of glibc's code.
 * In libc.so only (ldso/riscos64). */

#define _GNU_SOURCE
#include <arpa/nameser.h>
#include <ctype.h>
#include <dlfcn.h>
#include <errno.h>
#include <mntent.h>
#include <shadow.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* --- <fstab.h>: /etc/fstab, through getmntent -------------------------- */
struct fstab {
	char *fs_spec;
	char *fs_file;
	char *fs_vfstype;
	char *fs_mntops;
	const char *fs_type;
	int fs_freq;
	int fs_passno;
};

static FILE *fstab_file;
static struct fstab fstab_entry;
static struct mntent fstab_ment;
static char fstab_buf[1024];

int setfsent(void)
{
	if (fstab_file) {
		rewind(fstab_file);
		return 1;
	}
	fstab_file = setmntent("/etc/fstab", "r");
	return fstab_file != 0;
}

void endfsent(void)
{
	if (fstab_file)
		endmntent(fstab_file);
	fstab_file = 0;
}

/* fs_type: the first of rw, rq, ro, sw, xx in the options, as BSD's. */
static const char *fstype_of(const char *opts)
{
	static const char *const kinds[] = { "rw", "rq", "ro", "sw", "xx" };
	for (unsigned i = 0; i < sizeof kinds / sizeof *kinds; i++)
		if (hasmntopt(&fstab_ment, kinds[i]))
			return kinds[i];
	(void)opts;
	return "??";
}

struct fstab *getfsent(void)
{
	if (!fstab_file && !setfsent())
		return 0;
	if (!getmntent_r(fstab_file, &fstab_ment, fstab_buf, sizeof fstab_buf))
		return 0;
	fstab_entry.fs_spec = fstab_ment.mnt_fsname;
	fstab_entry.fs_file = fstab_ment.mnt_dir;
	fstab_entry.fs_vfstype = fstab_ment.mnt_type;
	fstab_entry.fs_mntops = fstab_ment.mnt_opts;
	fstab_entry.fs_type = fstype_of(fstab_ment.mnt_opts);
	fstab_entry.fs_freq = fstab_ment.mnt_freq;
	fstab_entry.fs_passno = fstab_ment.mnt_passno;
	return &fstab_entry;
}

static struct fstab *fs_find(const char *what, int by_file)
{
	struct fstab *f;
	if (!setfsent())
		return 0;
	while ((f = getfsent()))
		if (!strcmp(by_file ? f->fs_file : f->fs_spec, what))
			return f;
	return 0;
}

struct fstab *getfsspec(const char *spec) { return fs_find(spec, 0); }
struct fstab *getfsfile(const char *file) { return fs_find(file, 1); }

/* --- glob_pattern_p ---------------------------------------------------- */
/* Whether pattern has a wildcard glob would expand: *, ?, or a [ with a
 * ] after it; with quote, a backslash takes the next character
 * literally. */
int glob_pattern_p(const char *p, int quote)
{
	int open = 0;
	for (; *p; p++) {
		switch (*p) {
		case '?':
		case '*':
			return 1;
		case '\\':
			if (quote && p[1])
				p++;
			break;
		case '[':
			open = 1;
			break;
		case ']':
			if (open)
				return 1;
			break;
		}
	}
	return 0;
}

/* --- dlmopen ----------------------------------------------------------- */
/* One link map is all our loader has: the library joins it, whatever
 * namespace (LM_ID_BASE, LM_ID_NEWLM or another) was asked for.  A
 * program that only wanted the library kept apart still gets it. */
typedef long Lmid_t;
void *dlmopen(Lmid_t lmid, const char *file, int mode)
{
	(void)lmid;
	return dlopen(file, mode);
}

/* --- device numbers, glibc's encoding ---------------------------------- */
unsigned int gnu_dev_major(unsigned long long dev)
{
	return ((dev >> 8) & 0xfff) | ((unsigned int)(dev >> 32) & ~0xfffu);
}

unsigned int gnu_dev_minor(unsigned long long dev)
{
	return (dev & 0xff) | ((unsigned int)(dev >> 12) & ~0xffu);
}

unsigned long long gnu_dev_makedev(unsigned int maj, unsigned int min)
{
	return ((unsigned long long)(maj & 0xfffu) << 8) | ((unsigned long long)(maj & ~0xfffu) << 32) |
	       (min & 0xffu) | ((unsigned long long)(min & ~0xffu) << 12);
}

/* --- getutmp, getutmpx ------------------------------------------------- */
/* glibc's struct utmp and struct utmpx are one layout on AArch64 (384
 * bytes: ut_session and ut_tv are 32-bit there, __WORDSIZE_TIME64_COMPAT32),
 * and a glibc program passes its own, so the copy is of that size. */
#define GLIBC_UTMP_SIZE 384
void getutmp(const void *ux, void *u) { memmove(u, ux, GLIBC_UTMP_SIZE); }
void getutmpx(const void *u, void *ux) { memmove(ux, u, GLIBC_UTMP_SIZE); }

/* --- sgetspent: one line of /etc/shadow -------------------------------- */
static long sp_num(char **s)
{
	char *p = *s, *end;
	char *colon = strchr(p, ':');
	if (colon)
		*colon = 0;
	long v = *p ? strtol(p, &end, 10) : -1;
	if (*p && *end)
		v = -1;
	*s = colon ? colon + 1 : p + strlen(p);
	return v;
}

struct spwd *sgetspent(const char *line)
{
	static struct spwd sp;
	static char buf[1024];
	size_t n = strlen(line);
	if (n >= sizeof buf) {
		errno = ERANGE;
		return 0;
	}
	memcpy(buf, line, n + 1);
	if (n && buf[n - 1] == '\n')
		buf[n - 1] = 0;
	char *p = buf, *c;
	if (!(c = strchr(p, ':')))
		return 0;
	*c = 0;
	sp.sp_namp = p;
	p = c + 1;
	if (!(c = strchr(p, ':')))
		return 0;
	*c = 0;
	sp.sp_pwdp = p;
	p = c + 1;
	sp.sp_lstchg = sp_num(&p);
	sp.sp_min = sp_num(&p);
	sp.sp_max = sp_num(&p);
	sp.sp_warn = sp_num(&p);
	sp.sp_inact = sp_num(&p);
	sp.sp_expire = sp_num(&p);
	long f = sp_num(&p);
	sp.sp_flag = f < 0 ? ~0ul : (unsigned long)f;
	return &sp;
}

/* --- the resolver's message flags and name printing -------------------- */
/* The name in brackets: <arpa/nameser.h> has a macro of it too. */
int (ns_msg_getflag)(ns_msg handle, int flag)
{
	static const struct { unsigned short mask, shift; } bits[] = {
		{ 0x8000, 15 }, { 0x7800, 11 }, { 0x0400, 10 }, { 0x0200, 9 },
		{ 0x0100, 8 }, { 0x0080, 7 }, { 0x0040, 6 }, { 0x0020, 5 },
		{ 0x0010, 4 }, { 0x000f, 0 },
	};
	if (flag < 0 || flag >= (int)(sizeof bits / sizeof *bits))
		return 0;
	return (handle._flags & bits[flag].mask) >> bits[flag].shift;
}

/* A name in wire form (length-prefixed labels, uncompressed) as text:
 * labels joined by dots, ". ; \ ( ) @ $ \"" escaped with a backslash,
 * other unprintable bytes as \DDD; the root as ".".  The length written
 * with its terminating zero, as glibc counts it, or -1 (EMSGSIZE) if dst
 * is too small. */
int ns_name_ntop(const unsigned char *src, char *dst, size_t size)
{
	size_t o = 0;
	const unsigned char *p = src;
	int first = 1;
	for (;;) {
		unsigned len = *p++;
		if (len == 0)
			break;
		if (len > 63) {
			errno = EMSGSIZE;   /* a compression pointer or a bad label */
			return -1;
		}
		if (!first) {
			if (o + 1 >= size)
				goto small;
			dst[o++] = '.';
		}
		first = 0;
		for (unsigned i = 0; i < len; i++) {
			unsigned char ch = *p++;
			if (strchr(".;\\()@$\"", ch) && ch) {
				if (o + 2 >= size)
					goto small;
				dst[o++] = '\\';
				dst[o++] = ch;
			} else if (ch <= 0x20 || ch >= 0x7f) {
				if (o + 4 >= size)
					goto small;
				dst[o++] = '\\';
				dst[o++] = '0' + ch / 100;
				dst[o++] = '0' + ch / 10 % 10;
				dst[o++] = '0' + ch % 10;
			} else {
				if (o + 1 >= size)
					goto small;
				dst[o++] = ch;
			}
		}
	}
	if (first) {
		if (o + 1 >= size)
			goto small;
		dst[o++] = '.';
	}
	if (o >= size)
		goto small;
	dst[o] = 0;
	return (int)o + 1;
small:
	errno = EMSGSIZE;
	return -1;
}

/* --- hooks with nothing behind them ------------------------------------ */
/* Malloc tracing (MALLOC_TRACE): no trace is written. */
void mtrace(void) {}
void muntrace(void) {}

/* gprof's per-call hook, called with the argument registers live: an
 * empty routine, so written as one instruction. */
__asm__(".text\n.global _mcount\n.type _mcount,%function\n_mcount:\n\tret\n.size _mcount,.-_mcount\n");

/* NIS netgroups: there is no netgroup database, so no one is in one. */
int innetgr(const char *netgroup, const char *host, const char *user, const char *domain)
{
	(void)netgroup; (void)host; (void)user; (void)domain;
	return 0;
}

/* The BSD remote shell: not offered. */
int rcmd(char **ahost, unsigned short inport, const char *locuser, const char *remuser,
         const char *cmd, int *fd2p)
{
	(void)ahost; (void)inport; (void)locuser; (void)remuser; (void)cmd; (void)fd2p;
	errno = ENOSYS;
	return -1;
}

/* NSS has one source for each database here (files): a choice is taken
 * and ignored. */
int __nss_configure_lookup(const char *db, const char *service)
{
	(void)db; (void)service;
	return 0;
}

/* GNU printf extensions: not supported; glibc's failure return. */
int register_printf_specifier(int spec, void *render, void *arginfo)
{
	(void)spec; (void)render; (void)arginfo;
	errno = ENOSYS;
	return -1;
}

/* posix_spawn's terminal foreground action (glibc 2.35): our spawn file
 * actions have no such step, so it is refused, as the call's ENOSYS
 * failure lets a caller do it itself. */
int posix_spawn_file_actions_addtcsetpgrp_np(void *fa, int fd)
{
	(void)fa; (void)fd;
	return ENOSYS;
}

/* The program break as glibc's sbrk keeps it, which malloc debuggers and
 * MPI's memory hooks (libucm, libopen-pal) read.  Ours keeps no break of
 * glibc's kind, so it stays null.  An object: in the dynamic list
 * (riscos64/glibc/dynamic.list). */
void *__curbrk;
