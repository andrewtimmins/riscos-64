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

/* committest: the System updater's commit (c.sysinstall commit_set), on
 * the host, over a directory standing in for the hard disc: the old parts
 * out and the new in by renaming, what the person added put back, and the
 * undo when a rename fails part way (a unit whose parent is a file), which
 * must leave the disc exactly as it was; and the journal (undo_moves), which
 * puts back a commit the power was cut in, at any rename.  The RISC OS calls the commit
 * makes are stood in for here (OS_File, OS_FSControl 25, OS_GBPB 9,
 * OS_Args 254, OS_CLI's Wipe and Delete), over host paths. */

#include <dirent.h>
#include <errno.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "kernel.h"
#include "swis.h"

static char disc[512];                    /* ADFS::HardDisc.$ */
static int  checks, failed;

#define CHECK(c)                                                    \
  do {                                                              \
    checks++;                                                       \
    if (!(c)) {                                                     \
      failed++;                                                     \
      fprintf(stderr, "FAIL committest.c:%d: %s\n", __LINE__, #c);  \
    }                                                               \
  } while (0)

static _kernel_oserror err = { 0, "" };

static _kernel_oserror *fail(const char *what)
{
  snprintf(err.errmess, sizeof err.errmess, "%s", what);
  err.errnum = 1;
  return &err;
}

/* A RISC OS name as a host path: <Boot$Dir> and ^ resolved, '.' and '/'
 * swapped. */
static int host(const char *name, char *out, size_t size)
{
  char        full[1024], *parts[64];
  int         n = 0;
  const char *p = name;

  if (strncmp(p, "<Boot$Dir>", 10) == 0) {
    snprintf(full, sizeof full, "!Boot%s", p + 10);
  } else if (strncmp(p, "ADFS::HardDisc.$", 16) == 0) {
    snprintf(full, sizeof full, "%s", p[16] == '.' ? p + 17 : p + 16);
  } else
    return -1;
  for (char *t = strtok(full, "."); t != NULL && n < 64; t = strtok(NULL, ".")) {
    if (strcmp(t, "^") == 0) {
      if (n > 0)
        n--;
    } else
      parts[n++] = t;
  }
  snprintf(out, size, "%s", disc);
  for (int i = 0; i < n; i++) {
    size_t l = strlen(out);

    snprintf(out + l, size - l, "/%s", parts[i]);
    for (char *c = out + l + 1; *c != 0; c++)
      if (*c == '/')
        *c = '.';
  }
  return 0;
}

static void rmtree(const char *path)
{
  struct stat st;

  if (lstat(path, &st) != 0)
    return;
  if (S_ISDIR(st.st_mode)) {
    DIR           *d = opendir(path);
    struct dirent *e;

    while (d != NULL && (e = readdir(d)) != NULL) {
      char sub[1024];

      if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
        continue;
      snprintf(sub, sizeof sub, "%s/%s", path, e->d_name);
      rmtree(sub);
    }
    if (d != NULL)
      closedir(d);
    rmdir(path);
  } else
    unlink(path);
}

static int     renames, fail_at = -1;      /* the fail_at'th rename fails (from 0) */
static int     crash_at = -1;              /* the power is cut at the crash_at'th rename */
static jmp_buf crash;

_kernel_oserror *_swix(int swi, unsigned mask, ...)
{
  va_list ap;
  long    r[10] = { 0 };
  long   *o[10] = { 0 };
  char    a[1024], b[1024];
  struct stat st;

  va_start(ap, mask);
  for (int i = 0; i < 10; i++)
    if (mask & _IN(i))
      r[i] = va_arg(ap, long);
  for (int i = 0; i < 10; i++)
    if (mask & _OUT(i))
      o[i] = va_arg(ap, long *);
  va_end(ap);
#define OUT(i, v) do { if (o[i] != NULL) *o[i] = (long)(v); } while (0)
  switch (swi) {
  case 0x08:                                       /* OS_File */
    if (host((const char *)r[1], a, sizeof a) != 0)
      return fail("bad name");
    if (r[0] == 17) {
      if (stat(a, &st) != 0) {
        OUT(0, 0);
        return NULL;
      }
      OUT(0, S_ISDIR(st.st_mode) ? 2 : 1);
      OUT(2, 0xFFFFFD00L);
      OUT(4, st.st_size);
      return NULL;
    }
    if (r[0] == 8)
      return mkdir(a, 0755) == 0 || errno == EEXIST ? NULL : fail("cannot make the directory");
    if (r[0] == 6) {
      unlink(a);
      return NULL;
    }
    return NULL;                                   /* types and access */
  case 0x29:                                       /* OS_FSControl */
    if (r[0] == 25) {
      if (host((const char *)r[1], a, sizeof a) != 0 || host((const char *)r[2], b, sizeof b) != 0)
        return fail("bad name");
      if (renames == crash_at)
        longjmp(crash, 1);
      if (renames++ == fail_at)
        return fail("a rename made to fail");
      if (stat(b, &st) == 0)
        return fail("the name is taken");
      return rename(a, b) == 0 ? NULL : fail(strerror(errno));
    }
    if (r[0] == 37) {                              /* canonicalise: as it is */
      char *to = (char *)r[2];

      snprintf(to, (size_t)r[5], "%s", (const char *)r[1]);
      if (strncmp(to, "<Boot$Dir>", 10) == 0) {
        char rest[900];

        snprintf(rest, sizeof rest, "%s", to + 10);
        snprintf(to, (size_t)r[5], "ADFS::HardDisc.$.!Boot%s", rest);
      }
      {
        char *up;                                  /* ".^" taken away */

        while ((up = strstr(to, ".^")) != NULL) {
          char *dot = up - 1;

          while (dot > to && *dot != '.')
            dot--;
          memmove(dot, up + 2, strlen(up + 2) + 1);
        }
      }
      OUT(5, 1);
      return NULL;
    }
    return fail("FSControl");
  case 0x0C:                                       /* OS_GBPB 9: names */
    if (r[0] == 9) {
      DIR           *d;
      struct dirent *e;
      long           at = 0, n = 0;
      char          *to = (char *)r[2];

      if (host((const char *)r[1], a, sizeof a) != 0 || (d = opendir(a)) == NULL)
        return fail("not found");
      while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.')
          continue;
        if (at++ < r[4])
          continue;
        strcpy(to, e->d_name);
        for (char *c = to; *c != 0; c++)
          if (*c == '.')
            *c = '/';
        to += strlen(to) + 1;
        n++;
        if (n == r[3])
          break;
      }
      closedir(d);
      OUT(3, n);
      OUT(4, n == r[3] ? at : -1);
      return NULL;
    }
    return fail("GBPB");
  case 0x09:                                       /* OS_Args 254: no file open */
    OUT(0, 0x800);
    return NULL;
  case 0x05: {                                     /* OS_CLI */
    const char *line = (const char *)r[0];

    if (strncmp(line, "Wipe ", 5) == 0 || strncmp(line, "Delete ", 7) == 0) {
      char name[1024];

      sscanf(strchr(line, ' ') + 1, "%1023s", name);
      if (host(name, a, sizeof a) == 0)
        rmtree(a);
    }
    return NULL;
  }
  default:
    return fail("not stood in for");
  }
}

static int ul;
void        ulog_count(void) { ul++; }

/* What the commit needs from c.plugin. */
const char *plugin_message(const char *token) { return token; }

FILE *plugin_fopen(const char *riscos, const char *mode)
{
  char a[1024];

  return host(riscos, a, sizeof a) == 0 ? fopen(a, mode) : NULL;
}

#include "work/commitpart.c"

static void put(const char *rel, const char *text)
{
  char  p[1024], *s;
  FILE *f;

  snprintf(p, sizeof p, "%s/%s", disc, rel);
  for (s = strchr(p + strlen(disc) + 1, '/'); s != NULL; s = strchr(s + 1, '/')) {
    *s = 0;
    mkdir(p, 0755);
    *s = '/';
  }
  f = fopen(p, "w");
  fputs(text, f);
  fclose(f);
}

static int has(const char *rel, const char *text)
{
  char  p[1024], got[256] = "";
  FILE *f;

  snprintf(p, sizeof p, "%s/%s", disc, rel);
  if ((f = fopen(p, "r")) == NULL)
    return 0;
  if (fgets(got, sizeof got, f) == NULL)
    got[0] = 0;
  fclose(f);
  return text == NULL || strcmp(got, text) == 0;
}

static void fresh(void)
{
  rmtree(disc);
  mkdir(disc, 0755);
  put("!Boot/!Run", "old run");
  put("Apps/!Alarm/!RunImage", "old alarm");
  put("Apps/!Alarm/Mine", "the person's own");     /* added: must survive */
  put("Documents/Old", "old document");
  put("Scratch/Update/Stage/set/Apps/!Alarm/!RunImage", "new alarm");
  put("Scratch/Update/Stage/set/Documents/New", "new document");
  put("Scratch/Update/Stage/set/Zzz/Thing", "new thing");
  put("Scratch/Update/Stage/set/!Boot/!Run", "new run");
  renames = 0;
}

int main(void)
{
  char units[4][SU_PATH] = { "!Boot/!Run", "Apps/!Alarm", "Documents", "Zzz/Thing" };
  char why[600];
  bool in_use_part;

  snprintf(disc, sizeof disc, "%s/work/committest", getcwd(why, sizeof why));
  mkdir("work", 0755);

  /* 1: a clean commit. */
  fresh();
  CHECK(commit_set(units, 4, NULL, 0, why, sizeof why, &in_use_part));
  CHECK(!in_use_part);
  CHECK(has("!Boot/!Run", "new run"));
  CHECK(has("Apps/!Alarm/!RunImage", "new alarm"));
  CHECK(has("Apps/!Alarm/Mine", "the person's own"));
  CHECK(has("Documents/New", "new document"));
  CHECK(has("Documents/Old", "old document"));     /* the person's, put back */
  CHECK(has("Zzz/Thing", "new thing"));

  /* 2: the parent of the last unit is a file: its rename fails after the
   * others moved, and everything goes back. */
  fresh();
  put("Zzz", "a file where a directory should be");
  CHECK(!commit_set(units, 4, NULL, 0, why, sizeof why, &in_use_part));
  CHECK(!in_use_part);
  CHECK(why[0] != 0);
  CHECK(has("!Boot/!Run", "old run"));
  CHECK(has("Apps/!Alarm/!RunImage", "old alarm"));
  CHECK(has("Apps/!Alarm/Mine", "the person's own"));
  CHECK(has("Documents/Old", "old document"));
  CHECK(!has("Documents/New", NULL));
  CHECK(has("Zzz", "a file where a directory should be"));
  CHECK(has("Scratch/Update/Stage/set/Apps/!Alarm/!RunImage", "new alarm"));   /* back in the stage */
  CHECK(has("Scratch/Update/Stage/set/!Boot/!Run", "new run"));

  /* 3: every rename made to fail in turn, from the first old part out to
   * the last new part in: the disc ends as it began each time. */
  for (int k = 0; k < 7; k++) {
    fresh();
    fail_at = k;
    CHECK(!commit_set(units, 4, NULL, 0, why, sizeof why, &in_use_part));
    CHECK(has("!Boot/!Run", "old run"));
    CHECK(has("Apps/!Alarm/!RunImage", "old alarm"));
    CHECK(has("Apps/!Alarm/Mine", "the person's own"));
    CHECK(has("Documents/Old", "old document"));
    CHECK(!has("Documents/New", NULL));
    CHECK(!has("Zzz/Thing", NULL));
    CHECK(has("Scratch/Update/Stage/set/Zzz/Thing", "new thing"));
  }
  fail_at = -1;

  /* 4: the power cut at every rename in turn (the commit stops there, as
   * the next start finds it): the journal puts the disc back as it was. */
  for (int k = 0; k < 9; k++) {
    char backup[400];

    fresh();
    crash_at = k;
    if (setjmp(crash) == 0) {
      (void)commit_set(units, 4, NULL, 0, why, sizeof why, &in_use_part);
      crash_at = -1;                               /* past the last rename: a whole commit */
    }
    crash_at = -1;
    CHECK(undo_moves(backup, sizeof backup));
    CHECK(strstr(backup, "BootBackups") != NULL);
    CHECK(has("!Boot/!Run", "old run"));
    CHECK(has("Apps/!Alarm/!RunImage", "old alarm"));
    CHECK(has("Apps/!Alarm/Mine", "the person's own"));
    CHECK(has("Documents/Old", "old document"));
    CHECK(!has("Documents/New", NULL));
    CHECK(!has("Zzz/Thing", NULL));
    CHECK(has("Scratch/Update/Stage/set/Zzz/Thing", "new thing"));
    CHECK(has("Scratch/Update/Stage/set/Documents/New", "new document"));
    CHECK(!has("Scratch/Update/Moves", NULL));     /* the journal gone with it */
  }

  /* 5: a whole commit leaves its journal (deleted once the kernel is
   * made), and a failed one none. */
  fresh();
  CHECK(commit_set(units, 4, NULL, 0, why, sizeof why, &in_use_part));
  CHECK(has("Scratch/Update/Moves", NULL));
  fresh();
  fail_at = 4;
  CHECK(!commit_set(units, 4, NULL, 0, why, sizeof why, &in_use_part));
  CHECK(!has("Scratch/Update/Moves", NULL));
  fail_at = -1;
  rmtree(disc);
  printf("committest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
