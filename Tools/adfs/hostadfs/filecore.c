/* ADFS's own C (Sources.FileSys.ADFS), run on the host against discs that
 * RISC OS 5.30's FileCore wrote (Tools.adfs testfilecore runs this, and
 * Tools.adfs fixtures holds the discs and says how they were made).
 *
 * What 5.30 left is read back first: every file against the bytes it was
 * given.  Then the module changes the disc in the ways FileCore's small
 * file packing makes dangerous ("objects that share a fragment" in
 * c.module): a file moved out of a directory whose fragment it shares, a
 * directory moved, a shared file removed beside others, a shared file
 * grown past its share, and the block-layer suite's own step (a file
 * written and moved up a directory before its length is on the disc).
 * After each, everything still on the disc is read back again, and again
 * after a dismount and a mount.  The disc it leaves is then checked by
 * Tools.adfs testfilecore's own reader, and is what RISC OS 5.30 is given
 * back (Tools.adfs fixtures ReadMe).
 *
 *   filecore <image> [list]   exit status 0 if every step and read back
 *                             held; "list" prints each object and its
 *                             disc address first
 */

#define HOST_NO_MAIN
#include "host.c"

/* The bytes each file was made of on the host before RISC OS 5.30 copied
 * it to the disc (Tools.adfs fixtures, mkfiles): byte i of the file of
 * seed s is (i * 7 + s * 13 + (i >> 8)) & &FF. */
typedef struct {
  const char *path;                       /* from $, '.' between names */
  uint32_t    length;
  int         seed;                       /* -1: gone */
} object_t;

static object_t objects[] = {
  { "Tiny", 10, 0 },        { "Small", 300, 1 },      { "Dir1.A", 10, 0 },
  { "Dir1.B", 300, 1 },     { "Dir1.C", 1000, 2 },    { "Dir1.D", 5000, 3 },
  { "Dir1.E", 40000, 4 },   { "Dir1.Sub.F", 1024, 5 }, { "Dir1.Sub.G", 2049, 6 },
  { "Dir2.H", 10, 0 },      { "Dir2.I", 1000, 2 },
};
#define OBJECTS (sizeof objects / sizeof objects[0])

static uint8_t pattern(uint32_t at, int seed)
{
  return (uint8_t)((at * 7u + (uint32_t)seed * 13u + (at >> 8)) & 0xFFu);
}

/* An object by its path, or 0. */
static uint64_t walk(const char *path)
{
  char     name[64];
  uint64_t at = ROOT_INO;

  while (*path != 0 && at != 0) {
    size_t n = strcspn(path, ".");

    memcpy(name, path, n);
    name[n] = 0;
    at = find(at, name);
    path += n + (path[n] == '.');
  }
  return at;
}

static object_t *object(const char *path)
{
  for (unsigned i = 0; i < OBJECTS; i++)
    if (strcmp(objects[i].path, path) == 0)
      return &objects[i];
  return NULL;
}

/* One file read whole and compared with what it should hold.  Written
 * past the 5.30 length (grown), the rest is seed + 100's pattern. */
static bool reads_right(const object_t *o)
{
  static uint8_t buffer[65536];
  vfs_attr_t     attr;
  uint64_t       ino = walk(o->path), done = 0;

  if (o->seed < 0)
    return ino == 0;
  if (ino == 0 || l_get_attr(&disc, ino, &attr) != NULL || attr.size != o->length ||
      adfs_read(&disc, ino, NULL, 0, buffer, sizeof buffer, &done) != NULL ||
      done != o->length)
    return false;
  for (uint32_t i = 0; i < o->length; i++)
    if (buffer[i] != pattern(i, o->seed >= 100 && i >= 10u ? 100 : o->seed % 100))
      return false;
  return true;
}

static bool all_right(const char *after)
{
  bool ok = true;
  char what[200];

  for (unsigned i = 0; i < OBJECTS; i++)
    if (!reads_right(&objects[i])) {
      printf("host: %s is not as it should be\n", objects[i].path);
      ok = false;
    }
  snprintf(what, sizeof what, "every file reads back as 5.30 left it, %s", after);
  want(ok, what);
  return ok;
}

/* The objects and their disc addresses, so that the run shows which of
 * them share a fragment (a sector offset). */
static void list(uint64_t dir, const char *prefix, uint32_t dir_address)
{
  uint64_t index = 0;
  bool     end = false;

  for (;;) {
    adfs_entry_t e;
    char         path[600];

    if (adfs_dir_next(&disc, dir_address, &index, &e, &end) != NULL || end)
      return;
    snprintf(path, sizeof path, "%s%s", prefix, e.name);
    printf("host: %-16s &%06X%s %u bytes\n", path, (unsigned)e.address,
           ADFS_ADDR_SECTOR(e.address) != 0 ? " shared" : "       ", (unsigned)e.length);
    if ((e.attributes & ADFS_ATTR_DIRECTORY) != 0) {
      char deeper[700];

      snprintf(deeper, sizeof deeper, "%s.", path);
      list(e.ino, deeper, e.address);
    }
  }
}

static uint32_t address_of(const char *path)
{
  adfs_entry_t e;
  uint64_t     ino = walk(path);

  if (ino == 0 || adfs_entry_at(&disc, ino, &e) != NULL)
    return 0;
  return e.address;
}

static void move_object(const char *from_dir, const char *from, const char *to_dir, const char *to)
{
  char     path[100], what[200];
  uint64_t fd = *from_dir ? walk(from_dir) : ROOT_INO, td = *to_dir ? walk(to_dir) : ROOT_INO;
  object_t *o;

  snprintf(path, sizeof path, "%s%s%s", from_dir, *from_dir ? "." : "", from);
  snprintf(what, sizeof what, "moved %s (&%06X) to %s%s%s", path, (unsigned)address_of(path),
           to_dir, *to_dir ? "." : "", to);
  step(l_rename(&disc, walk(path), fd, from, td, to), what);
  /* Everything under it follows it in the list. */
  for (unsigned i = 0; i < OBJECTS; i++) {
    size_t n = strlen(path);

    o = &objects[i];
    if (strncmp(o->path, path, n) == 0 && (o->path[n] == 0 || o->path[n] == '.')) {
      static char renamed[OBJECTS][100];

      snprintf(renamed[i], sizeof renamed[i], "%s%s%s%s", to_dir, *to_dir ? "." : "", to,
               o->path + n);
      o->path = renamed[i];
    }
  }
}

int main(int argc, char *argv[])
{
  FILE *f;

  if (argc < 2 || (f = fopen(argv[1], "r+b")) == NULL) {
    fprintf(stderr, "filecore <image> [list]\n");
    return 2;
  }
  step(adfs_mount(f, &disc), "mount");
  if (failures != 0 || disc.map != ADFS_NEW_MAP || disc.dir_format == ADFS_G_DIR) {
    printf("host: FAILED: not a new-map disc RISC OS made\n");
    return 1;
  }
  printf("host: %s directories, %u zones, share size %u, idlen %u\n",
         disc.dir_format == ADFS_BIG_DIR ? "big" : "new", (unsigned)disc.zones,
         (unsigned)disc.share_size, (unsigned)disc.id_len);
  if (argc > 2)
    list(ROOT_INO, "", disc.root);
  all_right("before anything is changed");

  /* 1. Moved out of the directory it shares a fragment with. */
  {
    /* Not every disc shares: an F floppy's map bit is a sector, and
     * FileCore gives each small file a fragment of its own there. */
    bool shared = ADFS_ADDR_SECTOR(address_of("Dir1.A")) != 0;

    printf("host: Dir1.A %s\n", shared ? "shares a fragment, as 5.30 made it"
                                        : "has a fragment of its own on this disc");
    move_object("Dir1", "A", "", "MovedA");
    want(ADFS_ADDR_SECTOR(address_of("MovedA")) == 0, "and is in space of its own after the move");
  }
  all_right("after a shared file moved to another directory");

  /* 2. A directory moved, and what is in it still found. */
  move_object("Dir1", "Sub", "Dir2", "Sub2");
  all_right("after a directory moved");
  {
    uint64_t sub = walk("Dir2.Sub2"), up = 0;

    want(sub != 0 && l_lookup(&disc, sub, "^", &up) == NULL, "its parent asked for");
  }

  /* 3. A shared file removed, beside others in the same fragment. */
  step(l_remove(&disc, walk("Dir1"), "B", walk("Dir1.B")), "removed Dir1.B");
  object("Dir1.B")->seed = -1;
  lengths_written(&disc);                 /* its space given back, if it is to be */
  all_right("after a shared file was removed");

  /* 4. A shared file grown past its share room. */
  {
    static uint8_t more[3000];
    object_t      *h = object("Dir2.H");

    for (uint32_t i = 0; i < sizeof more; i++)
      more[i] = pattern(10u + i, 100);
    step(l_write(&disc, walk("Dir2.H"), NULL, 10, more, sizeof more), "Dir2.H grown to 3010 bytes");
    h->length = 3010;
    h->seed = 100;
    lengths_written(&disc);
    all_right("after a shared file grew");
  }

  /* 5. The block-layer suite's step: written in a directory, moved up
   * before its length is on the disc (13/12/2026). */
  {
    static uint8_t data[1234], back[1234];
    uint64_t       folder = make(ROOT_INO, "Folder", true, NULL), ino;
    vfs_attr_t     attr;
    uint64_t       done = 0;

    for (uint32_t i = 0; i < sizeof data; i++)
      data[i] = pattern(i, 9);
    ino = make(folder, "Moved", false, NULL);
    step(l_write(&disc, ino, NULL, 0, data, sizeof data), "1234 bytes written in Folder");
    step(l_rename(&disc, ino, folder, "Moved", ROOT_INO, "Moved"), "moved up");
    ino = find(ROOT_INO, "Moved");
    want(ino != 0 && l_get_attr(&disc, ino, &attr) == NULL && attr.size == sizeof data &&
         adfs_read(&disc, ino, NULL, 0, back, sizeof data, &done) == NULL &&
         done == sizeof data && memcmp(back, data, sizeof data) == 0,
         "and it is still 1234 bytes and reads the same");
    step(l_remove(&disc, ROOT_INO, "Folder", folder), "and the directory it left goes");
  }

  lengths_written(&disc);
  adfs_unmount(&disc);
  step(adfs_mount(f, &disc), "mount again");
  all_right("after a dismount and a mount");
  if (argc > 2)
    list(ROOT_INO, "", disc.root);
  lengths_written(&disc);
  fclose(f);
  printf("host: %u failed\n", failures);
  return failures == 0 ? 0 : 1;
}
