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
