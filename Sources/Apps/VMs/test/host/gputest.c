/* gputest.c: host test of c.vgpu: the 2D command set on a fake guest memory, the scanout and its
 * pixel formats, error replies, fences, and random requests under the sanitisers. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "vgpu.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

#define RAM_BASE 0x40000000ull
static uint8_t *ram;
static size_t ram_size = 64u << 20;
static bool rd(void *ctx, uint64_t addr, void *buf, size_t n)
{
  (void)ctx;
  if (addr < RAM_BASE || addr - RAM_BASE + n > ram_size) return false;
  memcpy(buf, ram + (addr - RAM_BASE), n);
  return true;
}

static uint8_t q[VGPU_REQ_MAX + 64], a[1024];
static size_t qn;
static void p32(uint32_t x) { q[qn++] = (uint8_t)x; q[qn++] = (uint8_t)(x >> 8); q[qn++] = (uint8_t)(x >> 16); q[qn++] = (uint8_t)(x >> 24); }
static void p64(uint64_t x) { p32((uint32_t)x); p32((uint32_t)(x >> 32)); }
static uint32_t g32(size_t at) { return a[at] | a[at + 1] << 8 | a[at + 2] << 16 | (uint32_t)a[at + 3] << 24; }
static void hdr(uint32_t type, uint32_t flags, uint64_t fence) { qn = 0; p32(type); p32(flags); p64(fence); p32(0); p32(0); }
static uint32_t go(vgpu_t *g) { size_t n = vgpu_command(g, q, qn, a, sizeof a); CHECK(n >= 24, "reply length %zu", n); return g32(0); }

static uint32_t create(vgpu_t *g, uint32_t id, uint32_t fmt, uint32_t w, uint32_t h) { hdr(0x101, 0, 0); p32(id); p32(fmt); p32(w); p32(h); return go(g); }
static uint32_t attach(vgpu_t *g, uint32_t id, uint64_t base, uint32_t pages, uint32_t stride_pages)
{
  hdr(0x106, 0, 0); p32(id); p32(pages);
  for (uint32_t i = 0; i < pages; i++) { p64(base + (uint64_t)i * 4096 * stride_pages); p32(4096); p32(0); }
  return go(g);
}
static uint32_t scanout(vgpu_t *g, uint32_t id, uint32_t x, uint32_t y, uint32_t w, uint32_t h) { hdr(0x103, 0, 0); p32(x); p32(y); p32(w); p32(h); p32(0); p32(id); return go(g); }

int main(void)
{
  vgpu_t *g = calloc(1, sizeof *g);
  uint8_t *row = malloc(4096 * 4);
  unsigned w, h, gen;

  ram = calloc(1, ram_size);
  vgpu_init(g, 800, 600);

  hdr(0x100, 0, 0);
  CHECK(go(g) == 0x1101 && g32(24 + 8) == 800 && g32(24 + 12) == 600 && g32(24 + 16) == 1 && g32(24 + 24 + 16) == 0, "display info");
  CHECK(!vgpu_scanout(g, &w, &h, &gen), "no scanout yet");

  /* a 64 x 32 resource over scattered pages (every other page), as DRM would make for shmem */
  CHECK(create(g, 1, 2, 64, 32) == 0x1100, "create");
  CHECK(create(g, 1, 2, 64, 32) == 0x1203, "creating it twice: invalid resource id");
  CHECK(create(g, 2, 99, 64, 32) == 0x1205, "unknown format");
  CHECK(create(g, 3, 2, 0, 32) == 0x1205, "zero width");
  CHECK(create(g, 0, 2, 8, 8) == 0x1203, "resource 0");
  CHECK(scanout(g, 1, 0, 0, 64, 32) == 0x1100, "scanout of a resource with no backing is accepted (as qemu does)");
  CHECK(attach(g, 1, RAM_BASE + 0x100000, 8, 2) == 0x1100, "attach 8 scattered pages (8192 bytes: 64*32*4)");
  for (int p = 0; p < 8; p++)
    for (int i = 0; i < 4096; i += 4) {                               /* pixel (x,y): B = x, G = y, R = 0x55 */
      unsigned px = (unsigned)(p * 4096 + i) / 4, x = px % 64, y = px / 64;
      uint8_t *at = ram + 0x100000 + (size_t)p * 8192 + i;
      at[0] = (uint8_t)x; at[1] = (uint8_t)y; at[2] = 0x55; at[3] = 0xEE;
    }
  hdr(0x105, 0, 0); p32(0); p32(0); p32(64); p32(32); p64(0); p32(1); p32(0);
  CHECK(go(g) == 0x1100, "transfer");
  hdr(0x105, 0, 0); p32(60); p32(0); p32(10); p32(32); p64(0); p32(1); p32(0);
  CHECK(go(g) == 0x1205, "a transfer rectangle outside the resource");
  CHECK(scanout(g, 1, 0, 0, 64, 32) == 0x1100, "set scanout");
  CHECK(vgpu_scanout(g, &w, &h, &gen) && w == 64 && h == 32, "scanout is 64 x 32");
  CHECK(scanout(g, 1, 0, 0, 65, 32) == 0x1205, "scanout larger than the resource");
  CHECK(scanout(g, 9, 0, 0, 8, 8) == 0x1203, "scanout of an unknown resource");
  hdr(0x103, 0, 0); p32(0); p32(0); p32(8); p32(8); p32(1); p32(1);
  CHECK(go(g) == 0x1202, "scanout id 1: invalid scanout");
  {
    unsigned before = g->flushes;
    hdr(0x104, 0, 0); p32(0); p32(0); p32(64); p32(32); p32(1); p32(0);
    CHECK(go(g) == 0x1100 && g->flushes == before + 1, "flush counts");
  }
  CHECK(vgpu_rows(g, rd, NULL, 0, 32, row) == true, "rows");
  {
    uint8_t *all = malloc(64 * 32 * 4);
    bool ok = vgpu_rows(g, rd, NULL, 0, 32, all);
    for (int y = 0; ok && y < 32; y++)
      for (int x = 0; x < 64; x++) {
        uint8_t *p = all + (y * 64 + x) * 4;
        if (p[0] != x || p[1] != y || p[2] != 0x55) { CHECK(0, "pixel %d,%d = %02x %02x %02x", x, y, p[0], p[1], p[2]); ok = false; break; }
      }
    free(all);
  }
  /* a sub-rectangle scanout: x 8 y 4, 16 x 8 */
  CHECK(scanout(g, 1, 8, 4, 16, 8) == 0x1100, "sub-rectangle scanout");
  CHECK(vgpu_rows(g, rd, NULL, 2, 3, row) && row[0] == 8 && row[1] == 6 && row[16 * 4] == 8 && row[16 * 4 + 1] == 7, "rows of a sub-rectangle");
  CHECK(!vgpu_rows(g, rd, NULL, 8, 1, row), "rows past the scanout");

  /* formats */
  CHECK(create(g, 2, 67, 4, 4) == 0x1100 && attach(g, 2, RAM_BASE + 0x200000, 1, 1) == 0x1100, "R8G8B8A8 resource");
  { uint8_t *p = ram + 0x200000; p[0] = 0x11; p[1] = 0x22; p[2] = 0x33; p[3] = 0x44; }
  CHECK(scanout(g, 2, 0, 0, 4, 4) == 0x1100 && vgpu_rows(g, rd, NULL, 0, 1, row) && row[0] == 0x33 && row[1] == 0x22 && row[2] == 0x11, "R8G8B8A8 as B G R: %02x %02x %02x", row[0], row[1], row[2]);
  CHECK(create(g, 3, 4, 4, 4) == 0x1100 && attach(g, 3, RAM_BASE + 0x300000, 1, 1) == 0x1100, "X8R8G8B8 resource");
  { uint8_t *p = ram + 0x300000; p[0] = 0xEE; p[1] = 0x11; p[2] = 0x22; p[3] = 0x33; }
  CHECK(scanout(g, 3, 0, 0, 4, 4) == 0x1100 && vgpu_rows(g, rd, NULL, 0, 1, row) && row[0] == 0x33 && row[1] == 0x22 && row[2] == 0x11, "X8R8G8B8 as B G R");

  /* fences */
  hdr(0x104, 1, 0x1122334455667788ull); p32(0); p32(0); p32(4); p32(4); p32(2); p32(0);
  CHECK(go(g) == 0x1100 && g32(4) == 1 && g32(8) == 0x55667788 && g32(12) == 0x11223344, "the fence id comes back");

  /* detach, unref */
  hdr(0x107, 0, 0); p32(3); p32(0);
  CHECK(go(g) == 0x1100 && g->res[2].count == 0, "detach");
  hdr(0x102, 0, 0); p32(3); p32(0);
  CHECK(go(g) == 0x1100 && !vgpu_scanout(g, &w, &h, &gen), "unref of the scanout's resource turns it off");
  hdr(0x102, 0, 0); p32(3); p32(0);
  CHECK(go(g) == 0x1203, "unref twice");

  /* the pool is compacted when a resource's backing goes */
  create(g, 5, 2, 8, 8); create(g, 6, 2, 8, 8);
  attach(g, 5, RAM_BASE, 4, 2); attach(g, 6, RAM_BASE + 0x500000, 4, 2);
  { uint32_t used = g->pool_used; hdr(0x107, 0, 0); p32(5); p32(0); go(g); CHECK(g->pool_used < used, "pool shrinks"); }
  { uint8_t *p = ram + 0x500000; p[0] = 0x7A; }
  scanout(g, 6, 0, 0, 8, 8);
  CHECK(vgpu_rows(g, rd, NULL, 0, 1, row) && row[0] == 0x7A, "resource 6 still reads its own pages after 5's entries were dropped");

  /* a mode change raises the event */
  g->events = 0;
  vgpu_set_mode(g, 1024, 768);
  CHECK(g->events == 1, "event on a mode change");
  hdr(0x100, 0, 0); CHECK(go(g) == 0x1101 && g32(24 + 8) == 1024 && g32(24 + 12) == 768, "new mode offered");
  vgpu_set_mode(g, 8, 8);
  CHECK(g->mode_w == 1024, "an absurd mode is refused");

  /* cursor commands and unknown ones */
  hdr(0x300, 0, 0); p32(0); p32(1); p32(1); p32(0); p32(0); p32(0); p32(0); p32(0);
  CHECK(go(g) == 0x1100, "update cursor accepted");
  hdr(0x777, 0, 0);
  CHECK(go(g) == 0x1200, "an unknown command: unspec");
  qn = 8; CHECK(vgpu_command(g, q, 8, a, sizeof a) >= 24 && g32(0) == 0x1200, "a short request");

  /* too many entries, and entries beyond the request */
  hdr(0x106, 0, 0); p32(6); p32(100000);
  CHECK(go(g) == 0x1205, "a huge entry count");
  hdr(0x106, 0, 0); p32(6); p32(10); p64(RAM_BASE); p32(4096); p32(0);
  CHECK(go(g) == 0x1205, "an entry count the request does not hold");

  /* random requests */
  {
    uint32_t seed = 777;
    static uint8_t junk[300];
    for (int i = 0; i < 300000; i++) {
      size_t n = (seed = seed * 1103515245 + 12345) % 120;
      for (size_t k = 0; k < n; k++) junk[k] = (uint8_t)((seed = seed * 1103515245 + 12345) >> 16);
      if (n >= 8) { junk[0] = (uint8_t)(i % 14); junk[1] = (i & 1) ? 1 : 3; junk[2] = junk[3] = 0; if (i & 2) junk[1] = 1; }
      (void)vgpu_command(g, junk, n, a, sizeof a);
      (void)vgpu_rows(g, rd, NULL, (unsigned)(i % 50), 3, row);
    }
  }
  free(g); free(ram); free(row);
  printf("gputest: %s (%d failures)\n", fails == 0 ? "PASSED" : "FAILED", fails);
  return fails != 0;
}
