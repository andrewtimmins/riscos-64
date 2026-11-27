/* Names ending ",xxx": a file's RISC OS type in its POSIX name.
 *
 * On 32-bit RISC OS a program built with UnixLib names a file "foo,ffb"
 * to make "foo" of type &FFB, and finds "foo" by either name (libunixlib
 * common/riscosify.c, __RISCOSIFY_FILETYPE_EXT).  Archives, build trees
 * and our own tools (mkdebapp, winapps, rdtree) carry types that way, so
 * every ported program here does the same, in one place, under the
 * system calls: tar, cp, unzip and Python make typed files rather than
 * files literally called "foo,ffb" (27/11/2026).  Before, each tool typed
 * its own output afterwards (rostool types, filetype_set), or did not.
 *
 * The rules, for a name whose last part ends in a comma and three
 * hexadecimal digits after at least one other character:
 *
 *   - If an object of that very name is there, it is that object: a file
 *     really called "foo,ffb" (made on another system, or before this)
 *     stays reachable, and a FAT or NTFS disc, whose driver keeps the type
 *     in the name itself (FileSys.FatFS c.name), is left to its driver.
 *   - Otherwise the name means "foo", whether it is there or not, and a
 *     call that makes a file (open with O_CREAT, rename, link) makes
 *     "foo".  open gives the file the type when it made the file or
 *     truncated it; rename gives the file it moved the type.  A directory
 *     is never given one (RISC OS's directories have none), and a link's
 *     new name makes no new object, so it changes no type.
 *   - A directory's name, a symbolic link's own name, mkdir and mknod are
 *     taken as they are.
 *
 * RISCOS_TYPE_SUFFIX=0 (or off, or no) in the environment turns it off,
 * for a program that must keep such names as they are: git in a working
 * tree whose files are named "!Run,feb" (this tree's own), which would
 * otherwise check them out as typed files and then find "!Run" untracked.
 * PosixEnv$RISCOS_TYPE_SUFFIX sets it for everything started after.
 *
 * Listing a directory gives the names as they are ("foo", not "foo,ffb"):
 * which types to show in names, if any, is a choice no program here has
 * asked for yet.  Only names ending ",xxx" pay for any of this: one more
 * Stat to see whether the name itself is there.
 *
 *   OS_Path 7     Stat, from a directory's descriptor (R6, -1 the current
 *                 directory; R7 AT_SYMLINK_NOFOLLOW)
 *   OS_Path 13    ReadLink: /proc/self/fd/<n>, the name a directory's
 *                 descriptor was opened by (FileSys.ProcFS c.driver)
 *   OS_File 18    set a file's type: R1 its name, R2 the type */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "riscos.h"

enum { P_STATAT = 7, P_READLINK = 13 };

static int hex(char c)
{
	return c >= '0' && c <= '9' ? c - '0'
	     : c >= 'a' && c <= 'f' ? c - 'a' + 10
	     : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

/* Whether RISCOS_TYPE_SUFFIX leaves this on (read only for a name with
 * a suffix, so never before the environment is there). */
static int wanted(void)
{
	const char *v = getenv("RISCOS_TYPE_SUFFIX");

	return v == NULL || !(strcmp(v, "0") == 0 || strcasecmp(v, "off") == 0 || strcasecmp(v, "no") == 0);
}

/* The type name's last part carries, or -1. */
static int suffix(const char *name)
{
	const char *leaf;
	size_t n;

	if (name == NULL) return -1;
	leaf = strrchr(name, '/');
	leaf = leaf ? leaf + 1 : name;
	n = strlen(leaf);
	if (n < 5 || leaf[n - 4] != ',' || hex(leaf[n - 3]) < 0 || hex(leaf[n - 2]) < 0 ||
	    hex(leaf[n - 1]) < 0)
		return -1;
	if ((n == 5 && leaf[0] == '.') || (n == 6 && leaf[0] == '.' && leaf[1] == '.'))
		return -1;                          /* ".,fff" and "..,fff" are no file's */
	if (!wanted()) return -1;
	return hex(leaf[n - 3]) << 8 | hex(leaf[n - 2]) << 4 | hex(leaf[n - 1]);
}

/* 0 if dirfd and name lead to something (not following a link at the
 * end), else -errno. */
static long there(long dirfd, const char *name)
{
	unsigned char block[128];
	long r[10];

	__riscos_regs(r);
	r[0] = P_STATAT; r[1] = (long)name; r[2] = (long)block;
	r[6] = dirfd == AT_FDCWD ? -1 : dirfd; r[7] = AT_SYMLINK_NOFOLLOW;
	return __riscos_call(OS_Path, r);
}

/* name without its last four characters, in stem; false if it does not
 * fit. */
static int strip(const char *name, char *stem, size_t size)
{
	size_t n = strlen(name) - 4;

	if (n + 1 > size) return 0;
	memcpy(stem, name, n);
	stem[n] = 0;
	return 1;
}

hidden const char *__riscos_typed_name(long dirfd, const char *name, char *stem, size_t size)
{
	if (suffix(name) < 0 || there(dirfd, name) != -ENOENT || !strip(name, stem, size))
		return name;
	return stem;
}

hidden const char *__riscos_typed_make(long dirfd, const char *name, char *stem, size_t size,
                                       int *type, int *was)
{
	int t = suffix(name);

	*type = -1;
	*was = 0;
	if (t < 0 || there(dirfd, name) != -ENOENT || !strip(name, stem, size))
		return name;
	*type = t;
	*was = there(dirfd, stem) == 0;
	return stem;
}

hidden long __riscos_type_set(long dirfd, const char *name, int type)
{
	char whole[1024], riscos[1024];
	long r[10], kind, e;

	if (name[0] == '/' || dirfd == AT_FDCWD) {
		if (strlen(name) + 1 > sizeof whole) return -ENAMETOOLONG;
		strcpy(whole, name);
	} else {
		/* From a directory's descriptor: the name it was opened by. */
		char link[32];
		size_t n;

		snprintf(link, sizeof link, "/proc/self/fd/%ld", dirfd);
		__riscos_regs(r);
		r[0] = P_READLINK; r[1] = (long)link; r[2] = (long)whole; r[3] = sizeof whole - 1;
		r[6] = -1;
		if ((e = __riscos_call(OS_Path, r)) < 0) return e;
		n = (size_t)r[0];
		if (n == 0 || n + 1 + strlen(name) + 1 > sizeof whole) return -ENAMETOOLONG;
		whole[n] = '/';
		strcpy(whole + n + 1, name);
	}
	if ((e = __riscos_filename(whole, riscos, sizeof riscos, &kind, NULL)) < 0) return e;
	if (kind == 2) return 0;                  /* a directory has no type */
	__riscos_regs(r);
	r[0] = 18; r[1] = (long)riscos; r[2] = type;
	return __riscos_call(OS_File, r);
}
