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
/* svgpack.h: a theme's SVG pack made into a sprite file for one screen
 * (Doc.Plans.SVGTheme 3 and 5).  A pack is text:
 *
 *   SVGTheme 1
 *   @icon <name> <w> <h> [max=<px>] [drop=<alpha>,<dy>,<blur>]
 *   <svg width="<w>" height="<h>" ...>...</svg>
 *   @tool <name> <w> <h> base=<index> [mask=1] [grow=1] layers=<p|s><n>,...
 *   <svg ...><g id="l0">...</g><g id="l1">...</g></svg>
 *   @table <name>
 *   <256 colours, RRGGBB, separated by spaces>
 *   @pixels <name> <w> <h> pal=<RRGGBB>,<RRGGBB>,<RRGGBB>,<RRGGBB>
 *   <h rows of w digits 0 to 3>
 *
 * Sizes are pixels of a screen of two OS units a pixel each way (100 per
 * cent, the old "22" sprites); a screen of xos by yos OS units a pixel gets
 * each one ceil(w * 2 / xos) by ceil(h * 2 / yos) pixels.  See svgpack.c
 * for what each kind becomes. */
#ifndef __svgpack_h
#define __svgpack_h

#include <stddef.h>

typedef struct {
  void *(*alloc)(size_t size);            /* plain memory, outside a claim */
  void  (*release)(void *p);
  int   (*fp_begin)(void);                /* 0 if the FP unit may be used */
  void  (*fp_end)(void);
  void   *arena;                          /* svgraster's memory */
  size_t  arena_size;
} svgpack_env_t;

typedef struct {
  unsigned sprites;                       /* made */
  unsigned failed;                        /* entries that could not be drawn */
  char     first_failed[16];              /* the first of them */
} svgpack_stats_t;

/* A sprite file (OS_SpriteOp's file: the area without its first word) for
 * a screen of xos by yos OS units a pixel (1, 2 or 4 each), in memory got
 * from env->alloc, its length in *len.  0; -1 if the pack is not one, or
 * there was no memory. */
int svgpack_render(const svgpack_env_t *env, const char *pack, size_t len, unsigned xos, unsigned yos,
                   unsigned char **file, size_t *file_len, svgpack_stats_t *stats);

/* True if the text starts as a pack does. */
int svgpack_is_pack(const char *pack, size_t len);

#endif
