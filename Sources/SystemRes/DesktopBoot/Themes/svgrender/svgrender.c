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
/* svgrender <pack> <xy> <sprite file>: the Wimp's theme renderer (Sources.
 * Lib.plutosvg riscos.svgpack, Desktop.Wimp c.svgtheme) on the build
 * machine, so the generators (Themes.mkpaper, mktools) can read back what
 * the Wimp will make from the packs they write and measure it against
 * their own drawing.  <xy> is the screen's OS units a pixel, as the Wimp's
 * sprite suffix: 22, 11 or 24.  Prints the sprites made, the time and the
 * arena's peak.  Built by the generators (cc, no make). */

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "svgpack.h"
#include "svgraster.h"

static int  fp_begin(void) { return 0; }
static void fp_end(void) {}

int main(int argc, char **argv)
{
  FILE           *f;
  char           *pack;
  long            len;
  unsigned char  *out;
  size_t          out_len;
  svgpack_env_t   env = { malloc, free, fp_begin, fp_end, NULL, 4u << 20 };
  svgpack_stats_t st;
  struct timespec t0, t1;

  if (argc != 4 || argv[2][0] < '1' || argv[2][1] < '1') {
    fprintf(stderr, "usage: svgrender <pack> <xy> <sprite file>\n");
    return 2;
  }
  if ((f = fopen(argv[1], "rb")) == NULL) {
    perror(argv[1]);
    return 1;
  }
  fseek(f, 0, SEEK_END);
  len = ftell(f);
  fseek(f, 0, SEEK_SET);
  pack = malloc((size_t)len);
  if (pack == NULL || fread(pack, 1, (size_t)len, f) != (size_t)len)
    return 1;
  fclose(f);
  env.arena = malloc(env.arena_size);
  clock_gettime(CLOCK_MONOTONIC, &t0);
  if (svgpack_render(&env, pack, (size_t)len, (unsigned)(argv[2][0] - '0'), (unsigned)(argv[2][1] - '0'),
                     &out, &out_len, &st) != 0) {
    fprintf(stderr, "svgrender: %s is not a pack, or no memory\n", argv[1]);
    return 1;
  }
  clock_gettime(CLOCK_MONOTONIC, &t1);
  if ((f = fopen(argv[3], "wb")) == NULL || fwrite(out, 1, out_len, f) != out_len) {
    perror(argv[3]);
    return 1;
  }
  fclose(f);
  printf("svgrender: %u sprites, %u failed%s%s%s, %ld ms, arena peak %zu KB\n", st.sprites, st.failed,
         st.failed ? " (first " : "", st.failed ? st.first_failed : "", st.failed ? ")" : "",
         (long)((t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000), svgraster_peak() / 1024);
  return st.failed ? 1 : 0;
}
