/* Copyright 2026 RISC OS Developments Ltd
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

/* prefetch: !UnixGUI's start-up prefetch (the kernel's OS_VM 10, Kernel
 * h.prefetch), for its launcher, which has no way to a SWI:
 *
 *   prefetch record <seconds>
 *       record what the caller (the launcher's shell) and everything it
 *       starts from now on touch for that long; prints the recording's
 *       tag and returns at once, so the shell starts nothing before it
 *       is being watched
 *   prefetch collect <tag> <seconds> <trace>
 *       after that long, write that recording's trace (to <trace>~,
 *       renamed over <trace> once whole)
 *   prefetch replay <trace>
 *       read what the trace names into memory, file by file
 *
 * collect and replay are run in the background (&) by the launcher; nothing it says reaches the
 * screen, and a failure only means no prefetch. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "riscos.h"

#define OS_VM 0x86

static long vm(long reason, long r2, long r3, long r4, long out[4])
{
  long r[10];

  riscos_clear_regs(r);
  r[0] = 10;                       /* Prefetch */
  r[1] = reason;
  r[2] = r2;
  r[3] = r3;
  r[4] = r4;
  if (riscos_swi(OS_VM | RISCOS_X_BIT, r) & RISCOS_FLAG_V) {
    fprintf(stderr, "prefetch: %s\n", (const char *)(r[0] + 4));
    return -1;
  }
  if (out != NULL)
    memcpy(out, r, 4 * sizeof out[0]);
  return r[0];
}

static int record(int seconds)
{
  long tag = vm(0, (long)getppid(), (long)seconds * 100, 0, NULL);

  if (tag <= 0)
    return 1;
  printf("%ld\n", tag);
  return 0;
}

static int collect(long tag, int seconds, const char *path)
{
  char  temp[1024];
  long  size;
  char *trace;
  FILE *f;

  sleep((unsigned)seconds);
  if ((size = vm(1, tag, 0, 0, NULL)) <= 0)
    return 1;
  if ((trace = malloc((size_t)size)) == NULL || vm(1, tag, (long)trace, size, NULL) != size)
    return 1;
  snprintf(temp, sizeof temp, "%s~", path);
  if ((f = fopen(temp, "wb")) == NULL) {
    perror(temp);
    return 1;
  }
  if (fwrite(trace, 1, (size_t)size, f) != (size_t)size || fclose(f) != 0) {
    perror(temp);
    remove(temp);
    return 1;
  }
  if (rename(temp, path) != 0) {
    perror(path);
    remove(temp);
    return 1;
  }
  printf("prefetch: %s: %ld bytes recorded\n", path, size);
  return 0;
}

static int replay(const char *path, long reason)
{
  FILE *f = fopen(path, "rb");
  long  size, out[4];
  char *trace;

  if (f == NULL)
    return 1;
  if (fseek(f, 0, SEEK_END) != 0 || (size = ftell(f)) <= 0 || fseek(f, 0, SEEK_SET) != 0 ||
      (trace = malloc((size_t)size)) == NULL || fread(trace, 1, (size_t)size, f) != (size_t)size) {
    fclose(f);
    return 1;
  }
  fclose(f);
  if (vm(reason, (long)trace, size, 0, out) < 0)
    return 1;
  printf("prefetch: %s: %ld files read, %ld passed over, %ld KB from the disc, %ld KB in memory\n",
         path, out[0], out[1], out[2], out[3]);
  return 0;
}

int main(int argc, char **argv)
{
  if (argc == 3 && strcmp(argv[1], "record") == 0)
    return record(atoi(argv[2]));
  if (argc == 5 && strcmp(argv[1], "collect") == 0)
    return collect(atol(argv[2]), atoi(argv[3]), argv[4]);
  if (argc == 3 && strcmp(argv[1], "replay") == 0)
    return replay(argv[2], 2);
  /* The same, giving way to every other read (OS_VM 10 reason 3): the
   * warming after a log-in (bin/warm). */
  if (argc == 3 && strcmp(argv[1], "warm") == 0)
    return replay(argv[2], 3);
  fprintf(stderr, "usage: prefetch record <seconds> | collect <tag> <seconds> <trace> | "
                  "replay <trace> | warm <trace>\n");
  return 2;
}
