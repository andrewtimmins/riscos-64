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

/* facetest.c: the Font Manager's readers of modern fonts (h.face) on the
 * host, built with AddressSanitizer and UndefinedBehaviorSanitizer.
 *
 *   facetest info FILE...           what each font says it is, and checks
 *   facetest render FILE OUT TEXT PX  TEXT (UTF-8) drawn at PX pixels to
 *                                   the em into a PPM, colour glyphs in
 *                                   colour, kerned
 *   facetest fuzz FILE N SEED       N damaged copies of FILE (bytes
 *                                   flipped, runs zeroed, the file cut
 *                                   short), each opened and every glyph
 *                                   asked for: the sanitizers find any
 *                                   read out of bounds, overflow or leak
 *
 * The Font Manager's own glyph names (Fonts.Encodings.UTF8Full) give a
 * Type 1 font its Unicode, as they do in the module (c.faces). */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "face.h"

static char  (*agl_name)[40];
static uint32_t *agl_code;
static unsigned  agl_count;

static void load_agl(const char *path)
{
  FILE *f = fopen(path, "rb");
  char  line[256];
  unsigned cap = 0;

  if (f == NULL)
    return;
  while (fgets(line, sizeof line, f) != NULL) {
    char    *semi = strchr(line, ';'), *end;
    uint32_t code;

    if (semi == NULL)
      continue;
    code = (uint32_t)strtoul(line, &end, 16);
    if (end != semi)
      continue;
    end = strchr(semi + 1, ';');
    if (end == NULL)
      continue;
    *end = 0;
    if (agl_count == cap) {
      cap = cap ? cap * 2 : 1024;
      agl_name = realloc(agl_name, cap * sizeof *agl_name);
      agl_code = realloc(agl_code, cap * sizeof *agl_code);
    }
    snprintf(agl_name[agl_count], sizeof agl_name[0], "%s", semi + 1);
    agl_code[agl_count++] = code;
  }
  fclose(f);
}

void face_lock(void)
{
}

void face_unlock(void)
{
}

uint32_t face_name_unicode(const char *name)
{
  if (strncmp(name, "uni", 3) == 0 && strlen(name) == 7) {
    char *end;
    unsigned long v = strtoul(name + 3, &end, 16);
    if (*end == 0)
      return (uint32_t)v;
  }
  if (name[0] == 'u' && strlen(name) >= 5 && strlen(name) <= 7) {
    char *end;
    unsigned long v = strtoul(name + 1, &end, 16);
    if (*end == 0)
      return (uint32_t)v;
  }
  for (unsigned i = 0; i < agl_count; i++)
    if (strcmp(agl_name[i], name) == 0)
      return agl_code[i];
  return 0;
}

static uint8_t *load(const char *path, size_t *size)
{
  FILE    *f = fopen(path, "rb");
  uint8_t *d;
  long     n;

  if (f == NULL)
    return NULL;
  fseek(f, 0, SEEK_END);
  n = ftell(f);
  fseek(f, 0, SEEK_SET);
  d = malloc((size_t)n + 1);
  if (fread(d, 1, (size_t)n, f) != (size_t)n) {
    free(d);
    fclose(f);
    return NULL;
  }
  fclose(f);
  *size = (size_t)n;
  return d;
}

static face_t *open_file(const char *path, unsigned index)
{
  size_t      n;
  uint8_t    *d = load(path, &n);
  const char *why = NULL;
  face_t     *f;

  if (d == NULL) {
    fprintf(stderr, "%s: cannot read\n", path);
    return NULL;
  }
  f = face_open(d, n, index, &why);
  if (f == NULL)
    fprintf(stderr, "%s: %s\n", path, why ? why : "?");
  /* A Type 1 font's AFM beside it, as c.faces loads it. */
  if (f != NULL && face_is_type1(f) && strlen(path) > 4) {
    char     afm[1024];
    size_t   an;
    uint8_t *a;

    snprintf(afm, sizeof afm, "%.*safm", (int)(strlen(path) - 3), path);
    if ((a = load(afm, &an)) != NULL) {
      face_type1_afm(f, a, an);
      free(a);
    }
  }
  return f;
}

/* --- outline to coverage ------------------------------------------------------ */

typedef struct {
  double  *x, *y;
  unsigned n, cap;
  unsigned *start, paths, pcap;
  double   cx, cy;
} poly_t;

static void poly_add(poly_t *p, double x, double y)
{
  if (p->n == p->cap) {
    p->cap = p->cap ? p->cap * 2 : 1024;
    p->x = realloc(p->x, p->cap * sizeof *p->x);
    p->y = realloc(p->y, p->cap * sizeof *p->y);
  }
  p->x[p->n] = x;
  p->y[p->n] = y;
  p->n++;
}

static void poly_sink(void *ctx, int type, const int32_t x[3], const int32_t y[3])
{
  poly_t *p = ctx;

  if (type == 1) {
    if (p->paths == p->pcap) {
      p->pcap = p->pcap ? p->pcap * 2 : 64;
      p->start = realloc(p->start, (p->pcap + 1) * sizeof *p->start);
    }
    p->start[p->paths++] = p->n;
    poly_add(p, x[0], y[0]);
    p->cx = x[0];
    p->cy = y[0];
  } else if (type == 2) {
    poly_add(p, x[0], y[0]);
    p->cx = x[0];
    p->cy = y[0];
  } else if (type == 3) {
    for (int i = 1; i <= 16; i++) {
      double t = i / 16.0, s = 1 - t;
      poly_add(p, s * s * s * p->cx + 3 * s * s * t * x[0] + 3 * s * t * t * x[1] + t * t * t * x[2],
               s * s * s * p->cy + 3 * s * s * t * y[0] + 3 * s * t * t * y[1] + t * t * t * y[2]);
    }
    p->cx = x[2];
    p->cy = y[2];
  }
}

/* Fill poly (font units, scaled by k, at pen ox, baseline oy, y down in
 * the image) into cov, non-zero winding, 4 by 4 samples a pixel. */
static void fill(poly_t *p, double k, double ox, double oy, float *cov, int w, int h)
{
  if (p->paths == 0)
    return;
  p->start[p->paths] = p->n;
  for (int row = 0; row < h; row++)
    for (int sub = 0; sub < 4; sub++) {
      double sy = row + (sub + 0.5) / 4, xs[4096];
      int    wind[4096], n = 0;

      for (unsigned q = 0; q < p->paths; q++) {
        unsigned a0 = p->start[q], a1 = p->start[q + 1];

        for (unsigned i = a0; i < a1 && n < 4096; i++) {
          unsigned j = i + 1 < a1 ? i + 1 : a0;
          double   y0 = oy - p->y[i] * k, y1 = oy - p->y[j] * k;

          if ((y0 <= sy && y1 > sy) || (y1 <= sy && y0 > sy)) {
            double x0 = ox + p->x[i] * k, x1 = ox + p->x[j] * k;
            xs[n] = x0 + (sy - y0) * (x1 - x0) / (y1 - y0);
            wind[n] = y1 > y0 ? 1 : -1;
            n++;
          }
        }
      }
      for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && xs[j - 1] > xs[j]; j--) {
          double t = xs[j]; xs[j] = xs[j - 1]; xs[j - 1] = t;
          int tw = wind[j]; wind[j] = wind[j - 1]; wind[j - 1] = tw;
        }
      for (int i = 0, c = 0; i < n; i++) {
        int was = c;
        c += wind[i];
        if (was != 0 && i > 0) {
          for (int sx = 0; sx < 4; sx++) {
            for (int px = (int)xs[i - 1]; px <= (int)xs[i] && px < w; px++) {
              double cx = px + (sx + 0.5) / 4;
              if (px >= 0 && cx >= xs[i - 1] && cx < xs[i])
                cov[row * w + px] += 1.0f / 16;
            }
          }
        }
      }
    }
}

static uint32_t utf8(const char **s)
{
  const uint8_t *p = (const uint8_t *)*s;
  uint32_t c = *p++;

  if (c >= 0xF0) { c = (c & 7) << 18 | (p[0] & 63u) << 12 | (p[1] & 63u) << 6 | (p[2] & 63u); p += 3; }
  else if (c >= 0xE0) { c = (c & 15) << 12 | (p[0] & 63u) << 6 | (p[1] & 63u); p += 2; }
  else if (c >= 0xC0) { c = (c & 31) << 6 | (p[0] & 63u); p += 1; }
  *s = (const char *)p;
  return c;
}

static int render(const char *path, const char *out, const char *text, double px)
{
  face_t   *f = open_file(path, 0);
  int       w = 1600, h = (int)(px * 1.6) + 8;
  float    *rgb;
  double    k, pen = 4, base;
  unsigned  prev = 0;
  FILE     *o;

  if (f == NULL)
    return 1;
  k = px / face_upem(f);
  base = px * 1.15 + 2;
  rgb = calloc((size_t)w * h * 3, sizeof *rgb);
  for (int i = 0; i < w * h * 3; i++)
    rgb[i] = 1;
  while (*text) {
    uint32_t c = utf8(&text);
    unsigned g = face_cmap(f, c);
    float   *cov = calloc((size_t)w * h, sizeof *cov);

    if (prev != 0 && g != 0)
      pen += face_kern(f, prev, g) * k;
    {
      unsigned layer, i = 0;
      uint32_t rgba;
      bool     own, coloured = false;
      face_bitmap_t bm;

      while (face_colour_layer(f, g, i++, &layer, &rgba, &own)) {
        poly_t p = { 0 };
        float  r = own ? 0 : (rgba & 255) / 255.0f, gg = own ? 0 : ((rgba >> 8) & 255) / 255.0f,
               b = own ? 0 : ((rgba >> 16) & 255) / 255.0f, a = own ? 1 : (rgba >> 24) / 255.0f;

        coloured = true;
        memset(cov, 0, (size_t)w * h * sizeof *cov);
        face_outline(f, layer, poly_sink, &p);
        fill(&p, k, pen, base, cov, w, h);
        for (int q = 0; q < w * h; q++) {
          float cv = (cov[q] > 1 ? 1 : cov[q]) * a;
          rgb[3 * q] = rgb[3 * q] * (1 - cv) + r * cv;
          rgb[3 * q + 1] = rgb[3 * q + 1] * (1 - cv) + gg * cv;
          rgb[3 * q + 2] = rgb[3 * q + 2] * (1 - cv) + b * cv;
        }
        free(p.x); free(p.y); free(p.start);
      }
      if (!coloured && face_colour_bitmap(f, g, (unsigned)px, &bm)) {
        double s = px / bm.strike;
        coloured = true;
        for (int y = 0; y < (int)(bm.height * s); y++)
          for (int x = 0; x < (int)(bm.width * s); x++) {
            int sx = (int)(x / s), sy = (int)(y / s);
            int dx = (int)(pen + bm.left * s) + x, dy = (int)(base - bm.top * s) + y;
            const uint8_t *q = bm.rgba + 4 * ((size_t)sy * bm.width + sx);
            float a = q[3] / 255.0f;

            if (dx < 0 || dy < 0 || dx >= w || dy >= h)
              continue;
            for (int ch = 0; ch < 3; ch++)
              rgb[3 * (dy * w + dx) + ch] = rgb[3 * (dy * w + dx) + ch] * (1 - a) + q[ch] / 255.0f * a;
          }
        free(bm.rgba);
      }
      if (!coloured) {
        poly_t p = { 0 };

        face_outline(f, g, poly_sink, &p);
        fill(&p, k, pen, base, cov, w, h);
        for (int q = 0; q < w * h; q++) {
          float cv = cov[q] > 1 ? 1 : cov[q];
          for (int ch = 0; ch < 3; ch++)
            rgb[3 * q + ch] *= 1 - cv;
        }
        free(p.x); free(p.y); free(p.start);
      }
    }
    free(cov);
    pen += face_advance(f, g) * k;
    prev = g;
  }
  o = fopen(out, "wb");
  fprintf(o, "P6\n%d %d\n255\n", w, h);
  for (int i = 0; i < w * h * 3; i++)
    fputc((int)(rgb[i] * 255 + 0.5), o);
  fclose(o);
  free(rgb);
  face_close(f);
  return 0;
}

/* --- info ---------------------------------------------------------------------- */

static void count_sink(void *ctx, int type, const int32_t x[3], const int32_t y[3])
{
  (void)type; (void)x; (void)y;
  (*(unsigned *)ctx)++;
}

static int info(const char *path)
{
  size_t   n;
  uint8_t *d = load(path, &n);
  unsigned faces = d ? face_file_faces(d, n) : 0;
  int      bad = 0;

  free(d);
  if (faces == 0)
    faces = 1;
  for (unsigned i = 0; i < faces && i < 4; i++) {
    face_t     *f = open_file(path, i);
    face_info_t fi;
    unsigned    gA, gV, segs = 0, outlined = 0;
    int32_t     box[4];

    if (f == NULL)
      return 1;
    face_info(f, &fi);
    gA = face_cmap(f, 'A');
    gV = face_cmap(f, 'V');
    (void)face_outline(f, face_cmap(f, 'g'), count_sink, &segs);
    for (unsigned g = 0; g < face_glyphs(f); g++) {
      unsigned c = 0;
      if (face_outline(f, g, count_sink, &c))
        outlined++;
    }
    printf("%s[%u]: \"%s\" \"%s\" ps=%s weight=%u%s%s glyphs=%u (%u outlined) upem=%u "
           "A=%u adv=%d kern(A,V)=%d g-segs=%u asc=%d desc=%d cap=%d x=%d colour=%u%s\n",
           path, i, fi.family, fi.style, fi.postscript, fi.weight, fi.bold ? " bold" : "",
           fi.italic ? " italic" : "", face_glyphs(f), outlined, face_upem(f), gA,
           face_advance(f, gA), face_kern(f, gA, gV), segs, fi.ascender, fi.descender,
           fi.cap_height, fi.x_height, face_colour_kind(f), face_symbol(f) ? " symbol" : "");
    if (gA == 0 && !face_symbol(f) && face_colour_kind(f) == 0)
      bad = 1;
    if (gA != 0 && !face_box(f, gA, box))
      bad = 1;
    face_close(f);
  }
  return bad;
}

/* --- fuzz ----------------------------------------------------------------------- */

static uint64_t rng;

static uint32_t rnd(void)
{
  rng ^= rng << 13;
  rng ^= rng >> 7;
  rng ^= rng << 17;
  return (uint32_t)(rng >> 16);
}

static void exercise(uint8_t *d, size_t n)
{
  const char *why;
  face_t     *f = face_open(d, n, rnd() % 2 ? 0 : 1, &why);
  face_info_t fi;
  unsigned    glyphs;
  uint32_t    code = 0;

  if (f == NULL)
    return;
  face_info(f, &fi);
  glyphs = face_glyphs(f);
  for (unsigned i = 0; i < 300; i++) {
    unsigned g = glyphs > 0 ? rnd() % (glyphs + 2) : 0, c = 0, layer;
    int32_t  box[4];
    uint32_t rgba;
    bool     own;
    face_bitmap_t bm;

    (void)face_outline(f, g, count_sink, &c);
    (void)face_box(f, g, box);
    (void)face_advance(f, g);
    (void)face_kern(f, g, rnd() % (glyphs + 2));
    (void)face_cmap(f, rnd() % 0x20000);
    (void)face_glyph_is_colour(f, g);
    for (unsigned k = 0; face_colour_layer(f, g, k, &layer, &rgba, &own) && k < 64; k++)
      (void)face_outline(f, layer, count_sink, &c);
    if (i < 8 && face_colour_bitmap(f, g, 20 + rnd() % 120, &bm))
      free(bm.rgba);
  }
  for (unsigned i = 0; i < 50 && face_cmap_next(f, code, &code); i++)
    code++;
  face_close(f);
}

static int fuzz(const char *path, unsigned runs, unsigned seed)
{
  size_t   n;
  uint8_t *orig = load(path, &n);

  if (orig == NULL)
    return 1;
  rng = 0x9E3779B97F4A7C15ull ^ seed;
  for (unsigned r = 0; r < runs; r++) {
    size_t   m = n;
    uint8_t *d;

    if (rnd() % 8 == 0)
      m = n > 0 ? rnd() % n : 0;          /* cut short */
    d = malloc(m + 1);
    memcpy(d, orig, m);
    {
      unsigned flips = 1 + rnd() % 32;

      for (unsigned i = 0; i < flips && m > 0; i++) {
        size_t at;

        /* Most damage near the front, where the directories are. */
        at = rnd() % 4 ? rnd() % (m < 4096 ? m : 4096) : ((size_t)rnd() << 16 ^ rnd()) % m;
        switch (rnd() % 4) {
        case 0: d[at] ^= (uint8_t)(1u << (rnd() % 8)); break;
        case 1: d[at] = (uint8_t)rnd(); break;
        case 2: d[at] = rnd() % 2 ? 0xFF : 0; break;
        default: {
          size_t len = rnd() % 64;
          for (size_t k = 0; k < len && at + k < m; k++)
            d[at + k] = 0;
        }
        }
      }
    }
    exercise(d, m);                       /* face_open takes d */
  }
  free(orig);
  printf("%s: %u damaged copies read\n", path, runs);
  return 0;
}

int main(int argc, char **argv)
{
  int bad = 0;

  load_agl(getenv("AGL") ? getenv("AGL") : "../Resources/UK/Fonts/Encodings/UTF8Full");
  if (argc >= 3 && strcmp(argv[1], "info") == 0) {
    for (int i = 2; i < argc; i++)
      bad |= info(argv[i]);
    return bad;
  }
  if (argc == 6 && strcmp(argv[1], "render") == 0)
    return render(argv[2], argv[3], argv[4], atof(argv[5]));
  if (argc == 5 && strcmp(argv[1], "fuzz") == 0)
    return fuzz(argv[2], (unsigned)atoi(argv[3]), (unsigned)atoi(argv[4]));
  fprintf(stderr, "usage: facetest info FILE... | render FILE OUT TEXT PX | fuzz FILE N SEED\n");
  return 2;
}
