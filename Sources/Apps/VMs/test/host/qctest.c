/* qctest.c: host test of c.qcow2 against qemu-img (Doc.Interface.VMs).  Builds with
 *   gcc -O1 -g -Wall -I../../h -x c ../../c/qcow2 -x c qctest.c -o qctest
 * and runs qemu-img check, convert and snapshot on the images it makes and reads.  Run from a scratch directory. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include "qcow2.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static int f_pread(void *c, void *b, size_t n, uint64_t off)
{
  ssize_t r = pread((int)(intptr_t)c, b, n, (off_t)off);
  if (r < 0) return -1;
  if ((size_t)r < n) memset((char *)b + r, 0, n - (size_t)r);     /* past the end reads as zeros */
  return 0;
}
static int f_pwrite(void *c, const void *b, size_t n, uint64_t off) { return pwrite((int)(intptr_t)c, b, n, (off_t)off) == (ssize_t)n ? 0 : -1; }
static int f_sync(void *c) { return fsync((int)(intptr_t)c); }
static uint64_t f_size(void *c) { struct stat st; fstat((int)(intptr_t)c, &st); return (uint64_t)st.st_size; }
static void f_close(void *c) { close((int)(intptr_t)c); }
static const qfile_ops_t ops = { f_pread, f_pwrite, f_sync, f_size, f_close };

static qfile_t fopen_q(const char *name, int flags)
{
  qfile_t f = { &ops, (void *)(intptr_t)open(name, flags, 0644) };
  return f;
}

static qdisk_t *opener(void *user, const char *name, const char *fmt)
{
  const char *err;
  uint8_t head[8];
  qfile_t f = fopen_q(name, O_RDONLY);
  (void)user;
  if ((intptr_t)f.ctx < 0) return NULL;
  if (fmt != NULL && strcmp(fmt, "raw") == 0) return qraw_open(f, false);
  f_pread(f.ctx, head, 8, 0);
  if (qc_is_qcow2(head, 8)) return qc_open(f, false, opener, user, &err);
  return qraw_open(f, false);
}

static qdisk_t *open_img(const char *name, bool w)
{
  const char *err = NULL;
  qdisk_t *d = qc_open(fopen_q(name, w ? O_RDWR : O_RDONLY), w, opener, NULL, &err);
  if (d == NULL) printf("open %s: %s\n", name, err);
  return d;
}

static uint64_t rng = 88172645463325252ull;
static uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return (uint32_t)(rng >> 11); }

static int sh(const char *fmt, ...)
{
  char cmd[1024];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(cmd, sizeof cmd, fmt, ap);
  va_end(ap);
  return system(cmd);
}
#include <stdarg.h>

/* random writes into disc d and the model */
static void scribble(qdisk_t *d, uint8_t *model, uint64_t size, int n)
{
  static uint8_t buf[300000];
  for (int i = 0; i < n; i++) {
    uint64_t off = ((uint64_t)rnd() * 4096 + rnd() % 4096) % size;
    size_t len = rnd() % 5 == 0 ? 200000 + rnd() % 100000 : 1 + rnd() % 20000;
    if (off + len > size) len = (size_t)(size - off);
    for (size_t k = 0; k < len; k++) buf[k] = (uint8_t)rnd();
    if (d->write(d, off, buf, len) != 0) { CHECK(0, "write at %llu len %zu", (unsigned long long)off, len); return; }
    memcpy(model + off, buf, len);
  }
}

static void compare_disc(qdisk_t *d, const uint8_t *model, uint64_t size, const char *what)
{
  uint8_t *buf = malloc(1 << 20);
  for (uint64_t off = 0; off < size; off += 1 << 20) {
    size_t n = size - off < (1 << 20) ? (size_t)(size - off) : (1 << 20);
    if (d->read(d, off, buf, n) != 0) { CHECK(0, "%s: read at %llu", what, (unsigned long long)off); break; }
    if (memcmp(buf, model + off, n) != 0) {
      size_t k = 0; while (buf[k] == model[off + k]) k++;
      CHECK(0, "%s: data differs at %llu", what, (unsigned long long)(off + k));
      break;
    }
  }
  free(buf);
}

static uint8_t *load_raw(const char *name, uint64_t size)
{
  uint8_t *m = calloc(1, size);
  FILE *f = fopen(name, "rb");
  if (f == NULL) { CHECK(0, "no %s", name); return m; }
  size_t got = fread(m, 1, size, f);
  CHECK(got == size, "%s is %zu not %llu", name, got, (unsigned long long)size);
  fclose(f);
  return m;
}

static void qemu_matches(const char *img, const uint8_t *model, uint64_t size, const char *what)
{
  CHECK(sh("qemu-img check %s >check.out 2>&1", img) == 0, "%s: qemu-img check failed (see check.out)", what);
  if (sh("qemu-img check %s >check.out 2>&1", img) != 0) { sh("cat check.out | head -20"); }
  CHECK(sh("qemu-img convert -O raw %s conv.raw", img) == 0, "%s: convert", what);
  uint8_t *m = load_raw("conv.raw", size);
  CHECK(memcmp(m, model, size) == 0, "%s: qemu-img reads different data", what);
  free(m);
}

#define MB (1024ull * 1024)

static void test_ours_to_qemu(void)
{
  uint64_t size = 70 * MB + 12288;
  uint8_t *model = calloc(1, size);
  unlink("a.qcow2");
  qfile_t f = fopen_q("a.qcow2", O_RDWR | O_CREAT | O_TRUNC);
  CHECK(qc_create(f, size, 16, NULL, NULL) == 0, "create");
  close((int)(intptr_t)f.ctx);
  CHECK(sh("qemu-img check a.qcow2 >check.out 2>&1") == 0, "fresh image checks");
  qdisk_t *d = open_img("a.qcow2", true);
  CHECK(d != NULL && d->size == size, "size");
  if (!d) return;
  scribble(d, model, size, 120);
  compare_disc(d, model, size, "ours reads own writes");
  d->flush(d);
  d->close(d);
  qemu_matches("a.qcow2", model, size, "ours->qemu");
  d = open_img("a.qcow2", true);
  compare_disc(d, model, size, "reopened");
  scribble(d, model, size, 60);
  d->close(d);
  qemu_matches("a.qcow2", model, size, "ours->qemu second session");
  free(model);
}

static void test_qemu_to_ours(void)
{
  uint64_t size = 40 * MB;
  uint8_t *model = calloc(1, size);
  sh("rm -f b.qcow2; qemu-img create -q -f qcow2 b.qcow2 40M");
  sh("qemu-io -c 'write -P 0x5a 0 1M' -c 'write -P 0x77 7M 3M' -c 'write -P 0x31 39M 1M' b.qcow2 >/dev/null");
  memset(model, 0x5a, 1 * MB); memset(model + 7 * MB, 0x77, 3 * MB); memset(model + 39 * MB, 0x31, 1 * MB);
  qdisk_t *d = open_img("b.qcow2", true);
  if (!d) return;
  compare_disc(d, model, size, "qemu-made image read by ours");
  scribble(d, model, size, 40);
  d->close(d);
  qemu_matches("b.qcow2", model, size, "qemu-made then ours wrote");
  free(model);
}

static void test_compressed(void)
{
  uint64_t size = 24 * MB;
  FILE *f = fopen("c.raw", "wb");
  uint8_t *model = calloc(1, size);
  for (uint64_t i = 0; i < size; i++) model[i] = (i / 1000) % 7 == 0 ? (uint8_t)(i * 31) : (uint8_t)((i / 64) & 3);
  for (uint64_t i = 4 * MB; i < 5 * MB; i++) model[i] = (uint8_t)rnd();         /* incompressible: stays plain */
  fwrite(model, 1, size, f); fclose(f);
  CHECK(sh("rm -f c.qcow2; qemu-img convert -c -f raw -O qcow2 c.raw c.qcow2") == 0, "convert -c");
  qdisk_t *d = open_img("c.qcow2", true);
  if (!d) return;
  compare_disc(d, model, size, "compressed clusters");
  scribble(d, model, size, 50);                                                  /* partial writes into compressed clusters */
  compare_disc(d, model, size, "compressed then written");
  d->close(d);
  qemu_matches("c.qcow2", model, size, "compressed then written, by qemu");
  free(model);
}

static void test_backing(void)
{
  uint64_t size = 30 * MB;
  uint8_t *model = calloc(1, size), *base = calloc(1, size);
  for (uint64_t i = 0; i < 20 * MB; i++) base[i] = (uint8_t)(i * 7 + (i >> 12));
  FILE *f = fopen("base.raw", "wb"); fwrite(base, 1, 20 * MB, f); fclose(f);          /* the base is 20 MB; the overlay 30 */
  memcpy(model, base, 20 * MB);
  sh("rm -f o1.qcow2; qemu-img create -q -f qcow2 -b base.raw -F raw o1.qcow2 30M");
  qdisk_t *d = open_img("o1.qcow2", true);
  if (!d) return;
  compare_disc(d, model, size, "qemu overlay reads through the backing file");
  scribble(d, model, size, 50);
  d->close(d);
  qemu_matches("o1.qcow2", model, size, "ours wrote an overlay");
  /* an overlay of ours */
  unlink("o2.qcow2");
  qfile_t qf = fopen_q("o2.qcow2", O_RDWR | O_CREAT | O_TRUNC);
  CHECK(qc_create(qf, size, 16, "base.raw", "raw") == 0, "create overlay");
  close((int)(intptr_t)qf.ctx);
  memcpy(model, base, 20 * MB); memset(model + 20 * MB, 0, 10 * MB);
  d = open_img("o2.qcow2", true);
  if (d) {
    CHECK(strcmp(qc_backing_name(d), "base.raw") == 0, "backing name %s", qc_backing_name(d));
    compare_disc(d, model, size, "our overlay reads through the backing file");
    scribble(d, model, size, 50);
    d->close(d);
  }
  qemu_matches("o2.qcow2", model, size, "our overlay by qemu");
  /* a chain: qcow2 on qcow2 */
  sh("rm -f o3.qcow2; qemu-img create -q -f qcow2 -b o2.qcow2 -F qcow2 o3.qcow2 30M");
  d = open_img("o3.qcow2", true);
  if (d) {
    compare_disc(d, model, size, "chain reads");
    scribble(d, model, size, 30);
    d->close(d);
  }
  qemu_matches("o3.qcow2", model, size, "chain by qemu");
  free(model); free(base);
}

static int listsnaps(qdisk_t *d, qc_snapshot_t *s) { return qc_snap_list(d, s, 16); }

static void test_snapshots(void)
{
  uint64_t size = 50 * MB;
  uint8_t *model = calloc(1, size), *snap1 = NULL, *snap2 = NULL;
  qc_snapshot_t sn[16];
  unlink("s.qcow2");
  qfile_t f = fopen_q("s.qcow2", O_RDWR | O_CREAT | O_TRUNC);
  qc_create(f, size, 16, NULL, NULL);
  close((int)(intptr_t)f.ctx);
  qdisk_t *d = open_img("s.qcow2", true);
  if (!d) return;
  scribble(d, model, size, 60);
  CHECK(qc_snap_create(d, "first", 1000) == 0, "snapshot create");
  CHECK(qc_snap_create(d, "first", 1000) != 0, "duplicate name refused");
  snap1 = malloc(size); memcpy(snap1, model, size);
  qemu_matches("s.qcow2", model, size, "after snapshot 1");
  scribble(d, model, size, 60);
  qemu_matches("s.qcow2", model, size, "writes after snapshot 1");
  CHECK(qc_snap_create(d, "second", 2000) == 0, "snapshot 2");
  snap2 = malloc(size); memcpy(snap2, model, size);
  scribble(d, model, size, 40);
  d->close(d);
  CHECK(sh("qemu-img snapshot -l s.qcow2 > snaps.out 2>&1; grep -q first snaps.out && grep -q second snaps.out") == 0, "qemu lists both snapshots");
  qemu_matches("s.qcow2", model, size, "two snapshots, more writes");
  /* qemu reads a snapshot */
  CHECK(sh("qemu-img convert -l first -O raw s.qcow2 snap1.raw") == 0, "convert -l first");
  uint8_t *m = load_raw("snap1.raw", size);
  CHECK(memcmp(m, snap1, size) == 0, "qemu reads snapshot 1 as it was");
  free(m);
  d = open_img("s.qcow2", true);
  CHECK(listsnaps(d, sn) == 2 && strcmp(sn[0].name, "first") == 0 && strcmp(sn[1].name, "second") == 0 && sn[0].date == 1000, "list");
  CHECK(qc_snap_goto(d, "first") == 0, "goto first");
  compare_disc(d, snap1, size, "after goto first");
  d->close(d);
  qemu_matches("s.qcow2", snap1, size, "after goto first, by qemu");
  d = open_img("s.qcow2", true);
  scribble(d, snap1, size, 30);                                                  /* writes after a revert */
  CHECK(qc_snap_goto(d, "2") == 0, "goto second by id");
  compare_disc(d, snap2, size, "after goto second");
  CHECK(qc_snap_delete(d, "first") == 0, "delete first");
  CHECK(listsnaps(d, sn) == 1 && strcmp(sn[0].name, "second") == 0, "one left");
  scribble(d, snap2, size, 30);
  d->close(d);
  qemu_matches("s.qcow2", snap2, size, "after delete, by qemu");
  d = open_img("s.qcow2", true);
  CHECK(qc_snap_delete(d, "second") == 0, "delete second");
  CHECK(listsnaps(d, sn) == 0, "none left");
  d->close(d);
  qemu_matches("s.qcow2", snap2, size, "no snapshots left");
  /* a snapshot made by qemu-img, then ours */
  sh("rm -f t.qcow2; qemu-img create -q -f qcow2 t.qcow2 20M; qemu-io -c 'write -P 0x11 0 4M' t.qcow2 >/dev/null; qemu-img snapshot -c qsnap t.qcow2; qemu-io -c 'write -P 0x22 1M 4M' t.qcow2 >/dev/null");
  d = open_img("t.qcow2", true);
  if (d) {
    uint8_t *tm = calloc(1, 20 * MB);
    memset(tm, 0x11, 4 * MB);
    CHECK(listsnaps(d, sn) == 1 && strcmp(sn[0].name, "qsnap") == 0, "qemu's snapshot listed");
    CHECK(qc_snap_goto(d, "qsnap") == 0, "goto qemu's snapshot");
    compare_disc(d, tm, 20 * MB, "qemu snapshot reverted by ours");
    CHECK(qc_snap_create(d, "ours", 5) == 0, "ours after qemu's");
    d->close(d);
    qemu_matches("t.qcow2", tm, 20 * MB, "mixed snapshots");
    free(tm);
  }
  free(model); free(snap1); free(snap2);
}

static void test_inflate_stored(void)
{
  uint8_t in[] = { 1, 5, 0, 0xfa, 0xff, 'h', 'e', 'l', 'l', 'o' }, out[5];
  CHECK(qc_inflate(in, sizeof in, out, 5) == 0 && memcmp(out, "hello", 5) == 0, "stored block");
  CHECK(qc_inflate(in, sizeof in - 1, out, 5) != 0, "truncated input refused");
}

int main(int argc, char **argv)
{
  (void)argc; (void)argv;
  test_inflate_stored();
  test_ours_to_qemu();
  test_qemu_to_ours();
  test_compressed();
  test_backing();
  test_snapshots();
  printf("qctest: %s (%d failures)\n", fails == 0 ? "PASSED" : "FAILED", fails);
  return fails != 0;
}
