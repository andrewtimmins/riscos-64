/* The user database (Doc.Plans.Users, step 1).
 *
 * musl reads /etc/passwd and /etc/group, which are <UnixFS$/etc>'s if
 * that is set (Kernel c.ospath).  Without them, as on every machine until
 * step 2 gives them out, a task still finds the users it can be: every
 * task starts as root, and POSIX's tests, and programs that drop root,
 * look for nobody by getpwnam or getpwent.  The lines are Debian's, as
 * the design names them (root, and nobody and nogroup at 65534), in the
 * format passwd(5) and group(5) give, so musl's own readers read them, as
 * resolvconf.c falls back to the Resolver module's servers. */

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include "sys_users.h"

static const char passwd_lines[] =
	"root:x:0:0:root:/root:/bin/bash\n"
	"nobody:x:65534:65534:nobody:/nonexistent:/usr/sbin/nologin\n";

static const char group_lines[] =
	"root:x:0:\n"
	"nogroup:x:65534:\n";

hidden FILE *__riscos_etc_open(const char *name)
{
	FILE *f = fopen(name, "rbe");
	const char *text;

	if (f || (errno != ENOENT && errno != ENOTDIR)) return f;
	if (!strcmp(name, "/etc/passwd")) text = passwd_lines;
	else if (!strcmp(name, "/etc/group")) text = group_lines;
	else return 0;
	return fmemopen((void *)text, strlen(text), "r");
}
