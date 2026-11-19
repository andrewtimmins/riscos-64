/* riscos64.h: what dropbear's riscos64 patch calls (riscos64/session.c,
 * Doc.Plans.SSH).  Included by upstream's includes.h when RISCOS64 is
 * defined. */
#ifndef DROPBEAR_RISCOS64_H
#define DROPBEAR_RISCOS64_H

#include <pwd.h>

int  dropbear_main(int argc, char **argv, const char *multipath);

void riscos64_log(int priority, const char *text);
void riscos64_auth_failed(const char *name);
void riscos64_auth_succeeded(const char *name);
int  riscos64_authenticate(const char *name, const char *password);
int  riscos64_shell_allowed(const char *shell);
int  riscos64_pty_allocate(int *ptyfd, int *ttyfd, char *namebuf, int namebuflen);
void riscos64_pty_release(const char *tty_name);
void riscos64_pty_make_controlling_tty(int *ttyfd, const char *tty_name);
void riscos64_choose_shell(const char **cmd, char **usershell, unsigned int maxfd);

#endif
