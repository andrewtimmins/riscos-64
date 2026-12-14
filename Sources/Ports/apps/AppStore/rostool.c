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
 *                           writes, as Tools.pi.rdtree types them.  Since
 *                           27/11/2026 a program built on CLib (Python, tar,
 *                           cp) makes "<name>,xxx" as <name> of type &xxx
 *                           itself (CLib sys_types.c), so this finds only
 *                           what came some other way (*Receive, an older
 *                           CLib, a disc written elsewhere)
 *   rostool name <path>     the object's RISC OS name on standard output
 *                           (CLib's filename_to_riscos, which follows /home
 *                           and the root's other links): for a * command
 *                           about something in a person's home
 *   rostool posix <name>    a RISC OS name made whole (OS_FSControl 37, so
 *                           "<Boot$Dir>.^.Apps.Linux" is the boot disc's) and
 *                           written as POSIX names it (CLib's
 *                           filename_to_posix): how the Python side finds
 *                           $.Apps.Linux and $.Apps.Windows without a disc
 *                           name of its own (CardImage 2.4)
 *   rostool cli <command>   the * command (OS_CLI), for *Filer_Boot and
 *                           *Unset; exit 1 and the error on stderr if it
 *                           fails
 *   rostool share <dir>     everything in <dir> (it too) given the group of
 *                           the directory it is in, and group write where
 *                           that directory has it: a shared application
 *                           made in $.Apps.Windows (group wheel, 2775) can be
 *                           replaced and removed by any administrator
 *                           (Doc.Plans.WindowsSubsystem 8.4)
 *   rostool own <path> <uid> <gid> <octal mode>   chown and chmod one object
 *                           (-1 leaves the owner or group as it is)
 *   rostool stat <path> <file>   "uid gid mode" of the object written to file
 */
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "filenames.h"
#include "filetypes.h"
#include "riscos.h"

#define OS_CLI       0x05
#define OS_FSControl 0x29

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

/* share: the tree below dir given gid, and group write if want_w. */
static int share_tree(const char *path, gid_t gid, bool want_w)
{
  struct stat st;
  int bad = 0;

  if (lstat(path, &st) != 0) {
    perror(path);
    return 1;
  }
  if (st.st_gid != gid && chown(path, (uid_t)-1, gid) != 0) {
    perror(path);
    bad = 1;
  }
  if (want_w && (st.st_mode & S_IWGRP) == 0 && chmod(path, (st.st_mode & 07777) | S_IWGRP |
                                                    (S_ISDIR(st.st_mode) ? S_IXGRP | S_IRGRP : S_IRGRP)) != 0) {
    perror(path);
    bad = 1;
  }
  if (S_ISDIR(st.st_mode)) {
    DIR *d = opendir(path);
    struct dirent *e;
    if (d == NULL)
      return 1;
    while ((e = readdir(d)) != NULL) {
      char sub[1024];
      if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
        continue;
      snprintf(sub, sizeof sub, "%s/%s", path, e->d_name);
      bad |= share_tree(sub, gid, want_w);
    }
    closedir(d);
  }
  return bad;
}

static int share(const char *dir)
{
  char parent[1024], *slash;
  struct stat st;

  snprintf(parent, sizeof parent, "%s", dir);
  while ((slash = strrchr(parent, '/')) != NULL && slash[1] == 0)
    *slash = 0;
  if ((slash = strrchr(parent, '/')) == NULL || slash == parent) {
    fprintf(stderr, "rostool: %s has no parent directory\n", dir);
    return 1;
  }
  *slash = 0;
  if (stat(parent, &st) != 0) {
    perror(parent);
    return 1;
  }
  return share_tree(dir, st.st_gid, (st.st_mode & S_IWGRP) != 0);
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

/* posix: the RISC OS name made whole, then as POSIX names it. */
static int posix(const char *name)
{
  long r[10];
  char whole[1024], out[1024];

  riscos_clear_regs(r);
  r[0] = 37;
  r[1] = (long)name;
  r[2] = (long)whole;
  r[5] = (long)sizeof whole;
  if (riscos_swi(OS_FSControl | RISCOS_X_BIT, r) & RISCOS_FLAG_V) {
    fprintf(stderr, "rostool: %s: %s\n", name, (const char *)(r[0] + 4));
    return 1;
  }
  if (filename_to_posix(whole, out, sizeof out) < 0) {
    perror(whole);
    return 1;
  }
  printf("%s\n", out);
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
  if (argc == 3 && strcmp(argv[1], "name") == 0) {
    char name[1024];
    if (filename_to_riscos(argv[2], name, sizeof name, NULL) != 0) {
      perror(argv[2]);
      return 1;
    }
    printf("%s\n", name);
    return 0;
  }
  if (argc == 3 && strcmp(argv[1], "posix") == 0)
    return posix(argv[2]);
  if (argc == 3 && strcmp(argv[1], "share") == 0)
    return share(argv[2]);
  if (argc == 6 && strcmp(argv[1], "own") == 0) {
    int bad = 0;
    if (chown(argv[2], (uid_t)strtol(argv[3], NULL, 10), (gid_t)strtol(argv[4], NULL, 10)) != 0) {
      perror(argv[2]);
      bad = 1;
    }
    if (chmod(argv[2], (mode_t)strtol(argv[5], NULL, 8)) != 0) {
      perror(argv[2]);
      bad = 1;
    }
    return bad;
  }
  if (argc == 4 && strcmp(argv[1], "stat") == 0) {
    struct stat st;
    FILE *f = fopen(argv[3], "w");
    if (f == NULL)
      return 1;
    if (stat(argv[2], &st) != 0)
      fprintf(f, "error %d\n", errno);
    else
      fprintf(f, "%u %u %o\n", (unsigned)st.st_uid, (unsigned)st.st_gid, (unsigned)st.st_mode);
    fclose(f);
    return 0;
  }
  fprintf(stderr, "usage: rostool types <dir> | name <path> | posix <name> | cli <command> | share <dir>"
                  " | own <path> <uid> <gid> <mode> | stat <path> <file>\n");
  return 2;
}
