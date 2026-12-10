/* ADFS's own C (Sources.FileSys.ADFS) on the host: what writing a file in
 * 64 KB pieces and reading it back cost, in time on this machine, block
 * calls and walks of the map (Tools.adfs testgwrite runs this).
 *
 *   wperf <image> <megabytes> [crash]
 *
 * Makes $.WPerf, writes <megabytes> of it 64 KB at a time as a program's
 * write() loop does (the kernel's VFS write, one call a write), closes
 * it as the kernel closes a file (the driver's flush), then reads it
 * back 64 KB at a time and 512 bytes at a time at random, and checks
 * every byte.  Then writes 300 small files into one directory, as a tar
 * unpack does.  "crash" stops after the writes without closing anything,
 * as a power cut would, for the crash-point test (testgwrite).
 *
 * Exit status 0 if everything read back as it was written.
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

static uint8_t pattern(uint64_t at)
{
  return (uint8_t)((at * 131u) ^ (at >> 9) ^ (at >> 17));
}

/* As the kernel ends a written file: FileSwitch's close syncs first
 * (VFS_Sync), POSIX's does not; then the driver's flush at the close. */
static void closed(uint64_t ino, bool sync)
{
  if (sync && l_flush(&disc, ino, VFS_FLUSH_SYNC) != NULL)
    failures++;
  if (l_flush(&disc, ino, VFS_FLUSH_CLOSE) != NULL)
    failures++;
}

int main(int argc, char *argv[])
{
  static uint8_t piece[65536], back[65536];
  FILE          *f;
  uint64_t       ino, mb, total, at;
  unsigned long  writes, sectors, reads;
  uint64_t       walks;
  double         start, took;
  bool           crash = argc > 3 && strcmp(argv[3], "crash") == 0;

  if (argc < 3 || (f = fopen(argv[1], "r+b")) == NULL) {
    fprintf(stderr, "wperf <image> <megabytes> [crash]\n");
    return 2;
  }
  mb = strtoull(argv[2], NULL, 10);
  total = mb * 1024u * 1024u;
  step(adfs_mount(f, &disc), "mount");
  if (failures != 0 || disc.dir_format != ADFS_G_DIR) {
    printf("wperf: FAILED: not a G disc\n");
    return 1;
  }
  printf("wperf: the disc has %u zones\n", disc.zones);

  ino = make(ROOT_INO, "WPerf", false, NULL);
  writes = host_block_writes;
  sectors = host_sectors_written;
  walks = adfs_cache_stats.zone_walks;
  start = now_ns();
  for (at = 0; at < total; at += sizeof piece) {
    for (unsigned i = 0; i < sizeof piece; i++)
      piece[i] = pattern(at + i);
    if (l_write(&disc, ino, NULL, at, piece, sizeof piece) != NULL) {
      printf("wperf: FAILED: the write at %llu\n", (unsigned long long)at);
      return 1;
    }
  }
  if (crash) {
    fflush(f);
    printf("wperf: stopped without closing, as a power cut\n");
    return 0;
  }
  {
    uint64_t before = 0, after = 0;

    (void)adfs_free_space(&disc, &before);
    closed(ino, true);
    (void)adfs_free_space(&disc, &after);
    printf("wperf: free space %llu before the close and %llu after (%llu given back)\n",
           (unsigned long long)before, (unsigned long long)after,
           (unsigned long long)(after - before));
  }
  took = now_ns() - start;
  printf("wperf: write %llu MB in 64 KB pieces: %.1f MB/s on this machine, %.1f us a write, "
         "%.2f block writes and %.1f zones walked a write, %.1f%% of the sectors written "
         "were not the file's\n",
         (unsigned long long)mb, (double)total / (took / 1e9) / 1e6,
         took / (double)(total / sizeof piece) / 1000.0,
         (double)(host_block_writes - writes) / (double)(total / sizeof piece),
         (double)(adfs_cache_stats.zone_walks - walks) / (double)(total / sizeof piece),
         100.0 * (double)((host_sectors_written - sectors) - total / 512u) /
             (double)(host_sectors_written - sectors));

  {
    vfs_attr_t   attr;
    adfs_entry_t entry;
    uint32_t     id, fragments = 0;

    step(l_get_attr(&disc, ino, &attr), "its attributes");
    want(attr.size == total, "its length is what was written");
    /* How many fragments it is in: one a zone it crosses, near enough,
     * when growing joins onto the last fragment (c.newmap, join). */
    step(adfs_entry_at(&disc, ino, &entry), "its entry");
    id = ADFS_ADDR_ID(entry.address);
    for (uint32_t z = 0; z < disc.zones; z++) {
      adfs_frags_t w;
      adfs_frag_t  fr;

      adfs_frags_start(&disc, disc.map_ram + (size_t)z * disc.sector_size, z, &w);
      while (adfs_frags_next(&w, &fr))
        if (!fr.free && fr.id == id)
          fragments++;
    }
    printf("wperf: the file is in %u fragments\n", fragments);
  }

  /* Read back, 64 KB at a time. */
  reads = host_block_reads;
  walks = adfs_cache_stats.zone_walks;
  start = now_ns();
  for (at = 0; at < total; at += sizeof back) {
    uint64_t done = 0;

    if (adfs_read(&disc, ino, NULL, at, back, sizeof back, &done) != NULL ||
        done != sizeof back) {
      printf("wperf: FAILED: the read at %llu\n", (unsigned long long)at);
      return 1;
    }
    for (unsigned i = 0; i < sizeof back; i++)
      if (back[i] != pattern(at + i)) {
        printf("wperf: FAILED: byte %llu reads back wrong\n", (unsigned long long)(at + i));
        return 1;
      }
  }
  took = now_ns() - start;
  printf("wperf: read in 64 KB pieces: %.1f MB/s on this machine, %.1f zones walked a read\n",
         (double)total / (took / 1e9) / 1e6,
         (double)(adfs_cache_stats.zone_walks - walks) / (double)(total / sizeof back));

  /* 512 bytes at random. */
  {
    unsigned seed = 4321;
    const int n = 20000;

    walks = adfs_cache_stats.zone_walks;
    start = now_ns();
    for (int i = 0; i < n; i++) {
      uint64_t done = 0;

      seed = seed * 1103515245u + 12345u;
      at = ((uint64_t)seed % (total / 512u)) * 512u;
      if (adfs_read(&disc, ino, NULL, at, back, 512, &done) != NULL || done != 512 ||
          back[0] != pattern(at) || back[511] != pattern(at + 511)) {
        printf("wperf: FAILED: the 512-byte read at %llu\n", (unsigned long long)at);
        return 1;
      }
    }
    took = now_ns() - start;
    printf("wperf: read of 512 bytes at random: %.2f us each on this machine, %.2f zones "
           "walked each\n", took / n / 1000.0,
           (double)(adfs_cache_stats.zone_walks - walks) / n);
  }

  /* 300 small files in one directory, as a tar unpack writes them: made,
   * written in two pieces and closed. */
  {
    uint64_t      dir = make(ROOT_INO, "Small", true, NULL);
    unsigned long w0 = host_block_writes, s0 = host_sectors_written;
    char          name[16];
    static char   text[6000];

    memset(text, 't', sizeof text);
    start = now_ns();
    for (int i = 0; i < 300; i++) {
      vfs_attr_t attr;
      uint64_t   file = 0;

      snprintf(name, sizeof name, "S%03d", i);
      memset(&attr, 0, sizeof attr);
      attr.kind = VFS_FILE;
      attr.access = VFS_ACCESS_READ | VFS_ACCESS_WRITE;
      attr.load = 0xFFFFFF00u;
      if (l_create(&disc, dir, name, &attr, &file) != NULL ||
          l_write(&disc, file, NULL, 0, text, 4000) != NULL ||
          l_write(&disc, file, NULL, 4000, text, 1000 + (unsigned)i) != NULL) {
        printf("wperf: FAILED: small file %d\n", i);
        return 1;
      }
      closed(file, false);
    }
    took = now_ns() - start;
    printf("wperf: 300 small files: %.1f us each on this machine, %.1f block writes and %.1f "
           "sectors each\n", took / 300 / 1000.0,
           (double)(host_block_writes - w0) / 300, (double)(host_sectors_written - s0) / 300);
    for (int i = 0; i < 300; i++) {
      vfs_attr_t attr;
      uint64_t   file;

      snprintf(name, sizeof name, "S%03d", i);
      file = find(dir, name);
      if (file == 0 || l_get_attr(&disc, file, &attr) != NULL ||
          attr.size != 5000u + (unsigned)i) {
        printf("wperf: FAILED: small file %d is not 5000 + %d long\n", i, i);
        failures++;
      }
    }
  }
  (void)reads;

  /* Space taken ahead in a disc whose free space is in hundreds of small
   * pieces, given back at the close (c.newmap, trim_walk, which walks a
   * zone again after 128 fragments: 26/11/2026, a second walk gave back
   * the file's own data); then every byte read back. */
  {
    uint64_t dir = make(ROOT_INO, "Holes", true, NULL), file = make(ROOT_INO, "Holey", false, NULL);
    char     name[16];
    bool     same = true;
    static uint8_t one[2048];

    /* Its first 64 KB before the holes, so that it grows into them. */
    for (unsigned i = 0; i < sizeof piece; i++)
      piece[i] = pattern(i);
    if (l_write(&disc, file, NULL, 0, piece, sizeof piece) != NULL)
      failures++;

    for (int i = 0; i < 1200; i++) {
      vfs_attr_t attr;
      uint64_t   f2 = 0;

      snprintf(name, sizeof name, "H%04d", i);
      memset(&attr, 0, sizeof attr);
      attr.kind = VFS_FILE;
      attr.access = VFS_ACCESS_READ | VFS_ACCESS_WRITE;
      attr.load = 0xFFFFFF00u;
      if (l_create(&disc, dir, name, &attr, &f2) != NULL ||
          l_write(&disc, f2, NULL, 0, one, sizeof one) != NULL)
        failures++;
    }
    for (int i = 0; i < 1200; i += 2) {
      snprintf(name, sizeof name, "H%04d", i);
      (void)l_remove(&disc, dir, name, find(dir, name));
    }
    lengths_written(&disc);              /* the removals' space given back */
    for (at = sizeof piece; at < 2u * 1024u * 1024u + 100000u; at += sizeof piece) {
      for (unsigned i = 0; i < sizeof piece; i++)
        piece[i] = pattern(at + i);
      if (l_write(&disc, file, NULL, at, piece, sizeof piece) != NULL)
        failures++;
    }
    closed(file, true);
    for (at = 0; at < 2u * 1024u * 1024u + 100000u && same; at += sizeof back) {
      uint64_t done = 0;

      if (adfs_read(&disc, file, NULL, at, back, sizeof back, &done) != NULL ||
          done != sizeof back)
        same = false;
      for (unsigned i = 0; i < sizeof back && same; i++)
        if (back[i] != pattern(at + i))
          same = false;
    }
    want(same, "a file grown ahead into a disc of small holes reads back whole after its "
               "close");
  }

  /* What the worker writes a second later, then everything read again
   * from the disc as a fresh mount finds it: every length on the disc. */
  lengths_written(&disc);
  adfs_unmount(&disc);
  step(adfs_mount(f, &disc), "mount again");
  {
    vfs_attr_t attr;
    uint64_t   dir = find(ROOT_INO, "Small"), file;
    char       name[16];
    bool       all = true;

    all = l_get_attr(&disc, find(ROOT_INO, "WPerf"), &attr) == NULL && attr.size == total;
    for (int i = 0; i < 300; i++) {
      snprintf(name, sizeof name, "S%03d", i);
      file = find(dir, name);
      if (file == 0 || l_get_attr(&disc, file, &attr) != NULL || attr.size != 5000u + (unsigned)i)
        all = false;
    }
    want(all, "every length is on the disc after the worker's write");
  }
  fclose(f);
  printf("wperf: %s\n", failures == 0 ? "ok" : "FAILED");
  return failures == 0 ? 0 : 1;
}
