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
/* svgmath.c: the float functions the SVG renderer calls (include/math.h),
 * for a module, which has no libm.  Built with SIMD_CFLAGS and called only
 * inside an OS_SIMD claim (svgraster).  Square roots and rounding are the
 * instructions; the circular functions are reduced to a quarter turn and
 * use minimax polynomials (Cephes' single precision coefficients), good
 * to about one unit in the last place for the angles a drawing has. */

#include "math.h"

float sqrtf(float x)
{
  float r;
  __asm__("fsqrt %s0, %s1" : "=w"(r) : "w"(x));
  return r;
}

double sqrt(double x)
{
  double r;
  __asm__("fsqrt %d0, %d1" : "=w"(r) : "w"(x));
  return r;
}

float fabsf(float x)
{
  float r;
  __asm__("fabs %s0, %s1" : "=w"(r) : "w"(x));
  return r;
}

double fabs(double x)
{
  double r;
  __asm__("fabs %d0, %d1" : "=w"(r) : "w"(x));
  return r;
}

float floorf(float x)
{
  float r;
  __asm__("frintm %s0, %s1" : "=w"(r) : "w"(x));
  return r;
}

float ceilf(float x)
{
  float r;
  __asm__("frintp %s0, %s1" : "=w"(r) : "w"(x));
  return r;
}

/* Half away from zero, as C's roundf. */
float roundf(float x)
{
  float r;
  __asm__("frinta %s0, %s1" : "=w"(r) : "w"(x));
  return r;
}

long lroundf(float x)
{
  long r;
  __asm__("fcvtas %x0, %s1" : "=r"(r) : "w"(x));
  return r;
}

static float truncf_(float x)
{
  float r;
  __asm__("frintz %s0, %s1" : "=w"(r) : "w"(x));
  return r;
}

float fmodf(float x, float y)
{
  if (y == 0.0f)
    return 0.0f;
  return x - truncf_(x / y) * y;
}

float hypotf(float x, float y)
{
  return sqrtf(x * x + y * y);
}

double hypot(double x, double y)
{
  return sqrt(x * x + y * y);
}

float fminf(float a, float b) { return a < b ? a : b; }
float fmaxf(float a, float b) { return a > b ? a : b; }

/* sin and cos of x in [-pi/4, pi/4]. */
static float sin_poly(float x)
{
  float z = x * x;
  return x + x * z * ((-1.9515295891e-4f * z + 8.3321608736e-3f) * z - 1.6666654611e-1f);
}

static float cos_poly(float x)
{
  float z = x * x;
  return 1.0f - 0.5f * z + z * z * ((2.443315711809948e-5f * z - 1.388731625493765e-3f) * z +
                                    4.166664568298827e-2f);
}

void sincosf(float x, float *s, float *c)
{
  /* x = q * pi/2 + r, |r| <= pi/4 (two-part pi/2 keeps r accurate for
   * the few turns an angle in a drawing makes). */
  float q = roundf(x * 0.63661977236758134f);
  float r = (x - q * 1.5707963705062866f) + q * 4.3711388286737929e-8f;
  float sr = sin_poly(r), cr = cos_poly(r);
  long  n = (long)q & 3;

  switch (n) {
  case 0: *s = sr;  *c = cr;  break;
  case 1: *s = cr;  *c = -sr; break;
  case 2: *s = -sr; *c = -cr; break;
  default: *s = -cr; *c = sr; break;
  }
}

float sinf(float x)
{
  float s, c;
  sincosf(x, &s, &c);
  return s;
}

float cosf(float x)
{
  float s, c;
  sincosf(x, &s, &c);
  return c;
}

float tanf(float x)
{
  float s, c;
  sincosf(x, &s, &c);
  return c == 0.0f ? (s < 0 ? -1e30f : 1e30f) : s / c;
}

/* atan of t in [0, 1]. */
static float atan_unit(float t)
{
  float off = 0.0f;

  if (t > 0.41421356f) {                  /* tan(pi/8): fold about pi/4 */
    t = (t - 1.0f) / (t + 1.0f);
    off = 0.78539816339f;
  }
  {
    float z = t * t;
    return off + t + t * z * (((8.05374449538e-2f * z - 1.38776856032e-1f) * z +
                               1.99777106478e-1f) * z - 3.33329491539e-1f);
  }
}

float atan2f(float y, float x)
{
  float ax = fabsf(x), ay = fabsf(y), a;

  if (ax == 0.0f && ay == 0.0f)
    return 0.0f;
  if (ay <= ax)
    a = atan_unit(ay / ax);
  else
    a = 1.57079632679f - atan_unit(ax / ay);
  if (x < 0.0f)
    a = 3.14159265359f - a;
  return y < 0.0f ? -a : a;
}

/* 2^x and log2 x for powf's general case. */
static float exp2f_(float x)
{
  float  i = floorf(x), f = x - i;
  float  p = 1.0f + f * (0.69314718f + f * (0.24022650f + f * (0.05550411f + f * (0.00961813f +
                                                                              f * 0.00133336f))));
  long   e = (long)i;
  union { float f; unsigned u; } v;

  if (e < -126)
    return 0.0f;
  if (e > 127)
    return 1e38f;
  v.u = (unsigned)(e + 127) << 23;
  return p * v.f;
}

static float log2f_(float x)
{
  union { float f; unsigned u; } v = { x };
  float e = (float)(int)((v.u >> 23) & 255) - 127.0f, m, t, z;

  v.u = (v.u & 0x007FFFFFu) | 0x3F800000u;   /* m in [1, 2) */
  m = v.f;
  t = (m - 1.0f) / (m + 1.0f);
  z = t * t;
  return e + 2.8853900818f * t * (1.0f + z * (0.33333333f + z * (0.2f + z * (0.14285714f +
                                                                           z * 0.11111111f))));
}

float powf(float x, float y)
{
  float yi = truncf_(y);

  if (y == yi && fabsf(y) < 64.0f) {      /* the case plutosvg has: 10^n */
    long  n = (long)y;
    float r = 1.0f, b = x;
    unsigned long k = (unsigned long)(n < 0 ? -n : n);

    while (k != 0) {
      if (k & 1)
        r *= b;
      b *= b;
      k >>= 1;
    }
    return n < 0 ? 1.0f / r : r;
  }
  if (x <= 0.0f)
    return 0.0f;
  return exp2f_(y * log2f_(x));
}
