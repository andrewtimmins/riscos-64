/* ADFS's own C (Sources.FileSys.ADFS) on the host: what removing files
 * costs, in time on this machine and in zones of the map walked, and that
 * every byte removed goes back to the map (Tools.adfs testgdelete runs
 * this).
 *
 *   dperf <image> <files>
 *
 * Makes <files> files of mixed sizes in eight directories: most of a few
 * KB, some of hundreds of KB written 64 KB at a time, every seventh one
 * cut short after it was written (a file cut short keeps its space,
 * c.newmap adfs_new_resize, so its length does not say where it ends) and
 * every eleventh closed without its space taken ahead given back (as the
 * kernel's close of a file it never synced leaves it); then removes them
 * all, as a Filer delete does, a directory at a time with the worker's
 * write of what waits after each.  Then the free space must be what it was
 * before the files were made, to the byte, and checkg reads the disc
 * (the script).
 *
 * Exit status 0 if it all held.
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

#define DIRS 8

static void closed_now(uint64_t file)
{
  if (l_flush(&disc, file, VFS_FLUSH_SYNC) != NULL || l_flush(&disc, file, VFS_FLUSH_CLOSE) != NULL)
    failures++;
}

/* The old module (before tspeed2) counted no objects given back:
 * testgdelete builds this against it with -DDPERF_OLD, to compare. */
#ifdef DPERF_OLD
#define FREED() 0ull
#define FREED_ZONES() 0ull
#else
#define FREED() adfs_cache_stats.freed
#define FREED_ZONES() adfs_cache_stats.freed_zones
#endif

/* The map in memory, both copies being written from it, as one number:
 * the old module and this one must leave the same map. */
static uint64_t map_hash(void)
{
  uint64_t h = 1469598103934665603ull;
  static int  n;
  const char *dump = getenv("DPERF_MAPDUMP");

  if (dump != NULL) {                     /* each map to <dump>.1, .2, to compare */
    char  path[512];
    FILE *o;

    snprintf(path, sizeof path, "%s.%d", dump, ++n);
    if ((o = fopen(path, "wb")) != NULL) {
      fwrite(disc.map_ram, 1, (size_t)disc.zones * disc.sector_size, o);
      fclose(o);
    }
  }

  /* Not zone 0's check byte, nor the disc record's id (record +20, two
   * bytes), which a mount makes afresh. */
  for (size_t i = 0; i < (size_t)disc.zones * disc.sector_size; i++)
    if (i != 0 && i != 4 + 20 && i != 4 + 21)
      h = (h ^ disc.map_ram[i]) * 1099511628211ull;
  return h;
}

int main(int argc, char *argv[])
{
  static uint8_t piece[65536];
  FILE          *f;
  unsigned       files, seed = 12345;
  uint64_t       dirs[DIRS];
  uint64_t       free0 = 0, free1 = 0, free2 = 0;
  uint64_t       walks0, freed0;
  double         start, took;
  char           name[24];

  if (argc < 3 || (f = fopen(argv[1], "r+b")) == NULL) {
    fprintf(stderr, "dperf <image> <files>\n");
    return 2;
  }
  files = (unsigned)strtoul(argv[2], NULL, 10);
  step(adfs_mount(f, &disc), "mount");
  if (failures != 0 || disc.dir_format != ADFS_G_DIR) {
    printf("dperf: FAILED: not a G disc\n");
    return 1;
  }
  printf("dperf: the disc has %u zones\n", disc.zones);
  for (unsigned i = 0; i < sizeof piece; i++)
    piece[i] = (uint8_t)(i * 7u);
  lengths_written(&disc);
  (void)adfs_free_space(&disc, &free0);
  for (unsigned k = 0; k < DIRS; k++) {
    snprintf(name, sizeof name, "D%u", k);
    dirs[k] = make(ROOT_INO, name, true, NULL);
  }

  start = now_ns();
  for (unsigned i = 0; i < files; i++) {
    vfs_attr_t attr;
    uint64_t   file = 0, size, at;

    seed = seed * 1103515245u + 12345u;
    switch ((seed >> 16) % 10u) {
    case 0:  size = 0; break;
    case 1:
    case 2:  size = 200u + (seed >> 8) % 900u; break;
    case 8:  size = 64u * 1024u + (seed >> 4) % (400u * 1024u); break;
    case 9:  if ((seed >> 20) % 8u == 0) { size = 1024u * 1024u + (seed >> 4) % (3u << 20); break; }
             /* fall through */
    default: size = 1024u + (seed >> 8) % 16384u; break;
    }
    snprintf(name, sizeof name, "F%05u", i);
    memset(&attr, 0, sizeof attr);
    attr.kind = VFS_FILE;
    attr.access = VFS_ACCESS_READ | VFS_ACCESS_WRITE;
    attr.load = 0xFFFFFF00u;
    if (l_create(&disc, dirs[i % DIRS], name, &attr, &file) != NULL) {
      printf("dperf: FAILED: making %s\n", name);
      return 1;
    }
    for (at = 0; at < size; at += sizeof piece) {
      uint64_t n = size - at < sizeof piece ? size - at : sizeof piece;

      if (l_write(&disc, file, NULL, at, piece, n) != NULL) {
        printf("dperf: FAILED: writing %s\n", name);
        return 1;
      }
    }
    if (i % 7u == 3u && size > 4096u && l_truncate(&disc, file, size / 3u) != NULL)
      failures++;
    if (i % 11u != 5u) {
      if (l_flush(&disc, file, VFS_FLUSH_SYNC) != NULL ||
          l_flush(&disc, file, VFS_FLUSH_CLOSE) != NULL)
        failures++;
    }
    if (i % 500u == 499u)
      lengths_written(&disc);
  }
  lengths_written(&disc);
  took = now_ns() - start;
  (void)adfs_free_space(&disc, &free1);
  printf("dperf: %u files made in %.0f ms, %llu KB of the disc taken\n", files, took / 1e6,
         (unsigned long long)((free0 - free1) / 1024u));
  printf("dperf: map with the files %016llx\n", (unsigned long long)map_hash());

  walks0 = FREED_ZONES();
  freed0 = FREED();
  start = now_ns();
  for (unsigned k = 0; k < DIRS; k++) {
    for (unsigned i = k; i < files; i += DIRS) {
      snprintf(name, sizeof name, "F%05u", i);
      if (l_remove(&disc, dirs[k], name, find(dirs[k], name)) != NULL) {
        printf("dperf: FAILED: removing %s\n", name);
        failures++;
      }
    }
    lengths_written(&disc);              /* the removals' space given back */
  }
  took = now_ns() - start;
  /* The directories, grown to hold the files, last. */
  for (unsigned k = 0; k < DIRS; k++) {
    snprintf(name, sizeof name, "D%u", k);
    if (l_remove(&disc, ROOT_INO, name, dirs[k]) != NULL)
      failures++;
  }
  lengths_written(&disc);
  (void)adfs_free_space(&disc, &free2);
  printf("dperf: %u files removed in %.0f ms on this machine, %.1f us a file; %llu objects "
         "given back, %.1f zones of %u walked for each\n", files, took / 1e6,
         took / files / 1000.0, (unsigned long long)(FREED() - freed0),
         (double)(FREED_ZONES() - walks0) /
             (double)(FREED() - freed0 ? FREED() - freed0 : 1),
         disc.zones);
  printf("dperf: free space %llu before the files, %llu with them, %llu after removing them and their directories\n",
         (unsigned long long)free0, (unsigned long long)free1, (unsigned long long)free2);
  want(free2 == free0, "every byte the files took is free again");
  printf("dperf: map after removing them %016llx\n", (unsigned long long)map_hash());

  /* Objects in many pieces over many zones: small files with every
   * other one removed, then large files written into the holes (each in
   * hundreds of fragments, from its home zone up and round), then all
   * removed; the map must be as before again. */
  {
    uint64_t dir, before = 0, after = 0;
    unsigned holes = files < 4000u ? files : 4000u, big = 12;
    static uint8_t one[6000];

    lengths_written(&disc);
    (void)adfs_free_space(&disc, &before);
    dir = make(ROOT_INO, "Holes", true, NULL);
    for (unsigned i = 0; i < holes; i++) {
      vfs_attr_t attr;
      uint64_t   file = 0;

      snprintf(name, sizeof name, "H%05u", i);
      memset(&attr, 0, sizeof attr);
      attr.kind = VFS_FILE;
      attr.access = VFS_ACCESS_READ | VFS_ACCESS_WRITE;
      attr.load = 0xFFFFFF00u;
      if (l_create(&disc, dir, name, &attr, &file) != NULL ||
          l_write(&disc, file, NULL, 0, one, 1000u + (i * 37u) % sizeof one) != NULL)
        failures++;
      else
        closed_now(file);
    }
    for (unsigned i = 0; i < holes; i += 2) {
      snprintf(name, sizeof name, "H%05u", i);
      (void)l_remove(&disc, dir, name, find(dir, name));
    }
    lengths_written(&disc);
    for (unsigned b = 0; b < big; b++) {
      uint64_t file = 0;
      vfs_attr_t attr;

      snprintf(name, sizeof name, "B%02u", b);
      memset(&attr, 0, sizeof attr);
      attr.kind = VFS_FILE;
      attr.access = VFS_ACCESS_READ | VFS_ACCESS_WRITE;
      attr.load = 0xFFFFFF00u;
      if (l_create(&disc, dir, name, &attr, &file) != NULL)
        failures++;
      for (uint64_t at = 0; at < 2u * 1024u * 1024u; at += sizeof piece)
        if (l_write(&disc, file, NULL, at, piece, sizeof piece) != NULL)
          failures++;
      if (b % 3u == 1u && l_truncate(&disc, file, 1000) != NULL)
        failures++;
      closed_now(file);
    }
    lengths_written(&disc);
    printf("dperf: map with large files in the holes %016llx\n", (unsigned long long)map_hash());
    for (unsigned i = 1; i < holes; i += 2) {
      snprintf(name, sizeof name, "H%05u", i);
      if (l_remove(&disc, dir, name, find(dir, name)) != NULL)
        failures++;
    }
    for (unsigned b = 0; b < big; b++) {
      snprintf(name, sizeof name, "B%02u", b);
      if (l_remove(&disc, dir, name, find(dir, name)) != NULL)
        failures++;
    }
    if (l_remove(&disc, ROOT_INO, "Holes", dir) != NULL)
      failures++;
    lengths_written(&disc);
    (void)adfs_free_space(&disc, &after);
    printf("dperf: free space %llu before the holes, %llu after removing everything\n",
           (unsigned long long)before, (unsigned long long)after);
    want(after == before, "every byte of the fragmented files is free again");
    printf("dperf: map after removing everything %016llx\n", (unsigned long long)map_hash());
  }

  adfs_unmount(&disc);
  step(adfs_mount(f, &disc), "mount again");
  {
    uint64_t again = 0;

    (void)adfs_free_space(&disc, &again);
    want(again == free0, "and is free as a fresh mount reads the map");
  }
  adfs_unmount(&disc);
  fclose(f);
  printf("dperf: %s\n", failures == 0 ? "ok" : "FAILED");
  return failures == 0 ? 0 : 1;
}
