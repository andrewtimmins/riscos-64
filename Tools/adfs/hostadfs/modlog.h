/* The host's KernelLib h.modlog: c.desks says its lines on stdout. */
#ifndef modlog_h
#define modlog_h
#include <stdio.h>
static inline void modlog_say(const char *line) { puts(line); }
#endif
