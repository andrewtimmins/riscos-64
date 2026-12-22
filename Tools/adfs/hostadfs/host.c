/* ADFS's own C (Sources.FileSys.ADFS), run on the host against a G disc
 * image, so that what the module writes is read back by something that
 * is not it: Tools.adfs gdisc and checkg (Tools.adfs testgdriver runs
 * this, then them).  The module's VFS operations are called as the kernel
 * calls them, through c.module, which is included here so that its
 * static operations can be reached; the SWIs it makes are answered below
 * from the image file.
 *
 *   host <image>   does the steps in xattrs() and says what it did; exit
 *                  status 0 if every operation succeeded and read back
 */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../Sources/FileSys/ADFS/c/module"

/* --- the SWIs ADFS makes, from an image file ------------------------------- */

/* Every VFS_BlockRead and VFS_BlockWrite, counted, for Tools.adfs
 * testgperf (hostadfs/perf.c). */
unsigned long host_block_reads, host_block_writes, host_sectors_read, host_sectors_written;

/* Every block write and every VFS_BlockFlush, in the order the module made
 * them, when HOST_WRITE_LOG names a file: "W", the sector (8 bytes), the
 * count (4) and the sectors; "B" for a flush.  Tools.adfs testgcrash
 * replays them, stopping after each, as a power cut would. */
static FILE *host_log;
static int   host_log_tried;

static FILE *write_log(void)
{
  if (!host_log_tried) {
    const char *name = getenv("HOST_WRITE_LOG");

    host_log_tried = 1;
    if (name != NULL && *name != 0)
      host_log = fopen(name, "wb");
  }
  return host_log;
}

_kernel_oserror *_swix(int swi, unsigned mask, ...)
{
  static _kernel_oserror failed = { 1, "host: the image could not be read or written" };
  long    r[10] = { 0 };
  long   *out[10] = { 0 };
  va_list args;

  va_start(args, mask);
  for (int i = 0; i < 10; i++)
    if (mask & (1u << i))
      r[i] = va_arg(args, long);
  for (int i = 0; i < 10; i++)
    if (mask & (1u << (31 - i)))
      out[i] = va_arg(args, long *);
  va_end(args);

  switch (swi) {
  case OS_VFS:
    if (r[0] == VFS_BlockInfo) {
      block_info_t *info = (block_info_t *)r[2];

      memset(info, 0, sizeof *info);      /* the module names a disc by it (mount_device) */
      snprintf(info->name, sizeof info->name, "Image");
      snprintf(info->kind, sizeof info->kind, "image");
      info->sector_size = 512;            /* ADFS mounts 512-byte devices only (c.module) */
    }
    if (r[0] == VFS_BlockFlush && write_log() != NULL) {
      fputc('B', host_log);
      fflush(host_log);
    }
    if (r[0] == VFS_BlockWrite && write_log() != NULL) {
      uint64_t sector = (uint64_t)r[2];
      uint32_t count = (uint32_t)r[3];

      fputc('W', host_log);
      fwrite(&sector, 8, 1, host_log);
      fwrite(&count, 4, 1, host_log);
      fwrite((const void *)r[4], 512, count, host_log);
    }
    if (r[0] == VFS_BlockRead || r[0] == VFS_BlockWrite) {
      FILE *f = (FILE *)r[1];

      if (fseek(f, r[2] * 512L, SEEK_SET) != 0)
        return &failed;
      if (r[0] == VFS_BlockRead) {
        size_t got;

        host_block_reads++;
        host_sectors_read += (unsigned long)r[3];
        got = fread((void *)r[4], 1, (size_t)r[3] * 512u, f);

        memset((char *)r[4] + got, 0, (size_t)r[3] * 512u - got);   /* sparse end */
      } else if (host_block_writes++, host_sectors_written += (unsigned long)r[3], fwrite((const void *)r[4], 512, (size_t)r[3], f) != (size_t)r[3]) {
        return &failed;
      }
    }
    break;
  case OS_Module:
    if (r[0] == 6)
      r[2] = (long)calloc(1, (size_t)r[3]);
    else if (r[0] == 7)
      free((void *)r[2]);
    break;
  case OS_Clock:
    /* A clock that is set, so that objects made keep when they were made
     * (c.gdir, entry_new) and a creation time's record is in every heap
     * the harnesses check (13/12/2026: a link left it behind, unseen
     * while this answered 0). */
    if (r[0] == 0)
      r[0] = 1700000000L * 1000000000L;
    break;
  case OS_Write0:
    fputs((const char *)r[0], stdout);
    break;
  case OS_NewLine:
    putchar('\n');
    break;
  default:
    break;
  }
  for (int i = 0; i < 10; i++)
    if (out[i] != NULL)
      *out[i] = r[i];
  return NULL;
}

/* --- the steps -------------------------------------------------------------- */

static adfs_disc_t disc;
static unsigned    failures;

static void step(_kernel_oserror *e, const char *what)
{
  if (e != NULL)
    failures++;
  printf("host: %s: %s%s%s\n", e == NULL ? "ok" : "FAILED", what, e ? ": " : "",
         e ? e->errmess : "");
}

static void want(int ok, const char *what)
{
  static _kernel_oserror no = { 2, "not as it should be" };

  step(ok ? NULL : &no, what);
}

static uint64_t find(uint64_t dir, const char *name)
{
  uint64_t ino = 0;

  (void)l_lookup(&disc, dir, name, &ino);
  return ino;
}

static uint64_t make(uint64_t dir, const char *name, bool directory, const char *data)
{
  vfs_attr_t attr;
  uint64_t   ino = 0;

  memset(&attr, 0, sizeof attr);
  attr.kind = directory ? VFS_DIRECTORY : VFS_FILE;
  attr.access = VFS_ACCESS_READ | VFS_ACCESS_WRITE | VFS_ACCESS_PUBLIC_READ;
  attr.load = 0xFFFFFF00u;
  attr.exec = 0;
  step(l_create(&disc, dir, name, &attr, &ino), name);
  if (data != NULL)
    step(l_write(&disc, ino, NULL, 0, data, strlen(data)), "its data");
  return ino;
}

static void set(uint64_t ino, const char *name, const char *value, size_t length)
{
  char what[300];

  snprintf(what, sizeof what, "set %s (%zu bytes)", name, length);
  step(l_set_xattr(&disc, ino, name, value, length), what);
}

static bool has(uint64_t ino, const char *name, const char *value, size_t length)
{
  static char buffer[70000];
  uint64_t    got = 0;
  bool        found = false;

  if (l_get_xattr(&disc, ino, name, buffer, sizeof buffer, &got, &found) != NULL)
    return false;
  return value == NULL ? !found : found && got == length && memcmp(buffer, value, length) == 0;
}

static void xattrs(void)
{
  static char big[65536];
  char        list[200];
  uint64_t    length = 0, x, f, g, plain, gone, linked;

  memset(big, 'q', sizeof big);
  x = make(ROOT_INO, "X", true, NULL);
  f = make(x, "F", false, "the file F");
  set(f, "user.a", "1", 1);
  set(f, "user.b", big, sizeof big);
  set(f, "user.a", "replaced", 8);
  want(has(f, "user.a", "replaced", 8) && has(f, "user.b", big, sizeof big) &&
       has(f, "user.none", NULL, 0), "F reads back both, and not one it has not");
  step(l_list_xattr(&disc, f, list, sizeof list, &length), "list F");
  want(length == 14 && memcmp(list, "user.a\0user.b\0", 14) == 0, "the list is both names");
  set(x, "user.dir", "d", 1);
  want(has(x, "user.dir", "d", 1), "the directory X reads back");

  /* A link: F's attributes go into the node, and both names see them. */
  step(l_link(&disc, ROOT_INO, "G", f), "link X.F as G");
  linked = find(ROOT_INO, "G");
  f = find(x, "F");
  want(linked == f && ADFS_INO_IS_NODE(linked), "both names are the node now");
  want(has(linked, "user.a", "replaced", 8) && has(f, "user.b", big, sizeof big),
       "the node has F's attributes");
  set(linked, "user.both", "via G", 5);
  want(has(f, "user.both", "via G", 5), "set through G, seen through F");

  /* Renamed in place and moved: the address after the name goes with it. */
  plain = make(ROOT_INO, "Plain", false, "plain");
  set(plain, "user.p", "pp", 2);
  step(l_rename(&disc, plain, ROOT_INO, "Plain", ROOT_INO, "Renamed"), "rename Plain");
  plain = find(ROOT_INO, "Renamed");
  want(has(plain, "user.p", "pp", 2), "Renamed still has it");
  step(l_rename(&disc, plain, ROOT_INO, "Renamed", x, "Moved"), "move Renamed into X");
  plain = find(x, "Moved");
  want(has(plain, "user.p", "pp", 2), "X.Moved still has it");
  set(plain, "user.q", "qq", 2);
  step(l_remove_xattr(&disc, plain, "user.p"), "remove user.p");
  want(has(plain, "user.p", NULL, 0) && has(plain, "user.q", "qq", 2), "only user.q left");
  step(l_remove_xattr(&disc, plain, "user.q"), "remove user.q, the last");
  step(l_list_xattr(&disc, plain, list, sizeof list, &length), "list X.Moved");
  want(length == 0, "none left");

  /* Removed with attributes: the object goes with the file. */
  gone = make(ROOT_INO, "Gone", false, "going");
  set(gone, "user.g", big, 3000);
  step(l_remove(&disc, ROOT_INO, "Gone", gone), "remove Gone");
  g = make(ROOT_INO, "Kept", false, "kept");
  set(g, "user.k", "k", 1);

  /* The names before and after an entry with attributes still read. */
  (void)make(ROOT_INO, "AAA", false, "first");
  (void)make(ROOT_INO, "ZZZ", false, "last");
  want(find(ROOT_INO, "AAA") != 0 && find(ROOT_INO, "ZZZ") != 0 &&
       has(find(ROOT_INO, "Kept"), "user.k", "k", 1), "names round it still found");
}

#ifndef HOST_NO_MAIN
/* Dates: RISC OS's stamp and POSIX's mtime are one time (17/11/2026: a
 * stamp set through set_attr was undone by the mtime read before it). */
#define CS_1970 (25567ull * 8640000ull)

static uint64_t stamp_of(uint64_t ino, int64_t *mtime)
{
  vfs_attr_t attr;

  *mtime = -1;
  if (l_get_attr(&disc, ino, &attr) != NULL)
    return 0;
  *mtime = attr.mtime;
  return ((uint64_t)(attr.load & 0xFFu) << 32) | attr.exec;
}

/* As *Stamp, OS_File 9 and a stamp at close: what get_attr gave, with a
 * new stamp, set back whole. */
static void restamp(uint64_t ino, uint64_t cs)
{
  vfs_attr_t attr;

  step(l_get_attr(&disc, ino, &attr), "read to restamp");
  attr.load = (attr.load & 0xFFFFFF00u) | (uint32_t)(cs >> 32);
  attr.exec = (uint32_t)cs;
  step(l_set_attr(&disc, ino, &attr), "restamp");
}

static void dates(void)
{
  const int64_t chosen = 981173045123456789ll;
  uint64_t      f = make(ROOT_INO, "Dated", false, "dated"), cs;
  int64_t       mtime;
  vfs_attr_t    attr;

  cs = CS_1970 + 4000000000ull;
  restamp(f, cs);
  want(stamp_of(f, &mtime) == cs && (uint64_t)(mtime / 10000000) + CS_1970 == cs,
       "a new stamp reads back, and mtime is the same time");
  step(l_write(&disc, f, NULL, 0, "rewritten", 9), "rewrite it");
  restamp(f, cs + 12345);
  want(stamp_of(f, &mtime) == cs + 12345 && (uint64_t)(mtime / 10000000) + CS_1970 == cs + 12345,
       "rewritten and stamped later: both later");
  step(l_get_attr(&disc, f, &attr), "read for utimensat");
  cs = (uint64_t)(chosen / 10000000) + CS_1970;
  attr.mtime = attr.atime = attr.ctime = chosen;
  attr.have = VFS_ATTR_TIMES;
  attr.load = (attr.load & 0xFFFFFF00u) | (uint32_t)(cs >> 32);
  attr.exec = (uint32_t)cs;
  step(l_set_attr(&disc, f, &attr), "set as utimensat");
  want(stamp_of(f, &mtime) == cs && mtime == chosen,
       "utimensat's time: the stamp from it, mtime to the nanosecond");
  step(l_get_attr(&disc, f, &attr), "read for chmod");
  attr.mode = 0640;
  attr.have = VFS_ATTR_MODE;
  step(l_set_attr(&disc, f, &attr), "chmod");
  want(stamp_of(f, &mtime) == cs && mtime == chosen, "a chmod leaves both as they were");
}

/* What *Copy and Filer_Action do to a typed file (24/11/2026: Andy found
 * copies to the Pinebook Pro's eMMC losing their types): OpenOut makes
 * it Data, stamped now; the data goes in a piece at a time, growing it
 * from nothing; the close stamps it; then the source's load and exec are
 * set on it, and then its access.  Each type must read back. */
static void copied(void)
{
  static const uint32_t types[] = { 0xFEB, 0xFF9, 0xFFF, 0xFFA, 0xAE5 };
  static char           piece[4096];

  memset(piece, 'c', sizeof piece);
  for (unsigned t = 0; t < sizeof types / sizeof types[0]; t++) {
    char       name[32], what[80];
    vfs_attr_t attr;
    uint64_t   ino = 0, stamp = CS_1970 + 5000000000ull + t;
    uint32_t   load = 0xFFF00000u | (types[t] << 8) | (uint32_t)(stamp >> 32);

    snprintf(name, sizeof name, "Copied%u", t);
    memset(&attr, 0, sizeof attr);
    attr.kind = VFS_FILE;
    attr.access = VFS_ACCESS_READ | VFS_ACCESS_WRITE;
    attr.load = 0xFFFFFD00u | (uint32_t)((stamp - 100u) >> 32);
    attr.exec = (uint32_t)(stamp - 100u);
    step(l_create(&disc, ROOT_INO, name, &attr, &ino), name);
    for (unsigned k = 0; k < 4u; k++)
      step(l_write(&disc, ino, NULL, (uint64_t)k * sizeof piece, piece, sizeof piece),
           "a piece of it");
    ino = find(ROOT_INO, name);           /* it may have moved as it grew */
    restamp(ino, stamp - 50u);            /* the close */
    step(l_get_attr(&disc, ino, &attr), "read to set the type");
    attr.load = load;
    attr.exec = (uint32_t)stamp;
    attr.have = 0;
    step(l_set_attr(&disc, ino, &attr), "set load and exec");
    step(l_get_attr(&disc, ino, &attr), "read to set the access");
    attr.access = VFS_ACCESS_READ | VFS_ACCESS_WRITE | VFS_ACCESS_PUBLIC_READ;
    attr.have = 0;
    step(l_set_attr(&disc, ino, &attr), "set the access");
    step(l_get_attr(&disc, find(ROOT_INO, name), &attr), "read it back");
    snprintf(what, sizeof what, "a copied file of type &%03X keeps its type, stamp and length",
             (unsigned)types[t]);
    want(attr.load == load && attr.exec == (uint32_t)stamp && attr.size == 4u * sizeof piece,
         what);
  }
}

/* POSIX's names, FIFOs and lengths on G (17/11/2026: the tools' own test
 * suites on the board could not make po/en@quot.header, a name with a
 * control character in it, or a FIFO, and a 4 GB truncate was refused). */
static void posix(void)
{
  vfs_attr_t attr;
  vfs_entry_t entry;
  uint64_t   ino = 0, f, index = 0;
  bool       end = false, seen = false;

  /* A POSIX "." arrives as "/"; every other byte but "." is a name's. */
  (void)make(ROOT_INO, "en@quot/header", false, "quot");
  (void)make(ROOT_INO, "a\001", false, "one");
  (void)make(ROOT_INO, "x|y$z:w#*", false, "odd");
  memset(&attr, 0, sizeof attr);
  attr.kind = VFS_FILE;
  attr.access = VFS_ACCESS_READ | VFS_ACCESS_WRITE;
  want(l_create(&disc, ROOT_INO, "a.b", &attr, &ino) != NULL && ino == 0,
       "a name with a full stop in it is refused (the VFS's separator)");
  want(find(ROOT_INO, "EN@QUOT/HEADER") != 0, "en@quot/header found without regard to case");

  /* A file and a directory made with a mode keep it exactly (the entry
   * was made from RISC OS's access, which has no group). */
  memset(&attr, 0, sizeof attr);
  attr.kind = VFS_DIRECTORY;
  attr.access = VFS_ACCESS_READ | VFS_ACCESS_WRITE;
  attr.mode = 0750;
  attr.have = VFS_ATTR_MODE;
  step(l_create(&disc, ROOT_INO, "Moded", &attr, &ino), "make Moded, mode 0750");
  step(l_get_attr(&disc, ino, &attr), "read Moded");
  want(attr.kind == VFS_DIRECTORY && attr.mode == 0750, "Moded has mode 0750");

  /* A FIFO: kind 4, no data, its mode kept. */
  memset(&attr, 0, sizeof attr);
  attr.kind = VFS_FIFO;
  attr.access = VFS_ACCESS_READ | VFS_ACCESS_WRITE;
  attr.mode = 0640;
  attr.have = VFS_ATTR_MODE;
  attr.load = 0xFFFFFF00u;
  step(l_create(&disc, ROOT_INO, "Pipe", &attr, &ino), "make the FIFO Pipe");
  step(l_get_attr(&disc, ino, &attr), "read Pipe");
  want(attr.kind == VFS_FIFO && attr.size == 0 && attr.mode == 0640,
       "Pipe is a FIFO, empty, mode 0640");
  while (!end && l_read_dir(&disc, ROOT_INO, &index, &entry, &end) == NULL)
    if (!end && strcmp(entry.name, "Pipe") == 0)
      seen = entry.attr.kind == VFS_FIFO;
  want(seen, "Pipe is a FIFO in its directory too");
  memset(&attr, 0, sizeof attr);
  attr.kind = VFS_FIFO;
  step(l_create(&disc, ROOT_INO, "Gone2", &attr, &ino), "make the FIFO Gone2");
  step(l_remove(&disc, ROOT_INO, "Gone2", ino), "remove Gone2");

  /* Past 4 GB: G's length is sixty-four bits, so what stops it is the
   * space on this 64 MB disc (disc full, ENOSPC), never "File too big". */
  f = make(ROOT_INO, "Big", false, "big");
  {
    _kernel_oserror *e = l_truncate(&disc, f, 0x100000000ull);

    want(e != NULL && (e->errnum & 0xFFu) == 0xC6, "a 4 GB truncate on a 64 MB disc: disc full");
  }
  step(l_truncate(&disc, f, 3), "Big as it was");
}

/* The root's owner, group and mode (18/11/2026: chown of $ was refused,
 * the root having no entry to keep them in): root's 0755 before, then
 * kept in the root's node, which the disc record leads to and a mount
 * reads again (Doc.Interface.Discs, "The root"). */
static void root(FILE *f)
{
  vfs_attr_t attr;

  step(l_get_attr(&disc, ROOT_INO, &attr), "read $");
  want((attr.have & VFS_ATTR_OWNER) != 0 && attr.uid == 0 && attr.gid == 0 &&
       attr.mode == 0755 && disc.root_node == 0, "$ is root's 0755 with no node");
  attr.uid = 1000;
  attr.gid = 1000;
  attr.have = VFS_ATTR_OWNER;
  step(l_set_attr(&disc, ROOT_INO, &attr), "chown $ 1000:1000");
  step(l_get_attr(&disc, ROOT_INO, &attr), "read $ again");
  want(attr.uid == 1000 && attr.gid == 1000 && attr.mode == 0755 && disc.root_node != 0,
       "$ is 1000:1000 0755, in a node");
  attr.mode = 0750;
  attr.have = VFS_ATTR_MODE;
  step(l_set_attr(&disc, ROOT_INO, &attr), "chmod $ 0750");
  attr.mode = 0755;
  step(l_set_attr(&disc, ROOT_INO, &attr), "chmod $ 0755");
  attr.have = 0;
  want(l_set_attr(&disc, ROOT_INO, &attr) != NULL, "RISC OS's half of $ is still refused");
  {
    uint32_t node = disc.root_node;

    lengths_written(&disc);       /* as a dismount writes them */
    adfs_unmount(&disc);
    step(adfs_mount(f, &disc), "mount again");
    step(l_get_attr(&disc, ROOT_INO, &attr), "read $ after the mount");
    want(disc.root_node == node && attr.uid == 1000 && attr.gid == 1000 && attr.mode == 0755,
         "$ is still 1000:1000 0755 after a mount");
  }
}

/* Free space, counted once and kept until the map changes (c.map,
 * new_free): asked twice it is the same; a file of 64 KB written takes
 * at least that from it; removed, it is all back. */
static void free_space(void)
{
  static char data[65536];
  uint64_t    before = 0, again = 0, with = 0, after = 0, ino;

  memset(data, 'f', sizeof data - 1);
  lengths_written(&disc);          /* what earlier removals left to give back, given */
  step(adfs_free_space(&disc, &before), "free space");
  step(adfs_free_space(&disc, &again), "free space again");
  want(before == again && before != 0, "free space asked twice is the same");
  ino = make(ROOT_INO, "FreeTest", false, data);
  step(adfs_free_space(&disc, &with), "free space with a file");
  want(with + sizeof data - 1 <= before, "a 64 KB file takes 64 KB of the free space");
  step(l_remove(&disc, ROOT_INO, "FreeTest", ino), "removed");
  /* Given back once the removal is on the disc (c.module, "Space given
   * back later"): the worker's next run, a second or so after. */
  step(adfs_free_space(&disc, &after), "free space after the removal");
  want(after == with, "removed, its space waits for the removal to be on the disc");
  lengths_written(&disc);
  step(adfs_free_space(&disc, &after), "free space after the worker");
  if (after != before)
    printf("host: free %llu before, %llu with, %llu after\n", (unsigned long long)before,
           (unsigned long long)with, (unsigned long long)after);
  want(after == before, "removed, its space is free again");
}

/* Two files grown a piece at a time, turn about, and a third grown alone
 * after them: c.newmap keeps where the object last grown ends (grown,
 * adfs_new_resize) for as long as the map is unchanged, so each of A and
 * B finds the other's growth has changed it and walks, and C uses what
 * it kept at every piece but the first.  checkg proves the map and the
 * driver compares every byte (Doc.Plans.Performance). */
static void grown(void)
{
  static char piece[4096];
  uint64_t    a = make(ROOT_INO, "GrowA", false, NULL);
  uint64_t    b = make(ROOT_INO, "GrowB", false, NULL);
  uint64_t    c;

  for (unsigned k = 0; k < 150u; k++) {
    memset(piece, 'A' + (int)(k % 26u), sizeof piece);
    step(l_write(&disc, a, NULL, (uint64_t)k * sizeof piece, piece, sizeof piece), "a piece of A");
    memset(piece, 'a' + (int)(k % 26u), sizeof piece);
    step(l_write(&disc, b, NULL, (uint64_t)k * sizeof piece, piece, sizeof piece), "a piece of B");
  }
  c = make(ROOT_INO, "GrowC", false, NULL);
  for (unsigned k = 0; k < 300u; k++) {
    memset(piece, '0' + (int)(k % 10u), sizeof piece);
    step(l_write(&disc, c, NULL, (uint64_t)k * sizeof piece, piece, 1000 + k % 3000u),
         "a piece of C");
  }
  printf("host: growths %llu from where the last ended, %llu walked for\n",
         (unsigned long long)adfs_cache_stats.grown_kept,
         (unsigned long long)adfs_cache_stats.grown_walked);
}

int main(int argc, char *argv[])
{
  FILE *f;

  if (argc < 2 || (f = fopen(argv[1], "r+b")) == NULL) {
    fprintf(stderr, "host <image>\n");
    return 2;
  }
  step(adfs_mount(f, &disc), "mount");
  if (failures != 0 || disc.dir_format != ADFS_G_DIR) {
    printf("host: FAILED: not a G disc\n");
    return 1;
  }
  xattrs();
  dates();
  copied();
  grown();
  posix();
  free_space();
  root(f);
  lengths_written(&disc);          /* as the module's worker, a second later */
  fclose(f);
  printf("host: %u failed\n", failures);
  return failures == 0 ? 0 : 1;
}
#endif
