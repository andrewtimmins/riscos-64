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


/* fsfeedtest: c.fsfeed, the queue of changes made outside FileSwitch
 * (h.fschange, OS_VFS 89), on the host: order and sequence numbers,
 * coalescing, a full ring, the lost discs given back as DISC records,
 * and "every disc" past FSFEED_LOST_DISCS of them. */

#include <stdio.h>
#include <string.h>

#include "fsfeed.h"

static int failures;

#define CHECK(cond, ...) do { \
  if (!(cond)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); \
                 printf("\n"); } \
} while (0)

static vfs_change_t make(unsigned kind, uint64_t mount, const char *name, const char *to)
{
  vfs_change_t c;

  memset(&c, 0, sizeof c);
  c.kind = kind;
  c.mount = mount;
  snprintf(c.fs, sizeof c.fs, "SDFS");
  snprintf(c.disc, sizeof c.disc, "Disc%u", (unsigned)mount);
  snprintf(c.name, sizeof c.name, "%s", name);
  snprintf(c.to, sizeof c.to, "%s", to != NULL ? to : "");
  return c;
}

static vfs_change_t ring[8];

static void order_and_coalescing(void)
{
  fsfeed_t     f;
  vfs_change_t c, out;
  unsigned     lost = 0, left = 0;

  fsfeed_init(&f, NULL, 0);
  c = make(VFS_CHANGE_CREATE, 1, "SDFS::Disc1.$.a", NULL);
  CHECK(!fsfeed_post(&f, &c), "no ring: nothing is posted");
  CHECK(!fsfeed_take(&f, &out, &lost, &left) && left == 0, "no ring: nothing to take");

  fsfeed_init(&f, ring, 8);
  CHECK(fsfeed_post(&f, &c), "first posted");
  CHECK(!fsfeed_post(&f, &c), "the same again is coalesced");
  c = make(VFS_CHANGE_SAVE, 1, "SDFS::Disc1.$.a", NULL);
  CHECK(fsfeed_post(&f, &c), "another kind on the same name is posted");
  c = make(VFS_CHANGE_CREATE, 1, "SDFS::Disc1.$.a", NULL);
  CHECK(fsfeed_post(&f, &c), "the first again, not the newest: posted");
  c = make(VFS_CHANGE_RENAME, 1, "SDFS::Disc1.$.a", "SDFS::Disc1.$.b");
  CHECK(fsfeed_post(&f, &c), "rename");
  c = make(VFS_CHANGE_RENAME, 1, "SDFS::Disc1.$.a", "SDFS::Disc1.$.c");
  CHECK(fsfeed_post(&f, &c), "rename to another name is another change");
  c = make(VFS_CHANGE_DISC, 2, "", NULL);
  CHECK(fsfeed_post(&f, &c), "disc 2");
  c = make(VFS_CHANGE_SAVE, 2, "SDFS::Disc2.$.x", NULL);
  CHECK(fsfeed_post(&f, &c), "a name on disc 2");
  c = make(VFS_CHANGE_DISC, 2, "", NULL);
  CHECK(!fsfeed_post(&f, &c), "disc 2 again while one waits: coalesced");

  {
    static const unsigned kinds[] = { VFS_CHANGE_CREATE, VFS_CHANGE_SAVE, VFS_CHANGE_CREATE,
                                      VFS_CHANGE_RENAME, VFS_CHANGE_RENAME, VFS_CHANGE_DISC,
                                      VFS_CHANGE_SAVE };
    uint64_t last = 0;

    for (unsigned i = 0; i < sizeof kinds / sizeof kinds[0]; i++) {
      CHECK(fsfeed_take(&f, &out, &lost, &left), "take %u", i);
      CHECK(out.kind == kinds[i], "take %u: kind %u, wanted %u", i, out.kind, kinds[i]);
      CHECK(out.sequence > last, "take %u: sequence %llu after %llu", i,
            (unsigned long long)out.sequence, (unsigned long long)last);
      CHECK(out.size == sizeof out, "take %u: size", i);
      last = out.sequence;
    }
    CHECK(strcmp(out.name, "SDFS::Disc2.$.x") == 0, "last name %s", out.name);
    CHECK(!fsfeed_take(&f, &out, &lost, &left) && left == 0 && lost == 0, "empty");
  }
}

static void full_ring(void)
{
  fsfeed_t     f;
  vfs_change_t c, out;
  unsigned     lost = 0, left = 0, n = 0;
  char         name[64];

  fsfeed_init(&f, ring, 8);
  for (unsigned i = 0; i < 8; i++) {
    snprintf(name, sizeof name, "SDFS::Disc1.$.f%u", i);
    c = make(VFS_CHANGE_CREATE, 1, name, NULL);
    CHECK(fsfeed_post(&f, &c), "fill %u", i);
  }
  /* Full: lost on disc 3 (twice), disc 4, and disc 1. */
  c = make(VFS_CHANGE_CREATE, 3, "SDFS::Disc3.$.g", NULL);
  CHECK(!fsfeed_post(&f, &c), "full: lost");
  c = make(VFS_CHANGE_DELETE, 3, "SDFS::Disc3.$.h", NULL);
  CHECK(!fsfeed_post(&f, &c), "full: lost");
  c = make(VFS_CHANGE_DELETE, 4, "SDFS::Disc4.$.h", NULL);
  CHECK(!fsfeed_post(&f, &c), "full: lost");
  CHECK(f.lost == 3 && f.lost_discs == 2 && !f.lost_all, "lost %u on %u discs", f.lost,
        f.lost_discs);

  /* First the lost discs, each a DISC record with its names. */
  CHECK(fsfeed_take(&f, &out, &lost, &left), "take lost");
  CHECK(lost == 3, "lost counted: %u", lost);
  CHECK(out.kind == VFS_CHANGE_DISC && out.mount == 4 && strcmp(out.disc, "Disc4") == 0 &&
        out.name[0] == 0, "lost disc 4: kind %u mount %llu disc %s", out.kind,
        (unsigned long long)out.mount, out.disc);
  CHECK(left == 9, "left %u", left);
  CHECK(fsfeed_take(&f, &out, &lost, &left), "take lost");
  CHECK(out.kind == VFS_CHANGE_DISC && out.mount == 3, "lost disc 3");
  CHECK(lost == 3, "lost not counted twice: %u", lost);
  while (fsfeed_take(&f, &out, &lost, &left))
    n++;
  CHECK(n == 8 && left == 0, "the eight waiting: %u", n);

  /* More discs lost than are remembered: one record for every disc. */
  for (unsigned i = 0; i < 8; i++) {
    snprintf(name, sizeof name, "SDFS::Disc1.$.f%u", i);
    c = make(VFS_CHANGE_CREATE, 1, name, NULL);
    (void)fsfeed_post(&f, &c);
  }
  for (unsigned d = 10; d < 10 + FSFEED_LOST_DISCS + 1; d++) {
    c = make(VFS_CHANGE_SAVE, d, "SDFS::DiscN.$.x", NULL);
    CHECK(!fsfeed_post(&f, &c), "full: lost on disc %u", d);
  }
  CHECK(f.lost_all, "every disc");
  lost = 0;
  CHECK(fsfeed_take(&f, &out, &lost, &left), "take every disc");
  CHECK(out.kind == VFS_CHANGE_DISC && out.mount == 0 && out.fs[0] == 0,
        "every disc: mount %llu fs %s", (unsigned long long)out.mount, out.fs);
  CHECK(lost == FSFEED_LOST_DISCS + 1, "lost %u", lost);
  CHECK(left == 8, "left %u", left);

  fsfeed_clear(&f);
  CHECK(!fsfeed_take(&f, &out, &lost, &left) && left == 0, "cleared");
}

/* A long run, wrapping the ring many times: every record taken is in
 * order, none twice. */
static void wrapping(void)
{
  fsfeed_t     f;
  vfs_change_t c, out;
  unsigned     lost = 0, left = 0, taken = 0;
  uint64_t     last = 0;
  char         name[64];

  fsfeed_init(&f, ring, 8);
  for (unsigned i = 0; i < 1000; i++) {
    snprintf(name, sizeof name, "SDFS::Disc1.$.n%u", i);
    c = make(VFS_CHANGE_SAVE, 1, name, NULL);
    CHECK(fsfeed_post(&f, &c), "post %u", i);
    if (i % 3 == 2)
      while (fsfeed_take(&f, &out, &lost, &left)) {
        CHECK(out.sequence == last + 1, "sequence %llu after %llu", (unsigned long long)out.sequence,
              (unsigned long long)last);
        last = out.sequence;
        taken++;
      }
  }
  while (fsfeed_take(&f, &out, &lost, &left))
    taken++;
  CHECK(taken == 1000 && lost == 0, "taken %u lost %u", taken, lost);
}

int main(void)
{
  order_and_coalescing();
  full_ring();
  wrapping();
  if (failures != 0) {
    printf("fsfeedtest: %d failed\n", failures);
    return 1;
  }
  printf("fsfeedtest: ok\n");
  return 0;
}
