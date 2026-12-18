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

/* test/crashtest.c: a native program that crashes on purpose, for proving
 * the crash reporter in QEMU (not on any card or in the ROM).
 *
 *   CrashTest           a write through a null pointer, two calls deep
 *   CrashTest abort     abort() (SIGABRT)
 *
 * The calls are kept apart (noinline) so the backtrace has frames. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

__attribute__((noinline)) static void write_through(volatile int *p)
{
  *p = 42;
}

__attribute__((noinline)) static void deeper(volatile int *p)
{
  write_through(p);
  printf("not reached\n");
}

int main(int argc, char *argv[])
{
  volatile int *nowhere = NULL;

  if (argc > 1 && strcmp(argv[1], "abort") == 0)
    abort();
  printf("CrashTest: writing through a null pointer\n");
  fflush(stdout);
  deeper(nowhere);
  return 0;
}
