/* unistd.h: KernelLib's, with getpid (c.compat). */
#ifndef ARCHIVEFS_UNISTD_H
#define ARCHIVEFS_UNISTD_H
#include_next <unistd.h>
pid_t getpid(void);
#endif
