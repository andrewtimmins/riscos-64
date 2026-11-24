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

/* nametest: c.namecache, the VFS core's name cache, on the host.  The
 * cases one at a time, then a model: a made-up disc of directories and
 * names changed at random, looked up as c.vfscore's vfs_lookup does
 * (cache first; else the stamp, the driver, then add), with every answer
 * checked against the disc itself. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "namecache.h"

static int failures;

#define CHECK(cond, ...) do { \
  if (!(cond)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); \
                 printf("\n"); } \
} while (0)

static void cases(void)
{
  uint32_t s1 = namecache_new_serial(), s2 = namecache_new_serial();
  uint64_t k1 = NAMECACHE_MKEY(s1, 0), k2 = NAMECACHE_MKEY(s2, 0), ino = 0;
  char     longname[80];

  CHECK(s1 != 0 && s2 != 0 && s1 != s2, "serials %u %u", s1, s2);
  CHECK(namecache_find(k1, 10, "libc.so.6", &ino, NULL, NULL) == NAMECACHE_MISS, "empty cache finds");

  namecache_add(k1, 10, "libc.so.6", 77, namecache_stamp(s1, 10), 0, NULL);
  CHECK(namecache_find(k1, 10, "libc.so.6", &ino, NULL, NULL) == NAMECACHE_FOUND && ino == 77, "found");
  CHECK(namecache_find(k1, 10, "LIBC.SO.6", &ino, NULL, NULL) == NAMECACHE_FOUND && ino == 77,
        "case is not regarded");
  CHECK(namecache_find(k1, 11, "libc.so.6", &ino, NULL, NULL) == NAMECACHE_MISS, "another directory");
  CHECK(namecache_find(k2, 10, "libc.so.6", &ino, NULL, NULL) == NAMECACHE_MISS, "another disc");
  CHECK(namecache_find(NAMECACHE_MKEY(s1, 1), 10, "libc.so.6", &ino, NULL, NULL) == NAMECACHE_MISS,
        "the disc's generation moved");

  namecache_add(k1, 10, "libnothere.so.1", 0, namecache_stamp(s1, 10), 0, NULL);
  CHECK(namecache_find(k1, 10, "libnothere.so.1", &ino, NULL, NULL) == NAMECACHE_ABSENT, "negative entry");

  namecache_dir_changed(s1, 10);
  CHECK(namecache_find(k1, 10, "libc.so.6", &ino, NULL, NULL) == NAMECACHE_MISS, "dir changed: positive");
  CHECK(namecache_find(k1, 10, "libnothere.so.1", &ino, NULL, NULL) == NAMECACHE_MISS,
        "dir changed: negative");

  /* An answer from before a change, added after it, is never found. */
  {
    uint32_t stamp = namecache_stamp(s1, 10);
    namecache_dir_changed(s1, 10);
    namecache_add(k1, 10, "late", 5, stamp, 0, NULL);
    CHECK(namecache_find(k1, 10, "late", &ino, NULL, NULL) == NAMECACHE_MISS, "stale add found");
  }

  memset(longname, 'a', sizeof longname - 1);
  longname[sizeof longname - 1] = '\0';
  namecache_add(k1, 10, longname, 9, namecache_stamp(s1, 10), 0, NULL);
  CHECK(namecache_find(k1, 10, longname, &ino, NULL, NULL) == NAMECACHE_MISS, "too long kept");
  longname[NAMECACHE_NAME_MAX] = '\0';
  namecache_add(k1, 10, longname, 9, namecache_stamp(s1, 10), 0, NULL);
  CHECK(namecache_find(k1, 10, longname, &ino, NULL, NULL) == NAMECACHE_FOUND && ino == 9,
        "longest kept name");
  CHECK(namecache_find(k1, 10, "", &ino, NULL, NULL) == NAMECACHE_MISS, "empty name");

  /* Attributes kept with a name, and not with a negative entry. */
  {
    namecache_attr_t a = { .kind = 2, .mode = 0755, .uid = 1000 }, got;
    bool             have = true;
    namecache_add(k1, 30, "dir", 44, namecache_stamp(s1, 30), 0, &a);
    CHECK(namecache_find(k1, 30, "DIR", &ino, &got, &have) == NAMECACHE_FOUND && have &&
          got.kind == 2 && got.mode == 0755 && got.uid == 1000, "attributes kept");
    namecache_object_changed(s1, 44);
    CHECK(namecache_find(k1, 30, "dir", &ino, &got, &have) == NAMECACHE_FOUND && ino == 44 &&
          !have, "attributes changed: the name stays, its attributes go");
    namecache_add(k1, 30, "plain", 45, namecache_stamp(s1, 30), 0, NULL);
    CHECK(namecache_find(k1, 30, "plain", &ino, &got, &have) == NAMECACHE_FOUND && !have,
          "no attributes given, none found");
    namecache_add(k1, 30, "none", 0, namecache_stamp(s1, 30), 0, &a);
    CHECK(namecache_find(k1, 30, "none", &ino, &got, &have) == NAMECACHE_ABSENT && !have,
          "negative entry with attributes");
  }

  /* Replaced in place: the same name again. */
  namecache_add(k1, 20, "x", 0, namecache_stamp(s1, 20), 0, NULL);
  namecache_add(k1, 20, "X", 3, namecache_stamp(s1, 20), 0, NULL);
  CHECK(namecache_find(k1, 20, "x", &ino, NULL, NULL) == NAMECACHE_FOUND && ino == 3, "replaced");

  /* Many names: older ones may go, none is ever wrong. */
  for (unsigned i = 0; i < 20000; i++) {
    char n[32];
    snprintf(n, sizeof n, "f%u", i);
    namecache_add(k2, 1, n, i + 1, namecache_stamp(s2, 1), 0, NULL);
  }
  {
    unsigned kept = 0;
    for (unsigned i = 0; i < 20000; i++) {
      char               n[32];
      namecache_result_t r;
      snprintf(n, sizeof n, "f%u", i);
      ino = 0;
      r = namecache_find(k2, 1, n, &ino, NULL, NULL);
      CHECK(r != NAMECACHE_ABSENT, "evicted name answered absent");
      if (r == NAMECACHE_FOUND) {
        CHECK(ino == i + 1, "wrong ino %llu for %s", (unsigned long long)ino, n);
        kept++;
      }
    }
    CHECK(kept >= 3000, "only %u of 20000 kept", kept);
  }
}

/* The model: DIRS directories of one disc, each holding up to NAMES of a
 * small set of names, so that the same names come and go. */
#define DIRS  40
#define NAMES 24

static uint64_t disc[DIRS][NAMES];       /* ino by name index, 0: none */
static uint64_t next_ino = 1000;
static uint32_t serial;
static uint32_t gen;

static const char *name_of(unsigned i, unsigned variant)
{
  static char buf[4][16];
  static unsigned at;
  char *b = buf[at++ % 4];
  snprintf(b, 16, variant ? "NAME%02u.SO" : "name%02u.so", i);
  return b;
}

static uint64_t model_lookup(unsigned dir, unsigned name, unsigned variant)
{
  uint64_t key = NAMECACHE_MKEY(serial, gen), ino = 0;
  uint32_t stamp;

  switch (namecache_find(key, dir + 1, name_of(name, variant), &ino, NULL, NULL)) {
  case NAMECACHE_FOUND:
    return ino;
  case NAMECACHE_ABSENT:
    return 0;
  case NAMECACHE_MISS:
    break;
  }
  stamp = namecache_stamp(serial, dir + 1);
  ino = disc[dir][name];                 /* the driver */
  namecache_add(key, dir + 1, name_of(name, variant), ino, stamp, 0, NULL);
  return ino;
}

static void model(void)
{
  unsigned long ops = 0, checks = 0;

  serial = namecache_new_serial();
  srand(12345);
  for (unsigned step = 0; step < 400000; step++) {
    unsigned dir = (unsigned)rand() % DIRS, name = (unsigned)rand() % NAMES;
    unsigned what = (unsigned)rand() % 1000;

    if (what < 940) {
      uint64_t got = model_lookup(dir, name, (unsigned)rand() & 1u);
      checks++;
      CHECK(got == disc[dir][name], "step %u: dir %u name %u: cache %llu, disc %llu", step, dir,
            name, (unsigned long long)got, (unsigned long long)disc[dir][name]);
      if (got != disc[dir][name])
        return;
    } else if (what < 965) {              /* create */
      if (disc[dir][name] == 0)
        disc[dir][name] = next_ino++;
      namecache_dir_changed(serial, dir + 1);
    } else if (what < 985) {              /* remove */
      disc[dir][name] = 0;
      namecache_dir_changed(serial, dir + 1);
    } else if (what < 999) {              /* rename to another directory */
      unsigned to = (unsigned)rand() % DIRS, to_name = (unsigned)rand() % NAMES;
      if (disc[dir][name] != 0 && (to != dir || to_name != name)) {
        disc[to][to_name] = disc[dir][name];
        disc[dir][name] = 0;
      }
      namecache_dir_changed(serial, dir + 1);
      namecache_dir_changed(serial, to + 1);
    } else {                              /* everything renumbered */
      for (unsigned d = 0; d < DIRS; d++)
        for (unsigned n = 0; n < NAMES; n++)
          if (disc[d][n] != 0)
            disc[d][n] = next_ino++;
      gen++;
    }
    ops++;
  }
  {
    namecache_stats_t st;
    namecache_stats(&st);
    printf("nametest: model: %lu operations, %lu lookups checked; cache: %llu lookups, %llu "
           "found, %llu absent, %llu added\n", ops, checks, (unsigned long long)st.lookups,
           (unsigned long long)st.found, (unsigned long long)st.absent,
           (unsigned long long)st.added);
    CHECK(st.found + st.absent > st.lookups / 8, "the cache hardly answered");
  }
}

int main(void)
{
  cases();
  model();
  if (failures != 0) {
    printf("nametest: %d failures\n", failures);
    return 1;
  }
  printf("nametest: ok\n");
  return 0;
}
