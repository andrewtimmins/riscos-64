/* RiscOS-64: musl 1.2.6's, with basename bound to __xpg_basename: libc.so's basename is glibc's
 * GNU one, for glibc-built programs (Doc.Plans.LinuxBinaries 2.4). */
#ifndef _LIBGEN_H
#define _LIBGEN_H

#include <features.h>

#ifdef __cplusplus
extern "C" {
#endif

char *dirname(char *);
char *basename(char *);
__REDIR(basename, __xpg_basename);

#ifdef __cplusplus
}
#endif

#endif
