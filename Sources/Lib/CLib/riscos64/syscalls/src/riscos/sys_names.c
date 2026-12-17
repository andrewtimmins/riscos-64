/* POSIX names as FileSwitch's, for the calls that need a RISC OS name:
 * exec's OS_Process 1 (sys_process.c) and a file type's OS_File 18
 * (sys_types.c).
 *
 * OS_Path 17 (Canonical) gives the name from the root that a name
 * reaches, with "." and ".." gone and the root's links followed (/tmp,
 * /home and /bin as <UnixFS$/home> and <UnixFS$/bin>, /dev/shm); then
 * /FSNAME/DiscName/a/b.c is FSNAME::DiscName.$.a.b/c, or FSNAME:$.a.b/c
 * for a filing system whose one disc has no name (Doc.Interface.Programs,
 * "Decided"), whichever is there. */

#define _GNU_SOURCE
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include "riscos.h"

hidden long __riscos_filename(const char *posix, char *out, size_t size, long *kind,
                              unsigned long *load)
{
	char absolute[1024], *p, *fs, *disc, *rest;
	long r[10], e;

	__riscos_regs(r);
	r[0] = 17; r[1] = (long)posix; r[2] = (long)absolute; r[3] = sizeof absolute;
	if ((e = __riscos_call(OS_Path, r)) < 0) return e;
	if (absolute[0] != '/' || absolute[1] == 0) return -EACCES;   /* the root has no RISC OS name */
	fs = absolute + 1;
	disc = NULL;
	rest = NULL;
	if ((p = strchr(fs, '/')) != NULL) {
		*p++ = 0;
		disc = p;
		rest = strchr(p, '/');
		if (rest) *rest++ = 0;
	}
	for (int with_disc = disc != NULL; with_disc >= 0; with_disc--) {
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
				/* POSIX's ':' is '\xF7' (Kernel h.ospath, path_swap_char). */
				out[at++] = *s == '/' ? '.' : *s == '.' ? '/' : *s == ':' ? '\xF7'
				          : *s == '\xF7' ? ':' : *s;
			}
		}
		out[at] = 0;
		/* OS_File 17 reads an object's catalogue information: R0 0 is
		 * "not found", 1 a file, 2 a directory, 3 an image. */
		__riscos_regs(r);
		r[0] = 17; r[1] = (long)out;
		if (__riscos_call(OS_File, r) == 0 && r[0] != 0) {
			if (kind) *kind = r[0];
			if (load) *load = (unsigned long)r[2] & 0xFFFFFFFFul;
			return 0;
		}
	}
	return -ENOENT;
}

/* A RISC OS name given where a POSIX one is taken: fopen, freopen,
 * remove, rename, opendir, stat, access and mkdir with "Choices:Alarm",
 * "<Choices$Write>.Alarm" or "ADFS::HardDisc4.$.Docs", which 5.30's
 * SharedCLibrary passed to FileSwitch as they were (OS_Find, OS_File and
 * OS_FSControl take any RISC OS name).  The kernel's calls take only POSIX
 * names, so such a name has its <variables> expanded (OS_GSTrans, with
 * quotes and '|' left as they are), is made whole by FileSwitch
 * (OS_FSControl 37, Canonicalise: the path variable expanded, the last
 * part need not exist) and is given as its POSIX name (h.filenames,
 * filename_to_posix, the same mapping).
 *
 * It is a RISC OS name if it does not start with '/' and either starts
 * with '<' and has a '>' after it, or has a ':' after a first part with
 * no '/' or '.' in it: "Choices:", "ADFS::Disc", "RAM:$".  A POSIX name
 * of that shape ("a:b" in the current directory) is left as it is unless
 * FileSwitch knows "a" as a filing system or a path variable. */
hidden int __riscos_is_os_name(const char *name)
{
	const char *p;

	if (name == NULL || name[0] == 0 || name[0] == '/') return 0;
	if (name[0] == '<') return strchr(name + 1, '>') != NULL;
	for (p = name; *p != 0 && *p != ':'; p++)
		if (*p == '/' || *p == '.') return 0;
	return *p == ':' && p != name;
}

hidden const char *__riscos_os_name(const char *name, char *out, size_t size)
{
	char canon[1024], expanded[1024], *p, *q;
	const char *whole = name;
	size_t n = 0;
	long r[10];

	if (!__riscos_is_os_name(name) || size < 2) return name;
	if (strchr(name, '<') != NULL) {
		__riscos_regs(r);
		r[0] = (long)name; r[1] = (long)expanded;
		r[2] = (long)(sizeof expanded | 0xC0000000ul);      /* no quotes, no bars */
		if (__riscos_call(OS_GSTrans, r) != 0 || r[2] < 0 || (size_t)r[2] >= sizeof expanded - 1)
			return name;
		expanded[r[2]] = 0;
		whole = expanded;
	}
	__riscos_regs(r);
	r[0] = 37; r[1] = (long)whole; r[2] = (long)canon; r[5] = sizeof canon;
	if (__riscos_call(OS_FSControl, r) != 0 || r[5] < 0) return name;
	/* FSNAME::Disc.$.a.b or FSNAME:$.a.b; a special field (net#arf:) has
	 * no POSIX name. */
	if (!(p = strchr(canon, ':')) || p == canon || memchr(canon, '#', (size_t)(p - canon)))
		return name;
	out[n++] = '/';
	for (q = canon; q < p && n + 1 < size; q++) out[n++] = *q;   /* FS */
	p++;
	if (*p == ':') {                                              /* ::Disc */
		p++;
		if (n + 1 < size) out[n++] = '/';
		while (*p && *p != '.' && n + 1 < size) out[n++] = *p++;
	}
	if (*p == '.') p++;
	if (*p == '$') p++;
	for (; *p && n + 1 < size; p++)
		out[n++] = *p == '.' ? '/' : *p == '/' ? '.' : *p == '\xF7' ? ':' : *p;
	out[n] = 0;
	return n + 1 < size ? out : name;
}
