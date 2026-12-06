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
/* svgraster.h: one SVG drawing rasterised by plutosvg (Doc.Plans.SVGTheme
 * 3).  Every call between svgraster_open and svgraster_close uses the
 * floating point unit: in a module, make them inside an OS_SIMD claim
 * (KernelLib simd.h), with no SWI in between.  The arena is the only
 * memory used, so nothing here makes one. */
#ifndef __svgraster_h
#define __svgraster_h

#include <stddef.h>
#include <stdint.h>

/* Read an SVG document into the arena (which is emptied first); its own
 * width and height (user units, the drawing's size at 100 per cent) in
 * *w and *h.  0, or -1 if it is not SVG or the arena is too small. */
int svgraster_open(const char *svg, size_t len, void *arena, size_t arena_size, float *w, float *h);

/* Draw the document, or the element with that id (NULL: all of it), scaled
 * to pw by ph pixels, over argb: pw x ph words, premultiplied &AARRGGBB,
 * rows top first.  0, or -1. */
int svgraster_draw(const char *id, int pw, int ph, uint32_t *argb);

/* The document is finished with. */
void svgraster_close(void);

/* The most of the arena any render has used, in bytes. */
size_t svgraster_peak(void);

#endif
