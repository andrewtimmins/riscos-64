/* mkhd.c: host test of c.adfsimg, c.vmzip and c.rpcdisc: a Risc PC hard disc made from archives as the New VM
 * wizard makes it, to boot with rpcboot -hd and to read back with Tools.adfs.
 *
 *   mkhd [-old] <image> <MB> <name> <zip>[:<strip>[:<into>]]...     (-old: format F, for RISC OS 3.5 to 3.7)
 *
 * e.g. mkhd hd.img 1024 HardDisc4 HardDisc4.5.30.zip:HardDisc4 PlingSystem.zip:!System:!Boot/Resources/!System
 * (the image is made sparse, as the wizard's qcow2 disc is). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "rpcdisc.h"

static int fread_at(void *ctx, void *buf, size_t n, uint64_t off)
{
  FILE *f = ctx;
  return fseeko(f, (off_t)off, SEEK_SET) == 0 && fread(buf, 1, n, f) == n ? 0 : -1;
}

static int fwrite_at(void *ctx, uint64_t off, const void *buf, size_t n)
{
  FILE *f = ctx;
  return fseeko(f, (off_t)off, SEEK_SET) == 0 && fwrite(buf, 1, n, f) == n ? 0 : -1;
}

int main(int argc, char *argv[])
{
  rpcdisc_src_t src[4];
  const char   *why;
  FILE         *out;
  uint64_t      bytes;
  rpcdisc_t    *d;
  int           n = 0, r, steps = 0;
  bool          old = argc > 1 && strcmp(argv[1], "-old") == 0;

  if (old) {
    argv++;
    argc--;
  }

  if (argc < 5 || argc > 8) {
    fprintf(stderr, "mkhd <image> <MB> <name> <zip>[:<strip>[:<into>]]...\n");
    return 2;
  }
  bytes = strtoull(argv[2], NULL, 0) << 20;
  for (int i = 4; i < argc; i++) {
    char       *spec = strdup(argv[i]), *strip = strchr(spec, ':'), *into = NULL;
    FILE       *f;
    vzip_src_t  zs;

    if (strip != NULL) {
      *strip++ = 0;
      into = strchr(strip, ':');
      if (into != NULL)
        *into++ = 0;
    }
    f = fopen(spec, "rb");
    if (f == NULL) {
      perror(spec);
      return 1;
    }
    fseeko(f, 0, SEEK_END);
    zs.pread = fread_at;
    zs.ctx = f;
    zs.size = (uint64_t)ftello(f);
    src[n].zip = vzip_open(zs, &why);
    if (src[n].zip == NULL) {
      fprintf(stderr, "%s: %s\n", spec, why);
      return 1;
    }
    src[n].strip = strip != NULL ? strip : "";
    src[n].into = into != NULL ? into : "";
    printf("mkhd: %s: %zu entries\n", spec, vzip_count(src[n].zip));
    n++;
  }
  out = fopen(argv[1], "w+b");
  if (out == NULL || ftruncate(fileno(out), (off_t)bytes) != 0) {
    perror(argv[1]);
    return 1;
  }
  d = rpcdisc_new(bytes, argv[3], old, fwrite_at, out, src, n, &why);
  if (d == NULL) {
    fprintf(stderr, "mkhd: %s\n", why);
    return 1;
  }
  while ((r = rpcdisc_step(d, 50, &why)) > 0)
    steps++;
  if (r < 0) {
    fprintf(stderr, "mkhd: FAILED: %s\n", why);
    return 1;
  }
  printf("mkhd: %s made in %d steps\n", argv[1], steps);
  rpcdisc_free(d);
  fclose(out);
  for (int i = 0; i < n; i++)
    vzip_close(src[i].zip);
  return 0;
}
