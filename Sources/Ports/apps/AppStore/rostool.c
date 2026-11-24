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

/* rostool: what !AppStore's Python side cannot do itself (its Python has
 * no way to a SWI):
 *
 *   rostool types <dir>     each "<name>,xxx" in the directory (not below)
 *                           renamed to <name> and given type &xxx (CLib's
 *                           filetype_set, OS_File 18): the names mkdebapp
 *                           writes, as Tools.pi.rdtree types them
 *   rostool cli <command>   the * command (OS_CLI), for *Filer_Boot and
 *                           *Unset; exit 1 and the error on stderr if it
 *                           fails
 */
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "filetypes.h"
#include "riscos.h"

#define OS_CLI 0x05

static int types(const char *dir)
{
  DIR *d = opendir(dir);
  struct dirent *e;
  int bad = 0;

  if (d == NULL) {
    perror(dir);
    return 1;
  }
  while ((e = readdir(d)) != NULL) {
    size_t n = strlen(e->d_name);
    char from[1024], to[1024], *end;
    long type;

    if (n < 5 || e->d_name[n - 4] != ',')
      continue;
    type = strtol(e->d_name + n - 3, &end, 16);
    if (*end != '\0')
      continue;
    snprintf(from, sizeof from, "%s/%s", dir, e->d_name);
    snprintf(to, sizeof to, "%s/%.*s", dir, (int)(n - 4), e->d_name);
    remove(to);
    if (rename(from, to) != 0 || filetype_set(to, (int)type) != 0) {
      perror(to);
      bad = 1;
    }
  }
  closedir(d);
  return bad;
}

static int cli(const char *command)
{
  long r[10];

  riscos_clear_regs(r);
  r[0] = (long)command;
  if (riscos_swi(OS_CLI | RISCOS_X_BIT, r) & RISCOS_FLAG_V) {
    fprintf(stderr, "rostool: %s: %s\n", command, (const char *)(r[0] + 4));
    return 1;
  }
  return 0;
}

int main(int argc, char **argv)
{
  if (argc == 3 && strcmp(argv[1], "types") == 0)
    return types(argv[2]);
  if (argc >= 3 && strcmp(argv[1], "cli") == 0) {
    char line[1024] = "";
    for (int i = 2; i < argc; i++) {
      if (i > 2)
        strncat(line, " ", sizeof line - strlen(line) - 1);
      strncat(line, argv[i], sizeof line - strlen(line) - 1);
    }
    return cli(line);
  }
  fprintf(stderr, "usage: rostool types <dir> | rostool cli <command>\n");
  return 2;
}
