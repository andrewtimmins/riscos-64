/* ADFS's own C (Sources.FileSys.ADFS) on the host, with the power cut at
 * every point of a run of changes (Tools.adfs testgcrash runs this).
 *
 *   crash <image> <log>
 *
 * First the changes, on <image>, with every block write and every
 * VFS_BlockFlush recorded in <log> (host.c, HOST_WRITE_LOG): directories
 * made, small files made and written and closed as POSIX closes them (no
 * sync), a large file written 64 KB at a time with space taken ahead,
 * synced and closed as FileSwitch closes one, files renamed, removed and
 * cut short, and the worker writing pending lengths every so often.
 *
 * Then the power cut, after each write in turn: a copy of the disc as it
 * was before the changes, with the writes up to that point put on it, in
 * <work>, checked by the module's own checker (c.gcheck) and every file
 * on it read back.  Two ways:
 *
 *   in order   every write up to the cut, as the module made them.  The
 *              disc must check with no broken directory, no entry leading
 *              to space the map does not have and no file longer than its
 *              object; a file nothing leads to (made, not yet named) is
 *              what a crash leaves and is allowed.
 *   reordered  as a disc cache may write them: everything before the last
 *              flush, and of the writes after it only the last few, in
 *              every count.  The lengths' promise is what is checked here:
 *              every byte of every file that can be read, up to its
 *              length, is the byte written there.
 *
 * Every file's bytes are a pattern of the number at the end of its name
 * (pattern), so a file can be checked by name whatever happened to it.
 * Exit status 0 when every cut holds.
 */

#define HOST_NO_MAIN
#include "host.c"

#include <sys/stat.h>

static uint8_t pattern(unsigned seed, uint64_t at)
{
  return (uint8_t)(seed * 37u + at * 131u + (at >> 9));
}

static unsigned seed_of(const char *name)
{
  const char *u = strrchr(name, '_');

  return u != NULL ? (unsigned)strtoul(u + 1, NULL, 10) : 0;
}

/* --- the changes ------------------------------------------------------------- */

static uint64_t made(uint64_t dir, const char *name)
{
  vfs_attr_t attr;
  uint64_t   ino = 0;

  memset(&attr, 0, sizeof attr);
  attr.kind = VFS_FILE;
  attr.access = VFS_ACCESS_READ | VFS_ACCESS_WRITE;
  attr.load = 0xFFFFFF00u;
  if (l_create(&disc, dir, name, &attr, &ino) != NULL)
    failures++;
  return ino;
}

static void written(uint64_t ino, const char *name, uint64_t at, uint64_t length)
{
  static uint8_t piece[65536];
  unsigned       seed = seed_of(name);

  while (length != 0) {
    uint64_t n = length < sizeof piece ? length : sizeof piece;

    for (uint64_t i = 0; i < n; i++)
      piece[i] = pattern(seed, at + i);
    if (l_write(&disc, ino, NULL, at, piece, n) != NULL)
      failures++;
    at += n;
    length -= n;
  }
}

static void changes(void)
{
  uint64_t d1, d2, big;
  char     name[32];

  d1 = make(ROOT_INO, "One", true, NULL);
  d2 = make(ROOT_INO, "Two", true, NULL);
  /* Small files, as a tar unpack makes them: made, written, closed
   * without a sync; the worker writes their lengths now and then. */
  for (int i = 1; i <= 24; i++) {
    uint64_t f;

    snprintf(name, sizeof name, "S_%d", i);
    f = made(d1, name);
    written(f, name, 0, 700u + 333u * (unsigned)i);
    (void)l_flush(&disc, f, VFS_FLUSH_CLOSE);
    if (i % 8 == 0)
      lengths_written(&disc);
  }
  /* A large file 64 KB at a time, taking space ahead, its length written
   * by the worker part way; then synced and closed as FileSwitch does. */
  big = made(d2, "Big_7");
  for (int i = 0; i < 40; i++) {
    written(big, "Big_7", (uint64_t)i * 65536u, 65536u);
    if (i % 13 == 12)
      lengths_written(&disc);
  }
  (void)l_flush(&disc, big, VFS_FLUSH_SYNC);
  (void)l_flush(&disc, big, VFS_FLUSH_CLOSE);
  /* Renamed into the other directory (its length written first), removed,
   * cut short. */
  {
    uint64_t f = find(d1, "S_3");

    written(f, "S_3", 1699, 5000);      /* longer, then moved at once */
    step(l_rename(&disc, f, d1, "S_3", d2, "R_3"), "move S_3 to Two.R_3");
    f = find(d1, "S_5");
    step(l_remove(&disc, d1, "S_5", f), "remove S_5");
    f = find(d1, "S_9");
    step(l_truncate(&disc, f, 100), "cut S_9 to 100");
  }
  /* A directory within, and a file in it never closed. */
  {
    uint64_t d3 = make(d2, "Three", true, NULL), f;

    f = made(d3, "Open_11");
    written(f, "Open_11", 0, 200000);
    /* Then the machine resets (Service_PreReset), with Open_11's length
     * still to write: the module writes it, after a flush, and refuses
     * every change after (e7065500c's check, for main's frozen flag). */
    memcpy(&discs[0], &disc, sizeof disc);
    discs[0].mount = &discs[0];          /* mounted, as far as the module looks */
    adfs_service((int)Service_PreReset, NULL, NULL);
    want(is_frozen() && discs[0].pendings == 0,
         "after Service_PreReset: every length written, changes refused");
    want(l_write(&discs[0], f, NULL, 200000, "more", 4) != NULL,
         "a write after the reset's service is refused");
    want(discs[0].dirs.next == discs[0].dirs.serving, "and the directory lock is free");
  }
}

/* --- the power cut ------------------------------------------------------------- */

typedef struct {
  long     at;                  /* offset of the data in the log, or -1 for a flush */
  uint64_t sector;
  uint32_t count;
} record_t;

static record_t *records;
static unsigned  nrecords;

static bool load_log(const char *path, FILE **log)
{
  FILE    *f = fopen(path, "rb");
  unsigned room = 0;
  int      c;

  if (f == NULL)
    return false;
  while ((c = fgetc(f)) != EOF) {
    record_t r = { -1, 0, 0 };

    if (c == 'W') {
      if (fread(&r.sector, 8, 1, f) != 1 || fread(&r.count, 4, 1, f) != 1)
        return false;
      r.at = ftell(f);
      fseek(f, (long)r.count * 512L, SEEK_CUR);
    } else if (c != 'B') {
      return false;
    }
    if (nrecords == room) {
      room = room == 0 ? 1024 : room * 2;
      records = realloc(records, room * sizeof *records);
    }
    records[nrecords++] = r;
  }
  *log = f;
  return true;
}

/* The log's data, all of it in memory, and the disc as images in memory:
 * a cut is a copy and a few writes, not 16 MB through the host's disc. */
static uint8_t *log_data;
static size_t   image_size;

static void apply(uint8_t *image, const record_t *r)
{
  if (r->at < 0 || (r->sector + r->count) * 512u > image_size)
    return;
  memcpy(image + r->sector * 512u, log_data + r->at, (size_t)r->count * 512u);
}

/* The checker, its findings sorted into what a crash may leave and what it
 * must not. */
static unsigned broken, dangling, too_long, other;

static int g_read_f(void *h, uint64_t at, void *buffer, size_t length)
{
  size_t n;

  if (fseeko(h, (off_t)at, SEEK_SET) != 0)
    return 1;
  n = fread(buffer, 1, length, h);
  if (n < length)
    memset((char *)buffer + n, 0, length - n);
  return 0;
}

static int g_write_f(void *h, uint64_t at, const void *buffer, size_t length)
{
  (void)h;
  (void)at;
  (void)buffer;
  (void)length;
  return 1;
}

static void *g_get(void *h, size_t n) { (void)h; return malloc(n); }
static void g_let_go(void *h, void *p) { (void)h; free(p); }

static char last_problem[300];

static void g_say_f(void *h, const char *line)
{
  (void)h;
  if (strncmp(line, "FAILED: ", 8) != 0)
    return;
  line += 8;
  if (strstr(line, "CRC") || strstr(line, "half way") || strstr(line, "cannot be read") ||
      strstr(line, "not a G directory") || strstr(line, "run past") ||
      strstr(line, "header size") || strstr(line, "name heap") || strstr(line, "out of order")) {
    broken++;
    snprintf(last_problem, sizeof last_problem, "%s", line);
    return;
  }
  else if (strstr(line, "which the map does not have"))
    dangling++;
  else if (strstr(line, "longer than its object"))
    too_long++;
  else
    other++;
  if (broken == 0)
    snprintf(last_problem, sizeof last_problem, "%s", line);
}

/* Every file of a directory read back and held against its pattern, as
 * far as its length; directories gone into.  False if a byte is wrong. */
static adfs_disc_t cut;

static bool files_right(uint64_t dir, unsigned depth, char *why, size_t size)
{
  static uint8_t buffer[65536];
  uint64_t       index = 0;
  vfs_entry_t    entry;
  bool           end = false;

  if (depth > 8)
    return true;
  while (l_read_dir(&cut, dir, &index, &entry, &end) == NULL && !end) {
    uint64_t ino = 0;

    if (l_lookup(&cut, dir, entry.name, &ino) != NULL || ino == 0)
      continue;
    if (entry.attr.kind == VFS_DIRECTORY) {
      if (!files_right(ino, depth + 1, why, size))
        return false;
      continue;
    }
    for (uint64_t at = 0; at < entry.attr.size; at += sizeof buffer) {
      uint64_t done = 0, want = entry.attr.size - at;
      unsigned seed = seed_of(entry.name);

      if (want > sizeof buffer)
        want = sizeof buffer;
      if (adfs_read(&cut, ino, NULL, at, buffer, want, &done) != NULL || done != want) {
        snprintf(why, size, "%s could not be read at %llu", entry.name,
                 (unsigned long long)at);
        return false;
      }
      for (uint64_t i = 0; i < want; i++)
        if (buffer[i] != pattern(seed, at + i)) {
          snprintf(why, size, "%s byte %llu of %llu is not what was written there",
                   entry.name, (unsigned long long)(at + i),
                   (unsigned long long)entry.attr.size);
          return false;
        }
    }
  }
  return true;
}

/* One cut: the image as it stands checked, and every file on it read. */
static bool one_cut(uint8_t *image, bool structure, const char *what)
{
  FILE           *to = fmemopen(image, image_size, "r+b");
  gcheck_io_t     io;
  gcheck_result_t result;
  char            why[300] = "";
  bool            ok = true;

  if (to == NULL)
    return false;
  broken = dangling = too_long = other = 0;
  last_problem[0] = 0;
  io.handle = to;
  io.read = g_read_f;
  io.write = g_write_f;
  io.alloc = g_get;
  io.release = g_let_go;
  io.say = g_say_f;
  memset(&result, 0, sizeof result);
  (void)gcheck_run(&io, false, &result);
  if (structure && (broken != 0 || dangling != 0 || too_long != 0 || !result.loaded)) {
    printf("crash: FAILED: %s: %u broken, %u dangling, %u too long%s (last: %s)\n", what,
           broken, dangling, too_long, result.loaded ? "" : ", not loaded",
           last_problem[0] ? last_problem : "none");
    ok = false;
  }
  if (adfs_mount(to, &cut) == NULL) {
    if (!files_right(ROOT_INO, 0, why, sizeof why) &&
        (structure || strstr(why, "is not what was written") != NULL)) {
      printf("crash: FAILED: %s: %s\n", what, why);
      ok = false;
    }
    adfs_unmount(&cut);
  } else if (structure) {
    printf("crash: FAILED: %s: the disc does not mount\n", what);
    ok = false;
  }
  fclose(to);
  return ok;
}

static uint8_t *slurp(const char *path, size_t *size)
{
  FILE    *f = fopen(path, "rb");
  uint8_t *data;
  long     n;

  if (f == NULL || fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) < 0)
    return NULL;
  rewind(f);
  data = malloc((size_t)n + 1);
  if (data == NULL || fread(data, 1, (size_t)n, f) != (size_t)n)
    return NULL;
  fclose(f);
  *size = (size_t)n;
  return data;
}

int main(int argc, char *argv[])
{
  FILE     *f, *log = NULL;
  uint8_t  *base, *now, *flushed, *trial;
  size_t    log_size = 0;
  unsigned  bad = 0, cuts = 0, flushes = 0, writes = 0;

  if (argc < 3) {
    fprintf(stderr, "crash <image> <log>\n");
    return 2;
  }
  if ((base = slurp(argv[1], &image_size)) == NULL)
    return 2;
  if ((f = fopen(argv[1], "r+b")) == NULL)
    return 2;
  setenv("HOST_WRITE_LOG", argv[2], 1);
  step(adfs_mount(f, &disc), "mount");
  changes();
  fclose(f);
  if (host_log != NULL)
    fclose(host_log);
  if (failures != 0) {
    printf("crash: FAILED: the changes themselves\n");
    return 1;
  }
  if (!load_log(argv[2], &log) || (log_data = slurp(argv[2], &log_size)) == NULL) {
    printf("crash: FAILED: the log could not be read\n");
    return 1;
  }
  for (unsigned i = 0; i < nrecords; i++) {
    if (records[i].at < 0)
      flushes++;
    else
      writes++;
  }
  printf("crash: %u writes and %u flushes recorded\n", writes, flushes);
  now = malloc(image_size);
  flushed = malloc(image_size);
  trial = malloc(image_size);
  memcpy(now, base, image_size);
  memcpy(flushed, base, image_size);

  /* In order: after every write, as the module made them; and with it,
   * reordered: of the writes since the last flush, only the last m. */
  {
    unsigned rcuts = 0, rbad = 0, last_flush = 0;

    for (unsigned k = 0; k <= nrecords; k++) {
      char what[96];

      if (k > 0)
        apply(now, &records[k - 1]);
      if (k > 0 && records[k - 1].at < 0) {
        memcpy(flushed, now, image_size);
        last_flush = k;
      }
      if (k < nrecords && records[k].at < 0)
        continue;                        /* a flush writes nothing itself */
      snprintf(what, sizeof what, "in order, cut after %u of %u records", k, nrecords);
      cuts++;
      if (!one_cut(now, true, what))
        bad++;
      for (unsigned m = 1; m <= 4 && last_flush + m < k; m++) {
        memcpy(trial, flushed, image_size);
        for (unsigned i = k - m; i < k; i++)
          apply(trial, &records[i]);
        snprintf(what, sizeof what, "reordered, flushed at %u, only %u..%u", last_flush,
                 k - m, k - 1);
        rcuts++;
        if (!one_cut(trial, false, what))
          rbad++;
      }
    }
    printf("crash: in order: %u cuts, %u failed\n", cuts, bad);
    printf("crash: reordered: %u cuts, %u with a length over data not written\n", rcuts, rbad);
    bad += rbad;
  }
  (void)log;
  printf("crash: %s\n", bad == 0 ? "ok" : "FAILED");
  return bad == 0 ? 0 : 1;
}
