/* p9test.c: host test of c.v9p: 9P2000.L requests as Linux's v9fs sends them, on a POSIX directory,
 * and random bytes at the parser (run under the address and undefined-behaviour sanitisers). */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "v9p.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static char root[100];
static void full(const char *p, char *out) { snprintf(out, 600, "%s/%s", root, p); }

static int fs_stat(void *fs, const char *path, p9stat_t *st)
{
  char f[600]; struct stat s; (void)fs;
  full(path, f);
  if (stat(f, &s) != 0) return -errno;
  st->is_dir = S_ISDIR(s.st_mode); st->size = (uint64_t)s.st_size; st->mtime = (uint32_t)s.st_mtime; st->read_only = !(s.st_mode & 0200);
  return 0;
}
static int fs_readdir(void *fs, const char *path, uint64_t index, char *name, size_t max, p9stat_t *st)
{
  char f[600]; DIR *d; struct dirent *e; uint64_t i = 0; (void)fs;
  full(path, f);
  d = opendir(f);
  if (!d) return -errno;
  while ((e = readdir(d)) != NULL) {
    if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
    if (i++ == index) {
      char c[900]; snprintf(c, sizeof c, "%s/%s", path, e->d_name);
      snprintf(name, max, "%s", e->d_name);
      fs_stat(NULL, c[0] == '/' ? c + 1 : c, st);
      closedir(d);
      return 1;
    }
  }
  closedir(d);
  return 0;
}
static int fs_open(void *fs, const char *path, unsigned flags, void **h)
{
  char f[600]; int fd; (void)fs;
  full(path, f);
  fd = open(f, (int)(flags & 3));
  if (fd < 0) return -errno;
  *h = (void *)(intptr_t)(fd + 1);
  return 0;
}
static int fs_pread(void *fs, void *h, void *b, uint32_t n, uint64_t off) { (void)fs; ssize_t r = pread((int)(intptr_t)h - 1, b, n, (off_t)off); return r < 0 ? -errno : (int)r; }
static int fs_pwrite(void *fs, void *h, const void *b, uint32_t n, uint64_t off) { (void)fs; ssize_t r = pwrite((int)(intptr_t)h - 1, b, n, (off_t)off); return r < 0 ? -errno : (int)r; }
static int fs_close(void *fs, void *h) { (void)fs; close((int)(intptr_t)h - 1); return 0; }
static int fs_create(void *fs, const char *path, unsigned flags, void **h)
{
  char f[600]; int fd; (void)fs;
  full(path, f);
  fd = open(f, O_CREAT | O_EXCL | (int)(flags & 3), 0644);
  if (fd < 0) return -errno;
  *h = (void *)(intptr_t)(fd + 1);
  return 0;
}
static int fs_mkdir(void *fs, const char *path) { char f[600]; (void)fs; full(path, f); return mkdir(f, 0755) == 0 ? 0 : -errno; }
static int fs_unlink(void *fs, const char *path, bool dir) { char f[600]; (void)fs; full(path, f); return (dir ? rmdir(f) : unlink(f)) == 0 ? 0 : -errno; }
static int fs_rename(void *fs, const char *a, const char *b) { char f[600], g[600]; (void)fs; full(a, f); full(b, g); return rename(f, g) == 0 ? 0 : -errno; }
static int fs_truncate(void *fs, const char *path, uint64_t size) { char f[600]; (void)fs; full(path, f); return truncate(f, (off_t)size) == 0 ? 0 : -errno; }
static int fs_sync(void *fs, void *h) { (void)fs; (void)h; return 0; }
static const p9fs_ops_t ops = { fs_stat, fs_readdir, fs_open, fs_pread, fs_pwrite, fs_close, fs_create, fs_mkdir, fs_unlink, fs_rename, fs_truncate, fs_sync };

/* --- a client -------------------------------------------------------------------------------- */
static uint8_t q[70000], a[70000];
static size_t qn;
static void put8(uint8_t x) { q[qn++] = x; }
static void put16(uint16_t x) { put8((uint8_t)x); put8((uint8_t)(x >> 8)); }
static void put32(uint32_t x) { put16((uint16_t)x); put16((uint16_t)(x >> 16)); }
static void put64(uint64_t x) { put32((uint32_t)x); put32((uint32_t)(x >> 32)); }
static void putstr(const char *s) { put16((uint16_t)strlen(s)); for (; *s; s++) put8((uint8_t)*s); }
static void begin(uint8_t type, uint16_t tag) { qn = 4; put8(type); put16(tag); }
static size_t send_it(p9srv_t *s)
{
  q[0] = (uint8_t)qn; q[1] = (uint8_t)(qn >> 8); q[2] = (uint8_t)(qn >> 16); q[3] = (uint8_t)(qn >> 24);
  return p9_handle(s, q, qn, a, sizeof a);
}
static uint32_t g32(size_t at) { return a[at] | a[at + 1] << 8 | a[at + 2] << 16 | (uint32_t)a[at + 3] << 24; }
static uint64_t g64(size_t at) { return g32(at) | (uint64_t)g32(at + 4) << 32; }
static int ty(void) { return a[4]; }
static int errno_of(void) { return ty() == 7 ? (int)g32(7) : 0; }

static void version(p9srv_t *s) { begin(100, 0xFFFF); put32(131072); putstr("9P2000.L"); send_it(s); }
static int attach(p9srv_t *s, uint32_t fid) { begin(104, 1); put32(fid); put32(~0u); putstr("u"); putstr(""); put32(0); send_it(s); return ty(); }
static int walk(p9srv_t *s, uint32_t fid, uint32_t nf, const char *a1, const char *a2)
{
  begin(110, 2); put32(fid); put32(nf); put16((uint16_t)((a1 != NULL) + (a2 != NULL)));
  if (a1) putstr(a1);
  if (a2) putstr(a2);
  send_it(s);
  return ty();
}

int main(void)
{
  p9srv_t *s = calloc(1, sizeof *s);
  char cmd[600];
  snprintf(root, sizeof root, "/tmp/p9test.%d", getpid());
  snprintf(cmd, sizeof cmd, "rm -rf %s; mkdir -p %s/dir/sub; echo hello > %s/hello.txt; echo deep > %s/dir/sub/deep,ffd", root, root, root, root);
  if (system(cmd)) {}
  p9_init(s, &ops, NULL, false);

  version(s);
  CHECK(ty() == 101 && g32(7) == 65536 && !memcmp(a + 13, "9P2000.L", 8), "version: msize %u", g32(7));
  begin(100, 0xFFFF); put32(8192); putstr("9P2000"); send_it(s);
  CHECK(ty() == 101 && !memcmp(a + 13, "unknown", 7), "plain 9P2000 refused");
  version(s);
  CHECK(attach(s, 1) == 105, "attach");
  CHECK(attach(s, 1) == 7, "attach to a used fid is an error");

  /* getattr */
  begin(24, 3); put32(1); put64(0x7ff); send_it(s);
  CHECK(ty() == 25 && (g32(4 + 3 + 8 + 13) & 040000), "getattr of the root is a directory");

  /* walk and read a file */
  CHECK(walk(s, 1, 2, "hello.txt", NULL) == 111 && a[7] == 1, "walk hello.txt");
  begin(12, 4); put32(2); put32(0); send_it(s);
  CHECK(ty() == 13, "lopen");
  begin(116, 5); put32(2); put64(0); put32(100); send_it(s);
  CHECK(ty() == 117 && g32(7) == 6 && !memcmp(a + 11, "hello\n", 6), "read");
  begin(116, 5); put32(2); put64(3); put32(100); send_it(s);
  CHECK(g32(7) == 3 && !memcmp(a + 11, "lo\n", 3), "read at an offset");
  begin(116, 5); put32(2); put64(100); put32(100); send_it(s);
  CHECK(ty() == 117 && g32(7) == 0, "read past the end");
  begin(120, 6); put32(2); send_it(s);
  CHECK(ty() == 121, "clunk");
  begin(120, 6); put32(2); send_it(s);
  CHECK(ty() == 7 && errno_of() == 9, "clunk of a clunked fid: EBADF");

  /* errors in walk */
  CHECK(walk(s, 1, 3, "nothing", NULL) == 7 && errno_of() == 2, "walk to a missing name: ENOENT");
  CHECK(walk(s, 1, 3, "dir", "missing") == 111 && a[7] == 1, "a partial walk returns the qids it got");
  begin(24, 3); put32(3); put64(0x7ff); send_it(s);
  CHECK(ty() == 7, "the new fid of a partial walk is not made");
  CHECK(walk(s, 1, 3, "..", "..") == 111 && a[7] == 2, "walks above the root stay at the root");
  begin(120, 6); put32(3); send_it(s);
  CHECK(walk(s, 1, 3, "dir", "sub") == 111 && a[7] == 2, "walk dir/sub");
  CHECK(walk(s, 3, 4, "deep,ffd", NULL) == 111, "typed names pass through to the file operations");
  begin(120, 6); put32(4); send_it(s);

  /* readdir of the root: ., .., dir, hello.txt */
  CHECK(walk(s, 1, 5, NULL, NULL) == 111, "clone");
  begin(12, 4); put32(5); put32(0); send_it(s);
  CHECK(ty() == 13, "open dir");
  begin(40, 7); put32(5); put64(0); put32(4096); send_it(s);
  CHECK(ty() == 41, "readdir type");
  if (ty() == 41) {
    uint32_t n = g32(7); size_t at = 11; int count = 0; int saw_dir = 0, saw_hello = 0; uint64_t last = 0;
    while (at < 11 + n) {
      uint16_t nl = (uint16_t)(a[at + 22] | a[at + 23] << 8); char nm[64] = {0};
      memcpy(nm, a + at + 24, nl);
      saw_dir += !strcmp(nm, "dir"); saw_hello += !strcmp(nm, "hello.txt");
      last = g64(at + 13); count++; at += 24 + nl;
    }
    CHECK(count == 4 && saw_dir && saw_hello, "readdir: %d entries", count);
    begin(40, 7); put32(5); put64(last); put32(4096); send_it(s);
    CHECK(g32(7) == 0, "readdir at the end gives nothing");
    begin(40, 7); put32(5); put64(2); put32(40); send_it(s);                   /* room for one entry only */
    CHECK(g32(7) > 0 && g32(7) < 40, "readdir with little room returns what fits: %u", g32(7));
  }
  begin(120, 6); put32(5); send_it(s);

  /* create, write, read back, truncate, rename, unlink */
  CHECK(walk(s, 1, 6, "dir", NULL) == 111, "walk dir");
  begin(14, 8); put32(6); putstr("new.txt"); put32(2); put32(0644); put32(0); send_it(s);
  CHECK(ty() == 15, "lcreate");
  begin(118, 9); put32(6); put64(0); put32(5); for (int i = 0; i < 5; i++) put8((uint8_t)"abcde"[i]); send_it(s);
  CHECK(ty() == 119 && g32(7) == 5, "write");
  snprintf(cmd, sizeof cmd, "grep -q abcde %s/dir/new.txt", root);
  CHECK(system(cmd) == 0, "the file is on disc");
  begin(26, 10); put32(6); put32(8); put32(0); put32(0); put32(0); put64(2); put64(0); put64(0); put64(0); put64(0); send_it(s);
  CHECK(ty() == 27, "setattr (truncate)");
  begin(120, 6); put32(6); send_it(s);
  begin(72, 11); put32(1); putstr("made"); put32(0755); put32(0); send_it(s);
  CHECK(ty() == 73, "mkdir");
  CHECK(walk(s, 1, 6, "dir", NULL) == 111, "walk dir");
  begin(74, 12); put32(6); putstr("new.txt"); put32(1); putstr("renamed.txt"); send_it(s);
  CHECK(ty() == 75, "renameat");
  snprintf(cmd, sizeof cmd, "test -f %s/renamed.txt && test \"$(stat -c %%s %s/renamed.txt)\" = 2", root, root);
  CHECK(system(cmd) == 0, "renamed and truncated");
  begin(76, 13); put32(1); putstr("renamed.txt"); put32(0); send_it(s);
  CHECK(ty() == 77, "unlinkat");
  begin(76, 13); put32(1); putstr("made"); put32(0x200); send_it(s);
  CHECK(ty() == 77, "unlinkat of a directory");
  begin(76, 13); put32(1); putstr("dir"); put32(0x200); send_it(s);
  CHECK(ty() == 7 && errno_of() == 39, "rmdir of a full directory: ENOTEMPTY");
  begin(14, 8); put32(6); putstr("../escape"); put32(2); put32(0644); put32(0); send_it(s);
  CHECK(ty() == 7 && errno_of() == 22 , "a create with a slash in the name is refused");
  begin(8, 14); put32(1); send_it(s);
  CHECK(ty() == 9, "statfs");
  begin(30, 15); put32(1); put32(2); putstr("user.x"); send_it(s);
  CHECK(ty() == 7, "xattrwalk answers with an error, not a hang");
  begin(250, 16); send_it(s);
  CHECK(ty() == 7 && errno_of() == 38, "an unknown request: ENOSYS");

  /* a read-only share */
  p9_init(s, &ops, NULL, true);
  version(s); attach(s, 1);
  begin(72, 11); put32(1); putstr("nope"); put32(0755); put32(0); send_it(s);
  CHECK(ty() == 7 && errno_of() == 30, "mkdir on a read-only share: EROFS");
  CHECK(walk(s, 1, 2, "hello.txt", NULL) == 111, "walk");
  begin(12, 4); put32(2); put32(1); send_it(s);
  CHECK(ty() == 7 && errno_of() == 30, "open for writing on a read-only share: EROFS");
  begin(12, 4); put32(2); put32(0); send_it(s);
  CHECK(ty() == 13, "open for reading is fine");

  /* a large read goes through in one piece */
  p9_init(s, &ops, NULL, false);
  snprintf(cmd, sizeof cmd, "head -c 200000 /dev/urandom > %s/big.bin", root);
  if (system(cmd)) {}
  version(s); attach(s, 1);
  walk(s, 1, 2, "big.bin", NULL);
  begin(12, 4); put32(2); put32(0); send_it(s);
  begin(116, 5); put32(2); put64(1000); put32(60000); send_it(s);
  CHECK(ty() == 117 && g32(7) == 60000, "a 60000-byte read: %u", g32(7));

  /* random and truncated requests: no crash, no overrun */
  {
    uint32_t seed = 12345;
    for (int i = 0; i < 200000; i++) {
      size_t n = (seed = seed * 1103515245 + 12345) % 80;
      for (size_t k = 0; k < n; k++) q[k] = (uint8_t)(seed = seed * 1103515245 + 12345) >> 16;
      if (n > 7 && (i & 1)) { q[4] = (uint8_t)(6 + (i * 7) % 130); q[0] = (uint8_t)n; q[1] = q[2] = q[3] = 0; }
      (void)p9_handle(s, q, n, a, sizeof a);
      if (i % 5000 == 0) { p9_init(s, &ops, NULL, false); version(s); attach(s, 1); }
    }
  }
  p9_reset(s);
  snprintf(cmd, sizeof cmd, "rm -rf %s", root);
  if (system(cmd)) {}
  free(s);
  printf("p9test: %s (%d failures)\n", fails == 0 ? "PASSED" : "FAILED", fails);
  return fails != 0;
}
