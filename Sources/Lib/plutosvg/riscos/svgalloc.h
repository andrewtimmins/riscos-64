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
/* svgalloc.h: put in front of every file of plutovg and plutosvg (-include)
 * so that their allocations come from svgraster's arena: a block given to
 * one render and taken back whole after it.  In a module the drawing runs
 * inside an OS_SIMD claim, where a SWI may change the V registers the
 * compiler keeps floats in, so it must make none: the arena is plain C. */
#ifndef __svgalloc_h
#define __svgalloc_h

#include <stddef.h>

void *svga_malloc(size_t size);
void *svga_calloc(size_t count, size_t size);
void *svga_realloc(void *p, size_t size);
void  svga_free(void *p);

#define malloc  svga_malloc
#define calloc  svga_calloc
#define realloc svga_realloc
#define free    svga_free

#endif
