/* The user database's files (sys_users.c), for src/passwd/riscos64. */

#ifndef SYS_USERS_H
#define SYS_USERS_H

#include <features.h>
#include <stdio.h>

/* /etc/passwd or /etc/group, opened for reading; without one (no
 * <UnixFS$/etc>, or no such file in it), the two users and groups every
 * task can be: root 0 and nobody 65534, root and nogroup. */
hidden FILE *__riscos_etc_open(const char *name);

#endif
