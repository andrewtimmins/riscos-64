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
/* svgpack.c: a theme's SVG pack (svgpack.h) made into a sprite file for one
 * screen.  No floating point here (a module builds this file
 * -mgeneral-regs-only); the drawing is svgraster's, between env->fp_begin
 * and env->fp_end, one entry at a time.
 *
 * What each kind becomes, in the formats the Paper theme's generators
 * wrote as bitmaps until 06/12/2026 (Themes.mkpaper, mkmarks, mktools):
 *
 *   @icon    32 bits a pixel, straight alpha, a RISC OS 5 mode word with
 *            ModeFlags bit 15 and the dpi codes of the screen (0 for one
 *            OS unit a pixel, 1 for two, 2 for four); no mask.  max=<px>
 *            makes the entry the drawing for a sprite no more than that
 *            many pixels across (fewer lines when small); the first entry
 *            of a name that applies is used.  drop= is a soft shadow of
 *            the drawing's own outline under it (mkpaper's Icon.drop):
 *            alpha in thousandths, the offset down and the blur's spread
 *            in thousandths of a 100 per cent pixel.
 *   @tool    8 bits a pixel, each pixel an index into the file's tables
 *            (Desktop.Wimp c.paint, master_table): the base index, then
 *            each layer l<i> drawn alone and its coverage made into
 *            "p<n>" n + 31 x coverage (where it covers more than 2%, and
 *            the pixel is then solid), or "s<n>" n where it covers half.
 *            mask=1 gives a mask of the solid pixels, grow=1 grows it a
 *            pixel all round (the glyph's antialiasing shows over the face
 *            the table gives).  Mode 28 at two OS units a pixel (as
 *            Themes.mktools wrote), else a RISC OS 3.5 mode word.
 *   @table   a tool table: 256 words &00BBGGRR as a 16 x 16 sprite of 32
 *            bits a pixel (Themes.mktools sprite_table), the same whatever
 *            the screen.
 *   @pixels  a pointer: 2 bits a pixel with its palette (OS_SpriteOp 36
 *            takes each colour "& 3"), drawn pixel by pixel; at four OS
 *            units a pixel down, row pairs are merged. */

#include <stdint.h>
#include <string.h>

#include "svgpack.h"
#include "svgraster.h"

#define MAX_LAYERS 8

typedef struct {
  unsigned char *data;
  size_t         used, size;
  unsigned       count;
  int            failed;
  const svgpack_env_t *env;
} out_t;

static int out_need(out_t *o, size_t more)
{
  unsigned char *n;
  size_t         size;

  if (o->used + more <= o->size)
    return 0;
  size = o->size ? o->size * 2 : 65536u;
  while (size < o->used + more)
    size *= 2;
  n = o->env->alloc(size);
  if (n == NULL) {
    o->failed = 1;
    return -1;
  }
  if (o->data != NULL) {
    memcpy(n, o->data, o->used);
    o->env->release(o->data);
  }
  o->data = n;
  o->size = size;
  return 0;
}

static void put32(unsigned char *p, uint32_t v)
{
  p[0] = (unsigned char)v;
  p[1] = (unsigned char)(v >> 8);
  p[2] = (unsigned char)(v >> 16);
  p[3] = (unsigned char)(v >> 24);
}

/* The 44 byte header of a sprite; returns where its image goes. */
static unsigned char *sprite_header(out_t *o, const char *name, size_t body, uint32_t words, uint32_t rows,
                                    uint32_t last_bit, uint32_t image, uint32_t mask, uint32_t mode)
{
  unsigned char *p;
  size_t         i;

  if (out_need(o, 44 + body) != 0)
    return NULL;
  p = o->data + o->used;
  memset(p, 0, 44 + body);
  put32(p, (uint32_t)(44 + body));
  for (i = 0; i < 12 && name[i] > ' '; i++)
    p[4 + i] = (unsigned char)name[i];
  put32(p + 16, words - 1);
  put32(p + 20, rows - 1);
  put32(p + 24, 0);
  put32(p + 28, last_bit);
  put32(p + 32, image);
  put32(p + 36, mask);
  put32(p + 40, mode);
  o->used += 44 + body;
  o->count++;
  return p + 44;
}

/* --- reading the pack ---------------------------------------------------- */

typedef struct {
  const char *p, *end;
} cursor_t;

static int is_space(char c)
{
  return c == ' ' || c == '\t';
}

/* The next word of a header line, into buf. */
static int word(const char **s, const char *end, char *buf, size_t size)
{
  size_t n = 0;

  while (*s < end && is_space(**s))
    (*s)++;
  while (*s < end && !is_space(**s) && **s != '\n' && **s != '\r') {
    if (n + 1 < size)
      buf[n++] = **s;
    (*s)++;
  }
  buf[n] = 0;
  return n != 0;
}

static long number(const char *s)
{
  long v = 0;
  int  neg = 0;

  if (*s == '-') {
    neg = 1;
    s++;
  }
  while (*s >= '0' && *s <= '9')
    v = v * 10 + (*s++ - '0');
  return neg ? -v : v;
}

/* A decimal "1.25" as thousandths, from *s up to a comma or the end. */
static long milli(const char **s)
{
  long v = 0, f = 0, scale = 1000;
  int  neg = 0;

  if (**s == '-') {
    neg = 1;
    (*s)++;
  }
  while (**s >= '0' && **s <= '9')
    v = v * 10 + (*(*s)++ - '0');
  if (**s == '.') {
    (*s)++;
    while (**s >= '0' && **s <= '9') {
      if (scale > 1) {
        scale /= 10;
        f += (**s - '0') * scale;
      }
      (*s)++;
    }
  }
  if (**s == ',')
    (*s)++;
  v = v * 1000 + f;
  return neg ? -v : v;
}

static uint32_t hex_colour(const char **s)
{
  uint32_t v = 0;
  int      n = 0;

  while (n < 6) {
    char c = **s;
    unsigned d;

    if (c >= '0' && c <= '9') d = (unsigned)(c - '0');
    else if (c >= 'a' && c <= 'f') d = (unsigned)(c - 'a' + 10);
    else if (c >= 'A' && c <= 'F') d = (unsigned)(c - 'A' + 10);
    else break;
    v = v << 4 | d;
    n++;
    (*s)++;
  }
  return v;                               /* &RRGGBB */
}

int svgpack_is_pack(const char *pack, size_t len)
{
  return len >= 10 && memcmp(pack, "SVGTheme 1", 10) == 0;
}

/* --- drawing helpers ------------------------------------------------------- */

static unsigned isqrt(unsigned long v)
{
  unsigned long r = 0, b = 1ul << 30;

  while (b > v)
    b >>= 2;
  while (b != 0) {
    if (v >= r + b) {
      v -= r + b;
      r = (r >> 1) + b;
    } else {
      r >>= 1;
    }
    b >>= 2;
  }
  return (unsigned)r;
}

/* One box blur of radius r along rows (step 1) or columns (step w). */
static void box_blur(uint8_t *a, uint8_t *tmp, int w, int h, int r, int horizontal)
{
  int n = horizontal ? w : h, lines = horizontal ? h : w;

  for (int l = 0; l < lines; l++) {
    int step = horizontal ? 1 : w, base = horizontal ? l * w : l;
    long sum = 0;

    for (int i = -r; i <= r; i++)
      if (i >= 0 && i < n)
        sum += a[base + i * step];
    for (int i = 0; i < n; i++) {
      tmp[i] = (uint8_t)(sum / (2 * r + 1));
      if (i + r + 1 < n)
        sum += a[base + (i + r + 1) * step];
      if (i - r >= 0)
        sum -= a[base + (i - r) * step];
    }
    for (int i = 0; i < n; i++)
      a[base + i * step] = tmp[i];
  }
}

/* mkpaper's Icon.drop: the drawing's alpha, times alpha/1000, blurred
 * (three box passes for a Gaussian of that spread), moved down dy pixels
 * and laid under the drawing.  argb is premultiplied. */
static void drop_shadow(uint32_t *argb, uint8_t *sh, uint8_t *tmp, int w, int h, long alpha, long dy_m,
                        long blur_m)
{
  int  dy = (int)((dy_m + 500) / 1000);
  int  r = 1, passes = 3;
  long s2 = blur_m * blur_m;              /* the variance, in millionths of a pixel squared */

  /* A box of radius r adds r(r + 1)/3 to the variance each pass.  A
   * spread under that of three passes of 1 takes fewer passes of 1;
   * above it, three passes of the radius that gives it. */
  if (s2 < 2000000)
    passes = (int)((s2 * 3 + 1000000) / 2000000);
  else
    r = (int)((isqrt((unsigned long)(4 * s2 + 1000000)) + 0u) / 2000u);
  for (int i = 0; i < w * h; i++)
    sh[i] = (uint8_t)(((argb[i] >> 24) * alpha + 500) / 1000);
  if (r > 0)
    for (int pass = 0; pass < passes; pass++) {
      box_blur(sh, tmp, w, h, r, 1);
      box_blur(sh, tmp, w, h, r, 0);
    }
  for (int y = h - 1; y >= 0; y--)
    for (int x = 0; x < w; x++) {
      int      sy = y - dy;
      uint32_t s = sy >= 0 && sy < h ? sh[sy * w + x] : 0, p = argb[y * w + x], a = p >> 24;

      if (s == 0 || a == 255)
        continue;
      a = a + (s * (255 - a) + 127) / 255;      /* black under: colour unchanged */
      argb[y * w + x] = (p & 0x00FFFFFFu) | (a << 24);
    }
}

static uint32_t straight_abgr(uint32_t p)
{
  uint32_t a = p >> 24, r, g, b;

  if (a == 0)
    return 0;
  r = (((p >> 16) & 255) * 255 + a / 2) / a;
  g = (((p >> 8) & 255) * 255 + a / 2) / a;
  b = ((p & 255) * 255 + a / 2) / a;
  if (r > 255) r = 255;
  if (g > 255) g = 255;
  if (b > 255) b = 255;
  return a << 24 | b << 16 | g << 8 | r;
}

static unsigned dpi_code(unsigned os)
{
  return os == 1 ? 0u : os == 4 ? 2u : 1u;
}

static uint32_t ro5_mode(unsigned xos, unsigned yos)
{
  return 0x78000001u | (6u << 20) | 0x8000u | (dpi_code(yos) << 6) | (dpi_code(xos) << 4);
}

static uint32_t new_mode(unsigned type, unsigned xos, unsigned yos)
{
  return 1u | ((180u / xos) << 1) | ((180u / yos) << 14) | (type << 27);
}

/* --- the entries ---------------------------------------------------------------- */

typedef struct {
  char  kind[8], name[16];
  long  w, h;                             /* 100 per cent pixels */
  long  max;                              /* 0: any size */
  long  drop_a, drop_dy, drop_blur;       /* thousandths */
  long  base;
  int   mask, grow;
  int   layers;
  char  layer_mode[MAX_LAYERS];
  int   layer_value[MAX_LAYERS];
  uint32_t pal[4];
} entry_t;

static void parse_header(const char *s, const char *end, entry_t *e)
{
  char buf[160];

  memset(e, 0, sizeof *e);
  word(&s, end, buf, sizeof buf);
  memcpy(e->kind, buf + 1, sizeof e->kind - 1);
  word(&s, end, e->name, sizeof e->name);
  if (strcmp(e->kind, "table") == 0)
    return;
  word(&s, end, buf, sizeof buf);
  e->w = number(buf);
  word(&s, end, buf, sizeof buf);
  e->h = number(buf);
  while (word(&s, end, buf, sizeof buf)) {
    const char *v = strchr(buf, '=');

    if (v == NULL)
      continue;
    v++;
    if (strncmp(buf, "max=", 4) == 0)
      e->max = number(v);
    else if (strncmp(buf, "drop=", 5) == 0) {
      e->drop_a = milli(&v);
      e->drop_dy = milli(&v);
      e->drop_blur = milli(&v);
    } else if (strncmp(buf, "base=", 5) == 0)
      e->base = number(v);
    else if (strncmp(buf, "mask=", 5) == 0)
      e->mask = number(v) != 0;
    else if (strncmp(buf, "grow=", 5) == 0)
      e->grow = number(v) != 0;
    else if (strncmp(buf, "layers=", 7) == 0) {
      while (*v != 0 && e->layers < MAX_LAYERS) {
        e->layer_mode[e->layers] = *v++;
        e->layer_value[e->layers] = (int)number(v);
        e->layers++;
        while (*v != 0 && *v != ',')
          v++;
        if (*v == ',')
          v++;
      }
    } else if (strncmp(buf, "pal=", 4) == 0) {
      for (int i = 0; i < 4; i++) {
        e->pal[i] = hex_colour(&v);
        if (*v == ',')
          v++;
      }
    }
  }
}

/* Names already made, so a later variant of one is passed over. */
typedef struct {
  char   (*names)[16];
  unsigned count, size;
} seen_t;

static int seen(const seen_t *s, const char *name)
{
  for (unsigned i = 0; i < s->count; i++)
    if (strcmp(s->names[i], name) == 0)
      return 1;
  return 0;
}

static long pixels(long v, unsigned os)
{
  return (v * 2 + (long)os - 1) / (long)os;
}

static int draw_icon(out_t *o, const entry_t *e, const char *svg, size_t len, unsigned xos, unsigned yos)
{
  long           pw = pixels(e->w, xos), ph = pixels(e->h, yos);
  size_t         n = (size_t)(pw * ph);
  uint32_t      *argb = o->env->alloc(n * 4);
  uint8_t       *sh = o->env->alloc(n + (size_t)(pw > ph ? pw : ph));
  unsigned char *img;
  int            ok = -1;
  float          dw, dh;

  if (argb == NULL || sh == NULL)
    goto done;
  memset(argb, 0, n * 4);
  if (o->env->fp_begin() == 0) {
    if (svgraster_open(svg, len, o->env->arena, o->env->arena_size, &dw, &dh) == 0) {
      ok = svgraster_draw(NULL, (int)pw, (int)ph, argb);
      svgraster_close();
    }
    o->env->fp_end();
  }
  if (ok != 0)
    goto done;
  if (e->drop_a > 0) {
    /* The spread and offset scale with the sprite: thousandths of a 100
     * per cent pixel, times this screen's pixels to those. */
    long dy = e->drop_dy * ph / e->h, blur = e->drop_blur * pw / e->w;

    drop_shadow(argb, sh, sh + n, (int)pw, (int)ph, e->drop_a, dy, blur);
  }
  img = sprite_header(o, e->name, n * 4, (uint32_t)pw, (uint32_t)ph, 31, 44, 44, ro5_mode(xos, yos));
  if (img == NULL) {
    ok = -1;
    goto done;
  }
  for (size_t i = 0; i < n; i++)
    put32(img + i * 4, straight_abgr(argb[i]));
done:
  if (argb != NULL)
    o->env->release(argb);
  if (sh != NULL)
    o->env->release(sh);
  return ok;
}

static int draw_tool(out_t *o, const entry_t *e, const char *svg, size_t len, unsigned xos, unsigned yos)
{
  long           pw = pixels(e->w, xos), ph = pixels(e->h, yos);
  size_t         n = (size_t)(pw * ph);
  uint32_t      *cov = o->env->alloc(n * 4);
  uint8_t       *idx = o->env->alloc(n), *solid = o->env->alloc(n * 2);
  unsigned char *img;
  int            ok = 0, old_mode = xos == 2 && yos == 2;
  uint32_t       row, mrow, words, image_size, mask_size;
  float          dw, dh;

  if (cov == NULL || idx == NULL || solid == NULL) {
    ok = -1;
    goto done;
  }
  memset(idx, (int)e->base, n);
  memset(solid, e->mask ? 0 : 1, n);
  for (int l = 0; l < e->layers && ok == 0; l++) {
    char id[4] = { 'l', (char)('0' + l), 0, 0 };

    memset(cov, 0, n * 4);
    ok = -1;
    if (o->env->fp_begin() == 0) {
      if (svgraster_open(svg, len, o->env->arena, o->env->arena_size, &dw, &dh) == 0) {
        ok = svgraster_draw(id, (int)pw, (int)ph, cov);
        svgraster_close();
      }
      o->env->fp_end();
    }
    if (ok != 0)
      break;
    for (size_t i = 0; i < n; i++) {
      uint32_t a = cov[i] >> 24;

      if (e->layer_mode[l] == 's') {
        if (a >= 128) {
          idx[i] = (uint8_t)e->layer_value[l];
          solid[i] = 1;
        }
      } else if (a >= 6) {
        uint32_t k = (a * 31 + 127) / 255;

        if (k != 0) {
          idx[i] = (uint8_t)(e->layer_value[l] + (int)k);
          solid[i] = 1;
        }
      }
    }
  }
  if (ok != 0)
    goto done;
  if (e->grow) {
    uint8_t *g = solid + n;

    memcpy(g, solid, n);
    for (long y = 0; y < ph; y++)
      for (long x = 0; x < pw; x++)
        if (solid[y * pw + x])
          for (long dy = -1; dy <= 1; dy++)
            for (long dx = -1; dx <= 1; dx++)
              if (y + dy >= 0 && y + dy < ph && x + dx >= 0 && x + dx < pw)
                g[(y + dy) * pw + x + dx] = 1;
    memcpy(solid, g, n);
  }
  words = (uint32_t)((pw + 3) / 4);
  row = words * 4;
  image_size = row * (uint32_t)ph;
  /* The mask: a byte a pixel with mode 28, as 5.30's tools and mktools
   * have it; one bit a pixel with a RISC OS 3.5 mode word. */
  mrow = old_mode ? row : (uint32_t)(((pw + 31) / 32) * 4);
  mask_size = e->mask ? mrow * (uint32_t)ph : 0;
  img = sprite_header(o, e->name, image_size + mask_size, words, (uint32_t)ph,
                      (uint32_t)((pw * 8 - 1) % 32), 44, 44 + (e->mask ? image_size : 0),
                      old_mode ? 28u : new_mode(4, xos, yos));
  if (img == NULL) {
    ok = -1;
    goto done;
  }
  for (long y = 0; y < ph; y++) {
    memcpy(img + (size_t)y * row, idx + y * pw, (size_t)pw);
    if (e->mask)
      for (long x = 0; x < pw; x++)
        if (solid[y * pw + x]) {
          unsigned char *m = img + image_size + (size_t)y * mrow;

          if (old_mode)
            m[x] = 0xFF;
          else
            m[x / 8] |= (unsigned char)(1u << (x % 8));
        }
  }
done:
  if (cov != NULL) o->env->release(cov);
  if (idx != NULL) o->env->release(idx);
  if (solid != NULL) o->env->release(solid);
  return ok;
}

static int draw_table(out_t *o, const entry_t *e, const char *s, const char *end)
{
  unsigned char *img = sprite_header(o, e->name, 1024, 16, 16, 31, 44, 44,
                                     (6u << 27) | (90u << 14) | (90u << 1) | 1u);

  if (img == NULL)
    return -1;
  for (int i = 0; i < 256; i++) {
    uint32_t c;

    while (s < end && (is_space(*s) || *s == '\n' || *s == '\r'))
      s++;
    if (s >= end)
      return -1;
    c = hex_colour(&s);
    put32(img + i * 4, (c >> 16) | (c & 0xFF00u) | ((c & 0xFFu) << 16));
  }
  return 0;
}

static int draw_pixels(out_t *o, const entry_t *e, const char *s, const char *end, unsigned xos, unsigned yos)
{
  static const int rank[4] = { 0, 1, 3, 2 };   /* mkpaper halve: white wins */
  long           w = e->w, h = e->h, oh = yos > xos ? (h + 1) / 2 : h;
  uint32_t       words = (uint32_t)((w * 2 + 31) / 32), row = words * 4;
  uint8_t        grid[64][64];
  unsigned char *img;

  if (w > 64 || h > 64)
    return -1;
  memset(grid, 0, sizeof grid);
  for (long y = 0; y < h; y++) {
    while (s < end && (*s == '\n' || *s == '\r'))
      s++;
    for (long x = 0; x < w && s < end && *s >= '0' && *s <= '3'; x++)
      grid[y][x] = (uint8_t)(*s++ - '0');
    while (s < end && *s != '\n')
      s++;
  }
  img = sprite_header(o, e->name, 32 + row * (uint32_t)oh, words, (uint32_t)oh, (uint32_t)((w * 2 - 1) % 32),
                      44 + 32, 44 + 32, new_mode(2, xos == 1 ? 1 : 2, yos > xos ? 4 : xos == 1 ? 1 : 2));
  if (img == NULL)
    return -1;
  for (int i = 0; i < 4; i++) {
    uint32_t c = e->pal[i], word = (c >> 16) << 8 | ((c >> 8) & 255) << 16 | (c & 255) << 24;

    put32(img + i * 8, word);
    put32(img + i * 8 + 4, word);
  }
  img += 32;
  for (long y = 0; y < oh; y++)
    for (long x = 0; x < w; x++) {
      int v;

      if (yos > xos) {
        int a = grid[y * 2][x], b = y * 2 + 1 < h ? grid[y * 2 + 1][x] : 0;
        v = rank[a] >= rank[b] ? a : b;
      } else {
        v = grid[y][x];
      }
      img[(size_t)y * row + (size_t)(x * 2 / 8)] |= (unsigned char)(v << ((x * 2) % 8));
    }
  return 0;
}

int svgpack_render(const svgpack_env_t *env, const char *pack, size_t len, unsigned xos, unsigned yos,
                   unsigned char **file, size_t *file_len, svgpack_stats_t *stats)
{
  out_t       o;
  seen_t      done;
  const char *s = pack, *end = pack + len;

  memset(stats, 0, sizeof *stats);
  *file = NULL;
  *file_len = 0;
  if (!svgpack_is_pack(pack, len) || (xos != 1 && xos != 2 && xos != 4) || (yos != 1 && yos != 2 && yos != 4))
    return -1;
  memset(&o, 0, sizeof o);
  o.env = env;
  memset(&done, 0, sizeof done);
  if (out_need(&o, 12) != 0)
    return -1;
  o.used = 12;                            /* count, first, free: filled in at the end */
  while (s < end) {
    const char *line = s, *body, *next;
    entry_t     e;
    int         r = 0;
    size_t      mark;
    unsigned    mark_count;

    while (s < end && *s != '\n')
      s++;
    if (s < end)
      s++;
    if (*line != '@')
      continue;
    body = s;
    /* The body runs to the next line that starts with '@'. */
    next = body;
    while (next < end && !(*next == '@' && (next == body || next[-1] == '\n'))) {
      while (next < end && *next != '\n')
        next++;
      if (next < end)
        next++;
    }
    s = next;
    parse_header(line, body, &e);
    if (e.name[0] == 0 || seen(&done, e.name))
      continue;
    if (strcmp(e.kind, "icon") == 0 || strcmp(e.kind, "tool") == 0 || strcmp(e.kind, "pixels") == 0) {
      long pw = pixels(e.w, xos), ph = pixels(e.h, yos);

      if (e.w <= 0 || e.h <= 0 || e.w > 1024 || e.h > 1024)
        continue;
      if (e.max > 0 && (pw < ph ? pw : ph) > e.max)
        continue;                         /* a small one's drawing, and this is not small */
    }
    mark = o.used;
    mark_count = o.count;
    if (strcmp(e.kind, "icon") == 0)
      r = draw_icon(&o, &e, body, (size_t)(next - body), xos, yos);
    else if (strcmp(e.kind, "tool") == 0)
      r = draw_tool(&o, &e, body, (size_t)(next - body), xos, yos);
    else if (strcmp(e.kind, "table") == 0)
      r = draw_table(&o, &e, body, next);
    else if (strcmp(e.kind, "pixels") == 0)
      r = draw_pixels(&o, &e, body, next, xos, yos);
    else
      continue;
    if (o.failed)
      break;
    if (done.count == done.size) {
      unsigned  size = done.size ? done.size * 2 : 256u;
      char    (*n)[16] = env->alloc(size * 16u);

      if (n == NULL) {
        o.failed = 1;
        break;
      }
      if (done.names != NULL) {
        memcpy(n, done.names, done.count * 16u);
        env->release(done.names);
      }
      done.names = n;
      done.size = size;
    }
    memcpy(done.names[done.count++], e.name, 16);
    if (r != 0) {
      o.used = mark;                      /* nothing of it is kept */
      o.count = mark_count;
      if (stats->failed++ == 0)
        memcpy(stats->first_failed, e.name, sizeof stats->first_failed);
    } else {
      stats->sprites++;
    }
  }
  if (done.names != NULL)
    env->release(done.names);
  if (o.failed) {
    if (o.data != NULL)
      env->release(o.data);
    return -1;
  }
  put32(o.data, o.count);
  put32(o.data + 4, 16);
  put32(o.data + 8, (uint32_t)(o.used + 4));
  *file = o.data;
  *file_len = o.used;
  return 0;
}
