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

/* POSIX names as RISC OS names, and names ending ",xxx", on the host:
 * libriscos's filename_to_riscos and filetype_set (riscos64/c/filenames,
 * filetypes) and the system-call layer's sys_names.c and sys_types.c,
 * with OS_Path 7, 13 and 17 and OS_File 17, 18 and 23 answered from a
 * made-up disc.  /home is <UnixFS$/home>, ADFS::HardDisc.$.Home, as the
 * Users module sets it: a name under it must reach the disc, not a filing
 * system called "home" (27/11/2026, winapps for a non-administrator:
 * filetype_set failed for everything in a person's home). */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "riscos.h"               /* inc/names: libriscos's, for the test */

/* --- the made-up disc ------------------------------------------------- */

typedef struct {
  const char *name;       /* the VFS's name, from the root */
  int         kind;       /* 1 a file, 2 a directory */
  int         type;
} object_t;

static object_t disc[] = {
  { "/ADFS/HardDisc", 2, 0 },
  { "/ADFS/HardDisc/Home", 2, 0 },
  { "/ADFS/HardDisc/Home/andy", 2, 0 },
  { "/ADFS/HardDisc/Home/andy/AppsWin", 2, 0 },
  { "/ADFS/HardDisc/Home/andy/AppsWin/!Run", 1, 0xFFD },
  { "/ADFS/HardDisc/Home/andy/AppsWin/notes.txt", 1, 0xFFD },
  { "/ADFS/HardDisc/Home/andy/literal,ffb", 1, 0xFFD },
  { "/ADFS/HardDisc/Home/andy/Dir", 2, 0 },
  { "/ADFS/HardDisc/AppsWin", 2, 0 },
  { "/ADFS/HardDisc/AppsWin/!Run", 1, 0xFFD },
  { "/Resources", 2, 0 },
  { "/Resources/Apps", 2, 0 },
  { "/Resources/Apps/!Example", 2, 0 },
};
#define OBJECTS (sizeof disc / sizeof disc[0])
#define CWD     "/home/andy"
#define DIRFD   5                 /* open on /home/andy/AppsWin */

static object_t *find(const char *name)
{
  for (size_t i = 0; i < OBJECTS; i++)
    if (strcmp(disc[i].name, name) == 0)
      return &disc[i];
  return NULL;
}

/* A POSIX name as the kernel walks it: from the current directory or
 * DIRFD, "." and ".." worked out, and /home followed to the disc; 0 if
 * it does not fit. */
static int walk(const char *name, long dirfd, char *out, size_t size)
{
  char whole[2048], *parts[64], *save = NULL, *p;
  int  n = 0;
  size_t at = 0;

  snprintf(whole, sizeof whole, "%s%s%s",
           name[0] == '/' ? "" : dirfd == DIRFD ? "/home/andy/AppsWin" : CWD,
           name[0] == '/' ? "" : "/", name);
  for (p = strtok_r(whole, "/", &save); p != NULL; p = strtok_r(NULL, "/", &save)) {
    if (strcmp(p, ".") == 0)
      continue;
    if (strcmp(p, "..") == 0) {
      if (n > 0)
        n--;
      continue;
    }
    parts[n++] = p;
  }
  out[0] = 0;
  for (int i = 0; i < n; i++) {
    const char *part = i == 0 && strcmp(parts[0], "home") == 0 ? "ADFS/HardDisc/Home" : parts[i];
    int k = snprintf(out + at, size - at, "/%s", part);
    if (k < 0 || (size_t)k >= size - at)
      return 0;
    at += (size_t)k;
  }
  if (n == 0)
    snprintf(out, size, "/");
  return 1;
}

/* A RISC OS name as the VFS's, or 0 for one FileSwitch would not know:
 * FS::Disc.$.a.b/c is /FS/Disc/a/b.c and FS:$.a /FS/a. */
static int unriscos(const char *riscos, char *out, size_t size)
{
  const char *colon = strchr(riscos, ':'), *p;
  size_t at = 0;

  if (colon == NULL)
    return 0;
  at = (size_t)snprintf(out, size, "/%.*s", (int)(colon - riscos), riscos);
  if (colon[1] == ':') {
    const char *root = strstr(colon + 2, ".$");
    if (root == NULL)
      return 0;
    at += (size_t)snprintf(out + at, size - at, "/%.*s", (int)(root - colon - 2), colon + 2);
    p = root + 2;
  } else if (colon[1] == '$')
    p = colon + 2;
  else
    return 0;
  for (; *p; p++)
    out[at++] = *p == '.' ? '/' : *p == '/' ? '.' : *p;
  out[at] = 0;
  /* Only the filing systems there are: ADFS's disc has a name, and
   * Resources's one disc none. */
  return colon[1] == ':' ? strncmp(out, "/ADFS/HardDisc", 14) == 0 && (out[14] == 0 || out[14] == '/')
                         : strncmp(out, "/Resources", 10) == 0 && (out[10] == 0 || out[10] == '/');
}

static unsigned long V = 1ul << 28;
static char error_block[64];

static unsigned long fail(long r[10])
{
  r[0] = (long)error_block;
  return V;
}

/* The SWIs filenames, filetypes, sys_names and sys_types make. */
static unsigned long swi(unsigned long number, long r[10], long *err)
{
  char where[2048];
  object_t *o;

  *err = 0;
  number &= ~0x20000ul;
  if (number == 0x88 && r[0] == 17) {                       /* OS_Path 17 */
    if (!walk((const char *)r[1], -1, where, sizeof where) ||
        (strcmp(where, "/") != 0 && find(where) == NULL)) {
      *err = -ENOENT;
      return fail(r);
    }
    if (strlen(where) + 1 > (size_t)r[3]) {
      *err = -ENAMETOOLONG;
      return fail(r);
    }
    strcpy((char *)r[2], where);
    return 0;
  }
  if (number == 0x88 && r[0] == 7) {                        /* OS_Path 7 */
    if (!walk((const char *)r[1], r[6], where, sizeof where) || find(where) == NULL) {
      *err = -ENOENT;
      return fail(r);
    }
    return 0;
  }
  if (number == 0x88 && r[0] == 13) {                       /* OS_Path 13 */
    char want[32];
    snprintf(want, sizeof want, "/proc/self/fd/%d", DIRFD);
    if (strcmp((const char *)r[1], want) != 0) {
      *err = -ENOENT;
      return fail(r);
    }
    strcpy(where, "/ADFS/HardDisc/Home/andy/AppsWin");
    memcpy((char *)r[2], where, strlen(where));
    r[0] = (long)strlen(where);
    return 0;
  }
  if (number == 0x08 && (r[0] == 17 || r[0] == 23)) {       /* OS_File 17, 23 */
    o = unriscos((const char *)r[1], where, sizeof where) ? find(where) : NULL;
    r[0] = o != NULL ? o->kind : 0;
    r[2] = o != NULL && o->kind == 1 ? (long)(0xFFF00000u | (unsigned)o->type << 8) : 0;
    r[6] = o == NULL ? 0 : o->kind == 2 ? 0x1000 : o->type;
    return 0;
  }
  if (number == 0x08 && r[0] == 18) {                       /* OS_File 18 */
    if (!unriscos((const char *)r[1], where, sizeof where) || (o = find(where)) == NULL) {
      *err = -ENOENT;
      return fail(r);
    }
    o->type = (int)r[2];
    return 0;
  }
  if (number == 0x27) {                                     /* OS_GSTrans */
    /* <Choices$Write> and <Unset$Var> ("" when unset), nothing else. */
    const char *in = (const char *)r[0];
    size_t      size = (size_t)r[2] & 0x1FFFFFFF, n;

    if (strncmp(in, "<Choices$Write>", 15) == 0)
      snprintf(where, sizeof where, "ADFS::HardDisc.$.Home.andy.Choices%s", in + 15);
    else if (strncmp(in, "<Unset$Var>", 11) == 0)
      snprintf(where, sizeof where, "%s", in + 11);
    else
      snprintf(where, sizeof where, "%s", in);
    n = strlen(where);
    if (n < size)
      memcpy((char *)r[1], where, n + 1);
    r[2] = (long)(n < size ? n : size);
    return 0;
  }
  if (number == 0x29 && r[0] == 37) {                       /* OS_FSControl 37 */
    /* Canonicalise: Choices: and <Choices$Write> are the person's
     * Choices directory; a full name is itself; anything else is not a
     * filing system or path FileSwitch knows. */
    const char *in = (const char *)r[1], *base, *rest;
    size_t      n;

    if (strncmp(in, "Choices:", 8) == 0)
      base = "ADFS::HardDisc.$.Home.andy.Choices", rest = in + 8;
    else if (strncmp(in, "ADFS::", 6) == 0 || strncmp(in, "Resources:", 10) == 0 ||
             strncmp(in, "net#", 4) == 0)
      base = "", rest = in;
    else {
      *err = -ENOENT;
      return fail(r);
    }
    snprintf(where, sizeof where, "%s%s%s", base, *base != 0 && *rest != 0 && *rest != '.' ? "." : "",
             rest);
    n = strlen(where) + 1;
    if ((long)n <= r[5])
      memcpy((char *)r[2], where, n);
    r[5] -= (long)n;
    return 0;
  }
  fprintf(stderr, "namestest: SWI &%lX reason %ld not expected\n", number, r[0]);
  exit(1);
}

/* --- libriscos's side (riscos64/c/filenames, filetypes) ---------------- */

unsigned long riscos_swi(unsigned long number, long r[10])
{
  long err;
  return swi(number, r, &err);
}


int __errno_from(const _kernel_oserror *error)
{
  (void)error;
  errno = ENOENT;
  return -1;
}

#define getcwd t_getcwd
static char *t_getcwd(char *buffer, size_t size)
{
  snprintf(buffer, size, "%s", CWD);
  return buffer;
}

#include "../../riscos64/c/filenames"
#undef LONGEST
#define call filetypes_call
#include "../../riscos64/c/filetypes"
#undef call

/* --- the system calls' side (sys_names.c, sys_types.c) ---------------- */

#define RISCOS_H                  /* the real riscos.h kept out (its guard) */
#define hidden static
#define RISCOS_TYPED_STEM 1024
#undef OS_File
#undef OS_Path
#undef OS_FSControl
#define OS_File 0x08ul
#define OS_Path 0x88ul
#define OS_FSControl 0x29ul
#undef OS_GSTrans
#define OS_GSTrans 0x27ul

static void __riscos_regs(long r[10])
{
  for (int i = 0; i < 10; i++)
    r[i] = 0;
}

static long __riscos_call(unsigned long number, long r[10])
{
  long err;
  swi(number, r, &err);
  return err;
}

#define hex types_hex
#include "../../riscos64/syscalls/src/riscos/sys_names.c"
#include "../../riscos64/syscalls/src/riscos/sys_types.c"

/* --- the checks -------------------------------------------------------- */

static int failures;

#define CHECK(x) \
  do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); failures++; } } while (0)

static void riscos_is(const char *posix, const char *want)
{
  char got[1024];
  int  type;

  if (filename_to_riscos(posix, got, sizeof got, &type) != 0) {
    printf("FAILED filename_to_riscos(%s): %s\n", posix, strerror(errno));
    failures++;
    return;
  }
  if (strcmp(got, want) != 0) {
    printf("FAILED filename_to_riscos(%s) = %s, wanted %s\n", posix, got, want);
    failures++;
    return;
  }
  printf("%s = %s\n", posix, got);
}

int main(void)
{
  char stem[RISCOS_TYPED_STEM], out[1024];
  int  type, was;
  long kind;
  unsigned long load;

  /* filename_to_riscos: the root's links followed; a name that is there,
   * one that is not yet (its directory is), and one whose directory is
   * not there either, taken as it is. */
  riscos_is("/home/andy/AppsWin/!Run", "ADFS::HardDisc.$.Home.andy.AppsWin.!Run");
  riscos_is("/home/andy/AppsWin/new.file", "ADFS::HardDisc.$.Home.andy.AppsWin.new/file");
  riscos_is("/home/andy/AppsWin/x,ffb", "ADFS::HardDisc.$.Home.andy.AppsWin.x");
  riscos_is("AppsWin/../AppsWin/!Run", "ADFS::HardDisc.$.Home.andy.AppsWin.!Run");
  riscos_is("/ADFS/HardDisc/AppsWin/!Run", "ADFS::HardDisc.$.AppsWin.!Run");
  riscos_is("/Resources/Apps/!Example", "Resources:$.Apps.!Example");
  riscos_is("/ADFS/HardDisc/No/Such", "ADFS::HardDisc.$.No.Such");
  /* POSIX's ":" is RISC OS's "\xF7" (Kernel h.ospath, path_swap_char;
   * CardImage decision 9): Perl's manual page App::Cpan.3. */
  riscos_is("/ADFS/HardDisc/No/App::Cpan.3", "ADFS::HardDisc.$.No.App\xF7\xF7" "Cpan/3");

  /* filetype_set and filetype_read under /home, and in $.AppsWin. */
  CHECK(filetype_set("/home/andy/AppsWin/!Run", 0xFEB) == 0);
  CHECK(filetype_read("/home/andy/AppsWin/!Run", &type) == 0 && type == 0xFEB);
  CHECK(find("/ADFS/HardDisc/Home/andy/AppsWin/!Run")->type == 0xFEB);
  CHECK(filetype_set("/ADFS/HardDisc/AppsWin/!Run", 0xFEB) == 0);
  CHECK(find("/ADFS/HardDisc/AppsWin/!Run")->type == 0xFEB);
  errno = 0;
  CHECK(filetype_set("/home/andy/AppsWin/none", 0xFFF) == -1 && errno == ENOENT);
  printf("filetype_set under /home: %s\n", failures == 0 ? "typed" : "failed");

  /* __riscos_filename (exec's and sys_types.c's). */
  CHECK(__riscos_filename("/home/andy/AppsWin/!Run", out, sizeof out, &kind, &load) == 0);
  CHECK(strcmp(out, "ADFS::HardDisc.$.Home.andy.AppsWin.!Run") == 0 && kind == 1);
  CHECK(load == 0xFFFFEB00ul);
  CHECK(__riscos_filename("/Resources/Apps", out, sizeof out, &kind, NULL) == 0);
  CHECK(strcmp(out, "Resources:$.Apps") == 0 && kind == 2);
  CHECK(__riscos_filename("/home/andy/none", out, sizeof out, &kind, NULL) == -ENOENT);
  CHECK(__riscos_filename("/", out, sizeof out, &kind, NULL) == -EACCES);

  /* ",xxx": the suffix read, and only a real one. */
  CHECK(suffix("a/b/foo,ffb") == 0xFFB);
  CHECK(suffix("foo,FfB") == 0xFFB);
  CHECK(suffix(",ffb") == -1);
  CHECK(suffix("foo,ff") == -1);
  CHECK(suffix("foo,ffg") == -1);
  CHECK(suffix("foo,ffb/") == -1);
  CHECK(suffix("..,fff") == -1);
  CHECK(suffix("x.,fff") == 0xFFF);
  setenv("RISCOS_TYPE_SUFFIX", "off", 1);
  CHECK(suffix("foo,ffb") == -1);
  CHECK(strcmp(__riscos_typed_name(AT_FDCWD, "AppsWin/notes.txt,fff", stem, sizeof stem),
               "AppsWin/notes.txt,fff") == 0);
  setenv("RISCOS_TYPE_SUFFIX", "1", 1);
  CHECK(suffix("foo,ffb") == 0xFFB);
  unsetenv("RISCOS_TYPE_SUFFIX");

  /* A name that is there literally is itself; one that is not is its
   * stem, there or not; no suffix is itself. */
  CHECK(strcmp(__riscos_typed_name(AT_FDCWD, "literal,ffb", stem, sizeof stem), "literal,ffb") == 0);
  CHECK(strcmp(__riscos_typed_name(AT_FDCWD, "AppsWin/notes.txt,fff", stem, sizeof stem),
               "AppsWin/notes.txt") == 0);
  CHECK(strcmp(__riscos_typed_name(DIRFD, "notes.txt,fff", stem, sizeof stem), "notes.txt") == 0);
  CHECK(strcmp(__riscos_typed_name(AT_FDCWD, "/home/andy/gone,fff", stem, sizeof stem),
               "/home/andy/gone") == 0);
  CHECK(strcmp(__riscos_typed_name(AT_FDCWD, "plain", stem, sizeof stem), "plain") == 0);

  /* Making: the stem, its type, and whether the stem was there. */
  CHECK(strcmp(__riscos_typed_make(DIRFD, "made,ffb", stem, sizeof stem, &type, &was), "made") == 0);
  CHECK(type == 0xFFB && was == 0);
  CHECK(strcmp(__riscos_typed_make(DIRFD, "!Run,feb", stem, sizeof stem, &type, &was), "!Run") == 0);
  CHECK(type == 0xFEB && was == 1);
  CHECK(strcmp(__riscos_typed_make(AT_FDCWD, "literal,ffb", stem, sizeof stem, &type, &was),
               "literal,ffb") == 0);
  CHECK(type == -1);
  CHECK(strcmp(__riscos_typed_make(AT_FDCWD, "plain", stem, sizeof stem, &type, &was), "plain") == 0);
  CHECK(type == -1);

  /* The type given: from the current directory, from DIRFD, absolute
   * under /home; a directory is left alone. */
  CHECK(__riscos_type_set(AT_FDCWD, "AppsWin/notes.txt", 0xFFF) == 0);
  CHECK(find("/ADFS/HardDisc/Home/andy/AppsWin/notes.txt")->type == 0xFFF);
  CHECK(__riscos_type_set(DIRFD, "notes.txt", 0xFAF) == 0);
  CHECK(find("/ADFS/HardDisc/Home/andy/AppsWin/notes.txt")->type == 0xFAF);
  CHECK(__riscos_type_set(AT_FDCWD, "/home/andy/AppsWin/!Run", 0xFEB) == 0);
  CHECK(__riscos_type_set(AT_FDCWD, "/home/andy/Dir", 0xFFF) == 0);
  CHECK(find("/ADFS/HardDisc/Home/andy/Dir")->type == 0);
  CHECK(__riscos_type_set(AT_FDCWD, "/home/andy/none", 0xFFF) == -ENOENT);

  /* RISC OS names given where a POSIX one is taken (sys_names.c,
   * __riscos_os_name, 17/12/2026): what counts as one, and its POSIX
   * name through FileSwitch's canonical name. */
  CHECK(__riscos_is_os_name("Choices:Alarm"));
  CHECK(__riscos_is_os_name("<Choices$Write>.Alarm"));
  CHECK(__riscos_is_os_name("ADFS::HardDisc.$.x"));
  CHECK(!__riscos_is_os_name("/ADFS/HardDisc/a:b"));
  CHECK(!__riscos_is_os_name("./x:y"));
  CHECK(!__riscos_is_os_name("dir/x:y"));
  CHECK(!__riscos_is_os_name("a.b:c"));
  CHECK(!__riscos_is_os_name(":x"));
  CHECK(!__riscos_is_os_name("<unclosed"));
  CHECK(!__riscos_is_os_name("plain"));
  CHECK(!__riscos_is_os_name(""));
  CHECK(!__riscos_is_os_name(NULL));
  CHECK(strcmp(__riscos_os_name("Choices:Alarm.Choices", out, sizeof out),
               "/ADFS/HardDisc/Home/andy/Choices/Alarm/Choices") == 0);
  printf("Choices:Alarm.Choices = %s\n", out);
  CHECK(strcmp(__riscos_os_name("<Choices$Write>.Alarm.a/txt", out, sizeof out),
               "/ADFS/HardDisc/Home/andy/Choices/Alarm/a.txt") == 0);
  printf("<Choices$Write>.Alarm.a/txt = %s\n", out);
  CHECK(strcmp(__riscos_os_name("Resources:$.Apps.!Example", out, sizeof out),
               "/Resources/Apps/!Example") == 0);
  CHECK(strcmp(__riscos_os_name("ADFS::HardDisc.$.x,ffb", out, sizeof out),
               "/ADFS/HardDisc/x,ffb") == 0);
  {
    const char *keep[] = { "NoSuch:x", "a:b", "net#arf:$.x", "/ADFS/HardDisc/x", "x",
                           "<Unset$Var>.a" };
    for (size_t i = 0; i < sizeof keep / sizeof keep[0]; i++)
      CHECK(__riscos_os_name(keep[i], out, sizeof out) == keep[i]);
    CHECK(__riscos_os_name(keep[0] + 0, out, 8) == keep[0]);      /* no room: as it was */
    CHECK(__riscos_os_name("Choices:a.long.name", out, 16) != out);
  }

  if (failures != 0) {
    printf("namestest: %d failed\n", failures);
    return 1;
  }
  printf("namestest: passed\n");
  return 0;
}
