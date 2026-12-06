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
/* math.h for the SVG renderer built into a module (riscos/ReadMe): the
 * few float functions plutovg and plutosvg call, from riscos/svgmath.
 * KernelLib has no libm; these are for drawing, accurate to a few units
 * in the last place of a float, not IEEE-exact. */
#ifndef __svg_math_h
#define __svg_math_h

#define M_PI 3.14159265358979323846
#define HUGE_VALF (__builtin_huge_valf())
#define INFINITY (__builtin_inff())
#define NAN (__builtin_nanf(""))
#define isnan(x) __builtin_isnan(x)
#define isinf(x) __builtin_isinf(x)
#define isfinite(x) __builtin_isfinite(x)

float  sqrtf(float x);
double sqrt(double x);
float  fabsf(float x);
double fabs(double x);
float  floorf(float x);
float  ceilf(float x);
float  roundf(float x);
long   lroundf(float x);
float  fmodf(float x, float y);
float  hypotf(float x, float y);
double hypot(double x, double y);
float  sinf(float x);
float  cosf(float x);
void   sincosf(float x, float *s, float *c);
float  tanf(float x);
float  atan2f(float y, float x);
float  powf(float x, float y);
float  fminf(float a, float b);
float  fmaxf(float a, float b);

#endif
