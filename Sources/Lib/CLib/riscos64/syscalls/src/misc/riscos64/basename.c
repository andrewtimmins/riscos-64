/* RiscOS-64: musl 1.2.6's basename, defined as __xpg_basename with
 * basename a weak alias of it.  libc.so's basename is glibc's GNU one
 * (ldso/riscos64/glibc_string.c), for glibc-built programs; our libgen.h
 * binds basename to __xpg_basename, so native programs keep POSIX's
 * (Doc.Plans.LinuxBinaries 2.4). */
#include <string.h>

char *__xpg_basename(char *s)
{
	size_t i;
	if (!s || !*s) return ".";
	i = strlen(s)-1;
	for (; i&&s[i]=='/'; i--) s[i] = 0;
	for (; i&&s[i-1]!='/'; i--);
	return s+i;
}

/* basename by its symbol, not its declaration, which our libgen.h binds
 * to __xpg_basename. */
__asm__(".weak basename\n.type basename, %function\n.set basename, __xpg_basename");
