/* string.h: KernelLib's, with what libarchive also uses (c.compat). */
#ifndef ARCHIVEFS_STRING_H
#define ARCHIVEFS_STRING_H
#include_next <string.h>
char *strdup(const char *s);
char *strndup(const char *s, size_t n);
char *strerror(int e);
#endif
