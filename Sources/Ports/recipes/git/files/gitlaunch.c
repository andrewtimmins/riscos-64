/* gitlaunch: /usr/bin/git, which starts git itself
 * (/usr/libexec/git-core/git) with RISCOS_TYPE_SUFFIX=0 unless the
 * environment already sets it.
 *
 * CLib takes a name ending ",xxx" as a file of that RISC OS type
 * (sys_types.c, 27/11/2026): "!Run,feb" checked out would become "!Run"
 * of type &FEB, and git would then find "!Run,feb" deleted and "!Run"
 * untracked.  A working tree keeps its names exactly as the repository
 * has them, so git runs with the suffix rule off by default; set
 * RISCOS_TYPE_SUFFIX=1 to have it on.  git's own helpers and the git it
 * runs again (git-core/git, git-remote-https) inherit the setting.
 *
 * Copyright 2026 RiscOS-64 contributors.  Licensed under the Apache
 * License, Version 2.0. */

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define GIT "/usr/libexec/git-core/git"

int main(int argc, char **argv)
{
	(void)argc;
	if (getenv("RISCOS_TYPE_SUFFIX") == NULL && setenv("RISCOS_TYPE_SUFFIX", "0", 1) != 0) {
		fprintf(stderr, "git: setenv: %s\n", strerror(errno));
		return 128;
	}
	execv(GIT, argv);
	fprintf(stderr, "git: %s: %s\n", GIT, strerror(errno));
	return 128;
}
