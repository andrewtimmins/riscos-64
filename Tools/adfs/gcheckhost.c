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
/* gcheckhost: the ADFS module's G checker and formatter (Sources.FileSys.
 * ADFS c.gcheck) built for the host, so that what the module
 * does is proved on images by the host's own tests:
 *
 *   gcheckhost <image> [--repair]       as checkg (exit 0 when good)
 *   gcheckhost <image> --format <name>  a new G disc the image's size
 *
 *   mkdir -p inc && ln -sf ../../../Sources/FileSys/ADFS/h/gcheck inc/gcheck.h
 *   cc -O2 -Wall -Iinc -o gcheckhost gcheckhost.c -x c ../../Sources/FileSys/ADFS/c/gcheck
 *
 * CHECKG=<this binary> testcheckg runs testcheckg's damage cases through
 * it in place of checkg. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "gcheck.h"

static int disc_read(void *h, uint64_t at, void *buffer, size_t length)
{
  FILE  *f = h;
  size_t n;

  if (fseeko(f, (off_t)at, SEEK_SET) != 0)
    return 1;
  n = fread(buffer, 1, length, f);
  if (n < length)
    memset((char *)buffer + n, 0, length - n);
  return 0;
}

static int disc_write(void *h, uint64_t at, const void *buffer, size_t length)
{
  FILE *f = h;

  if (fseeko(f, (off_t)at, SEEK_SET) != 0 || fwrite(buffer, 1, length, f) != length)
    return 1;
  return 0;
}

static void *get(void *h, size_t n) { (void)h; return malloc(n); }
static void let_go(void *h, void *p) { (void)h; free(p); }
static void say(void *h, const char *line) { (void)h; printf("checkg: %s\n", line); }

int main(int argc, char **argv)
{
  gcheck_io_t     io = { 0 };
  gcheck_result_t r;
  FILE           *f;
  bool            repair = argc >= 3 && strcmp(argv[2], "--repair") == 0;
  bool            format = argc >= 4 && strcmp(argv[2], "--format") == 0;
  bool            good;

  if (argc < 2) {
    fprintf(stderr, "gcheckhost <image> [--repair | --format <name>]\n");
    return 2;
  }
  if ((f = fopen(argv[1], repair || format ? "r+b" : "rb")) == NULL) {
    perror(argv[1]);
    return 2;
  }
  io.handle = f;
  io.read = disc_read;
  io.write = disc_write;
  io.alloc = get;
  io.release = let_go;
  io.say = say;
  io.busy = NULL;
  if (format) {
    struct stat st;

    if (fstat(fileno(f), &st) != 0)
      return 2;
    good = gformat_write(&io, (uint64_t)st.st_size / 512u, argv[3],
                         (uint64_t)time(NULL) * 1000000000ull);
  } else {
    good = gcheck_run(&io, repair, &r);
  }
  fclose(f);
  return good ? 0 : 1;
}
