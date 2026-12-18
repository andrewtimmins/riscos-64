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

/* pagekeeptest: c.pagekeep, closed files kept for the next open
 * (h.pagekeep), on the host.
 *
 * First the list itself: most recent first, a re-keep moving a file to
 * the front without a second count, the oldest pushed off when full, one
 * file, one disc or everything let go.  Then which nodes may be kept, a
 * fact at a time.
 *
 * Then the invalidation cases, against a model of a disc and of the VFS
 * core's nodes that makes the same calls c.vfscore, c.vfsfile and
 * c.pagecache make at the same points (open, read through the cache,
 * write, truncate, the last close, remove, rename over, a new object
 * given a removed one's number, dismount, a driver's OS_VFS 85, an
 * encrypted home's key, a change behind the cache's back): after each,
 * a re-open and read must give what the disc holds now, and a re-open
 * with nothing changed must be served from the kept pages. */

#include <stdio.h>
#include <string.h>

#include "pagekeep.h"

static int failures;

#define CHECK(cond, ...) do { \
  if (!(cond)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); \
                 printf("\n"); } \
} while (0)

/* --- The list ------------------------------------------------------------ */

static int tokens[PAGEKEEP_MOST + 8];
static int mounts[3];

static pagekeep_entry_t entry(int i, int mount)
{
  pagekeep_entry_t e = { &tokens[i], &mounts[mount], (uint64_t)i * 100u, 0xFFFFFF00u, (uint32_t)i };
  return e;
}

static pagekeep_list_t list;

static void the_list(void)
{
  void            *evicted;
  void            *out[PAGEKEEP_MOST];
  pagekeep_entry_t e;

  memset(&list, 0, sizeof list);
  e = entry(1, 0);
  CHECK(pagekeep_add(&list, &e, &evicted) && evicted == NULL && list.count == 1,
        "a first file is added, counted once");
  e = entry(2, 0);
  CHECK(pagekeep_add(&list, &e, &evicted) && list.e[0].node == &tokens[2],
        "the most recently closed first");
  e = entry(1, 0);
  e.size = 999;
  CHECK(!pagekeep_add(&list, &e, &evicted) && list.count == 2 && list.e[0].node == &tokens[1] &&
            list.e[0].size == 999 && evicted == NULL,
        "closed again: moved first, not counted again, its record the new one");
  CHECK(pagekeep_find(&list, &tokens[2]) != NULL && pagekeep_find(&list, &tokens[3]) == NULL,
        "found if listed, and only then");
  CHECK(pagekeep_remove(&list, &tokens[2]) && !pagekeep_remove(&list, &tokens[2]) &&
            list.count == 1,
        "a file taken off once, and not twice");

  /* Full: the oldest goes. */
  memset(&list, 0, sizeof list);
  for (int i = 0; i < (int)PAGEKEEP_MOST; i++) {
    e = entry(i, i % 3);
    (void)pagekeep_add(&list, &e, &evicted);
    CHECK(evicted == NULL, "room for %d", i);
  }
  e = entry(PAGEKEEP_MOST, 0);
  CHECK(pagekeep_add(&list, &e, &evicted) && evicted == &tokens[0] &&
            list.count == PAGEKEEP_MOST && list.e[0].node == &tokens[PAGEKEEP_MOST],
        "full: the least recently closed pushed off, the new one first");
  {
    unsigned on1 = 0, gone;
    for (unsigned i = 0; i < list.count; i++)
      on1 += list.e[i].mount == &mounts[1];
    gone = pagekeep_remove_mount(&list, &mounts[1], out);
    CHECK(gone == on1 && list.count == PAGEKEEP_MOST - on1, "one disc's files let go (%u)", gone);
    for (unsigned i = 0; i < gone; i++)
      CHECK(((int *)out[i] - tokens) % 3 == 1, "only that disc's");
    for (unsigned i = 0; i < list.count; i++)
      CHECK(list.e[i].mount != &mounts[1], "none of that disc's left");
    gone = pagekeep_remove_mount(&list, NULL, out);
    CHECK(gone == PAGEKEEP_MOST - on1 && list.count == 0, "everything let go");
  }
  e = entry(5, 0);
  CHECK(pagekeep_same(&e, 500, 0xFFFFFF00u, 5) && !pagekeep_same(&e, 501, 0xFFFFFF00u, 5) &&
            !pagekeep_same(&e, 500, 0xFFFFFF01u, 5) && !pagekeep_same(&e, 500, 0xFFFFFF00u, 6),
        "the same only with the same size, load and exec");
}

/* --- Which nodes ---------------------------------------------------------- */

static void which_nodes(void)
{
  pagekeep_facts_t good = { 0 }, f;

  good.names_cached = good.file = good.pages = true;
  CHECK(pagekeep_eligible(&good), "a closed, clean file with pages on a cached disc");
#define NOT(field, value, why) \
  f = good; f.field = value; CHECK(!pagekeep_eligible(&f), why)
  NOT(opens, 1, "still open elsewhere: not yet");
  NOT(maps, 1, "mapped: the mapping holds it, and may dirty it");
  NOT(orphan, true, "an orphan (removed while open)");
  NOT(unlinked, true, "unlinked on a driver that keeps removed objects");
  NOT(removed, true, "removed");
  NOT(names_cached, false, "a disc that changes behind the VFS, an image, or one gone");
  NOT(streams, true, "a driver of streams");
  NOT(driver_open, true, "a driver with open-file data");
  NOT(file, false, "not a file");
  NOT(pages, false, "nothing cached: nothing to keep");
  NOT(dirty, true, "a page dirty: written back as its node goes, as before");
  NOT(image, true, "a program running from it");
#undef NOT
}

/* --- A model of the VFS core round the list ------------------------------ */

#define INOS  8
#define NODES 16

typedef struct {
  bool     exists;
  unsigned version;              /* what the bytes are */
  uint64_t size;
  uint32_t load, exec;
} object_t;

typedef struct {
  bool     used;
  int      mount;
  unsigned ino;
  unsigned refs, opens;
  int      cached;               /* the version its pages hold, -1 none */
  bool     kept;                 /* page_kept */
} node_t;

static object_t objects[2][INOS];  /* two discs */
static node_t   nodes[NODES];
static unsigned driver_reads, stamp;
static bool     name_cache = true;

static node_t *node_get(int mount, unsigned ino)
{
  node_t *free_one = NULL;

  for (int i = 0; i < NODES; i++) {
    if (nodes[i].used && nodes[i].mount == mount && nodes[i].ino == ino) {
      nodes[i].refs++;
      return &nodes[i];
    }
    if (!nodes[i].used && free_one == NULL)
      free_one = &nodes[i];
  }
  memset(free_one, 0, sizeof *free_one);
  free_one->used = true;
  free_one->mount = mount;
  free_one->ino = ino;
  free_one->refs = 1;
  free_one->cached = -1;
  return free_one;
}

static void node_put(node_t *n)
{
  if (--n->refs == 0)
    n->used = false;             /* its pages with it (pagecache_forget) */
}

static unsigned live_nodes(void)
{
  unsigned count = 0;
  for (int i = 0; i < NODES; i++)
    count += nodes[i].used;
  return count;
}

/* c.pagecache's half. */
static void unkeep(node_t *n)
{
  if (n->kept && pagekeep_remove(&list, n)) {
    n->kept = false;
    node_put(n);
  }
}

static void unkeep_mount(int mount)
{
  void    *out[PAGEKEEP_MOST];
  unsigned gone = pagekeep_remove_mount(&list, mount < 0 ? NULL : &mounts[mount], out);

  for (unsigned i = 0; i < gone; i++) {
    ((node_t *)out[i])->kept = false;
    node_put(out[i]);
  }
}

static void trim(node_t *n)
{
  n->cached = -1;
}

/* vfs_open: the first open of a kept file asks whether it is still what it
 * was (pagecache_kept_open). */
static node_t *open_file(int mount, unsigned ino)
{
  node_t   *n = node_get(mount, ino);
  object_t *o = &objects[mount][ino];

  if (n->opens++ == 0 && n->kept) {
    pagekeep_entry_t *e = pagekeep_find(&list, n);
    if (e != NULL && !pagekeep_same(e, o->size, o->load, o->exec)) {
      trim(n);
      e->size = o->size;
      e->load = o->load;
      e->exec = o->exec;
    }
  }
  return n;
}

static unsigned read_file(node_t *n)
{
  if (n->cached < 0) {
    driver_reads++;
    n->cached = (int)objects[n->mount][n->ino].version;
  }
  return (unsigned)n->cached;
}

/* vfs_write_kernel: to the driver, then into the pages it has
 * (pagecache_wrote_locked); vfs_set_extent the same (pagecache_truncated). */
static void write_file(node_t *n, unsigned version)
{
  object_t *o = &objects[n->mount][n->ino];

  o->version = version;
  o->size += 10;
  o->exec = ++stamp;
  if (n->cached >= 0)
    n->cached = (int)version;
}

/* vfs_close: the last close keeps it (pagecache_keep), under the names
 * lock, then the close's own hold goes. */
static void close_file(node_t *n)
{
  object_t        *o = &objects[n->mount][n->ino];
  pagekeep_facts_t f = { 0 };

  n->opens--;
  f.opens = n->opens;
  f.names_cached = name_cache;
  f.file = true;
  f.pages = n->cached >= 0;
  if (pagekeep_eligible(&f)) {
    pagekeep_entry_t e = { n, &mounts[n->mount], o->size, o->load, o->exec };
    void            *evicted;
    if (pagekeep_add(&list, &e, &evicted)) {
      n->refs++;
      n->kept = true;
    }
    if (evicted != NULL) {
      ((node_t *)evicted)->kept = false;
      node_put(evicted);
    }
  }
  node_put(n);
}

static void make(int mount, unsigned ino, unsigned version)
{
  object_t *o = &objects[mount][ino];
  o->exists = true;
  o->version = version;
  o->size = 4096u * version;
  o->load = 0xFFFFFF00u;
  o->exec = ++stamp;
}

/* remove_locked: looked up (counted), let go of by the list, removed from
 * the disc, its node put: freed now, so its number may be given again. */
static void remove_object(int mount, unsigned ino)
{
  node_t *n = node_get(mount, ino);

  unkeep(n);
  objects[mount][ino].exists = false;
  node_put(n);
}

/* Read it whole, open to close, as *Type or cat does. */
static unsigned read_whole(int mount, unsigned ino)
{
  node_t  *n = open_file(mount, ino);
  unsigned v = read_file(n);
  close_file(n);
  return v;
}

static bool kept_ino(int mount, unsigned ino)
{
  for (unsigned i = 0; i < list.count; i++) {
    node_t *n = list.e[i].node;
    if (n->used && n->mount == mount && n->ino == ino)
      return true;
  }
  return false;
}

static void reset(void)
{
  memset(&list, 0, sizeof list);
  memset(nodes, 0, sizeof nodes);
  memset(objects, 0, sizeof objects);
  driver_reads = 0;
  name_cache = true;
}

static void invalidation(void)
{
  unsigned reads;

  /* Kept: a second read is the cache's. */
  reset();
  make(0, 1, 1);
  CHECK(read_whole(0, 1) == 1 && driver_reads == 1, "read once from the disc");
  CHECK(live_nodes() == 1 && list.count == 1, "closed: the node kept, counted by the list");
  CHECK(read_whole(0, 1) == 1 && driver_reads == 1, "read again from the kept pages");

  /* Written through another handle (another open, or another name for
   * the same object: one node). */
  {
    node_t *w = open_file(0, 1);
    write_file(w, 2);
    close_file(w);
  }
  reads = driver_reads;
  CHECK(read_whole(0, 1) == 2 && driver_reads == reads,
        "written through another open: the new bytes, from the pages it updated");

  /* Removed, and a new object given the same number. */
  remove_object(0, 1);
  CHECK(list.count == 0 && live_nodes() == 0, "removed: let go of, its node gone");
  make(0, 1, 3);
  CHECK(read_whole(0, 1) == 3, "a new object with the old one's number reads as itself");

  /* Renamed over: the target removed first (vfs_rename_replace). */
  make(0, 2, 4);
  (void)read_whole(0, 2);
  CHECK(kept_ino(0, 1) && kept_ino(0, 2), "both kept before the rename");
  remove_object(0, 1);              /* 2 renamed over 1: 1 goes */
  CHECK(!kept_ino(0, 1) && kept_ino(0, 2), "the replaced object's node let go of, not the other");
  make(0, 1, 5);
  CHECK(read_whole(0, 1) == 5, "and what is there now is read");

  /* Dismounted: every file on it let go of, the other disc's kept. */
  make(1, 1, 6);
  (void)read_whole(1, 1);
  unkeep_mount(0);
  CHECK(list.count == 1 && list.e[0].mount == &mounts[1], "dismounted: only its files go");
  objects[0][1].version = 7;        /* changed while dismounted (another machine, *CheckMap) */
  CHECK(read_whole(0, 1) == 7, "mounted again: read from the disc");

  /* The driver says it changed (OS_VFS 85, vfs_changed): let go of and
   * its clean pages trimmed. */
  objects[0][1].version = 8;
  {
    node_t *n = node_get(0, 1);
    unkeep(n);
    trim(n);
    node_put(n);
  }
  CHECK(read_whole(0, 1) == 8, "changed by its driver: read again");

  /* An encrypted home's key: everything. */
  unkeep_mount(-1);
  CHECK(list.count == 0 && live_nodes() == 0, "a key came or went: every kept file let go");

  /* Changed behind the cache with its attributes changed: the open sees
   * the new size or datestamp and drops the pages. */
  (void)read_whole(0, 1);
  objects[0][1].version = 9;
  objects[0][1].exec = ++stamp;
  CHECK(read_whole(0, 1) == 9, "attributes changed behind it: read from the disc again");

  /* Open elsewhere at the close: not kept yet, kept at the last. */
  reset();
  make(0, 3, 1);
  {
    node_t *a = open_file(0, 3), *b = open_file(0, 3);
    (void)read_file(a);
    close_file(a);
    CHECK(list.count == 0, "another open: not kept at the first close");
    close_file(b);
    CHECK(list.count == 1, "kept at the last");
  }

  /* A disc that is not cached (an image, a network disc): never kept. */
  reset();
  name_cache = false;
  make(0, 4, 1);
  (void)read_whole(0, 4);
  CHECK(list.count == 0 && live_nodes() == 0, "a disc that changes behind the VFS: not kept");

  /* Full: the oldest file's node goes, with its pages. */
  reset();
  for (unsigned i = 0; i < INOS; i++)
    make(0, i, i + 1);
  for (unsigned i = 0; i < INOS; i++)
    (void)read_whole(0, i);
  CHECK(list.count == INOS && live_nodes() == INOS, "every one kept");
  unkeep_mount(-1);
  CHECK(live_nodes() == 0, "*DropCaches: every node gone");
}

int main(void)
{
  the_list();
  which_nodes();
  invalidation();
  if (failures != 0) {
    printf("pagekeeptest: %d failed\n", failures);
    return 1;
  }
  printf("pagekeeptest: closed files kept: the list, who may be kept, and every invalidation case\n");
  return 0;
}
