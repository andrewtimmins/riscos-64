/*aarch64.h - the AArch64 back end (see aarch64.c)*/
#ifndef aarch64_H
#define aarch64_H

#include <stdio.h>

#ifndef os_H
   #include "oslib/os.h"
#endif
#ifndef lookup_H
   #include "lookup.h"
#endif

/*TRUE when generating for AArch64: C headers use 32-bit words for addresses
  in blocks and for handles; the library is AArch64 veneers.*/
extern osbool Aarch64;
extern lookup_t main_wide;

extern osbool aarch64_wide_name (const char *id);
extern osbool aarch64_int64_name (const char *id);
extern os_error *aarch64_load_wide (const char *file);

extern os_error *aarch64_output (const char *title, const char *author,
      lookup_t types, lookup_t swis, const char *output, osbool one_file);

#endif
