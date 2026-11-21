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

/* CLib's getenv (riscos64/syscalls/src/env/riscos64/getenv.c) on the host,
 * with OS_ReadVarVal answered from a table of system variables: environ
 * first; a "$" name from the system variables, as the desktop has them
 * when asked; a POSIX name, a wildcard or an "=" never; a long value read
 * by growing the buffer; one value's copy shared and never overwritten. */

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

/* What the file takes from riscos.h, the real one kept out (its guard). */
#define RISCOS_H
#define hidden
#define XOS_Bit       0x20000ul
#define RISCOS_V      (1ul << 28)
#define OS_ReadVarVal 0x23ul

static void __riscos_regs(long r[10])
{
  for (int i = 0; i < 10; i++)
    r[i] = 0;
}

static struct { const char *name; const char *value; } vars[8];
static char long_value[1000];
static int  calls;
static struct { unsigned errnum; char mess[32]; } not_found = { 0x124, "not found" },
                                                  overflow = { 0x1E4, "Buffer overflow" };

/* OS_ReadVarVal, R4 3: the value as a string, or an error. */
static unsigned long __riscos_swi(unsigned long number, long r[10])
{
  calls++;
  if (number != (OS_ReadVarVal | XOS_Bit) || r[3] != 0 || r[4] != 3) {
    fprintf(stderr, "getenvtest: unexpected SWI &%lX\n", number);
    exit(1);
  }
  for (int i = 0; i < 8 && vars[i].name; i++)
    if (strcasecmp(vars[i].name, (const char *)r[0]) == 0) {
      size_t n = strlen(vars[i].value);
      if ((long)n > r[2]) {
        r[0] = (long)&overflow;
        return RISCOS_V;
      }
      memcpy((char *)r[1], vars[i].value, n);
      r[2] = (long)n;
      return 0;
    }
  r[0] = (long)&not_found;
  return RISCOS_V;
}

#define __strchrnul strchrnul
#define getenv      clib_getenv
#include "../../riscos64/syscalls/src/env/riscos64/getenv.c"
#undef getenv

static int failures;

static void check(const char *what, const char *got, const char *want)
{
  if ((got == NULL) != (want == NULL) || (got && strcmp(got, want) != 0)) {
    printf("FAIL %s: got %s%s%s, wanted %s%s%s\n", what, got ? "\"" : "", got ? got : "NULL",
           got ? "\"" : "", want ? "\"" : "", want ? want : "NULL", want ? "\"" : "");
    failures++;
  } else
    printf("ok   %s\n", what);
}

int main(void)
{
  static char *env[] = { "HOME=/home/andy", "Both$Here=from environ", "A=1", NULL };
  const char  *first, *second;
  int          before;

  memset(long_value, 'x', sizeof long_value - 1);
  vars[0].name = "Choices$Write";
  vars[0].value = "ADFS::HardDisc.$.!Boot.Choices";
  vars[1].name = "Both$Here";
  vars[1].value = "from the system variable";
  vars[2].name = "HOME";
  vars[2].value = "a system variable a POSIX name must not see";
  vars[3].name = "Long$Value";
  vars[3].value = long_value;
  vars[4].name = "TERM";
  vars[4].value = "a system variable a POSIX name must not see";
  __environ = env;

  check("environ: HOME", clib_getenv("HOME"), "/home/andy");
  check("environ: A", clib_getenv("A"), "1");
  check("environ first: Both$Here", clib_getenv("Both$Here"), "from environ");
  check("system variable: Choices$Write", clib_getenv("Choices$Write"),
        "ADFS::HardDisc.$.!Boot.Choices");
  check("system variable, any case: choices$write", clib_getenv("choices$write"),
        "ADFS::HardDisc.$.!Boot.Choices");
  check("POSIX name not in environ: TERM", clib_getenv("TERM"), NULL);
  check("unset: No$Such", clib_getenv("No$Such"), NULL);
  check("wildcard: Choices$*", clib_getenv("Choices$*"), NULL);
  check("wildcard: Choices$Writ#", clib_getenv("Choices$Writ#"), NULL);
  check("with =: Choices$Write=x", clib_getenv("Choices$Write=x"), NULL);
  check("empty name", clib_getenv(""), NULL);
  check("space in name", clib_getenv("Choices$Write x"), NULL);
  check("long value (999 bytes, buffer grown)", clib_getenv("Long$Value"), long_value);

  /* Set at log-in, after the program started: read as it is now; the
   * first copy is kept, not overwritten. */
  first = clib_getenv("Choices$Write");
  vars[0].value = "ADFS::HardDisc.$.Home.andy.Choices";
  second = clib_getenv("Choices$Write");
  check("changed since: Choices$Write", second, "ADFS::HardDisc.$.Home.andy.Choices");
  check("earlier pointer kept", first, "ADFS::HardDisc.$.!Boot.Choices");
  check("same text, same copy", clib_getenv("Choices$Write") == second ? "same" : "different",
        "same");

  before = calls;
  (void)clib_getenv("HOME");
  (void)clib_getenv("PATH");
  check("POSIX names make no SWI", calls == before ? "none" : "some", "none");

  __environ = NULL;
  check("no environ: Choices$Write", clib_getenv("Choices$Write"),
        "ADFS::HardDisc.$.Home.andy.Choices");
  check("no environ: HOME", clib_getenv("HOME"), NULL);

  printf("getenvtest: %d failure%s\n", failures, failures == 1 ? "" : "s");
  return failures != 0;
}
