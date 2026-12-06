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
/* svgstubs.c: what plutovg's canvas and plutosvg link to and the theme's
 * drawings never use: text (plutovg-font.c, with stb_truetype, is not
 * built; an SVG <text> draws nothing) and embedded images (stb_image is
 * not built; an <image> draws nothing).  The theme's drawings have no
 * letters and no pictures (Doc.Plans.SVGTheme 4). */

#include <stdbool.h>
#include <stddef.h>
#include "plutovg.h"

plutovg_surface_t *plutovg_surface_load_from_image_base64(const char *data, int length)
{
  (void)data; (void)length;
  return NULL;
}

plutovg_font_face_cache_t *plutovg_font_face_cache_create(void) { return NULL; }
plutovg_font_face_cache_t *plutovg_font_face_cache_reference(plutovg_font_face_cache_t *c) { return c; }
void plutovg_font_face_cache_destroy(plutovg_font_face_cache_t *c) { (void)c; }

void plutovg_font_face_cache_add(plutovg_font_face_cache_t *c, const char *family, bool bold, bool italic,
                                 plutovg_font_face_t *face)
{
  (void)c; (void)family; (void)bold; (void)italic; (void)face;
}

bool plutovg_font_face_cache_add_file(plutovg_font_face_cache_t *c, const char *family, bool bold, bool italic,
                                      const char *filename, int ttcindex)
{
  (void)c; (void)family; (void)bold; (void)italic; (void)filename; (void)ttcindex;
  return false;
}

plutovg_font_face_t *plutovg_font_face_cache_get(plutovg_font_face_cache_t *c, const char *family, bool bold,
                                                bool italic)
{
  (void)c; (void)family; (void)bold; (void)italic;
  return NULL;
}

plutovg_font_face_t *plutovg_font_face_reference(plutovg_font_face_t *face) { return face; }
void plutovg_font_face_destroy(plutovg_font_face_t *face) { (void)face; }

void plutovg_font_face_get_metrics(const plutovg_font_face_t *face, float size, float *ascent, float *descent,
                                   float *line_gap, plutovg_rect_t *extents)
{
  (void)face; (void)size;
  if (ascent) *ascent = 0;
  if (descent) *descent = 0;
  if (line_gap) *line_gap = 0;
  if (extents) { extents->x = extents->y = extents->w = extents->h = 0; }
}

void plutovg_font_face_get_glyph_metrics(plutovg_font_face_t *face, float size, plutovg_codepoint_t codepoint,
                                         float *advance_width, float *left_side_bearing, plutovg_rect_t *extents)
{
  (void)face; (void)size; (void)codepoint;
  if (advance_width) *advance_width = 0;
  if (left_side_bearing) *left_side_bearing = 0;
  if (extents) { extents->x = extents->y = extents->w = extents->h = 0; }
}

float plutovg_font_face_get_glyph_path(plutovg_font_face_t *face, float size, float x, float y,
                                       plutovg_codepoint_t codepoint, plutovg_path_t *path)
{
  (void)face; (void)size; (void)x; (void)y; (void)codepoint; (void)path;
  return 0;
}

float plutovg_font_face_text_extents(plutovg_font_face_t *face, float size, const void *text, int length,
                                     plutovg_text_encoding_t encoding, plutovg_rect_t *extents)
{
  (void)face; (void)size; (void)text; (void)length; (void)encoding;
  if (extents) { extents->x = extents->y = extents->w = extents->h = 0; }
  return 0;
}

void plutovg_text_iterator_init(plutovg_text_iterator_t *it, const void *text, int length,
                                plutovg_text_encoding_t encoding)
{
  it->text = text;
  it->length = 0;
  it->encoding = encoding;
  it->index = 0;
  (void)length;
}

bool plutovg_text_iterator_has_next(const plutovg_text_iterator_t *it) { (void)it; return false; }
plutovg_codepoint_t plutovg_text_iterator_next(plutovg_text_iterator_t *it) { (void)it; return 0; }
