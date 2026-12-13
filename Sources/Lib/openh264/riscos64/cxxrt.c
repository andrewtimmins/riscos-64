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
/* cxxrt.c: the C++ run-time OpenH264 needs in a module, where there is no
 * libstdc++: operator new and delete over KernelLib's malloc (OpenH264
 * is built without exceptions: a failed new gives NULL, which its code
 * tests), and a pure virtual call, which cannot happen in correct code.
 * And the few C library calls KernelLib has no use for: getpid (a name
 * for the encoder's events, which are not named here), localtime and
 * strftime (the time in its debug file names, never written here), and
 * log and log10 (its rate control's quantiser steps and the PSNR it
 * reports), which this file is built with the FP registers for. */

#include <stddef.h>

#include "stdlib.h"
#include "time.h"

void *_Znwm(size_t n);          /* operator new (size_t) */
void *_Znam(size_t n);          /* operator new[] (size_t) */
void  _ZdlPv(void *p);          /* operator delete (void *) */
void  _ZdaPv(void *p);          /* operator delete[] (void *) */
void  _ZdlPvm(void *p, size_t n);
void  _ZdaPvm(void *p, size_t n);
void  __cxa_pure_virtual(void);

void *_Znwm(size_t n) { return malloc(n != 0 ? n : 1); }
void *_Znam(size_t n) { return malloc(n != 0 ? n : 1); }
void  _ZdlPv(void *p) { free(p); }
void  _ZdaPv(void *p) { free(p); }
void  _ZdlPvm(void *p, size_t n) { (void)n; free(p); }
void  _ZdaPvm(void *p, size_t n) { (void)n; free(p); }
void  __cxa_pure_virtual(void) { abort(); }

int    getpid(void);
struct tm *localtime(const time_t *t);
size_t strftime(char *s, size_t max, const char *format, const struct tm *tm);

int getpid(void) { return 1; }
struct tm *localtime(const time_t *t) { (void)t; return NULL; }
size_t strftime(char *s, size_t max, const char *format, const struct tm *tm)
{
  (void)format;
  (void)tm;
  if (max > 0)
    s[0] = 0;
  return 0;
}

double log(double x);
double log10(double x);

/* The natural logarithm: x = m * 2^e with m in [sqrt(1/2), sqrt(2)), then
 * log m = 2 atanh(s), s = (m - 1) / (m + 1), |s| < 0.172, whose series
 * has converged to a double's precision by the 21st power. */
double log(double x)
{
  union { double d; unsigned long long u; } v;
  double m, s, s2, sum, term;
  int    e;

  if (!(x > 0.0))
    return x == 0.0 ? -__builtin_huge_val() : __builtin_nan("");
  if (x == __builtin_huge_val())
    return x;
  v.d = x;
  e = (int)((v.u >> 52) & 0x7FFu);
  if (e == 0) {                           /* subnormal: scale it up first */
    v.d = x * 18014398509481984.0;        /* 2^54 */
    e = (int)((v.u >> 52) & 0x7FFu) - 54;
  }
  e -= 1023;
  v.u = (v.u & 0x000FFFFFFFFFFFFFull) | 0x3FF0000000000000ull;
  m = v.d;                                /* [1, 2) */
  if (m > 1.4142135623730951) {
    m *= 0.5;
    e++;
  }
  s = (m - 1.0) / (m + 1.0);
  s2 = s * s;
  sum = 0.0;
  term = s;
  for (int k = 1; k <= 21; k += 2) {
    sum += term / k;
    term *= s2;
  }
  return 2.0 * sum + e * 0.69314718055994530942;
}

double log10(double x)
{
  return log(x) * 0.43429448190325182765;
}
