/* Copyright 2026 RISC OS Developments Ltd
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

/* riscosfonts: the RISC OS outline fonts (Homerton, Trinity, Corpus and
 * the rest the Font Manager lists) written out as OpenType for the Linux
 * programs' fontconfig, by !UnixGUI's launcher, into the person's cache:
 *
 *   riscosfonts <directory> [-skip Family]...
 *
 * Each face whose files are RISC OS Outlines (a font file from elsewhere,
 * TrueType or OpenType, is not converted) becomes <identifier>.otf, the
 * identifier's dots made dashes.  A face already written is written again
 * only when its Outlines file has changed (its load and execution
 * addresses and length, kept in <directory>/index); a face gone has its
 * file removed.  Prints the number of faces written, kept and removed.
 * "riscosfonts -test <identifier>" reads one face and prints a few of
 * its characters' advances and boxes, writing nothing.
 *
 * Read through the Font Manager's published interface alone, so every
 * kind of RISC OS font it reads is read the same way:
 *   - Font_ListFonts (R2 bit 16) for the identifiers;
 *   - Font_FindFont "\F<id>\EUTF8" at 1000 points, 72 dpi, so a
 *     character is asked for by its Unicode code point;
 *   - Font_SwitchOutputToBuffer then Font_Paint, one character at a time:
 *     its outline as a Draw path object, in Draw units (s.Fonts02,
 *     paintbuffer; our c.paint, buffer_char), exactly the font's design
 *     outline scaled; the path's style word says even-odd or non-zero;
 *   - Font_ScanString for its advance, in millipoints.
 * A code point the font has no character for gives no path, and the same
 * advance as one surely missing (U+E000), and is left out.
 *
 * Written as OpenType with a CFF table (Type 2 charstrings), not as
 * Type 1: Pango since 1.44 shapes with HarfBuzz and shows no Type 1
 * font, and CFF keeps RISC OS's cubic curves exactly, which TrueType's
 * quadratic ones would not.  1000 units to the em.  The contours of an
 * even-odd font are turned so that each one nested inside an odd number
 * of others runs the other way, as non-zero filling (CFF's) needs.
 *
 * Names: family from the identifier's first part ("Homerton"), style
 * from the rest ("Medium.Oblique" -> "Oblique": RISC OS's Medium is the
 * regular weight); weight and italic from the style's words. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "riscos.h"
#include "swinums.h"

#define OS_File             0x08
#define OS_ReadVarVal       0x23
#define OS_ReadModeVariable 0x35

#define SIZE16      16000                  /* 1000 points, in 1/16 point */
#define DPI         72
#define UPM         1000
#define MAX_GLYPHS  4096
#define PATH_BYTES  (256 * 1024)

/* --- SWIs ------------------------------------------------------------- */

static bool swi(unsigned long n, long r[10])
{
  return (riscos_swi(n | RISCOS_X_BIT, r) & RISCOS_FLAG_V) == 0;
}

/* --- the output buffer ------------------------------------------------ */

typedef struct {
  uint8_t *b;
  size_t   n, cap;
} buf_t;

static void need(buf_t *o, size_t more)
{
  if (o->n + more <= o->cap)
    return;
  while (o->n + more > o->cap)
    o->cap = o->cap ? o->cap * 2 : 4096;
  if ((o->b = realloc(o->b, o->cap)) == NULL) {
    fputs("riscosfonts: out of memory\n", stderr);
    exit(1);
  }
}

static void put8(buf_t *o, unsigned v)  { need(o, 1); o->b[o->n++] = (uint8_t)v; }
static void put16(buf_t *o, unsigned v) { put8(o, v >> 8); put8(o, v); }
static void put32(buf_t *o, uint32_t v) { put16(o, v >> 16); put16(o, v & 0xFFFF); }
static void putbytes(buf_t *o, const void *p, size_t n)
{
  need(o, n);
  memcpy(o->b + o->n, p, n);
  o->n += n;
}
static void pad4(buf_t *o) { while (o->n & 3) put8(o, 0); }
static void set16(buf_t *o, size_t at, unsigned v) { o->b[at] = (uint8_t)(v >> 8); o->b[at + 1] = (uint8_t)v; }
static void set32(buf_t *o, size_t at, uint32_t v) { set16(o, at, v >> 16); set16(o, at + 2, v & 0xFFFF); }

/* --- glyphs ----------------------------------------------------------- */

typedef struct {
  char     op;                             /* 'M', 'L', 'C' */
  int32_t  x[3], y[3];
} seg_t;

typedef struct {
  uint32_t code;                           /* Unicode; 0 for .notdef */
  int32_t  advance;
  int32_t  box[4];                         /* xmin ymin xmax ymax; all 0 if empty */
  buf_t    cs;                             /* its Type 2 charstring */
} glyph_t;

static glyph_t glyphs[MAX_GLYPHS];
static unsigned nglyphs;

static int32_t round_div(int64_t a, int64_t b)
{
  return (int32_t)(a >= 0 ? (a + b / 2) / b : -((-a + b / 2) / b));
}

/* Type 2 charstring numbers. */
static void cs_num(buf_t *o, int32_t v)
{
  if (v >= -107 && v <= 107)
    put8(o, (unsigned)(v + 139));
  else if (v >= 108 && v <= 1131) {
    v -= 108;
    put8(o, (unsigned)(v / 256 + 247));
    put8(o, (unsigned)(v % 256));
  } else if (v >= -1131 && v <= -108) {
    v = -v - 108;
    put8(o, (unsigned)(v / 256 + 251));
    put8(o, (unsigned)(v % 256));
  } else {
    put8(o, 28);
    put16(o, (unsigned)(uint16_t)(int16_t)v);
  }
}

/* A contour's signed area, twice, from its points (curves by their
 * control polygon, which is near enough for which way it runs). */
static int64_t contour_area(const seg_t *s, unsigned n)
{
  int64_t a = 0;
  int32_t px = s[0].x[0], py = s[0].y[0];

  for (unsigned i = 1; i < n; i++) {
    unsigned k = s[i].op == 'C' ? 3 : 1;

    for (unsigned j = 0; j < k; j++) {
      a += (int64_t)px * s[i].y[j] - (int64_t)s[i].x[j] * py;
      px = s[i].x[j];
      py = s[i].y[j];
    }
  }
  a += (int64_t)px * s[0].y[0] - (int64_t)s[0].x[0] * py;
  return a;
}

/* Whether (x, y) is inside a contour, even-odd, by its control polygon. */
static bool contour_holds(const seg_t *s, unsigned n, int32_t x, int32_t y)
{
  bool    in = false;
  int32_t px = s[0].x[0], py = s[0].y[0];

  for (unsigned i = 1; i <= n; i++) {
    unsigned k = i < n ? (s[i].op == 'C' ? 3 : 1) : 1;

    for (unsigned j = 0; j < k; j++) {
      int32_t qx = i < n ? s[i].x[j] : s[0].x[0], qy = i < n ? s[i].y[j] : s[0].y[0];

      if ((py > y) != (qy > y) &&
          x < px + (double)(qx - px) * (y - py) / (double)(qy - py))
        in = !in;
      px = qx;
      py = qy;
    }
  }
  return in;
}

/* A contour run the other way: the same segments from the end. */
static void contour_reverse(seg_t *s, unsigned n)
{
  seg_t   *t = malloc(n * sizeof *t);
  int32_t  ex, ey;

  if (t == NULL)
    return;
  /* the end point of each segment */
  ex = s[n - 1].op == 'C' ? s[n - 1].x[2] : s[n - 1].x[0];
  ey = s[n - 1].op == 'C' ? s[n - 1].y[2] : s[n - 1].y[0];
  t[0].op = 'M';
  t[0].x[0] = ex;
  t[0].y[0] = ey;
  for (unsigned i = n - 1, o = 1; i >= 1; i--, o++) {
    int32_t sx = s[i - 1].op == 'C' ? s[i - 1].x[2] : s[i - 1].x[0];
    int32_t sy = s[i - 1].op == 'C' ? s[i - 1].y[2] : s[i - 1].y[0];

    t[o].op = s[i].op;
    if (s[i].op == 'C') {
      t[o].x[0] = s[i].x[1]; t[o].y[0] = s[i].y[1];
      t[o].x[1] = s[i].x[0]; t[o].y[1] = s[i].y[0];
      t[o].x[2] = sx;        t[o].y[2] = sy;
    } else {
      t[o].x[0] = sx;
      t[o].y[0] = sy;
    }
  }
  memcpy(s, t, n * sizeof *t);
  free(t);
}

/* The Draw path object in the buffer, made into a charstring.  even_odd:
 * the path is filled even-odd, so its contours are turned for non-zero. */
static void make_glyph(glyph_t *g, const uint32_t *w, size_t words, int32_t scale, bool even_odd)
{
  static seg_t segs[16384];
  static unsigned starts[2048];
  unsigned n = 0, ncont = 0;
  int32_t  cx = 0, cy = 0;
  bool     first = true;

  g->box[0] = g->box[1] = INT32_MAX;
  g->box[2] = g->box[3] = INT32_MIN;
  for (size_t i = 0; i < words && n < 16384;) {
    uint32_t op = w[i++];
    seg_t   *s = &segs[n];
    unsigned k;

    if (op == 0)
      break;
    if (op == 5)                            /* close: CFF closes at each move */
      continue;
    if (op == 2) {
      if (ncont >= 2048)
        break;
      starts[ncont++] = n;
      s->op = 'M';
      k = 1;
    } else if (op == 8) {
      s->op = 'L';
      k = 1;
    } else if (op == 6) {
      s->op = 'C';
      k = 3;
    } else {
      break;                                /* not a path element we know */
    }
    if (i + 2 * k > words)
      break;
    for (unsigned j = 0; j < k; j++) {
      s->x[j] = round_div((int32_t)w[i++], scale);
      s->y[j] = round_div((int32_t)w[i++], scale);
      if (s->x[j] < g->box[0]) g->box[0] = s->x[j];
      if (s->y[j] < g->box[1]) g->box[1] = s->y[j];
      if (s->x[j] > g->box[2]) g->box[2] = s->x[j];
      if (s->y[j] > g->box[3]) g->box[3] = s->y[j];
    }
    n++;
  }
  if (n == 0)
    g->box[0] = g->box[1] = g->box[2] = g->box[3] = 0;

  if (even_odd)
    for (unsigned c = 0; c < ncont; c++) {
      unsigned at = starts[c], len = (c + 1 < ncont ? starts[c + 1] : n) - at;
      unsigned depth = 0;
      int64_t  area;

      if (len < 2)
        continue;
      for (unsigned d = 0; d < ncont; d++) {
        unsigned dat = starts[d], dlen = (d + 1 < ncont ? starts[d + 1] : n) - dat;

        if (d != c && dlen >= 2 && contour_holds(&segs[dat], dlen, segs[at].x[0], segs[at].y[0]))
          depth++;
      }
      area = contour_area(&segs[at], len);
      if ((area > 0) != (depth % 2 == 0) && area != 0)
        contour_reverse(&segs[at], len);
    }

  /* The charstring: the width first, then each segment relative. */
  cs_num(&g->cs, g->advance);
  for (unsigned i = 0; i < n; i++) {
    seg_t *s = &segs[i];

    if (first && s->op != 'M')
      continue;
    if (s->op == 'M') {
      if (first) {
        first = false;
      }
      cs_num(&g->cs, s->x[0] - cx);
      cs_num(&g->cs, s->y[0] - cy);
      put8(&g->cs, 21);                     /* rmoveto */
      cx = s->x[0];
      cy = s->y[0];
    } else if (s->op == 'L') {
      cs_num(&g->cs, s->x[0] - cx);
      cs_num(&g->cs, s->y[0] - cy);
      put8(&g->cs, 5);                      /* rlineto */
      cx = s->x[0];
      cy = s->y[0];
    } else {
      for (unsigned j = 0; j < 3; j++) {
        cs_num(&g->cs, s->x[j] - cx);
        cs_num(&g->cs, s->y[j] - cy);
        cx = s->x[j];
        cy = s->y[j];
      }
      put8(&g->cs, 8);                      /* rrcurveto */
    }
  }
  put8(&g->cs, 14);                         /* endchar */
}

/* --- reading a face through the Font Manager -------------------------- */

static uint32_t *pathbuf;

/* One character painted to the buffer: its path object's words (NULL
 * when it has none), and its advance in units. */
static bool read_char(long handle, uint32_t code, const uint32_t **path, size_t *words,
                      bool *even_odd, int32_t *advance)
{
  char  s[8];
  int   n;
  long  r[10];

  if (code < 0x80) { s[0] = (char)code; n = 1; }
  else if (code < 0x800) { s[0] = (char)(0xC0 | code >> 6); s[1] = (char)(0x80 | (code & 63)); n = 2; }
  else if (code < 0x10000) {
    s[0] = (char)(0xE0 | code >> 12); s[1] = (char)(0x80 | ((code >> 6) & 63));
    s[2] = (char)(0x80 | (code & 63)); n = 3;
  } else {
    s[0] = (char)(0xF0 | code >> 18); s[1] = (char)(0x80 | ((code >> 12) & 63));
    s[2] = (char)(0x80 | ((code >> 6) & 63)); s[3] = (char)(0x80 | (code & 63)); n = 4;
  }
  s[n] = 0;

  riscos_clear_regs(r);
  r[0] = handle;
  r[1] = (long)s;
  r[2] = (1 << 8) | (1 << 7);               /* the handle in R0, the length in R7 */
  r[3] = 0x7FFFFFFF;
  r[4] = 0x7FFFFFFF;
  r[7] = n;
  if (!swi(Font_ScanString, r))
    return false;
  *advance = round_div(r[3], 1000);         /* millipoints at 1000 points */

  pathbuf[0] = 0;
  pathbuf[1] = PATH_BYTES - 8;
  riscos_clear_regs(r);
  r[0] = 1 << 4;                            /* outlines, never bitmaps */
  r[1] = (long)pathbuf;
  if (!swi(Font_SwitchOutputToBuffer, r))
    return false;
  riscos_clear_regs(r);
  r[0] = handle;
  r[1] = (long)s;
  r[2] = (1 << 4) | (1 << 8) | (1 << 7);    /* OS units, the handle, the length */
  r[3] = 0;
  r[4] = 0;
  r[7] = n;
  (void)swi(Font_Paint, r);
  riscos_clear_regs(r);
  r[0] = 0;
  r[1] = 0;
  (void)swi(Font_SwitchOutputToBuffer, r);

  /* Every path object in the buffer (a composite character, such as
   * t with a stroke, is one object for each of its parts), their
   * elements put together, each one's end word left out. */
  *path = NULL;
  *words = 0;
  {
    static uint32_t joined[PATH_BYTES / 4];
    size_t          at = 0, n = 0;

    while (at + 10 < PATH_BYTES / 4 && pathbuf[at] == 2 && pathbuf[at + 1] > 44 &&
           at + pathbuf[at + 1] / 4 <= PATH_BYTES / 4) {
      size_t len = (pathbuf[at + 1] - 40) / 4;

      if (n == 0)
        *even_odd = (pathbuf[at + 9] & (1u << 6)) != 0;
      memcpy(joined + n, pathbuf + at + 10, len * 4);
      n += len;
      if (n > 0 && joined[n - 1] == 0)
        n--;                                /* its end */
      at += pathbuf[at + 1] / 4;
    }
    if (n > 0) {
      joined[n++] = 0;
      *path = joined;
      *words = n;
    }
  }
  return true;
}

static const uint32_t ranges[][2] = {
  { 0x0020, 0x007E }, { 0x00A0, 0x024F }, { 0x0250, 0x02FF }, { 0x0300, 0x036F },
  { 0x0370, 0x03FF }, { 0x0400, 0x052F }, { 0x1E00, 0x1EFF }, { 0x2000, 0x206F },
  { 0x2070, 0x209F }, { 0x20A0, 0x20CF }, { 0x2100, 0x218F }, { 0x2190, 0x21FF },
  { 0x2200, 0x22FF }, { 0x2300, 0x23FF }, { 0x2460, 0x24FF }, { 0x2500, 0x25FF },
  { 0x2600, 0x26FF }, { 0x2700, 0x27BF }, { 0xF000, 0xF0FF }, { 0xFB00, 0xFB06 },
};

static bool is_space(uint32_t c)
{
  return c == 0x20 || c == 0xA0 || (c >= 0x2000 && c <= 0x200A) || c == 0x202F || c == 0x205F;
}

/* The whole face read into glyphs[]. */
static bool read_face(const char *id)
{
  char           find[300];
  long           r[10];
  long           handle;
  int32_t        scale, miss_adv = -1;
  const uint32_t *path;
  size_t         words;
  bool           eo = false;

  for (unsigned i = 0; i < nglyphs; i++)
    free(glyphs[i].cs.b);
  memset(glyphs, 0, sizeof glyphs);
  nglyphs = 0;

  snprintf(find, sizeof find, "\\F%s\\EUTF8", id);
  riscos_clear_regs(r);
  r[1] = (long)find;
  r[2] = SIZE16;
  r[3] = SIZE16;
  r[4] = DPI;
  r[5] = DPI;
  if (!swi(Font_FindFont, r))
    return false;
  handle = r[0];
  /* Paint needs colours, though a path's are not used. */
  riscos_clear_regs(r);
  r[0] = handle;
  r[1] = (long)0xFFFFFF00;
  r[2] = 0;
  r[3] = 14;
  (void)swi(ColourTrans_SetFontColours, r);

  /* Draw units to the em: the Font Manager scales design units by size,
   * resolution and the mode's eigen factors (c.paint, buffer_char). */
  riscos_clear_regs(r);
  r[0] = -1;
  r[1] = 4;
  scale = 256;
  if (swi(OS_ReadModeVariable, r))
    scale <<= (int)r[2];

  /* .notdef: an empty box. */
  glyphs[0].advance = 500;
  cs_num(&glyphs[0].cs, 500);
  put8(&glyphs[0].cs, 14);
  nglyphs = 1;

  /* A code point the font surely has not: its advance is what "missing" gives. */
  {
    int32_t adv = 0;

    if (read_char(handle, 0xE000, &path, &words, &eo, &adv) && path == NULL)
      miss_adv = adv;
  }

  for (unsigned r0 = 0; r0 < sizeof ranges / sizeof ranges[0]; r0++)
    for (uint32_t c = ranges[r0][0]; c <= ranges[r0][1] && nglyphs < MAX_GLYPHS; c++) {
      glyph_t *g = &glyphs[nglyphs];
      int32_t  adv = 0;

      if (!read_char(handle, c, &path, &words, &eo, &adv))
        continue;
      if (path == NULL && !(is_space(c) && adv > 0 && adv != miss_adv))
        continue;
      g->code = c;
      g->advance = adv;
      make_glyph(g, path, words, scale, eo);
      nglyphs++;
    }

  riscos_clear_regs(r);
  r[0] = handle;
  (void)swi(Font_LoseFont, r);
  return nglyphs > 1;
}

/* --- CFF -------------------------------------------------------------- */

static void cff_index(buf_t *o, buf_t *items, unsigned n)
{
  size_t total = 1;
  unsigned osz;

  put16(o, n);
  if (n == 0)
    return;
  for (unsigned i = 0; i < n; i++)
    total += items[i].n;
  osz = total < 0x100 ? 1 : total < 0x10000 ? 2 : total < 0x1000000 ? 3 : 4;
  put8(o, osz);
  total = 1;
  for (unsigned i = 0; i <= n; i++) {
    for (unsigned b = osz; b-- > 0;)
      put8(o, (unsigned)(total >> (8 * b)) & 0xFF);
    if (i < n)
      total += items[i].n;
  }
  for (unsigned i = 0; i < n; i++)
    putbytes(o, items[i].b, items[i].n);
}

static void dict_int(buf_t *o, int32_t v)
{
  if (v >= -107 && v <= 107)
    put8(o, (unsigned)(v + 139));
  else if (v >= 108 && v <= 1131) {
    v -= 108;
    put8(o, (unsigned)(v / 256 + 247));
    put8(o, (unsigned)(v % 256));
  } else if (v >= -1131 && v <= -108) {
    v = -v - 108;
    put8(o, (unsigned)(v / 256 + 251));
    put8(o, (unsigned)(v % 256));
  } else {
    put8(o, 29);
    put32(o, (uint32_t)v);
  }
}

static void dict_int5(buf_t *o, int32_t v)       /* always 5 bytes: offsets */
{
  put8(o, 29);
  put32(o, (uint32_t)v);
}

typedef struct {
  char family[64], style[64], full[160], ps[160];
  int  weight;
  bool italic, bold;
} names_t;

static void make_cff(buf_t *out, const names_t *nm, const int32_t fbox[4])
{
  static buf_t strings[MAX_GLYPHS + 8], cs[MAX_GLYPHS];
  buf_t    name, top, priv;
  unsigned nstr = 0, sid_full, sid_family, sid_weight;
  size_t   top_at, charset_off, cs_off, priv_off;
  char     gname[16];

  memset(strings, 0, sizeof strings);
  memset(&name, 0, sizeof name);
  memset(&priv, 0, sizeof priv);
#define ADDSTR(s) (putbytes(&strings[nstr], (s), strlen(s)), 391 + nstr++)
  sid_full = ADDSTR(nm->full);
  sid_family = ADDSTR(nm->family);
  sid_weight = ADDSTR(nm->bold ? "Bold" : "Regular");
  for (unsigned i = 1; i < nglyphs; i++) {
    snprintf(gname, sizeof gname, glyphs[i].code < 0x10000 ? "uni%04X" : "u%05X", (unsigned)glyphs[i].code);
    (void)ADDSTR(gname);
  }
#undef ADDSTR
  putbytes(&name, nm->ps, strlen(nm->ps));

  /* Private: nominal and default widths 0. */
  dict_int(&priv, 0);
  put8(&priv, 20);                         /* defaultWidthX */
  dict_int(&priv, 0);
  put8(&priv, 21);                         /* nominalWidthX */

  for (unsigned pass = 0; pass < 2; pass++) {
    buf_t topi;

    memset(&top, 0, sizeof top);
    dict_int(&top, (int32_t)sid_full);   put8(&top, 2);   /* FullName */
    dict_int(&top, (int32_t)sid_family); put8(&top, 3);   /* FamilyName */
    dict_int(&top, (int32_t)sid_weight); put8(&top, 4);   /* Weight */
    for (unsigned i = 0; i < 4; i++)
      dict_int(&top, fbox[i]);
    put8(&top, 5);                                         /* FontBBox */
    dict_int5(&top, pass ? (int32_t)charset_off : 0);  put8(&top, 15);
    dict_int5(&top, pass ? (int32_t)cs_off : 0);       put8(&top, 17);
    dict_int5(&top, (int32_t)priv.n);
    dict_int5(&top, pass ? (int32_t)priv_off : 0);     put8(&top, 18);

    out->n = 0;
    put8(out, 1); put8(out, 0); put8(out, 4); put8(out, 4);   /* header */
    cff_index(out, &name, 1);
    top_at = out->n;
    topi = top;
    cff_index(out, &topi, 1);
    cff_index(out, strings, nstr);
    cff_index(out, NULL, 0);                                 /* no global subrs */
    charset_off = out->n;
    put8(out, 0);                                            /* charset format 0 */
    for (unsigned i = 1; i < nglyphs; i++)
      put16(out, 391 + 3 + (i - 1));
    cs_off = out->n;
    for (unsigned i = 0; i < nglyphs; i++)
      cs[i] = glyphs[i].cs;
    cff_index(out, cs, nglyphs);
    priv_off = out->n;
    putbytes(out, priv.b, priv.n);
    free(top.b);
  }
  (void)top_at;
  for (unsigned i = 0; i < nstr; i++)
    free(strings[i].b);
  free(name.b);
  free(priv.b);
}

/* --- the sfnt --------------------------------------------------------- */

typedef struct {
  char  tag[5];
  buf_t data;
} table_t;

static uint32_t checksum(const uint8_t *p, size_t n)
{
  uint32_t s = 0;

  for (size_t i = 0; i < n; i += 4) {
    uint32_t w = 0;

    for (unsigned j = 0; j < 4; j++)
      w = w << 8 | (i + j < n ? p[i + j] : 0);
    s += w;
  }
  return s;
}

static void name_rec(buf_t *recs, buf_t *str, unsigned id, const char *text)
{
  size_t at = str->n;

  for (const unsigned char *p = (const unsigned char *)text; *p; p++)
    put16(str, *p);                        /* Latin 1 to UTF-16BE */
  put16(recs, 3); put16(recs, 1); put16(recs, 0x409); put16(recs, id);
  put16(recs, (unsigned)(str->n - at)); put16(recs, (unsigned)at);
}

static int cmp_code(const void *a, const void *b)
{
  const glyph_t *x = a, *y = b;

  return x->code < y->code ? -1 : x->code > y->code;
}

static bool write_otf(const char *file, const names_t *nm)
{
  table_t  t[9];
  unsigned nt = 0;
  int32_t  fbox[4] = { 0, 0, 0, 0 }, amax = 0, minl = 0, minr = 0, xext = 0;
  int64_t  asum = 0;
  unsigned acount = 0;
  int32_t  xh = 0, caph = 0, asc, desc;
  uint32_t first = 0xFFFF, last = 0;
  buf_t    o;
  FILE    *f;
  bool     have_box = false;

  memset(t, 0, sizeof t);
  qsort(glyphs + 1, nglyphs - 1, sizeof glyphs[0], cmp_code);
  for (unsigned i = 1; i < nglyphs; i++) {
    glyph_t *g = &glyphs[i];

    if (g->advance > amax) amax = g->advance;
    if (g->advance > 0) { asum += g->advance; acount++; }
    if (g->code < first) first = g->code;
    if (g->code > last) last = g->code;
    if (g->code == 'x') xh = g->box[3];
    if (g->code == 'H') caph = g->box[3];
    if (g->box[0] == 0 && g->box[2] == 0 && g->box[1] == 0 && g->box[3] == 0)
      continue;
    if (!have_box) {
      memcpy(fbox, g->box, sizeof fbox);
      minl = g->box[0];
      minr = g->advance - g->box[2];
      have_box = true;
    }
    if (g->box[0] < fbox[0]) fbox[0] = g->box[0];
    if (g->box[1] < fbox[1]) fbox[1] = g->box[1];
    if (g->box[2] > fbox[2]) fbox[2] = g->box[2];
    if (g->box[3] > fbox[3]) fbox[3] = g->box[3];
    if (g->box[0] < minl) minl = g->box[0];
    if (g->advance - g->box[2] < minr) minr = g->advance - g->box[2];
    if (g->box[2] > xext) xext = g->box[2];
  }
  if (last > 0xFFFF) last = 0xFFFF;
  /* The line: from the ASCII characters' extent (an accented capital
   * would space every line for itself); Windows' clip from all of them. */
  asc = desc = 0;
  for (unsigned i = 1; i < nglyphs; i++)
    if (glyphs[i].code < 0x7F) {
      if (glyphs[i].box[3] > asc) asc = glyphs[i].box[3];
      if (glyphs[i].box[1] < desc) desc = glyphs[i].box[1];
    }
  if (asc <= 0) asc = fbox[3] > 0 ? fbox[3] : 800;
  if (desc >= 0) desc = fbox[1] < 0 ? fbox[1] : -200;

  /* CFF */
  memcpy(t[nt].tag, "CFF ", 5);
  make_cff(&t[nt].data, nm, fbox);
  nt++;

  /* OS/2, version 4 */
  memcpy(t[nt].tag, "OS/2", 5);
  {
    buf_t *b = &t[nt].data;

    put16(b, 4);
    put16(b, acount ? (unsigned)(asum / acount) : 500);
    put16(b, (unsigned)nm->weight);
    put16(b, 5);                           /* medium width */
    put16(b, 0);                           /* fsType: installable */
    put16(b, 650); put16(b, 600); put16(b, 0); put16(b, 75);     /* subscript */
    put16(b, 650); put16(b, 600); put16(b, 0); put16(b, 350);    /* superscript */
    put16(b, 50); put16(b, 300);           /* strikeout */
    put16(b, 0);                           /* family class */
    for (unsigned i = 0; i < 10; i++) put8(b, 0);                /* panose */
    put32(b, 3); put32(b, 0); put32(b, 0); put32(b, 0);          /* Basic Latin, Latin-1 */
    putbytes(b, "ROSX", 4);
    put16(b, (nm->italic ? 1u : 0u) | (nm->bold ? 32u : 0u) |
             (!nm->italic && !nm->bold ? 64u : 0u) | 128u);    /* USE_TYPO_METRICS */
    put16(b, first);
    put16(b, last);
    put16(b, (unsigned)(uint16_t)(int16_t)asc);
    put16(b, (unsigned)(uint16_t)(int16_t)desc);
    put16(b, 0);                           /* typo line gap */
    put16(b, (unsigned)(fbox[3] > asc ? fbox[3] : asc));
    put16(b, (unsigned)(fbox[1] < desc ? -fbox[1] : -desc));
    put32(b, 1); put32(b, 0);              /* code pages: Latin 1 */
    put16(b, (unsigned)(uint16_t)(int16_t)xh);
    put16(b, (unsigned)(uint16_t)(int16_t)caph);
    put16(b, 0); put16(b, 32); put16(b, 1);
  }
  nt++;

  /* cmap: format 4, one segment per run of consecutive codes */
  memcpy(t[nt].tag, "cmap", 5);
  {
    buf_t   *b = &t[nt].data;
    static unsigned s0[MAX_GLYPHS + 1], s1[MAX_GLYPHS + 1], g0[MAX_GLYPHS + 1];
    unsigned segs = 0;

    for (unsigned i = 1; i < nglyphs; i++) {
      if (glyphs[i].code > 0xFFFF)
        break;
      if (segs > 0 && glyphs[i].code == s1[segs - 1] + 1 && i == g0[segs - 1] + (s1[segs - 1] - s0[segs - 1]) + 1) {
        s1[segs - 1]++;
        continue;
      }
      s0[segs] = s1[segs] = glyphs[i].code;
      g0[segs] = i;
      segs++;
    }
    s0[segs] = s1[segs] = 0xFFFF;
    g0[segs] = 1;                          /* delta 1: 0xFFFF -> 0 */
    segs++;
    put16(b, 0); put16(b, 1);
    put16(b, 3); put16(b, 1); put32(b, 12);
    {
      unsigned len = 16 + 8 * segs, sr = 1, es = 0;

      while (sr * 2 <= segs) { sr *= 2; es++; }
      put16(b, 4); put16(b, len); put16(b, 0);
      put16(b, segs * 2); put16(b, sr * 2); put16(b, es); put16(b, segs * 2 - sr * 2);
      for (unsigned i = 0; i < segs; i++) put16(b, s1[i]);
      put16(b, 0);
      for (unsigned i = 0; i < segs; i++) put16(b, s0[i]);
      for (unsigned i = 0; i < segs; i++) put16(b, (g0[i] - s0[i]) & 0xFFFF);
      for (unsigned i = 0; i < segs; i++) put16(b, 0);
    }
  }
  nt++;

  /* head */
  memcpy(t[nt].tag, "head", 5);
  {
    buf_t *b = &t[nt].data;

    put32(b, 0x00010000); put32(b, 0x00010000);
    put32(b, 0);                           /* checkSumAdjustment, later */
    put32(b, 0x5F0F3CF5);
    put16(b, 3); put16(b, UPM);
    put32(b, 0); put32(b, 0); put32(b, 0); put32(b, 0);
    for (unsigned i = 0; i < 4; i++) put16(b, (unsigned)(uint16_t)(int16_t)fbox[i]);
    put16(b, (nm->bold ? 1u : 0u) | (nm->italic ? 2u : 0u));
    put16(b, 8); put16(b, 2); put16(b, 0); put16(b, 0);
  }
  nt++;

  /* hhea */
  memcpy(t[nt].tag, "hhea", 5);
  {
    buf_t *b = &t[nt].data;

    put32(b, 0x00010000);
    put16(b, (unsigned)(uint16_t)(int16_t)asc);
    put16(b, (unsigned)(uint16_t)(int16_t)desc);
    put16(b, 0);
    put16(b, (unsigned)amax);
    put16(b, (unsigned)(uint16_t)(int16_t)minl);
    put16(b, (unsigned)(uint16_t)(int16_t)minr);
    put16(b, (unsigned)(uint16_t)(int16_t)xext);
    put16(b, 1); put16(b, 0); put16(b, 0);
    put16(b, 0); put16(b, 0); put16(b, 0); put16(b, 0);
    put16(b, 0);
    put16(b, nglyphs);
  }
  nt++;

  /* hmtx */
  memcpy(t[nt].tag, "hmtx", 5);
  for (unsigned i = 0; i < nglyphs; i++) {
    put16(&t[nt].data, (unsigned)glyphs[i].advance);
    put16(&t[nt].data, (unsigned)(uint16_t)(int16_t)glyphs[i].box[0]);
  }
  nt++;

  /* maxp 0.5 */
  memcpy(t[nt].tag, "maxp", 5);
  put32(&t[nt].data, 0x00005000);
  put16(&t[nt].data, nglyphs);
  nt++;

  /* name */
  memcpy(t[nt].tag, "name", 5);
  {
    buf_t       recs, str, *b = &t[nt].data;
    char        f1[160], unique[200];
    const char *s2;
    unsigned    count = 7;

    memset(&recs, 0, sizeof recs);
    memset(&str, 0, sizeof str);
    /* IDs 1 and 2: the four-style family (Regular, Italic, Bold, Bold
     * Italic); 16 and 17 the family and style as they are. */
    s2 = nm->bold ? (nm->italic ? "Bold Italic" : "Bold") : (nm->italic ? "Italic" : "Regular");
    if (nm->weight == 400 || nm->weight == 700)
      snprintf(f1, sizeof f1, "%s", nm->family);
    else
      snprintf(f1, sizeof f1, "%s %s", nm->family, nm->style);
    snprintf(unique, sizeof unique, "RISC OS: %s", nm->full);
    name_rec(&recs, &str, 1, f1);
    name_rec(&recs, &str, 2, (nm->weight == 400 || nm->weight == 700) ? s2 : (nm->italic ? "Italic" : "Regular"));
    name_rec(&recs, &str, 3, unique);
    name_rec(&recs, &str, 4, nm->full);
    name_rec(&recs, &str, 6, nm->ps);
    name_rec(&recs, &str, 16, nm->family);
    name_rec(&recs, &str, 17, nm->style);
    put16(b, 0); put16(b, count); put16(b, 6 + 12 * count);
    putbytes(b, recs.b, recs.n);
    putbytes(b, str.b, str.n);
    free(recs.b);
    free(str.b);
  }
  nt++;

  /* post 3.0 */
  memcpy(t[nt].tag, "post", 5);
  {
    buf_t *b = &t[nt].data;

    put32(b, 0x00030000);
    put32(b, 0);                           /* italic angle: not known */
    put16(b, (unsigned)(uint16_t)(int16_t)-100); put16(b, 50);
    put32(b, 0); put32(b, 0); put32(b, 0); put32(b, 0); put32(b, 0);
  }
  nt++;

  /* The file: tables in tag order. */
  for (unsigned i = 0; i < nt; i++)
    for (unsigned j = i + 1; j < nt; j++)
      if (strcmp(t[j].tag, t[i].tag) < 0) {
        table_t x = t[i];

        t[i] = t[j];
        t[j] = x;
      }
  memset(&o, 0, sizeof o);
  {
    unsigned sr = 1, es = 0;
    size_t   off = 12 + 16 * nt, head_at = 0;

    while (sr * 2 <= nt) { sr *= 2; es++; }
    put32(&o, 0x4F54544F);                 /* 'OTTO' */
    put16(&o, nt); put16(&o, sr * 16); put16(&o, es); put16(&o, nt * 16 - sr * 16);
    for (unsigned i = 0; i < nt; i++) {
      putbytes(&o, t[i].tag, 4);
      put32(&o, checksum(t[i].data.b, t[i].data.n));
      put32(&o, (uint32_t)off);
      put32(&o, (uint32_t)t[i].data.n);
      if (strcmp(t[i].tag, "head") == 0)
        head_at = off;
      off += (t[i].data.n + 3) & ~(size_t)3;
    }
    for (unsigned i = 0; i < nt; i++) {
      putbytes(&o, t[i].data.b, t[i].data.n);
      pad4(&o);
      free(t[i].data.b);
    }
    set32(&o, head_at + 8, 0xB1B0AFBA - checksum(o.b, o.n));
  }

  {
    char tmp[1100];

    snprintf(tmp, sizeof tmp, "%s.new", file);
    if ((f = fopen(tmp, "wb")) == NULL) {
      free(o.b);
      return false;
    }
    if (fwrite(o.b, 1, o.n, f) != o.n) {
      fclose(f);
      remove(tmp);
      free(o.b);
      return false;
    }
    fclose(f);
    free(o.b);
    return rename(tmp, file) == 0;
  }
}

/* --- names ------------------------------------------------------------ */

static void make_names(const char *id, names_t *nm)
{
  const char *dot = strchr(id, '.');
  char        rest[128], words[128] = "";
  size_t      fl = dot != NULL ? (size_t)(dot - id) : strlen(id);

  memset(nm, 0, sizeof *nm);
  snprintf(nm->family, sizeof nm->family, "%.*s", (int)fl, id);
  snprintf(rest, sizeof rest, "%s", dot != NULL ? dot + 1 : "");
  nm->weight = 400;
  for (char *w = strtok(rest, "."); w != NULL; w = strtok(NULL, ".")) {
    if (strcasecmp(w, "Medium") == 0 || strcasecmp(w, "Regular") == 0 ||
        strcasecmp(w, "Roman") == 0 || strcasecmp(w, "Book") == 0 || strcasecmp(w, "Normal") == 0)
      continue;                             /* RISC OS's Medium is the regular weight */
    if (strcasecmp(w, "Thin") == 0) nm->weight = 100;
    else if (strcasecmp(w, "ExtraLight") == 0 || strcasecmp(w, "UltraLight") == 0) nm->weight = 200;
    else if (strcasecmp(w, "Light") == 0) nm->weight = 300;
    else if (strcasecmp(w, "Demi") == 0 || strcasecmp(w, "DemiBold") == 0 ||
             strcasecmp(w, "SemiBold") == 0) nm->weight = 600;
    else if (strcasecmp(w, "Bold") == 0) nm->weight = 700;
    else if (strcasecmp(w, "ExtraBold") == 0 || strcasecmp(w, "UltraBold") == 0 ||
             strcasecmp(w, "Heavy") == 0) nm->weight = 800;
    else if (strcasecmp(w, "Black") == 0 || strcasecmp(w, "Ultra") == 0) nm->weight = 900;
    else if (strcasecmp(w, "Italic") == 0 || strcasecmp(w, "Oblique") == 0 ||
             strcasecmp(w, "Slanted") == 0 || strcasecmp(w, "Slant") == 0) nm->italic = true;
    if (words[0] != 0)
      strncat(words, " ", sizeof words - strlen(words) - 1);
    strncat(words, w, sizeof words - strlen(words) - 1);
  }
  nm->bold = nm->weight >= 700;
  snprintf(nm->style, sizeof nm->style, "%s", words[0] != 0 ? words : "Regular");
  snprintf(nm->full, sizeof nm->full, "%s %s", nm->family, nm->style);
  snprintf(nm->ps, sizeof nm->ps, "%s-%s", nm->family, nm->style);
  for (char *p = nm->ps; *p; p++)
    if (*p == ' ' || *p < 33 || *p > 126 || strchr("[](){}<>/%", *p) != NULL)
      *p = '-';
  if (strcmp(nm->style, "Regular") == 0)
    snprintf(nm->ps, sizeof nm->ps, "%s", nm->family);
}

/* --- where a face's Outlines are -------------------------------------- */

/* The Outlines file of a face, if it is a RISC OS font: its addresses
 * and length, the stamp a written file is kept by. */
static bool outlines_of(const char *id, char *stamp, size_t size)
{
  static char path[1024];
  long        r[10];
  char       *p, *next;
  static const char *const leaves[] = { "Outlines0", "Outlines" };

  riscos_clear_regs(r);
  r[0] = (long)"Font$Path";
  r[1] = (long)path;
  r[2] = sizeof path - 1;
  r[3] = 0;
  r[4] = 3;                                 /* expanded */
  if (!swi(OS_ReadVarVal, r))
    snprintf(path, sizeof path, "Resources:$.Fonts.");
  else
    path[r[2]] = 0;
  for (p = path; p != NULL && *p; p = next) {
    next = strchr(p, ',');
    if (next != NULL)
      *next++ = 0;
    for (unsigned l = 0; l < 2; l++) {
      char name[1200];

      snprintf(name, sizeof name, "%s%s.%s", p, id, leaves[l]);
      riscos_clear_regs(r);
      r[0] = 17;
      r[1] = (long)name;
      if (swi(OS_File, r) && r[0] == 1) {
        snprintf(stamp, size, "%08lX%08lX%08lX", (unsigned long)r[2] & 0xFFFFFFFFul,
                 (unsigned long)r[3] & 0xFFFFFFFFul, (unsigned long)r[4] & 0xFFFFFFFFul);
        return true;
      }
    }
  }
  return false;
}

/* --- the cache's index ------------------------------------------------ */

typedef struct {
  char id[128], stamp[32];
  bool seen;
} entry_t;

static entry_t index_[512];
static unsigned nindex;

static void index_read(const char *dir)
{
  char  file[1100], line[256];
  FILE *f;

  snprintf(file, sizeof file, "%s/index", dir);
  if ((f = fopen(file, "r")) == NULL)
    return;
  while (nindex < 512 && fgets(line, sizeof line, f) != NULL)
    if (sscanf(line, "%127s %31s", index_[nindex].id, index_[nindex].stamp) == 2)
      nindex++;
  fclose(f);
}

static entry_t *index_find(const char *id)
{
  for (unsigned i = 0; i < nindex; i++)
    if (strcmp(index_[i].id, id) == 0)
      return &index_[i];
  return NULL;
}

static void file_of(const char *dir, const char *id, char *out, size_t size)
{
  int n = snprintf(out, size, "%s/", dir);

  for (const char *p = id; *p && n + 5 < (int)size; p++)
    out[n++] = *p == '.' ? '-' : *p;
  snprintf(out + n, size - (size_t)n, ".otf");
}

/* --- the command ------------------------------------------------------ */

int main(int argc, char **argv)
{
  const char *dir;
  const char *skip[16];
  unsigned    nskip = 0, written = 0, kept = 0, removed = 0;
  char        id[256], stamp[32], file[1100];
  long        r[10];

  if (argc < 2) {
    fputs("Syntax: riscosfonts <directory> [-skip Family]...\n", stderr);
    return 2;
  }
  dir = argv[1];
  if (strcmp(dir, "-test") == 0 && argc > 2) {
    if ((pathbuf = malloc(PATH_BYTES)) == NULL || !read_face(argv[2]))
      return 1;
    printf("%u glyphs\n", nglyphs);
    for (unsigned i = 1; i < nglyphs; i++)
      if ((glyphs[i].code < 128 && strchr("Hxgoi ", (int)glyphs[i].code) != NULL) || glyphs[i].code == 0x131 || glyphs[i].code == 0x167 || glyphs[i].code == 0xE9)
        printf("U+%04X adv %d box %d %d %d %d cs %zu\n", (unsigned)glyphs[i].code, glyphs[i].advance,
               glyphs[i].box[0], glyphs[i].box[1], glyphs[i].box[2], glyphs[i].box[3], glyphs[i].cs.n);
    return 0;
  }
  for (int i = 2; i + 1 < argc; i += 2)
    if (strcmp(argv[i], "-skip") == 0 && nskip < 16)
      skip[nskip++] = argv[i + 1];
  if ((pathbuf = malloc(PATH_BYTES)) == NULL)
    return 1;
  index_read(dir);

  for (long counter = 0;;) {
    entry_t *e;
    names_t  nm;
    bool     skipped = false;

    riscos_clear_regs(r);
    r[1] = (long)id;
    r[2] = counter | (1L << 16);           /* return the identifier */
    r[3] = sizeof id;
    if (!swi(Font_ListFonts, r) || (int32_t)r[2] == -1)
      break;
    counter = r[2] & 0xFFFF;
    for (char *p = id; *p; p++)
      if (*p < 32) { *p = 0; break; }
    make_names(id, &nm);
    for (unsigned s = 0; s < nskip; s++)
      if (strcasecmp(nm.family, skip[s]) == 0)
        skipped = true;
    if (skipped || !outlines_of(id, stamp, sizeof stamp))
      continue;
    file_of(dir, id, file, sizeof file);
    e = index_find(id);
    if (e != NULL && strcmp(e->stamp, stamp) == 0 && access(file, R_OK) == 0) {
      e->seen = true;
      kept++;
      continue;
    }
    if (!read_face(id) || !write_otf(file, &nm)) {
      fprintf(stderr, "riscosfonts: %s not written\n", id);
      continue;
    }
    written++;
    if (e == NULL && nindex < 512)
      e = &index_[nindex++];
    if (e != NULL) {
      snprintf(e->id, sizeof e->id, "%s", id);
      snprintf(e->stamp, sizeof e->stamp, "%s", stamp);
      e->seen = true;
    }
  }

  /* Faces gone: their files removed; the index written again. */
  {
    char  name[1100], tmp[1100];
    FILE *f;

    snprintf(name, sizeof name, "%s/index", dir);
    snprintf(tmp, sizeof tmp, "%s/index.new", dir);
    if ((f = fopen(tmp, "w")) != NULL) {
      for (unsigned i = 0; i < nindex; i++) {
        if (!index_[i].seen) {
          file_of(dir, index_[i].id, file, sizeof file);
          if (remove(file) == 0)
            removed++;
          continue;
        }
        fprintf(f, "%s %s\n", index_[i].id, index_[i].stamp);
      }
      fclose(f);
      rename(tmp, name);
    }
  }
  printf("%u written, %u kept, %u removed\n", written, kept, removed);
  return 0;
}
