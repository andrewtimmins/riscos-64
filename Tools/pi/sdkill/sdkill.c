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

/* SDKill: a writer for Tools.pi.sdkill to kill, to prove that a task
 * killed while writing a file leaves it closed and the card working
 * (29/11/2026: FileSwitch closes the files a task opened for writing when
 * it ends; SDCard's lock knows its holder and sleeps its waiters).
 *
 *   SDKill riscos <file> <KB>   OS_Find OpenOut <file>, then for ever:
 *                               <KB> written in 64 KB pieces with
 *                               OS_GBPB 1 from the start, and OS_Args 255
 *                               (written back to the card) after each pass
 *   SDKill posix <file> <KB>    the same through open, pwrite and fsync
 *
 * It never closes the file and never ends of itself: *Kill ends it. */

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "kernel.h"
#include "swis.h"

static unsigned char piece[65536];

int main(int argc, char **argv)
{
  unsigned long kb, pass = 0;

  if (argc != 4 || (strcmp(argv[1], "riscos") != 0 && strcmp(argv[1], "posix") != 0)) {
    fprintf(stderr, "Syntax: SDKill riscos|posix <file> <KB>\n");
    return 1;
  }
  kb = strtoul(argv[3], NULL, 10);
  if (kb < 64)
    kb = 64;
  if (strcmp(argv[1], "riscos") == 0) {
    long             h = 0;
    _kernel_oserror *e = _swix(OS_Find, _INR(0, 1) | _OUT(0), 0x83L, argv[2], &h);

    if (e != NULL || h == 0) {
      fprintf(stderr, "SDKill: %s\n", e != NULL ? e->errmess : "not opened");
      return 1;
    }
    for (;;) {
      memset(piece, (int)(pass & 0xFF), sizeof piece);
      for (unsigned long at = 0; at < kb * 1024ul; at += sizeof piece)
        if ((e = _swix(OS_GBPB, _INR(0, 4), 1L, h, piece, (long)sizeof piece, (long)at)) != NULL) {
          fprintf(stderr, "SDKill: %s\n", e->errmess);
          return 1;
        }
      (void)_swix(OS_Args, _INR(0, 1), 255L, h);
      pass++;
    }
  }
  {
    int fd = open(argv[2], O_WRONLY | O_CREAT | O_TRUNC, 0644);

    if (fd < 0) {
      perror("SDKill");
      return 1;
    }
    for (;;) {
      memset(piece, (int)(pass & 0xFF), sizeof piece);
      for (unsigned long at = 0; at < kb * 1024ul; at += sizeof piece)
        if (pwrite(fd, piece, sizeof piece, (off_t)at) != (ssize_t)sizeof piece) {
          perror("SDKill");
          return 1;
        }
      (void)fsync(fd);
      pass++;
    }
  }
}
