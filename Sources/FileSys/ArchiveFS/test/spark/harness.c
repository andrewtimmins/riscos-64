/*
 * Copyright 2026 RISC OS Developments Ltd
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/* harness.c: c.fmtspark and c.fmtarcfs on the host, over a file in place
 * of FileSwitch's handle.  A tiny core: afs_read, afs_add, afs_stamp and
 * the rest as h.archivefs describes them (not c.tree, which needs the
 * module's SWIs).  Lists the archive's tree, each node's load, exec,
 * attributes, size and method, and writes each file out under outdir
 * (directories as directories, '/' in a RISC OS leaf kept as '/' would
 * not do on the host, so written as '.').
 *
 *   harness [-q] archive [outdir]
 *   harness -Z file.Z size out    (Unix compress data through afs_unlzw)
 *
 * Exit status 0 if every file extracted with its CRC right. */

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "archivefs.h"
#include "lzw.h"

static FILE *archive;

_kernel_oserror *afs_read(afs_image_t *img, uint64_t at, void *to, size_t n)
{
  static _kernel_oserror e = { 1, "Read failed" };
  (void)img;
  if (fseek(archive, (long)at, SEEK_SET) != 0 || fread(to, 1, n, archive) != n)
    return &e;
  return NULL;
}

static _kernel_oserror err_corrupt = { 2, "Archive is damaged" },
                       err_memory = { 3, "Not enough memory" },
                       err_method = { 4, "Unknown compression method" },
                       err_readonly = { 5, "Archive cannot be changed" };
_kernel_oserror *afs_error_corrupt(void) { return &err_corrupt; }
_kernel_oserror *afs_error_memory(void) { return &err_memory; }
_kernel_oserror *afs_error_method(void) { return &err_method; }
_kernel_oserror *afs_error_readonly(void) { return &err_readonly; }

afs_node_t *afs_add(afs_node_t *dir, const char *leaf, unsigned kind)
{
  afs_node_t *n, **tail;
  for (tail = &dir->child; *tail != NULL; tail = &(*tail)->sibling)
    if (strcasecmp((*tail)->name, leaf) == 0)
      return *tail;
  if ((n = calloc(1, sizeof *n)) == NULL || (n->name = strdup(leaf)) == NULL)
    return NULL;
  n->kind = kind;
  n->attr = kind == AFS_FILE ? AFS_ATTR_FILE : 0;
  n->load = 0xFFFFFD00u;
  n->parent = dir;
  *tail = n;
  return n;
}

void afs_leaf_from_archive(const char *leaf, size_t len, char *out, size_t size)
{
  size_t o = 0;
  for (size_t i = 0; i < len && o + 1 < size; i++) {
    char c = leaf[i];
    out[o++] = c == '.' ? '/' : ((unsigned char)c < 32 || c == 127) ? '_' : c;
  }
  out[o] = 0;
}

afs_node_t *afs_add_path(afs_image_t *img, const char *path, unsigned kind)
{
  (void)img; (void)path; (void)kind;
  return NULL;                           /* not used by Spark and ArcFS */
}

void afs_stamp(afs_node_t *n, uint32_t type, int64_t unix_time)
{
  uint64_t cs = (uint64_t)(unix_time + 2208988800ll) * 100u;
  n->load = 0xFFF00000u | ((type & 0xFFFu) << 8) | (uint32_t)((cs >> 32) & 0xFFu);
  n->exec = (uint32_t)cs;
}

uint32_t afs_type_from_name(const char *leaf)
{
  static const struct { const char *ext; uint32_t type; } map[] = {
    { "txt", 0xFFF }, { "doc", 0xFFF }, { "c", 0xFFF }, { "h", 0xFFF },
    { "exe", 0xFD9 }, { "com", 0xFD9 }, { "arc", 0xDDC }, { "zip", 0xA91 },
  };
  const char *dot = strrchr(leaf, '/');
  if (dot != NULL)
    for (size_t i = 0; i < sizeof map / sizeof map[0]; i++)
      if (strcasecmp(dot + 1, map[i].ext) == 0)
        return map[i].type;
  return 0xFFDu;
}

static int failures, files, quiet;
static afs_image_t img;

static void walk(afs_node_t *dir, const char *path, const char *out)
{
  for (afs_node_t *n = dir->child; n != NULL; n = n->sibling) {
    char p[1024], o[1024], hostleaf[256];
    size_t i;
    for (i = 0; n->name[i] != 0 && i + 1 < sizeof hostleaf; i++)
      hostleaf[i] = n->name[i] == '/' ? '.' : n->name[i];
    hostleaf[i] = 0;
    snprintf(p, sizeof p, "%s%s%s", path, *path ? "." : "", n->name);
    snprintf(o, sizeof o, "%s/%s", out, hostleaf);
    if (n->kind == AFS_DIR) {
      if (!quiet)
        printf("D %-40s load %08X exec %08X attr %02X\n", p, n->load, n->exec, n->attr);
      if (*out)
        mkdir(o, 0777);
      walk(n, p, *out ? o : out);
      continue;
    }
    files++;
    uint8_t *data = malloc(n->size ? n->size : 1);
    _kernel_oserror *e = img.format->extract(&img, n, data);
    if (!quiet || e)
      printf("F %-40s load %08X exec %08X attr %02X size %8llu csize %8llu m %3u%s%s\n", p,
             n->load, n->exec, n->attr, (unsigned long long)n->size,
             (unsigned long long)n->csize, n->method & 0xFFu, e ? " ERROR " : "",
             e ? e->errmess : "");
    if (e)
      failures++;
    else if (*out) {
      FILE *f = fopen(o, "wb");
      if (f == NULL || fwrite(data, 1, n->size, f) != n->size)
        failures++;
      if (f)
        fclose(f);
    }
    free(data);
  }
}

int main(int argc, char **argv)
{
  static const afs_format_t *formats[] = { &afs_format_spark, &afs_format_arcfs };
  uint8_t head[8192];
  size_t  n;
  int     a = 1;

  if (argc == 5 && strcmp(argv[1], "-Z") == 0) {
    /* compress(1)'s header: 0x1F 0x9D, then block mode and the width. */
    FILE *f = fopen(argv[2], "rb"), *o;
    size_t size = strtoul(argv[3], NULL, 0), len;
    uint8_t *in = malloc(64u << 20), *out = malloc(size + 1);
    afs_unpack_t u;
    int r;
    if (f == NULL || (len = fread(in, 1, 64u << 20, f)) < 3 || in[0] != 0x1F || in[1] != 0x9D ||
        !(in[2] & 0x80))
      return 2;
    afs_unpack_init(&u, out, size, false);
    r = afs_unlzw(in + 3, len - 3, in[2] & 0x1Fu, &u);
    printf("width %u: result %d, %zu of %zu bytes\n", in[2] & 0x1Fu, r, u.done, size);
    if ((o = fopen(argv[4], "wb")) == NULL || fwrite(out, 1, u.done, o) != u.done)
      return 2;
    fclose(o);
    fclose(f);
    free(in);
    free(out);
    return r != 0 || u.done != size;
  }
  if (a < argc && strcmp(argv[a], "-q") == 0) {
    quiet = 1;
    a++;
  }
  if (a >= argc) {
    fprintf(stderr, "usage: harness [-q] archive [outdir]\n");
    return 2;
  }
  if ((archive = fopen(argv[a], "rb")) == NULL) {
    perror(argv[a]);
    return 2;
  }
  fseek(archive, 0, SEEK_END);
  img.extent = (uint64_t)ftell(archive);
  fseek(archive, 0, SEEK_SET);
  n = fread(head, 1, sizeof head, archive);
  for (size_t i = 0; i < sizeof formats / sizeof formats[0]; i++)
    if (formats[i]->probe(head, n, img.extent)) {
      img.format = formats[i];
      break;
    }
  if (img.format == NULL) {
    printf("%s: not Spark, Arc or ArcFS\n", argv[a]);
    return 3;
  }
  img.root.kind = AFS_DIR;
  img.root.name = "";
  _kernel_oserror *e = img.format->load(&img);
  printf("%s: %s%s%s\n", argv[a], img.format->name, e ? ": load ERROR " : "",
         e ? e->errmess : "");
  if (a + 1 < argc)
    mkdir(argv[a + 1], 0777);
  walk(&img.root, "", a + 1 < argc ? argv[a + 1] : "");
  printf("%d files, %d failed\n", files, failures);
  return e || failures ? 1 : 0;
}
