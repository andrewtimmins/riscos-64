/*
 * Copyright 2026 RISC OS Developments Ltd
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/* ft/ftstdlib.h: FreeType's C library (FT_CONFIG_STANDARD_LIBRARY_H) for
 * NetPrinters, a module: KernelLib's string and memory routines, no
 * files (fonts come from the PDF in memory), and c.ftjmp's setjmp. */

#ifndef FTSTDLIB_H_
#define FTSTDLIB_H_

#include <stddef.h>
#include <stdint.h>
#include <limits.h>
#include "string.h"
#include "stdlib.h"
#include "stdio.h"
#include <stdarg.h>

#define ft_ptrdiff_t  ptrdiff_t
#define FT_CHAR_BIT    CHAR_BIT
#define FT_USHORT_MAX  USHRT_MAX
#define FT_INT_MAX     INT_MAX
#define FT_INT_MIN     INT_MIN
#define FT_UINT_MAX    UINT_MAX
#define FT_LONG_MIN    LONG_MIN
#define FT_LONG_MAX    LONG_MAX
#define FT_ULONG_MAX   ULONG_MAX
#define FT_LLONG_MAX   LLONG_MAX
#define FT_LLONG_MIN   LLONG_MIN
#define FT_ULLONG_MAX  ULLONG_MAX

#define ft_memchr   memchr
#define ft_memcmp   memcmp
#define ft_memcpy   memcpy
#define ft_memmove  memmove
#define ft_memset   memset
#define ft_strcat   strcat
#define ft_strcmp   strcmp
#define ft_strcpy   strcpy
#define ft_strlen   strlen
#define ft_strncmp  strncmp
#define ft_strncpy  strncpy
#define ft_strrchr  strrchr
#define ft_strstr   strstr

#define FT_FILE      void
#define ft_fclose(f)          ((void)(f), 0)
#define ft_fopen(n, m)        ((void *)0)
#define ft_fread(b, s, n, f)  0
#define ft_fseek(f, o, w)     (-1)
#define ft_ftell(f)           (-1L)
#define ft_snprintf  snprintf

#define ft_qsort  qsort
#define ft_scalloc   calloc
#define ft_sfree     free
#define ft_smalloc   malloc
#define ft_srealloc  realloc
#define ft_strtol  strtol
#define ft_getenv(n)  ((char *)0)

typedef long np_jmp_buf[14];
int  np_setjmp(np_jmp_buf env);
void np_longjmp(np_jmp_buf env, int val) __attribute__((noreturn));
#define ft_jmp_buf     np_jmp_buf
#define ft_longjmp     np_longjmp
#define ft_setjmp( b ) np_setjmp( *(ft_jmp_buf*) &(b) )

#endif
