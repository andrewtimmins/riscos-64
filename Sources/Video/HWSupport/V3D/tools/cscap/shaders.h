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

/* shaders.h: the V3D 7.1 2D engine's compute shaders, GLSL ES 3.10, the
 * same operations as the VideoCore IV engine's (c.engine, c.shaders2d)
 * and the same arithmetic as the CPU's (c.testengine):
 *
 *   muld(a, b) = (a * b + 127) / 255 for bytes, exact, as
 *   t = a * b + 128, (t + (t >> 8)) >> 8;
 *   over(s, d, a) per byte: min(255, muld(s, a) + muld(d, 255 - a)).
 *
 * Every shader draws one piece: a rectangle of the destination (one
 * clip of a job), w by h pixels from (ox, oy), one invocation a pixel,
 * 16 a workgroup across; the destination is SSBO 0 (32-bit words, ds a
 * row), the source SSBO 1 (ss a row).  The kernel dispatches
 * ceil(w / 16) by h workgroups. */

#ifndef CSCAP_SHADERS_H
#define CSCAP_SHADERS_H

typedef struct {
	const char *name;
	const char *src;
	const char *uniforms[24];       /* in the order the kernel numbers them */
} shader_t;

#define HEAD \
	"#version 310 es\n" \
	"precision highp float;\n" \
	"precision highp int;\n" \
	"layout(local_size_x = 16, local_size_y = 1, local_size_z = 1) in;\n" \
	"layout(std430, binding = 0) buffer D { uint d[]; };\n" \
	"uniform uint ox, oy, w, h, ds;\n" \
	"uint muld(uint a, uint b) { uint t = a * b + 128u; return (t + (t >> 8)) >> 8; }\n" \
	"uint over(uint s, uint t, uint a) {\n" \
	"  uint o = 0u;\n" \
	"  for (uint k = 0u; k < 32u; k += 8u) {\n" \
	"    uint v = muld((s >> k) & 255u, a) + muld((t >> k) & 255u, 255u - a);\n" \
	"    o |= min(v, 255u) << k;\n" \
	"  }\n" \
	"  return o;\n" \
	"}\n" \
	"uint swaprb(uint p) { return (p & 0xFF00FF00u) | ((p >> 16) & 255u) | ((p & 255u) << 16); }\n"

#define PIXEL \
	"  uint x = gl_GlobalInvocationID.x, y = gl_GlobalInvocationID.y;\n" \
	"  if (x >= w || y >= h) return;\n" \
	"  uint i = (oy + y) * ds + ox + x;\n"

#define SRC "layout(std430, binding = 1) readonly buffer S { uint s[]; };\n"

static const shader_t shaders[] = {
	{ "v7s_fill",
	  HEAD
	  "uniform uint colour, alpha;\n"
	  "void main() {\n" PIXEL
	  "  d[i] = over(colour, d[i], alpha);\n"
	  "}\n",
	  { "ox", "oy", "w", "h", "ds", "colour", "alpha", NULL } },

	/* The source pixel of (x, y) is (sx + x, sy + y); a is the global
	 * alpha, or muld(the source's, it) when force is 0 (force 255
	 * ignores the source's: max(sa, force)). */
	{ "v7s_blend",
	  HEAD SRC
	  "uniform uint sx, sy, ss, force, alpha;\n"
	  "void main() {\n" PIXEL
	  "  uint p = s[(sy + y) * ss + sx + x];\n"
	  "  uint a = muld(max(p >> 24, force), alpha);\n"
	  "  d[i] = over(p, d[i], a);\n"
	  "}\n",
	  { "ox", "oy", "w", "h", "ds", "sx", "sy", "ss", "force", "alpha", NULL } },

	/* BLEND at 255 without the source's alpha, red and blue swapped if
	 * swap is 1. */
	{ "v7s_copy",
	  HEAD SRC
	  "uniform uint sx, sy, ss, swap;\n"
	  "void main() {\n" PIXEL
	  "  uint p = s[(sy + y) * ss + sx + x];\n"
	  "  d[i] = swap != 0u ? swaprb(p) : p;\n"
	  "}\n",
	  { "ox", "oy", "w", "h", "ds", "sx", "sy", "ss", "swap", NULL } },

	/* Bilinear: u = x * ax + bx and v = y * ay + by are the source
	 * position less half a pixel (texel centres on whole numbers), in
	 * source pixels; the four texels clamped to the source (sw1 = its
	 * width - 1, sh1 its height - 1); weights in 1/256ths as the CPU's;
	 * then blended as BLEND is. */
	{ "v7s_scale",
	  HEAD SRC
	  "uniform float ax, bx, ay, by;\n"
	  "uniform int sw1, sh1;\n"
	  "uniform uint ss, force, alpha, swap;\n"
	  "void main() {\n" PIXEL
	  "  int u = int(floor((float(x) * ax + bx) * 256.0));\n"
	  "  int v = int(floor((float(y) * ay + by) * 256.0));\n"
	  "  int i0 = clamp(u >> 8, 0, sw1), i1 = clamp((u >> 8) + 1, 0, sw1);\n"
	  "  int j0 = clamp(v >> 8, 0, sh1), j1 = clamp((v >> 8) + 1, 0, sh1);\n"
	  "  uint fx = uint(u & 255), fy = uint(v & 255);\n"
	  "  uint c00 = s[uint(j0) * ss + uint(i0)], c10 = s[uint(j0) * ss + uint(i1)];\n"
	  "  uint c01 = s[uint(j1) * ss + uint(i0)], c11 = s[uint(j1) * ss + uint(i1)];\n"
	  "  uint p = 0u;\n"
	  "  for (uint k = 0u; k < 32u; k += 8u) {\n"
	  "    uint top = ((c00 >> k) & 255u) * (256u - fx) + ((c10 >> k) & 255u) * fx;\n"
	  "    uint bot = ((c01 >> k) & 255u) * (256u - fx) + ((c11 >> k) & 255u) * fx;\n"
	  "    p |= ((top * (256u - fy) + bot * fy + 32768u) >> 16) << k;\n"
	  "  }\n"
	  "  if (swap != 0u) p = swaprb(p);\n"
	  "  uint a = muld(max(p >> 24, force), alpha);\n"
	  "  d[i] = over(p, d[i], a);\n"
	  "}\n",
	  { "ox", "oy", "w", "h", "ds", "ax", "bx", "ay", "by", "sw1", "sh1", "ss", "force", "alpha",
	    "swap", NULL } },

	/* A box-blurred rectangle's shadow (c.testengine shadow_a): the
	 * rectangle moved by (dx, dy) and grown by s each way is (ra, rc) to
	 * (rb, re); the shadow's alpha at a pixel is the product of how far
	 * in it is across and down (each to 4s, in half pixels) times alpha,
	 * over 16 s squared; the destination is darkened by it. */
	{ "v7s_shadow",
	  HEAD
	  "uniform int ra, rb, rc, re, sz;\n"
	  "uniform uint alpha;\n"
	  "void main() {\n" PIXEL
	  "  int X = int(ox + x), Y = int(oy + y);\n"
	  "  int nx = clamp(min(2 * X + 1 - 2 * ra, 2 * rb - (2 * X + 1)), 0, 4 * sz);\n"
	  "  int ny = clamp(min(2 * Y + 1 - 2 * rc, 2 * re - (2 * Y + 1)), 0, 4 * sz);\n"
	  "  float den = 16.0 * float(sz) * float(sz);\n"
	  "  uint a = uint(floor((float(nx) * float(ny) * float(alpha) * 2.0 + den) / (2.0 * den)));\n"
	  "  d[i] = over(0u, d[i], min(a, 255u));\n"
	  "}\n",
	  { "ox", "oy", "w", "h", "ds", "ra", "rb", "rc", "re", "sz", "alpha", NULL } },

	{ NULL, NULL, { NULL } }
};

#endif
