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
/* svgraster.c: plutosvg (Sources.Lib.plutosvg, MIT) driven for the theme
 * renderer, and the arena its allocations come from (svgalloc.h).  Built
 * with SIMD_CFLAGS in a module: see svgraster.h for when it may run. */

#include <stdbool.h>
#include <string.h>

#include "svgalloc.h"
#include "svgraster.h"
#include "plutosvg.h"

/* --- the arena ------------------------------------------------------------- */

/* Each block is a 16 byte header (its size) and the space, 16-aligned;
 * the last one can grow or go back in place, which is how a growing
 * path array or span buffer behaves. */
static unsigned char *arena_base;
static size_t         arena_size, arena_used, arena_last, arena_peak;

#define HDR 16u

static size_t up16(size_t n)
{
  return (n + 15u) & ~(size_t)15u;
}

void *svga_malloc(size_t size)
{
  size_t need = HDR + up16(size ? size : 1);
  unsigned char *p;

  if (arena_base == NULL || arena_used + need > arena_size)
    return NULL;
  p = arena_base + arena_used;
  *(size_t *)p = size;
  arena_last = arena_used;
  arena_used += need;
  if (arena_used > arena_peak)
    arena_peak = arena_used;
  return p + HDR;
}

void *svga_calloc(size_t count, size_t size)
{
  void *p;

  if (size != 0 && count > (size_t)-1 / size)
    return NULL;
  p = svga_malloc(count * size);
  if (p != NULL)
    memset(p, 0, count * size);
  return p;
}

void svga_free(void *p)
{
  unsigned char *b = (unsigned char *)p - HDR;

  if (p == NULL)
    return;
  if ((size_t)(b - arena_base) == arena_last && arena_last + HDR + up16(*(size_t *)b) == arena_used)
    arena_used = arena_last;              /* the last block: taken back */
}

void *svga_realloc(void *p, size_t size)
{
  unsigned char *b;
  size_t         old;
  void          *n;

  if (p == NULL)
    return svga_malloc(size);
  b = (unsigned char *)p - HDR;
  old = *(size_t *)b;
  if ((size_t)(b - arena_base) == arena_last) {   /* grow in place */
    size_t need = HDR + up16(size ? size : 1);

    if (arena_last + need > arena_size)
      return NULL;
    *(size_t *)b = size;
    arena_used = arena_last + need;
    if (arena_used > arena_peak)
      arena_peak = arena_used;
    return p;
  }
  n = svga_malloc(size);
  if (n != NULL)
    memcpy(n, p, old < size ? old : size);
  return n;
}

size_t svgraster_peak(void)
{
  return arena_peak;
}

/* --- drawing ---------------------------------------------------------------- */

static plutosvg_document_t *doc;
static float                doc_w, doc_h;

int svgraster_open(const char *svg, size_t len, void *arena, size_t size, float *w, float *h)
{
  arena_base = (unsigned char *)arena;
  arena_size = size;
  arena_used = arena_last = 0;
  doc = plutosvg_document_load_from_data(svg, (int)len, -1, -1, NULL, NULL);
  if (doc == NULL)
    return -1;
  doc_w = plutosvg_document_get_width(doc);
  doc_h = plutosvg_document_get_height(doc);
  if (!(doc_w > 0.0f) || !(doc_h > 0.0f)) {
    svgraster_close();
    return -1;
  }
  *w = doc_w;
  *h = doc_h;
  return 0;
}

int svgraster_draw(const char *id, int pw, int ph, uint32_t *argb)
{
  plutovg_surface_t *surface;
  plutovg_canvas_t  *canvas;
  bool               ok;

  if (doc == NULL || pw <= 0 || ph <= 0)
    return -1;
  surface = plutovg_surface_create_for_data((unsigned char *)argb, pw, ph, pw * 4);
  if (surface == NULL)
    return -1;
  canvas = plutovg_canvas_create(surface);
  if (canvas == NULL) {
    plutovg_surface_destroy(surface);
    return -1;
  }
  plutovg_canvas_scale(canvas, (float)pw / doc_w, (float)ph / doc_h);
  ok = plutosvg_document_render(doc, id, canvas, NULL, NULL, NULL);
  plutovg_canvas_destroy(canvas);
  plutovg_surface_destroy(surface);
  return ok ? 0 : -1;
}

void svgraster_close(void)
{
  if (doc != NULL)
    plutosvg_document_destroy(doc);
  doc = NULL;
  arena_used = arena_last = 0;
}
