/* ADFS's own C (Sources.FileSys.ADFS) on the host: what giving objects
 * back costs on a disc aged the way a browser's cache ages one (Tools.adfs
 * testgchurn runs this).
 *
 *   cperf <image> <rounds> [<keep>]
 *
 * A round makes 200 files in four directories, four at a time written in
 * turn 16 KB a piece (so their space is taken ahead and given back at the
 * close, and their fragments fall between each other's), most of a few
 * KB, some of hundreds of KB, a few of MBs; then removes the oldest until
 * <keep> are left (default 2000).  Each round says the objects given
 * back, the zones of the map walked for them and the zones that held
 * some.  On the Pinebook (!Web, the BBC, 23/12/2026) 61 objects given back
 * walked 7,125 zones; the disc dperf (testgdelete) makes, fresh, walks
 * fewer than two.  At the end every byte must be free again and checkg
 * reads the disc (the script).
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

#define DIRS     4
#define PER      200u
#define TOGETHER 4u
#define PIECE    16384u

typedef struct {
  unsigned dir, number;
} cfile_t;

static unsigned seed = 4242;

static unsigned rnd(void)
{
  seed = seed * 1103515245u + 12345u;
  return seed >> 8;
}

static uint64_t size_of(void)
{
  unsigned r = rnd() % 100u;

  if (r < 10u)
    return 0;
  if (r < 70u)
    return 300u + rnd() % 30000u;
  if (r < 95u)
    return 32768u + rnd() % (400u * 1024u);
  return 1024u * 1024u + rnd() % (4u << 20);
}

int main(int argc, char *argv[])
{
  static uint8_t piece[PIECE];
  static cfile_t ring[65536];
  FILE          *f;
  unsigned       rounds, keep = 2000, head = 0, tail = 0, made = 0;
  uint64_t       dirs[DIRS], free0 = 0, free1 = 0;
  uint64_t       all_freed = 0, all_zones = 0, all_held = 0;
  double         took_free = 0;
  char           name[24];

  if (argc < 3 || (f = fopen(argv[1], "r+b")) == NULL) {
    fprintf(stderr, "cperf <image> <rounds> [<keep>]\n");
    return 2;
  }
  rounds = (unsigned)strtoul(argv[2], NULL, 10);
  if (argc > 3)
    keep = (unsigned)strtoul(argv[3], NULL, 10);
  if (keep + PER > sizeof ring / sizeof ring[0])
    keep = sizeof ring / sizeof ring[0] - PER;
  step(adfs_mount(f, &disc), "mount");
  if (failures != 0 || disc.dir_format != ADFS_G_DIR) {
    printf("cperf: FAILED: not a G disc\n");
    return 1;
  }
  for (unsigned i = 0; i < sizeof piece; i++)
    piece[i] = (uint8_t)(i * 13u);
  lengths_written(&disc);
  (void)adfs_free_space(&disc, &free0);
  for (unsigned k = 0; k < DIRS; k++) {
    snprintf(name, sizeof name, "C%u", k);
    dirs[k] = make(ROOT_INO, name, true, NULL);
  }

  for (unsigned round = 0; round < rounds; round++) {
    uint64_t freed0 = adfs_cache_stats.freed, zones0 = adfs_cache_stats.freed_zones;
    uint64_t held0 = adfs_cache_stats.freed_held;
    double   start;
    unsigned removed = 0;

    for (unsigned g = 0; g < PER; g += TOGETHER) {
      uint64_t file[TOGETHER], size[TOGETHER], at = 0, most = 0;

      for (unsigned j = 0; j < TOGETHER; j++) {
        vfs_attr_t attr;
        unsigned   k = rnd() % DIRS;

        size[j] = size_of();
        if (size[j] > most)
          most = size[j];
        snprintf(name, sizeof name, "F%06u", made);
        memset(&attr, 0, sizeof attr);
        attr.kind = VFS_FILE;
        attr.access = VFS_ACCESS_READ | VFS_ACCESS_WRITE;
        attr.load = 0xFFFFFF00u;
        file[j] = 0;
        if (l_create(&disc, dirs[k], name, &attr, &file[j]) != NULL) {
          printf("cperf: FAILED: making %s\n", name);
          return 1;
        }
        ring[head % (sizeof ring / sizeof ring[0])] = (cfile_t){ k, made };
        head++;
        made++;
      }
      for (at = 0; at < most; at += PIECE)
        for (unsigned j = 0; j < TOGETHER; j++)
          if (at < size[j]) {
            uint64_t n = size[j] - at < PIECE ? size[j] - at : PIECE;

            if (l_write(&disc, file[j], NULL, at, piece, n) != NULL) {
              printf("cperf: FAILED: writing\n");
              return 1;
            }
          }
      for (unsigned j = 0; j < TOGETHER; j++)
        if (l_flush(&disc, file[j], VFS_FLUSH_SYNC) != NULL ||
            l_flush(&disc, file[j], VFS_FLUSH_CLOSE) != NULL)
          failures++;
    }
    lengths_written(&disc);
    start = now_ns();
    while (head - tail > keep) {
      cfile_t *c = &ring[tail % (sizeof ring / sizeof ring[0])];

      snprintf(name, sizeof name, "F%06u", c->number);
      if (l_remove(&disc, dirs[c->dir], name, find(dirs[c->dir], name)) != NULL) {
        printf("cperf: FAILED: removing %s\n", name);
        failures++;
      }
      tail++;
      removed++;
    }
    lengths_written(&disc);
    took_free += now_ns() - start;
    {
      uint64_t fr = adfs_cache_stats.freed - freed0, zo = adfs_cache_stats.freed_zones - zones0;
      uint64_t he = adfs_cache_stats.freed_held - held0;

      if (round % 5u == 4u || round + 1u == rounds)
        printf("cperf: round %u: %u removed, %llu objects given back, %.1f zones walked each, "
               "%.2f held some\n", round + 1u, removed, (unsigned long long)fr,
               fr ? (double)zo / (double)fr : 0.0, fr ? (double)he / (double)fr : 0.0);
      if (round >= rounds / 2u) {
        all_freed += fr;
        all_zones += zo;
        all_held += he;
      }
    }
  }
  printf("cperf: the second half: %llu objects given back, %.1f zones of %u walked each, "
         "%.2f held some; removing took %.0f ms in all on this machine\n",
         (unsigned long long)all_freed, all_freed ? (double)all_zones / (double)all_freed : 0.0,
         disc.zones, all_freed ? (double)all_held / (double)all_freed : 0.0, took_free / 1e6);

  {
    /* Every file kept read back to its end, 16 KB a read, and checked:
     * reads answered from the kept runs in place, and the walks for the
     * rest past the zones that hold none of a file (an ask at the end
     * walked every zone of the disc). */
    static uint8_t back[PIECE];
    uint64_t       walks0 = adfs_cache_stats.zone_walks, passed0 = adfs_cache_stats.zones_passed;
    uint64_t       finds0 = adfs_cache_stats.run_finds, hits0 = adfs_cache_stats.run_hits;
    uint64_t       bytes = 0;
    unsigned       bad = 0, nfiles = 0;
    double         start = now_ns();

    for (unsigned t = tail; t != head; t++) {
      cfile_t *c = &ring[t % (sizeof ring / sizeof ring[0])];
      uint64_t ino, at = 0, done = 0;

      snprintf(name, sizeof name, "F%06u", c->number);
      ino = find(dirs[c->dir], name);
      nfiles++;
      do {
        if (adfs_read(&disc, ino, NULL, at, back, sizeof back, &done) != NULL) {
          bad++;
          break;
        }
        for (uint64_t i = 0; i < done; i++)
          if (back[i] != piece[(at + i) % PIECE]) {
            bad++;
            break;
          }
        at += done;
      } while (done == sizeof back);
      bytes += at;
    }
    printf("cperf: %u files read back, %llu KB, in %.0f ms on this machine: %llu asks, %llu kept, "
           "%llu zones walked, %llu passed\n", nfiles, (unsigned long long)(bytes / 1024u),
           (now_ns() - start) / 1e6,
           (unsigned long long)(adfs_cache_stats.run_finds - finds0),
           (unsigned long long)(adfs_cache_stats.run_hits - hits0),
           (unsigned long long)(adfs_cache_stats.zone_walks - walks0),
           (unsigned long long)(adfs_cache_stats.zones_passed - passed0));
    want(bad == 0, "every file read back as written");
  }
  {
    /* The aged map, for a look at its zones (CPERF_MAPDUMP: the disc
     * record, then the map). */
    const char *dump = getenv("CPERF_MAPDUMP");
    FILE       *o;

    if (dump != NULL && (o = fopen(dump, "wb")) != NULL) {
      fwrite(disc.map_ram + 4, 1, 60, o);
      fwrite(disc.map_ram, 1, (size_t)disc.zones * disc.sector_size, o);
      fclose(o);
    }
  }
  while (head != tail) {
    cfile_t *c = &ring[tail % (sizeof ring / sizeof ring[0])];

    snprintf(name, sizeof name, "F%06u", c->number);
    if (l_remove(&disc, dirs[c->dir], name, find(dirs[c->dir], name)) != NULL)
      failures++;
    tail++;
  }
  for (unsigned k = 0; k < DIRS; k++) {
    snprintf(name, sizeof name, "C%u", k);
    if (l_remove(&disc, ROOT_INO, name, dirs[k]) != NULL)
      failures++;
  }
  lengths_written(&disc);
  (void)adfs_free_space(&disc, &free1);
  printf("cperf: free space %llu before, %llu after removing everything\n",
         (unsigned long long)free0, (unsigned long long)free1);
  want(free1 == free0, "every byte is free again");
  adfs_unmount(&disc);
  step(adfs_mount(f, &disc), "mount again");
  {
    uint64_t again = 0;

    (void)adfs_free_space(&disc, &again);
    want(again == free0, "and is free as a fresh mount reads the map");
  }
  adfs_unmount(&disc);
  fclose(f);
  printf("cperf: %s\n", failures == 0 ? "ok" : "FAILED");
  return failures == 0 ? 0 : 1;
}
