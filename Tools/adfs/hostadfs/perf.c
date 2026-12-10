/* ADFS's own C (Sources.FileSys.ADFS) on the host, counting what one
 * open, read and close and one catalogue of a G disc cost in block reads
 * and walks of the map, so that a change that makes ADFS read and prove
 * every directory again on every call is caught on the host
 * (Tools.adfs testgperf runs this; 17/11/2026, tgperf: on the board that
 * was 2.7 ms an open, 15 times FatFS on the same card).
 *
 *   perf <image>   exit status 0 if each count is within its limit and
 *                  everything read back as it was written
 *
 * The calls are the ones the kernel makes for OS_Find, OS_GBPB 4 and
 * *Cat of a file four directories down ($.Scratch.T.A.F4K, beside a
 * directory of 200 files, as TestProg fs-time on the board).
 */

#define HOST_NO_MAIN
#include "host.c"

#include <time.h>

static double now_ns(void)
{
  struct timespec t;

  clock_gettime(CLOCK_MONOTONIC, &t);
  return (double)t.tv_sec * 1e9 + (double)t.tv_nsec;
}

static const char *const path[] = { "Scratch", "T", "A", "F4K" };

/* One open, read of 4096 bytes and close, as the VFS core asks for it:
 * each name looked up in turn and the object's description read. */
static bool open_read(uint8_t *buffer)
{
  uint64_t   ino = ROOT_INO, done = 0;
  vfs_attr_t attr;

  for (unsigned i = 0; i < sizeof path / sizeof path[0]; i++) {
    uint64_t next = 0;

    if (l_lookup(&disc, ino, path[i], &next) != NULL || next == 0)
      return false;
    if (l_get_attr(&disc, next, &attr) != NULL)
      return false;
    ino = next;
  }
  return adfs_read(&disc, ino, NULL, 0, buffer, 4096, &done) == NULL && done == 4096;
}

/* A catalogue: every entry read, and each one's description. */
static unsigned catalogue(uint64_t dir)
{
  uint64_t    index = 0;
  unsigned    n = 0;
  vfs_entry_t entry;
  bool        end = false;

  while (l_read_dir(&disc, dir, &index, &entry, &end) == NULL && !end) {
    uint64_t   ino = 0;
    vfs_attr_t attr;

    if (l_lookup(&disc, dir, entry.name, &ino) == NULL && ino != 0 &&
        l_get_attr(&disc, ino, &attr) == NULL)
      n++;
  }
  return n;
}

static bool limit(const char *what, double got, double most)
{
  bool ok = got <= most;

  printf("perf: %s: %.1f (limit %.1f): %s\n", what, got, most, ok ? "ok" : "FAILED");
  if (!ok)
    failures++;
  return ok;
}

int main(int argc, char *argv[])
{
  static uint8_t data[8192], back[8192];
  FILE          *f;
  uint64_t       scratch, t, a, cat, f4k, made;
  unsigned long  reads;
  uint64_t       walks;
  double         start;
  const int      rounds = 200;

  if (argc < 2 || (f = fopen(argv[1], "r+b")) == NULL) {
    fprintf(stderr, "perf <image>\n");
    return 2;
  }
  step(adfs_mount(f, &disc), "mount");
  if (failures != 0 || disc.dir_format != ADFS_G_DIR) {
    printf("perf: FAILED: not a G disc\n");
    return 1;
  }

  /* $.Scratch with 60 others beside T, T.A with F4K and Cat of 200. */
  for (unsigned i = 0; i < sizeof data; i++)
    data[i] = (uint8_t)(i * 7u + 3u);
  scratch = make(ROOT_INO, "Scratch", true, NULL);
  for (int i = 0; i < 60; i++) {
    char name[16];

    snprintf(name, sizeof name, "Other%02d", i);
    (void)make(scratch, name, false, "x");
  }
  t = make(scratch, "T", true, NULL);
  a = make(t, "A", true, NULL);
  f4k = make(a, "F4K", false, NULL);
  step(l_write(&disc, f4k, NULL, 0, data, 4096), "F4K's 4096 bytes");
  cat = make(a, "Cat", true, NULL);
  for (int i = 0; i < 200; i++) {
    char name[16];

    snprintf(name, sizeof name, "File%03d", i);
    (void)make(cat, name, false, NULL);
  }
  if (failures != 0) {
    printf("perf: FAILED: the tree could not be made\n");
    return 1;
  }

  /* Open, read and close: once to warm what is kept, then timed. */
  want(open_read(back) && memcmp(back, data, 4096) == 0, "F4K reads back");
  reads = host_block_reads;
  walks = adfs_cache_stats.zone_walks;
  start = now_ns();
  for (int i = 0; i < rounds; i++)
    if (!open_read(back))
      failures++;
  printf("perf: open, read 4096, close: %.2f us each on this machine\n",
         (now_ns() - start) / rounds / 1000.0);
  limit("block reads an open, read and close", (double)(host_block_reads - reads) / rounds,
        1.0);
  limit("zones of the map walked an open, read and close",
        (double)(adfs_cache_stats.zone_walks - walks) / rounds, 0.0);

  /* A catalogue of 200: once to warm, then counted. */
  want(catalogue(cat) == 200, "Cat lists 200");
  reads = host_block_reads;
  walks = adfs_cache_stats.zone_walks;
  start = now_ns();
  for (int i = 0; i < 20; i++)
    if (catalogue(cat) != 200)
      failures++;
  printf("perf: catalogue of 200: %.1f us each on this machine\n",
         (now_ns() - start) / 20 / 1000.0);
  limit("block reads a catalogue of 200", (double)(host_block_reads - reads) / 20, 0.0);
  limit("zones walked a catalogue of 200", (double)(adfs_cache_stats.zone_walks - walks) / 20,
        0.0);

  /* A small file made and written, as a shell's "echo x > f" or one file
   * of an unpacked tree: timed and its block calls counted, for the board's
   * 11 ms a file (24/11/2026). */
  {
    uint64_t      many = make(scratch, "Many", true, NULL);
    unsigned long writes = host_block_writes;
    unsigned long reads0 = host_block_reads;

    start = now_ns();
    for (int i = 0; i < 100; i++) {
      char name[16];

      snprintf(name, sizeof name, "Made%03d", i);
      (void)make(many, name, false, "xxxxxxxxxxxxxxxx\n");
    }
    printf("perf: make and write a small file: %.1f us each on this machine, %.1f block "
           "writes and %.1f block reads each\n", (now_ns() - start) / 100 / 1000.0,
           (double)(host_block_writes - writes) / 100, (double)(host_block_reads - reads0) / 100);
  }

  /* A directory of 300 changed a piece at a time (gdir write_changed: only
   * the 512-byte pieces that differ from the copy kept are written): 600
   * changes at random (made, removed, renamed, restamped, written), each
   * counted in sectors; then everything kept is forgotten and the
   * directory read back from the disc (its CRC proved) must hold exactly
   * what the changes left.  checkg reads the disc after, as for the rest. */
  {
    enum { NAMES = 300 };
    static bool     there[NAMES];
    static uint64_t inos[NAMES];
    uint64_t        big = make(scratch, "Pieces", true, NULL);
    unsigned long   sectors = host_sectors_written;
    unsigned        seed = 12345, changes = 0, ok = 0;
    char            name[24], other[24];

    for (int i = 0; i < NAMES; i += 2) {
      snprintf(name, sizeof name, "Piece%03d", i);
      inos[i] = make(big, name, false, "p");
      there[i] = true;
    }
    sectors = host_sectors_written;
    for (int step_n = 0; step_n < 600; step_n++) {
      int i, what;
      seed = seed * 1103515245u + 12345u;
      i = (int)((seed >> 8) % NAMES);
      what = (int)((seed >> 20) % 4);
      snprintf(name, sizeof name, "Piece%03d", i);
      if (!there[i]) {
        inos[i] = make(big, name, false, what == 0 ? NULL : "made again");
        there[i] = true;
      } else if (what == 0) {
        step(l_remove(&disc, big, name, inos[i]), "remove a piece");
        there[i] = false;
      } else if (what == 1) {
        vfs_attr_t attr;
        step(l_get_attr(&disc, inos[i], &attr), "a piece's attributes");
        attr.exec += 1u;
        attr.have = 0;
        step(l_set_attr(&disc, inos[i], &attr), "restamp a piece");
      } else if (what == 2) {
        step(l_write(&disc, inos[i], NULL, 0, data, 700), "write a piece");
      } else {
        int j = (i + 150) % NAMES;
        if (!there[j]) {
          snprintf(other, sizeof other, "Piece%03d", j);
          step(l_rename(&disc, inos[i], big, name, big, other), "rename a piece");
          there[i] = false;
          there[j] = true;
          inos[j] = find(big, other);
        }
      }
      changes++;
    }
    printf("perf: a directory of about %d changed %u times: %.1f sectors written a change\n",
           NAMES / 2, changes, (double)(host_sectors_written - sectors) / changes);
    adfs_dircache_empty(&disc);
    for (int i = 0; i < NAMES; i++) {
      snprintf(name, sizeof name, "Piece%03d", i);
      if ((find(big, name) != 0) == there[i])
        ok++;
    }
    want(ok == NAMES, "read back from the disc, the directory holds what 600 changes left");
  }

  /* What is kept follows every change: a file made, found, removed, not
   * found; F4K grown to 8192 (the map changes) and read back whole. */
  made = make(a, "New", false, "new one");
  want(made != 0 && find(a, "New") == made, "a file made is found at once");
  step(l_remove(&disc, a, "New", made), "remove New");
  want(find(a, "New") == 0, "a file removed is gone at once");
  step(l_write(&disc, f4k, NULL, 0, data, sizeof data), "F4K grown to 8192");
  {
    uint64_t done = 0;

    memset(back, 0, sizeof back);
    want(adfs_read(&disc, find(a, "F4K"), NULL, 0, back, sizeof back, &done) == NULL &&
         done == sizeof back && memcmp(back, data, sizeof back) == 0,
         "F4K reads back all 8192 after the map changed");
  }
  step(l_rename(&disc, f4k, a, "F4K", t, "Moved"), "F4K moved to T.Moved");
  want(find(a, "F4K") == 0 && find(t, "Moved") != 0, "the move is seen in both directories");

  /* Files grown a piece at a time in turn, so that each is in many
   * fragments (more than are kept for one object, h.adfs ADFS_RUN_FRAGS),
   * read back whole and from the middle. */
  {
    enum { FILES = 6, PIECES = 48, PIECE = 4096 };
    static uint8_t want_data[FILES][PIECES * PIECE], got[PIECES * PIECE];
    uint64_t       ino[FILES];
    bool           same = true;

    for (int i = 0; i < FILES; i++) {
      char name[16];

      snprintf(name, sizeof name, "Grown%d", i);
      ino[i] = make(t, name, false, NULL);
      for (unsigned j = 0; j < sizeof want_data[i]; j++)
        want_data[i][j] = (uint8_t)(j / 3u + (unsigned)i * 41u + j / 4096u);
    }
    for (int p = 0; p < PIECES; p++)
      for (int i = 0; i < FILES; i++)
        if (l_write(&disc, ino[i], NULL, (uint64_t)p * PIECE, want_data[i] + p * PIECE,
                    PIECE) != NULL)
          failures++;
    for (int i = 0; i < FILES; i++) {
      uint64_t done = 0;

      memset(got, 0, sizeof got);
      if (adfs_read(&disc, ino[i], NULL, 0, got, sizeof got, &done) != NULL ||
          done != sizeof got || memcmp(got, want_data[i], sizeof got) != 0)
        same = false;
      for (int p = PIECES - 1; p >= 0; p -= 5) {
        done = 0;
        if (adfs_read(&disc, ino[i], NULL, (uint64_t)p * PIECE + 100, got, 1000, &done) !=
                NULL || done != 1000 || memcmp(got, want_data[i] + p * PIECE + 100, 1000) != 0)
          same = false;
      }
    }
    want(same, "files in many fragments read back whole and in pieces");
  }

  lengths_written(&disc);          /* as the module's worker, a second later */
  fclose(f);
  printf("perf: %u failed\n", failures);
  return failures == 0 ? 0 : 1;
}
